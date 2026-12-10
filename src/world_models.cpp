#include "world_models.h"
#include "collision.h"
#include "water_config.h"
#include "world_scale.h"
#include "texture.h"
#include "terrain_height.h"
#include <glad/gl.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <assimp/postprocess.h>
#include <assimp/material.h>
#if __has_include(<stb/stb_image.h>)
#include <stb/stb_image.h>
#else
#include <stb_image.h>
#endif
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <initializer_list>
#include <utility>
#include <map>
#include <set>
#include <stdexcept>
#include <vector>

namespace {
namespace fs = std::filesystem;
std::set<std::string> active;
struct Mesh { GLuint vao=0, vbo=0, ebo=0; GLsizei count=0; unsigned material=0; };
// whiteKey: foliage decals painted on a white background (no alpha channel);
// the shader discards near-white pixels so only the leaves remain.
struct Surface { MaterialMaps maps{}; glm::vec3 tint{1}; bool cutout=false; bool whiteKey=false; };

// Uses the same bottom-left image convention as the existing texture loader.
struct Pixels { int w=1,h=1; std::vector<unsigned char> rgba; };
Pixels decode(const aiScene* scene, const fs::path& base, const aiString& name) {
    Pixels p; int channels=0; unsigned char* raw=nullptr;
    stbi_set_flip_vertically_on_load(1);
    if (const aiTexture* t=scene->GetEmbeddedTexture(name.C_Str())) {
        if (t->mHeight==0) raw=stbi_load_from_memory(reinterpret_cast<const unsigned char*>(t->pcData),static_cast<int>(t->mWidth),&p.w,&p.h,&channels,4);
        else {
            p.w=t->mWidth; p.h=t->mHeight; p.rgba.resize(size_t(p.w)*p.h*4);
            for(int y=0;y<p.h;++y) for(int x=0;x<p.w;++x) {
                const auto& q=t->pcData[(p.h-1-y)*p.w+x];
                size_t i=(size_t(y)*p.w+x)*4;
                p.rgba[i]=q.r; p.rgba[i+1]=q.g; p.rgba[i+2]=q.b; p.rgba[i+3]=q.a;
            }
            return p;
        }
    } else {
        std::string n=name.C_Str(); std::replace(n.begin(),n.end(),'\\','/');
        raw=stbi_load((base/fs::path(n)).string().c_str(),&p.w,&p.h,&channels,4);
    }
    if(!raw) throw std::runtime_error("Cannot decode texture: "+std::string(name.C_Str()));
    p.rgba.assign(raw,raw+size_t(p.w)*p.h*4); stbi_image_free(raw); return p;
}
void cap(Pixels& p,int limit) {
    // Box-filter each halving; never upscale original images.
    while(p.w>limit || p.h>limit) {
        int w=std::max(1,p.w/2), h=std::max(1,p.h/2);
        std::vector<unsigned char> out(size_t(w)*h*4);
        for(int y=0;y<h;++y) for(int x=0;x<w;++x) for(int c=0;c<4;++c) {
            unsigned total=0,n=0;
            for(int dy=0;dy<2;++dy) for(int dx=0;dx<2;++dx) {
                int sx=std::min(p.w-1,2*x+dx),sy=std::min(p.h-1,2*y+dy);
                total+=p.rgba[(size_t(sy)*p.w+sx)*4+c]; ++n;
            }
            out[(size_t(y)*w+x)*4+c]=total/n;
        }
        p.w=w;p.h=h;p.rgba.swap(out);
    }
}
GLuint upload(const Pixels& p,int channel=-1) {
    GLuint id=0; glGenTextures(1,&id); glBindTexture(GL_TEXTURE_2D,id);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glPixelStorei(GL_UNPACK_ALIGNMENT,1);
    if(channel<0) glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,p.w,p.h,0,GL_RGBA,GL_UNSIGNED_BYTE,p.rgba.data());
    else {
        std::vector<unsigned char> mono(size_t(p.w)*p.h);
        for(size_t i=0;i<mono.size();++i) mono[i]=p.rgba[i*4+channel];
        glTexImage2D(GL_TEXTURE_2D,0,GL_R8,p.w,p.h,0,GL_RED,GL_UNSIGNED_BYTE,mono.data());
    }
    glGenerateMipmap(GL_TEXTURE_2D); glPixelStorei(GL_UNPACK_ALIGNMENT,4); return id;
}
Pixels solid(unsigned char r,unsigned char g,unsigned char b,unsigned char a=255) { return {1,1,{r,g,b,a}}; }

class Model {
public:
    std::vector<Mesh> meshes;

    std::vector<glm::vec3> collisionTriangles;
    std::vector<Surface> surfaces;
    std::vector<MaterialMaps> maps;
    std::map<std::string,GLuint> textures;
    glm::vec3 low{std::numeric_limits<float>::max()}, high{-std::numeric_limits<float>::max()};
    ~Model() { for(auto& m:meshes){glDeleteVertexArrays(1,&m.vao);glDeleteBuffers(1,&m.vbo);glDeleteBuffers(1,&m.ebo);} for(auto& t:textures) glDeleteTextures(1,&t.second); }
    GLuint mapTexture(const aiScene* scene,const aiMaterial* mat,const fs::path& base,
                      std::initializer_list<aiTextureType> types,Pixels fallback,int channel,int limit,bool opaque=false) {
        aiString name; unsigned uv=0; bool found=false;
        for(auto type:types) if(mat->GetTexture(type,0,&name,nullptr,&uv)==AI_SUCCESS && uv==0){found=true;break;}
        std::string key=found?std::string(name.C_Str()):std::string("constant:")+std::to_string(fallback.rgba[0])+":"+std::to_string(fallback.rgba[1])+":"+std::to_string(fallback.rgba[2]);
        key+=":"+std::to_string(channel)+":"+std::to_string(opaque);
        auto it=textures.find(key); if(it!=textures.end()) return it->second;
        // TASK_31_IMPORT_FALLBACK: evaluate the policy before moving the pixels.
        const bool requiredTexture = channel < 0 && (opaque || fallback.rgba[0] == 255);
        Pixels p = std::move(fallback);
        if(found) { try {p=decode(scene,base,name);} catch(const std::exception& e){if(requiredTexture) throw; std::cerr<<e.what()<<"; using fallback map\n";} }
        // HD remaster: decals such as ivy store a clean cut-out mask in alpha
        // even when the material says OPAQUE. Keep alpha only when it is a
        // genuine mask (mostly fully clear or fully solid, with real holes);
        // otherwise force it opaque as before.
        if(opaque) {
            size_t clear=0,binary=0,count=p.rgba.size()/4;
            for(size_t i=3;i<p.rgba.size();i+=4){unsigned char a=p.rgba[i]; clear+=a<20; binary+=(a<20||a>235);}
            bool mask=found && count>64 && clear>count/25 && binary>count*9/10;
            if(mask) std::cout<<"Alpha mask kept: "<<name.C_Str()<<'\n';
            else for(size_t i=3;i<p.rgba.size();i+=4) p.rgba[i]=255;
        }
        cap(p,limit); GLuint id=upload(p,channel);textures.emplace(key,id);return id;
    }
    void load(const fs::path& path,int limit) {
        Assimp::Importer importer;
        const aiScene* scene=importer.ReadFile(path.string(),aiProcess_Triangulate|aiProcess_JoinIdenticalVertices|aiProcess_GenSmoothNormals|aiProcess_PreTransformVertices|aiProcess_ValidateDataStructure);
        if(!scene || !scene->mNumMeshes) throw std::runtime_error(importer.GetErrorString());
        // VRAM budget: models with only a few texture atlases keep 4K detail;
        // models with many maps (27 in the WW2 house) are capped at 2K so the
        // whole village fits in a 4 GB laptop GPU.
        if(scene->mNumTextures>0 && scene->mNumTextures<=4) limit=std::max(limit,4096);
        surfaces.resize(scene->mNumMaterials);
        std::set<unsigned> used; for(unsigned i=0;i<scene->mNumMeshes;++i)used.insert(scene->mMeshes[i]->mMaterialIndex);
        for(unsigned i:used) {
            const aiMaterial* mat=scene->mMaterials[i]; auto& s=surfaces[i];
            aiString mode; mat->Get("$mat.gltf.alphaMode",0,0,mode);
            s.cutout=std::string(mode.C_Str())=="MASK"||std::string(mode.C_Str())=="BLEND";
            const std::string materialName=mat->GetName().C_Str();
            s.whiteKey=materialName.rfind("List_",0)==0;   // ivy leaves in the old French house
            aiColor4D color(1,1,1,1); if(mat->Get(AI_MATKEY_BASE_COLOR,color)!=AI_SUCCESS)mat->Get(AI_MATKEY_COLOR_DIFFUSE,color);
            s.tint=glm::pow(glm::max(glm::vec3(color.r,color.g,color.b),glm::vec3(0)),glm::vec3(1.0f/2.2f));
            float rough=.8f;mat->Get(AI_MATKEY_ROUGHNESS_FACTOR,rough);
            auto value=static_cast<unsigned char>(255*std::clamp(rough,0.f,1.f));
            s.maps.diffuse=mapTexture(scene,mat,path.parent_path(),{aiTextureType_BASE_COLOR,aiTextureType_DIFFUSE},solid(255,255,255),-1,limit,!s.cutout);
            s.maps.normal=mapTexture(scene,mat,path.parent_path(),{aiTextureType_NORMALS},solid(128,128,255),-1,limit);
            s.maps.roughness=mapTexture(scene,mat,path.parent_path(),{aiTextureType_DIFFUSE_ROUGHNESS,aiTextureType_UNKNOWN},solid(value,value,value),1,limit);
            maps.push_back(s.maps);
        }
        size_t triangles=0;
        for(unsigned i=0;i<scene->mNumMeshes;++i) {
            const aiMesh* m=scene->mMeshes[i]; std::vector<float> v; std::vector<unsigned> indices;
            v.reserve(size_t(m->mNumVertices)*8);
            for(unsigned j=0;j<m->mNumVertices;++j){const auto& p=m->mVertices[j]; glm::vec3 q(p.x,p.y,p.z);low=glm::min(low,q);high=glm::max(high,q);aiVector3D uv=m->HasTextureCoords(0)?m->mTextureCoords[0][j]:aiVector3D();
    aiVector3D normal = m->HasNormals()
        ? m->mNormals[j]
        : aiVector3D(0,0,0);

    v.insert(v.end(),{
        p.x,p.y,p.z,
        uv.x,uv.y,
        normal.x,normal.y,normal.z
    });
    }
            for(unsigned j=0;j<m->mNumFaces;++j)if(m->mFaces[j].mNumIndices==3)for(unsigned k=0;k<3;++k)indices.push_back(m->mFaces[j].mIndices[k]);
            if(indices.empty())continue;

            // Retain opaque geometry for collision.
            // Ignore transparent foliage materials.
            if (!surfaces[m->mMaterialIndex].cutout)
            {
                for (unsigned int index : indices)
                {
                    const auto& p =
                        m->mVertices[index];

                    collisionTriangles.emplace_back(
                        p.x,p.y,p.z
                    );
                }
            }

            Mesh gpu;gpu.count=static_cast<GLsizei>(indices.size());gpu.material=m->mMaterialIndex;
            glGenVertexArrays(1,&gpu.vao);glGenBuffers(1,&gpu.vbo);glGenBuffers(1,&gpu.ebo);
            glBindVertexArray(gpu.vao);glBindBuffer(GL_ARRAY_BUFFER,gpu.vbo);glBufferData(GL_ARRAY_BUFFER,v.size()*sizeof(float),v.data(),GL_STATIC_DRAW);
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,gpu.ebo);glBufferData(GL_ELEMENT_ARRAY_BUFFER,indices.size()*sizeof(unsigned),indices.data(),GL_STATIC_DRAW);
            glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,8*sizeof(float),nullptr);glEnableVertexAttribArray(0);
            glVertexAttribPointer(1,2,GL_FLOAT,GL_FALSE,8*sizeof(float),reinterpret_cast<void*>(3*sizeof(float)));
    glEnableVertexAttribArray(1);

    glVertexAttribPointer(
        2,3,GL_FLOAT,GL_FALSE,
        8*sizeof(float),
        reinterpret_cast<void*>(5*sizeof(float))
    );

    glEnableVertexAttribArray(2);
    glBindVertexArray(0);
    
            meshes.push_back(gpu);triangles+=indices.size()/3;
        }
        if(meshes.empty()||!std::isfinite(high.y-low.y)||high.y-low.y<1e-5f)throw std::runtime_error("No usable model geometry");
        std::cout<<"World model: "<<path.string()<<" | "<<triangles<<" triangles | bounds "<<(high.x-low.x)<<", "<<(high.y-low.y)<<", "<<(high.z-low.z)<<'\n';
    }
    glm::mat4 transform(glm::vec3 pos,float yaw,glm::vec3 target)const {
        glm::vec3 extent=glm::max(high-low,glm::vec3(.0001f)); glm::vec3 ratios=target/extent;
        float scale=std::min({ratios.x,ratios.y,ratios.z});
        glm::vec3 center((low.x+high.x)*.5f,low.y,(low.z+high.z)*.5f);
        auto mat=glm::translate(glm::mat4(1),pos);mat=glm::rotate(mat,glm::radians(yaw),glm::vec3(0,1,0));mat=glm::scale(mat,glm::vec3(scale));return scaleWorldModel(glm::translate(mat,-center));
    }
    void render(GLuint shader,const glm::mat4& matrix,bool depth)const {
        glUniformMatrix4fv(glGetUniformLocation(shader,"model"),1,GL_FALSE,glm::value_ptr(matrix));
        for(const auto& m:meshes){const auto& s=surfaces[m.material];
            if(depth){glUniform1i(glGetUniformLocation(shader,"alphaCutout"),s.cutout);glUniform1i(glGetUniformLocation(shader,"shadowAlphaTexture"),0);glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,s.maps.diffuse);}
            
    else {
        glUniform1i(
            glGetUniformLocation(shader,"useVertexNormals"),
            1
        );

        glUniform3fv(glGetUniformLocation(shader,"tint")
    ,1,glm::value_ptr(s.tint));
        glUniform1i(glGetUniformLocation(shader,"whiteKeyCutout"),s.whiteKey);
                // One material per call avoids ambiguity for shared diffuse IDs.
                bindMaterialMaps(shader,s.maps.diffuse,std::vector<MaterialMaps>{s.maps});}
            glBindVertexArray(m.vao);glDrawElements(GL_TRIANGLES,m.count,GL_UNSIGNED_INT,nullptr);
        }
        
    glBindVertexArray(0);

    if(depth)
        glUniform1i(
            glGetUniformLocation(shader,"alphaCutout"),0
        );
    else
    {
        glUniform1i(
            glGetUniformLocation(shader,"useVertexNormals"),0
        );
        glUniform1i(glGetUniformLocation(shader,"whiteKeyCutout"),0);
    }
    
    }
};
// collide = false for scenery outside the playable area (no collision cost).
struct Placement { std::string key; glm::vec3 pos; float yaw; glm::vec3 target; bool collide = true; };
}

struct WorldModels::Impl {
    std::map<std::string,std::unique_ptr<Model>> models;
    std::vector<Placement> placements;

    GLuint waterVAO = 0;
    GLuint waterVBO = 0;

    void createWater()
    {
        constexpr float PI = 3.14159265359f;

        std::vector<float> vertices;

        vertices.insert(
            vertices.end(),
            {0.0f, 0.0f, 0.0f}
        );

        for (int i = 0; i <= WATER_SEGMENTS; ++i)
        {
            float angle =
                2.0f * PI * i / WATER_SEGMENTS;

            vertices.insert(
                vertices.end(),
                {
                    std::cos(angle),
                    0.0f,
                    -std::sin(angle)
                }
            );
        }

        glGenVertexArrays(1, &waterVAO);
        glGenBuffers(1, &waterVBO);

        glBindVertexArray(waterVAO);

        glBindBuffer(
            GL_ARRAY_BUFFER, waterVBO
        );

        glBufferData(
            GL_ARRAY_BUFFER,
            vertices.size() * sizeof(float),
            vertices.data(),
            GL_STATIC_DRAW
        );

        glVertexAttribPointer(
            0, 3, GL_FLOAT, GL_FALSE,
            3 * sizeof(float), nullptr
        );

        glEnableVertexAttribArray(0);

        glBindVertexArray(0);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
    }

    ~Impl()
    {
        glDeleteVertexArrays(1, &waterVAO);
        glDeleteBuffers(1, &waterVBO);
    }
};
bool importedWorldHas(const std::string& key){return active.count(key)!=0;}
bool WorldModels::has(const std::string& key)const{return importedWorldHas(key);}
WorldModels::WorldModels():impl(std::make_unique<Impl>()) {
    active.clear();
    for(const char* key:{"house_ww2","house_old","church","fountain","rubble","crate","barrels","opel_truck","willys_jeep","sandbag_cover","villa_ruin","forest_ruin","rubble_photo"}){
        fs::path dir=fs::path("assets/models/world")/key;
        std::ifstream in(dir/"model.path");std::string relative;std::getline(in,relative);
        if(relative.empty())continue;
        try {auto model=std::make_unique<Model>(); model->load(dir/relative,2048);impl->models.emplace(key,std::move(model));active.insert(key);}
        catch(const std::exception& e){std::cerr<<"World model skipped ("<<key<<"): "<<e.what()<<'\n';}
    }
    // HD remaster: optimised M1 Garand for third-person soldiers (not placed in
    // the village; drawn at each soldier's rifle socket by drawRifle()).
    try {
        auto rifle=std::make_unique<Model>();
        rifle->load("assets/models/weapons/m1_garand_world/model.glb",1024);
        impl->models.emplace("rifle",std::move(rifle));
    } catch(const std::exception& e){ std::cerr<<"Third-person rifle model unavailable: "<<e.what()<<'\n'; }

    auto add=[&](std::string key,glm::vec3 p,float yaw,glm::vec3 size){if(has(key))impl->placements.push_back({key,p,yaw,size});};

    // TASK_24_VILLAGE_LAYOUT

    auto house = [&](glm::vec3 position,
                     float yaw,
                     bool damaged,
                     glm::vec3 dimensions)
    {
        std::string key =
            damaged ? "house_ww2" : "house_old";

        if (!has(key))
            key = has("house_ww2")
                ? "house_ww2"
                : "house_old";

        add(key, position, yaw, dimensions);
    };

    if (has("house_ww2") || has("house_old"))
    {
        active.insert("houses");

        // Eight outer buildings.
        for (int side : {-1, 1})
        {
            for (int i = 0; i < 4; ++i)
            {
                float x = 21.5f * side;
                float z = -18.0f + 12.0f * i;

                float yaw =
                    side < 0 ? 90.0f : -90.0f;

                bool damaged =
                    (i + (side > 0)) % 2 == 0;

                // HD remaster: the north-east plot is now the ruined quarter,
                // a decimated photogrammetry villa ruin (see asset_pipeline/).
                if (side > 0 && i == 0 && has("villa_ruin"))
                {
                    add("villa_ruin", {x, 0, z}, -90.0f, {9.6f, 8.5f, 9.6f});
                    continue;
                }

                house(
                    {x, 0, z},
                    yaw,
                    damaged,
                    {9.2f, 10.0f, 8.0f}
                );
            }
        }

        // Four inner buildings.
        // Create narrow streets and alleys.
        for (int side : {-1, 1})
        {
            for (int row : {-1, 1})
            {
                house(
                    {9.5f * side, 0, 14.0f * row},
                    side < 0 ? 90.0f : -90.0f,
                    side == row,
                    {8.4f, 9.5f, 7.2f}
                );
            }
        }
    }

    // Main village landmarks.
    add(
        "church",
        {0, 0, -21.0f},
        0,
        {9.5f, 15.0f, 9.0f}
    );

    add(
        "fountain",
        {0, 0, 0},
        0,
        {4.7f, 3.1f, 4.7f}
    );

    // Military supply crates.
    for (auto p : std::vector<glm::vec3>{
        {-16, 0, -12},
        {-16, 0, -10.8f},
        {16, 0, 12},
        {16, 0, 13.2f},
        {-5, 0, -8},
        {5, 0, 8},
        {-16, 0, 13},
        {16, 0, -13}
    })
    {
        add(
            "crate",
            p,
            12.0f,
            {1.35f, 1.0f, 1.0f}
        );
    }

    // Barrel groups along the side streets.
    add("barrels", {-16,0,-1}, 15,
        {2.2f,1.3f,1.7f});

    add("barrels", {16,0,1}, -25,
        {2.2f,1.3f,1.7f});

    add("barrels", {-3.8f,0,17}, 80,
        {2.2f,1.3f,1.7f});

    add("barrels", {3.8f,0,-16}, -50,
        {2.2f,1.3f,1.7f});

    // Battlefield debris.
    add("rubble", {-16,0,-19}, 25,
        {2.6f,0.8f,2.0f});

    add("rubble", {16,0,19}, 125,
        {2.1f,0.8f,1.8f});

    add("rubble", {-16,0,5}, 60,
        {2.4f,0.75f,1.8f});

    add("rubble", {16,0,-5}, 30,
        {2.4f,0.75f,1.8f});

    // TASK_31_2_BATTLEFIELD_ASSETS: dimensions divided by WORLD_SCALE.
    // Static props share the world renderer, shadow pass and finite box colliders.
    add("opel_truck", {-4.7f,0,0}, 90, glm::vec3(5.9f,2.8f,2.2f)/WORLD_SCALE);
    add("willys_jeep", {5.0f,0,-1.0f}, 90, glm::vec3(3.4f,1.8f,1.6f)/WORLD_SCALE);
    // The imported cover is one naturally-sized sandbag section (~1.79 x 0.818 x 0.9 m).
    // Build the longer barricades from adjoining sections instead of stretching one short mesh.
    add("sandbag_cover", {-5.67f,0,-5.0f}, 0, glm::vec3(1.79f,0.818f,0.9f)/WORLD_SCALE);
    add("sandbag_cover", {-3.93f,0,-5.0f}, 0, glm::vec3(1.79f,0.818f,0.9f)/WORLD_SCALE);
    add("sandbag_cover", {3.93f,0,5.0f}, 0, glm::vec3(1.79f,0.818f,0.9f)/WORLD_SCALE);
    add("sandbag_cover", {5.67f,0,5.0f}, 0, glm::vec3(1.79f,0.818f,0.9f)/WORLD_SCALE);
    // The two shorter cover positions use proportionally reduced sections.
    add("sandbag_cover", {-3.63f,0,11.0f}, 0, glm::vec3(1.3f,0.594f,0.653f)/WORLD_SCALE);
    add("sandbag_cover", {-2.37f,0,11.0f}, 0, glm::vec3(1.3f,0.594f,0.653f)/WORLD_SCALE);
    add("sandbag_cover", {2.37f,0,-10.0f}, 0, glm::vec3(1.3f,0.594f,0.653f)/WORLD_SCALE);
    add("sandbag_cover", {3.63f,0,-10.0f}, 0, glm::vec3(1.3f,0.594f,0.653f)/WORLD_SCALE);
    // =========================================================
    // HD REMASTER: RUINED QUARTER, RUBBLE AND DISTANT SKYLINE
    // =========================================================

    // Photoscanned rubble heaps around the ruin and along the streets.
    add("rubble_photo", {15.2f, 0, -12.6f}, 40, {3.1f, 1.0f, 3.1f});
    add("rubble_photo", {13.6f, 0, -22.4f}, 160, {2.7f, 0.85f, 2.7f});
    add("rubble_photo", {-15.8f, 0, 16.2f}, 200, {2.6f, 0.85f, 2.6f});
    add("rubble_photo", {8.6f, 0, -23.0f}, 110, {2.4f, 0.8f, 2.4f});

    // Background buildings beyond the village wall: they sit on the hills
    // (countrysideHeight) and have no colliders because nobody can reach them.
    auto background = [&](std::string key, float x, float z, float yaw, glm::vec3 size)
    {
        if (!has(key)) return;
        float y = countrysideHeight(x, z) - 0.35f;
        impl->placements.push_back({key, {x, y, z}, yaw, size, false});
    };
    background("forest_ruin", 37.0f, -31.0f, 28.0f, {20.0f, 7.5f, 10.0f});
    background("house_ww2", -46.0f, -12.0f, 90.0f, {9.2f, 10.0f, 8.0f});
    background("house_old", -47.0f, 11.0f, 84.0f, {9.6f, 9.5f, 8.4f});
    background("house_old", 46.0f, -4.0f, -92.0f, {9.4f, 9.6f, 8.2f});
    background("house_ww2", 45.0f, 17.0f, -86.0f, {9.0f, 10.0f, 8.0f});
    background("house_old", -13.0f, 47.0f, 182.0f, {9.8f, 9.6f, 8.6f});
    background("house_ww2", 15.0f, 46.0f, 176.0f, {9.2f, 10.0f, 8.0f});
    background("house_old", -9.0f, -48.0f, 4.0f, {9.0f, 9.0f, 8.0f});
    background("house_ww2", 13.0f, -47.0f, -3.0f, {9.4f, 10.0f, 8.2f});
    background("forest_ruin", -38.0f, -38.0f, 135.0f, {16.0f, 6.0f, 8.0f});
    background("house_old", 39.0f, 39.0f, -135.0f, {9.4f, 9.4f, 8.2f});

    if (has("fountain"))
        impl->createWater();

    std::cout<<"Imported environment placements: "<<impl->placements.size()<<'\n';
}
WorldModels::~WorldModels()=default;
void WorldModels::draw(unsigned int shaderID)const {if(!impl)return;for(const auto& p:impl->placements){const auto& m=*impl->models.at(p.key);m.render(shaderID,m.transform(p.pos,p.yaw,p.target),false);}}
void WorldModels::drawDepth(unsigned int shaderID)const {if(!impl)return;for(const auto& p:impl->placements){const auto& m=*impl->models.at(p.key);m.render(shaderID,m.transform(p.pos,p.yaw,p.target),true);}}

void WorldModels::drawWater(
    unsigned int shaderID,
    float time
) const
{
    if (!impl || !impl->waterVAO)
        return;

    GLint modeLocation = glGetUniformLocation(
        shaderID, "waterSurface"
    );

    glUniform1i(modeLocation, 1);

    glUniform1f(
        glGetUniformLocation(shaderID, "waterTime"),
        time
    );

    glBindVertexArray(impl->waterVAO);

    for (const auto& p : impl->placements)
    {
        if (p.key != "fountain")
            continue;

        const auto& m = *impl->models.at(p.key);

        glm::vec3 extent = m.high - m.low;

        glm::vec3 center(
            (m.low.x + m.high.x) * 0.5f,
            m.low.y + extent.y * WATER_HEIGHT,
            (m.low.z + m.high.z) * 0.5f
        );

        glm::mat4 model =
            m.transform(p.pos, p.yaw, p.target);

        model = glm::translate(
            model, center
        );

        model = glm::scale(
            model,
            glm::vec3(
                extent.x * WATER_RADIUS,
                1.0f,
                extent.z * WATER_RADIUS
            )
        );

        glUniformMatrix4fv(
            glGetUniformLocation(shaderID, "model"),
            1,
            GL_FALSE,
            glm::value_ptr(model)
        );

        glDrawArrays(
            GL_TRIANGLE_FAN,
            0,
            WATER_SEGMENTS + 2
        );
    }

    glBindVertexArray(0);

    // Restore normal material rendering.
    glUniform1i(modeLocation, 0);
}


void WorldModels::destroy(){impl.reset();active.clear();}


// TASK_28_IMPORTED_COLLISION

void WorldModels::addColliders(
    CollisionWorld& collision) const
{
    if (!impl)
        return;

    for (const auto& placement : impl->placements)
    {
        if (!placement.collide)
            continue;

        const auto& model =
            *impl->models.at(placement.key);

        // Use the exact same transformation
        // as the normal rendering pass.
        glm::mat4 matrix = model.transform(
            placement.pos,
            placement.yaw,
            placement.target
        );

        
        bool detailed =
            placement.key == "house_ww2" ||
            placement.key == "house_old" ||
            placement.key == "church" ||
            placement.key == "villa_ruin" ||
            placement.key == "rubble" ||
            placement.key == "barrels";

        if (detailed &&
            !model.collisionTriangles.empty())
        {
            const auto& triangles =
                model.collisionTriangles;

            for (size_t i=0;
                 i+2<triangles.size(); i+=3)
            {
                glm::vec3 a = glm::vec3(
                    matrix*glm::vec4(triangles[i],1)
                );

                glm::vec3 b = glm::vec3(
                    matrix*glm::vec4(triangles[i+1],1)
                );

                glm::vec3 c = glm::vec3(
                    matrix*glm::vec4(triangles[i+2],1)
                );

                collision.addMeshTriangle(a,b,c);
            }
        }
        else
        {
            collision.addBox(
                model.low,
                model.high,
                matrix,
                placement.key != "opel_truck" && placement.key != "willys_jeep"
            );
        }

    }
}


// =============================================================
// THIRD-PERSON RIFLE
// The soldier animation provides a "socket" matrix at the right hand:
// +Z points along the barrel, +Y up (see CombatDisplay). The GLB was
// prepared with the muzzle along -Z, centred, 2.0 units long, so we turn
// it around, scale it to a real Garand length and slide it forward so the
// pistol grip sits in the hand.
// =============================================================
bool WorldModels::hasRifle() const
{
    return impl && impl->models.count("rifle") != 0;
}

void WorldModels::drawRifle(unsigned int shaderID, const glm::mat4& socket, bool depth) const
{
    if (!hasRifle())
        return;
    const auto& rifle = *impl->models.at("rifle");
    const float length = 1.10f;                      // metres, M1 Garand
    glm::mat4 matrix = glm::translate(socket, glm::vec3(0.0f, 0.035f, 0.20f));
    matrix = glm::rotate(matrix, glm::radians(180.0f), glm::vec3(0, 1, 0));
    matrix = glm::scale(matrix, glm::vec3(length / std::max(rifle.high.z - rifle.low.z, 0.001f)));
    matrix = glm::translate(matrix, -(rifle.low + rifle.high) * 0.5f);
    rifle.render(shaderID, matrix, depth);
}
