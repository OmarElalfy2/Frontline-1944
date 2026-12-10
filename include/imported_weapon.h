#pragma once
// TASK_30_1_TEXTURED_VIEWMODEL
#include <glad/gl.h>
#include "weapon_pose.h"
#include "scene_lighting.h"
#ifndef GLFW_INCLUDE_NONE
#define GLFW_INCLUDE_NONE
#endif
#include <GLFW/glfw3.h>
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
#include <cstddef>
#include <cctype>
#include <filesystem>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

class ImportedWeapon {
public:
    // Artistic camera-space settings. If the asset faces backwards, change
    // REVERSE_FORWARD to true. ROLL_DEGREES corrects an upside-down asset.
    static constexpr bool REVERSE_FORWARD = false;
    static constexpr float ROLL_DEGREES = 0.0f;
    static constexpr float DISPLAY_LENGTH = 1.18f;
    ImportedWeapon() = default;
    ImportedWeapon(const ImportedWeapon&) = delete;
    ImportedWeapon& operator=(const ImportedWeapon&) = delete;
    ~ImportedWeapon() { if (glfwGetCurrentContext()) release(); }

    bool draw(int width, int height, const glm::mat4& model) {
        if (width <= 0 || height <= 0) return false;
        State saved;
        if (!attempted) {
            attempted = true;
            try { load(); }
            catch (const std::exception& e) {
                std::cerr << "Textured viewmodel unavailable: " << e.what()
                          << "\nUsing procedural fallback.\n";
                release();
            }
        }
        if (!program || meshes.empty()) return false;
        glEnable(GL_DEPTH_TEST); glDepthMask(GL_TRUE); glDepthFunc(GL_LESS);
        glDisable(GL_CULL_FACE); glDisable(GL_BLEND);
        glClear(GL_DEPTH_BUFFER_BIT);
        const glm::mat4 projection = glm::perspective(glm::radians(VIEWMODEL_FOV),
            float(width)/float(height), 0.03f, 8.0f);
        glUseProgram(program);
        glUniformMatrix4fv(glGetUniformLocation(program,"projection"),1,GL_FALSE,glm::value_ptr(projection));
        glUniformMatrix4fv(glGetUniformLocation(program,"model"),1,GL_FALSE,glm::value_ptr(model));
        glUniform1i(glGetUniformLocation(program,"baseMap"),0);
        glUniform1i(glGetUniformLocation(program,"normalMap"),1);
        glUniform1i(glGetUniformLocation(program,"materialMap"),2);
        {   // Shared scene lighting (see scene_lighting.h).
            const SceneLighting& light=sceneLighting();
            glm::vec3 sunDir=light.viewSunDirection(), sunLight=light.sunColor*light.sunStrength;
            glm::mat3 viewToWorld=glm::transpose(glm::mat3(light.view));
            glUniform3fv(glGetUniformLocation(program,"viewSunDirection"),1,glm::value_ptr(sunDir));
            glUniform3fv(glGetUniformLocation(program,"sunLight"),1,glm::value_ptr(sunLight));
            glUniformMatrix3fv(glGetUniformLocation(program,"viewToWorld"),1,GL_FALSE,glm::value_ptr(viewToWorld));
            glUniform1f(glGetUniformLocation(program,"exposure"),light.exposure);
            glUniform1f(glGetUniformLocation(program,"ambientStrength"),light.ambientStrength);
            glUniform1f(glGetUniformLocation(program,"skyIntensity"),light.skyIntensity);
            glUniform1i(glGetUniformLocation(program,"skyMap"),4);
            glActiveTexture(GL_TEXTURE4); glBindTexture(GL_TEXTURE_2D,light.skyTexture);
            glUniform1i(glGetUniformLocation(program,"shadowMap"),3);
            glActiveTexture(GL_TEXTURE3); glBindTexture(GL_TEXTURE_2D,light.shadowTexture);
            glUniformMatrix4fv(glGetUniformLocation(program,"lightSpaceMatrix"),1,GL_FALSE,glm::value_ptr(light.lightSpaceMatrix));
            glUniform3fv(glGetUniformLocation(program,"cameraPosition"),1,glm::value_ptr(light.cameraPosition));
            glUniform1i(glGetUniformLocation(program,"shadowsEnabled"),light.shadowsEnabled && light.shadowTexture!=0);
            glUniform1i(glGetUniformLocation(program,"hasOcclusion"),hdModel);
            glUniform1f(glGetUniformLocation(program,"muzzleFlash"),light.muzzleFlash);
        }
        for (const auto& mesh : meshes) {
            const auto& mat = materials.at(mesh.material);
            glUniform3fv(glGetUniformLocation(program,"baseFactor"),1,glm::value_ptr(mat.color));
            glUniform1f(glGetUniformLocation(program,"roughFactor"),mat.roughness);
            glUniform1f(glGetUniformLocation(program,"metalFactor"),mat.metallic);
            glUniform1i(glGetUniformLocation(program,"hasNormal"),mat.normal!=0);
            glUniform1i(glGetUniformLocation(program,"hasMaterial"),mat.combined!=0);
            glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D,mat.base);
            glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D,mat.normal);
            glActiveTexture(GL_TEXTURE2); glBindTexture(GL_TEXTURE_2D,mat.combined);
            glBindVertexArray(mesh.vao);
            glDrawElements(GL_TRIANGLES,mesh.count,GL_UNSIGNED_INT,nullptr);
        }
        return true;
    }
private:
    struct State {
        GLint program=0,vao=0,buffer=0,depthFunc=0,active=0,unpack=4,tex[3]{};
        GLboolean mask=GL_TRUE,depth=GL_FALSE,cull=GL_FALSE,blend=GL_FALSE;
        State() {
            glGetIntegerv(GL_CURRENT_PROGRAM,&program); glGetIntegerv(GL_VERTEX_ARRAY_BINDING,&vao);
            glGetIntegerv(GL_ARRAY_BUFFER_BINDING,&buffer); glGetIntegerv(GL_DEPTH_FUNC,&depthFunc);
            glGetIntegerv(GL_ACTIVE_TEXTURE,&active); glGetIntegerv(GL_UNPACK_ALIGNMENT,&unpack);
            glGetBooleanv(GL_DEPTH_WRITEMASK,&mask);
            depth=glIsEnabled(GL_DEPTH_TEST); cull=glIsEnabled(GL_CULL_FACE); blend=glIsEnabled(GL_BLEND);
            for(int i=0;i<3;++i) { glActiveTexture(GL_TEXTURE0+i); glGetIntegerv(GL_TEXTURE_BINDING_2D,&tex[i]); }
            glActiveTexture(active);
        }
        ~State() {
            for(int i=0;i<3;++i) { glActiveTexture(GL_TEXTURE0+i); glBindTexture(GL_TEXTURE_2D,tex[i]); }
            glActiveTexture(active); glPixelStorei(GL_UNPACK_ALIGNMENT,unpack);
            glBindVertexArray(vao); glBindBuffer(GL_ARRAY_BUFFER,buffer); glUseProgram(program);
            glDepthFunc(depthFunc); glDepthMask(mask);
            if(depth) glEnable(GL_DEPTH_TEST); else glDisable(GL_DEPTH_TEST);
            if(cull) glEnable(GL_CULL_FACE); else glDisable(GL_CULL_FACE);
            if(blend) glEnable(GL_BLEND); else glDisable(GL_BLEND);
        }
    };
    struct Vertex { glm::vec3 p,n; glm::vec2 uv; };
    struct Mesh { GLuint vao=0,vbo=0,ebo=0; GLsizei count=0; unsigned material=0; };
    struct Material {
        GLuint base=0,normal=0,combined=0;
        glm::vec3 color{1.0f}; float roughness=0.85f,metallic=0.0f;
    };
    std::vector<Mesh> meshes;
    std::vector<Material> materials;
    GLuint program=0;
    bool attempted=false;
    bool hdModel=false;   // packed ORM map with ambient occlusion in red
public:
    bool hasArms=false;   // posed first-person arms loaded with the rifle
private:
    void release() {
        for(auto& m:meshes) { glDeleteVertexArrays(1,&m.vao); glDeleteBuffers(1,&m.vbo); glDeleteBuffers(1,&m.ebo); }
        for(auto& m:materials) { glDeleteTextures(1,&m.base); glDeleteTextures(1,&m.normal); glDeleteTextures(1,&m.combined); }
        if(program) glDeleteProgram(program);
        meshes.clear(); materials.clear(); program=0;
    }
    static GLuint upload(const unsigned char* data,int w,int h,bool srgb) {
        GLuint id=0; glGenTextures(1,&id); glBindTexture(GL_TEXTURE_2D,id);
        glPixelStorei(GL_UNPACK_ALIGNMENT,1);
        glTexImage2D(GL_TEXTURE_2D,0,srgb?GL_SRGB8_ALPHA8:GL_RGBA8,w,h,0,GL_RGBA,GL_UNSIGNED_BYTE,data);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_REPEAT);
        // 16x anisotropic filtering keeps the wood grain sharp at grazing angles
        // (GL_TEXTURE_MAX_ANISOTROPY, core in 4.6 / extension on 3.3 drivers).
        float maxAniso=1.0f; glGetFloatv(0x84FF,&maxAniso);
        if(maxAniso>1.0f) glTexParameterf(GL_TEXTURE_2D,0x84FE,std::min(16.0f,maxAniso));
        glGenerateMipmap(GL_TEXTURE_2D); return id;
    }
    static GLuint texture(const aiScene* scene,const std::filesystem::path& dir,const aiString& name,bool srgb) {
        int w=0,h=0,c=0; unsigned char* raw=nullptr;
        // Same image convention used by the village importer.
        stbi_set_flip_vertically_on_load(1);
        if(const aiTexture* t=scene->GetEmbeddedTexture(name.C_Str())) {
            if(t->mHeight==0) raw=stbi_load_from_memory(reinterpret_cast<const unsigned char*>(t->pcData),int(t->mWidth),&w,&h,&c,4);
            else {
                w=int(t->mWidth); h=int(t->mHeight); std::vector<unsigned char> pixels(size_t(w)*h*4);
                for(int y=0;y<h;++y) for(int x=0;x<w;++x) {
                    const auto& p=t->pcData[(h-1-y)*w+x]; size_t i=(size_t(y)*w+x)*4;
                    pixels[i]=p.r; pixels[i+1]=p.g; pixels[i+2]=p.b; pixels[i+3]=p.a;
                }
                return upload(pixels.data(),w,h,srgb);
            }
        } else {
            std::string relative=name.C_Str(); std::replace(relative.begin(),relative.end(),'\\','/');
            raw=stbi_load((dir/relative).string().c_str(),&w,&h,&c,4);
        }
        if(!raw) { std::cerr<<"Viewmodel texture unavailable: "<<name.C_Str()<<'\n'; return 0; }
        GLuint id=upload(raw,w,h,srgb); stbi_image_free(raw); return id;
    }
    static glm::vec3 vec(const aiVector3D& p) { return {p.x,p.y,p.z}; }
    static GLuint compile(GLenum type,const char* src) {
        GLuint s=glCreateShader(type); glShaderSource(s,1,&src,nullptr); glCompileShader(s);
        GLint ok=0; glGetShaderiv(s,GL_COMPILE_STATUS,&ok);
        if(!ok) { char log[4096]{}; glGetShaderInfoLog(s,sizeof(log),nullptr,log); glDeleteShader(s); throw std::runtime_error(log); }
        return s;
    }
    void shaders() {
        const char* vs=R"GLSL(#version 330 core
layout(location=0) in vec3 pos;
layout(location=1) in vec3 normal;
layout(location=2) in vec2 uv;
uniform mat4 model,projection;
out vec3 P,N;
out vec2 UV;
void main(){vec4 p=model*vec4(pos,1); P=p.xyz; N=mat3(model)*normal; UV=uv; gl_Position=projection*p;}
)GLSL";
        const char* fs=R"GLSL(#version 330 core
in vec3 P,N;
in vec2 UV;
out vec4 FragColor;
uniform sampler2D baseMap,normalMap,materialMap;
uniform vec3 baseFactor;
uniform float roughFactor,metalFactor;
uniform bool hasNormal,hasMaterial;
uniform vec3 viewSunDirection,sunLight;
uniform mat3 viewToWorld;
uniform float exposure,ambientStrength,skyIntensity;
uniform sampler2D skyMap;
uniform sampler2DShadow shadowMap;
uniform mat4 lightSpaceMatrix;
uniform vec3 cameraPosition;
uniform bool shadowsEnabled, hasOcclusion;
uniform float muzzleFlash;
// Sun visibility at the rifle: the view-space position is moved into the
// world and looked up in the same shadow map as the village, so the rifle
// darkens when the player walks into the shade of a building.
float sunVisibility(vec3 worldPos){
    if(!shadowsEnabled) return 1.0;
    vec4 p=lightSpaceMatrix*vec4(worldPos,1.0);
    vec3 c=p.xyz/p.w*0.5+0.5;
    if(any(lessThan(c.xy,vec2(0.0)))||any(greaterThan(c,vec3(1.0)))) return 1.0;
    vec2 texel=1.0/vec2(textureSize(shadowMap,0));
    float lit=0.0;
    for(int x=-1;x<=1;++x) for(int y=-1;y<=1;++y)
        lit+=texture(shadowMap,vec3(c.xy+vec2(x,y)*texel*2.0,c.z-0.0008));
    return lit/9.0;
}
vec3 skySample(vec3 d,float lod){
    d.y=max(d.y,0.02); d=normalize(d);
    vec2 uv=vec2(atan(d.z,d.x)/6.2831853+0.5, asin(d.y)/3.1415927+0.5);
    return textureLod(skyMap,uv,lod).rgb*skyIntensity;
}
void main(){
    vec4 sampleColor=texture(baseMap,UV);
    vec3 n=normalize(N), dx=dFdx(P), dy=dFdy(P);
    vec2 ux=dFdx(UV), uy=dFdy(UV);
    float det=ux.x*uy.y-ux.y*uy.x;
    if(hasNormal && abs(det)>0.0000001){
        vec3 t=(dx*uy.y-dy*ux.y)/det;
        vec3 b=(dy*ux.x-dx*uy.x)/det;
        t=t-n*dot(n,t);
        if(length(t)>0.00001){t=normalize(t); b=normalize(cross(n,t))*(dot(cross(n,t),b)<0?-1.0:1.0); n=normalize(mat3(t,b,n)*(texture(normalMap,UV).xyz*2.0-1.0));}
    }
    if(sampleColor.a<0.35) discard;
    vec3 c=sampleColor.rgb*baseFactor;
    float rough=roughFactor, metal=metalFactor;
    float ao=1.0;
    if(hasMaterial){vec3 packedMap=texture(materialMap,UV).rgb; rough*=packedMap.g; metal*=packedMap.b; if(hasOcclusion) ao=packedMap.r;}
    rough=clamp(rough,0.30,1.0); metal=clamp(metal,0.0,1.0);
    // HD remaster: the rifle is lit by the real sun direction (moved into
    // view space) and reflects the HDR sky, so metal and wood match the world.
    vec3 l=normalize(viewSunDirection), v=normalize(-P), h=normalize(l+v);
    float nl=max(dot(n,l),0.0), nv=max(dot(n,v),0.001), nh=max(dot(n,h),0.0);
    float a=rough*rough,a2=a*a,d=nh*nh*(a2-1.0)+1.0;
    float D=a2/max(3.141593*d*d,0.00001);
    float k=(rough+1.0)*(rough+1.0)/8.0;
    float G=(nv/max(nv*(1.0-k)+k,0.001))*(nl/max(nl*(1.0-k)+k,0.001));
    vec3 f0=mix(vec3(0.04),c,metal), F=f0+(1.0-f0)*pow(1.0-max(dot(h,v),0.0),5.0);
    vec3 spec=D*G*F/max(4.0*nv*nl,0.001);
    vec3 worldPos=cameraPosition+viewToWorld*P;
    vec3 direct=(c*(1.0-F)*(1.0-metal)/3.141593+spec)*nl*sunLight*3.141593*sunVisibility(worldPos);
    // Firing: a short warm point light at the muzzle (view space).
    vec3 toFlash=vec3(0.0,0.05,-1.0)-P; float flashD2=max(dot(toFlash,toFlash),0.02);
    vec3 lf=toFlash*inversesqrt(flashD2);
    direct+=c*(1.0-metal)*max(dot(n,lf),0.0)*vec3(5.0,2.6,1.0)*muzzleFlash/flashD2*0.25
           +F*pow(max(dot(n,normalize(lf+v)),0.0),40.0)*vec3(5.0,2.6,1.0)*muzzleFlash*0.2;
    // Environment: world-space normal and reflection sample the sky panorama.
    vec3 worldN=normalize(viewToWorld*n);
    vec3 worldR=normalize(viewToWorld*reflect(-v,n));
    vec3 env=skySample(worldR, rough*7.0);
    vec3 irradiance=mix(vec3(0.30,0.26,0.21)*sunLight, skySample(worldN,7.5), smoothstep(-0.6,0.6,worldN.y));
    float fres=pow(1.0-nv,5.0);
    vec3 envSpec=env*(f0+(max(vec3(1.0-rough),f0)-f0)*fres)*(1.0-rough*0.6);
    // Specular occlusion: crevices also block reflections, not only diffuse light.
    float specOcclusion=clamp(pow(nv+ao,2.0)-1.0+ao,0.0,1.0);
    vec3 lit=direct+(c*(1.0-metal)*irradiance*ao+envSpec*specOcclusion)*ambientStrength;
    // Same filmic (ACES) curve and exposure as the world post-process.
    lit*=exposure;
    lit=clamp((lit*(2.51*lit+0.03))/(lit*(2.43*lit+0.59)+0.14),0.0,1.0);
    FragColor=vec4(pow(lit,vec3(1.0/2.2)),1.0);
}
)GLSL";
        GLuint a=compile(GL_VERTEX_SHADER,vs),b=0;
        try { b=compile(GL_FRAGMENT_SHADER,fs); } catch(...) { glDeleteShader(a); throw; }
        program=glCreateProgram(); glAttachShader(program,a); glAttachShader(program,b); glLinkProgram(program);
        glDeleteShader(a); glDeleteShader(b); GLint ok=0; glGetProgramiv(program,GL_LINK_STATUS,&ok);
        if(!ok) { char log[4096]{}; glGetProgramInfoLog(program,sizeof(log),nullptr,log); throw std::runtime_error(log); }
    }
    void load() {
        namespace fs=std::filesystem;
        // HD remaster: prefer the Blender-prepared Sky_Hunter M1 Garand
        // (asset_pipeline/prepare_weapon.py); fall back to the earlier model.
        fs::path root="assets/models/weapons/m1_garand_hd";
        hdModel=fs::exists(root);
        if(!hdModel) root="assets/models/weapons/m1_garand";
        if(!fs::exists(root)) throw std::runtime_error("Missing weapon asset directory");
        std::vector<fs::path> paths;
        for(const auto& f:fs::recursive_directory_iterator(root)) if(f.is_regular_file()) {
            auto ext=f.path().extension().string();
            std::transform(ext.begin(),ext.end(),ext.begin(),[](unsigned char c){return char(std::tolower(c));});
            if(ext==".glb"||ext==".gltf") paths.push_back(f.path());
        }
        if(paths.size()!=1) throw std::runtime_error("Expected exactly one GLB/glTF in weapon asset directory");
        Assimp::Importer importer;
        importer.SetPropertyBool(AI_CONFIG_PP_PTV_KEEP_HIERARCHY,true);
        const auto* scene=importer.ReadFile(paths[0].string(),aiProcess_Triangulate|aiProcess_JoinIdenticalVertices|aiProcess_GenSmoothNormals|aiProcess_PreTransformVertices|aiProcess_ValidateDataStructure);
        if(!scene||!scene->HasMeshes()) throw std::runtime_error(importer.GetErrorString());
        glm::vec3 lo(std::numeric_limits<float>::max()),hi(-std::numeric_limits<float>::max());
        // Object_2 contains a loose clip and eight cartridges above the sights.
        // Its tenth connected component sits inside the rifle and stays visible.
        auto detached=[&](const aiMesh* mesh,unsigned index){
            return !hdModel && mesh->mNumFaces==3328 && std::string(mesh->mName.C_Str())=="Object_2" && mesh->mVertices[index].y>8.f;
        };
        for(unsigned i=0;i<scene->mNumMeshes;++i) for(unsigned j=0;j<scene->mMeshes[i]->mNumVertices;++j) {
            if(detached(scene->mMeshes[i],j)) continue;
            auto p=vec(scene->mMeshes[i]->mVertices[j]);lo=glm::min(lo,p);hi=glm::max(hi,p);
        }
        glm::vec3 extent=hi-lo,center=(lo+hi)*0.5f;
        int axis=0;if(extent.y>extent[axis])axis=1;if(extent.z>extent[axis])axis=2;
        if(extent[axis]<0.00001f) throw std::runtime_error("Degenerate weapon model");
        int upAxis=axis==1?2:1;
        // Infer which end is narrower (artistic orientation heuristic).
        float minY[2]={1e30f,1e30f},maxY[2]={-1e30f,-1e30f};
        for(unsigned i=0;i<scene->mNumMeshes;++i) for(unsigned j=0;j<scene->mMeshes[i]->mNumVertices;++j) {
            auto p=vec(scene->mMeshes[i]->mVertices[j]); float q=(p[axis]-lo[axis])/extent[axis];
            int end=q<0.18f?0:(q>0.82f?1:-1);
            if(end>=0){minY[end]=std::min(minY[end],p[upAxis]);maxY[end]=std::max(maxY[end],p[upAxis]);}
        }
        float sign=(maxY[1]-minY[1]) <= (maxY[0]-minY[0]) ? 1.0f : -1.0f;
        if(REVERSE_FORWARD) sign=-sign;
        glm::vec3 forward(0),up(0); forward[axis]=sign;up[upAxis]=1;
        // The HD file was oriented in Blender: muzzle along -Z, sights along +Y.
        if(hdModel){axis=2;upAxis=1;forward=glm::vec3(0,0,-1);up=glm::vec3(0,1,0);}
        glm::vec3 right=glm::cross(forward,up);
        auto rotate=[&](glm::vec3 p){return glm::vec3(glm::dot(p,right),glm::dot(p,up),-glm::dot(p,forward));};
        float scale=DISPLAY_LENGTH/extent[axis];
        // Aim-down-sights alignment: find the top of the front sight post
        // (highest point in the last 6% towards the muzzle) and shift the
        // model so that it lies on the camera's centre line while aiming.
        glm::vec3 meshOffset(0,0,-0.24f);
        if(hdModel){
            float best=-1e30f; glm::vec3 sight(0);
            for(unsigned i=0;i<scene->mNumMeshes;++i) for(unsigned j=0;j<scene->mMeshes[i]->mNumVertices;++j){
                glm::vec3 q=vec(scene->mMeshes[i]->mVertices[j]);
                if((q.z-lo.z)/extent.z<0.06f && q.y>best){best=q.y;sight=q;}
            }
            glm::vec3 local=glm::vec3(sight.x-center.x,sight.y-center.y,-(sight.z-center.z))*scale;
            // WeaponPose places the aimed rifle at (0.0068, -0.106, -0.39).
            meshOffset=glm::vec3(-0.0068f-local.x,0.106f-local.y-0.0015f,-0.24f);
        }
        shaders(); glActiveTexture(GL_TEXTURE0);
        materials.resize(scene->mNumMaterials);
        unsigned textured=0;
        for(unsigned i=0;i<scene->mNumMaterials;++i) {
            auto* m=scene->mMaterials[i]; auto& mat=materials[i]; aiColor4D color(1,1,1,1);
            if(m->Get(AI_MATKEY_BASE_COLOR,color)!=AI_SUCCESS)m->Get(AI_MATKEY_COLOR_DIFFUSE,color);
            mat.color={color.r,color.g,color.b}; m->Get(AI_MATKEY_ROUGHNESS_FACTOR,mat.roughness); m->Get(AI_MATKEY_METALLIC_FACTOR,mat.metallic);
            aiString name; unsigned uv=0;
            if((m->GetTexture(aiTextureType_BASE_COLOR,0,&name,nullptr,&uv)==AI_SUCCESS||m->GetTexture(aiTextureType_DIFFUSE,0,&name,nullptr,&uv)==AI_SUCCESS)&&uv==0) mat.base=texture(scene,paths[0].parent_path(),name,true);
            if(mat.base) ++textured; else { const unsigned char white[]={255,255,255,255};mat.base=upload(white,1,1,true); }
            if(m->GetTexture(aiTextureType_NORMALS,0,&name,nullptr,&uv)==AI_SUCCESS&&uv==0)mat.normal=texture(scene,paths[0].parent_path(),name,false);
            // glTF stores roughness in G and metallic in B of the packed map.
            if((m->GetTexture(aiTextureType_METALNESS,0,&name,nullptr,&uv)==AI_SUCCESS||m->GetTexture(aiTextureType_DIFFUSE_ROUGHNESS,0,&name,nullptr,&uv)==AI_SUCCESS||m->GetTexture(aiTextureType_UNKNOWN,0,&name,nullptr,&uv)==AI_SUCCESS)&&uv==0) mat.combined=texture(scene,paths[0].parent_path(),name,false);
        }
        if(!textured) throw std::runtime_error("No base-color textures decoded; check the downloaded GLB/glTF");
        unsigned triangles=0;
        for(unsigned i=0;i<scene->mNumMeshes;++i) {
            const auto* m=scene->mMeshes[i]; std::vector<Vertex> vertices;std::vector<unsigned> indices;
            vertices.reserve(m->mNumVertices);
            for(unsigned j=0;j<m->mNumVertices;++j) {
                glm::vec3 p=rotate(vec(m->mVertices[j])-center)*scale+meshOffset;
                glm::vec3 n=m->HasNormals()?rotate(vec(m->mNormals[j])):glm::vec3(0,1,0);
                if(glm::length(n)<0.00001f)n=glm::vec3(0,1,0);
                glm::vec2 uv(0);if(m->HasTextureCoords(0))uv={m->mTextureCoords[0][j].x,m->mTextureCoords[0][j].y};
                vertices.push_back({p,glm::normalize(n),uv});
            }
            for(unsigned j=0;j<m->mNumFaces;++j) { const auto& f=m->mFaces[j]; if(f.mNumIndices==3 && !detached(m,f.mIndices[0])) indices.insert(indices.end(),f.mIndices,f.mIndices+3); }
            if(indices.empty())continue;
            meshes.emplace_back();auto& mesh=meshes.back();mesh.count=GLsizei(indices.size());mesh.material=m->mMaterialIndex;
            glGenVertexArrays(1,&mesh.vao);glGenBuffers(1,&mesh.vbo);glGenBuffers(1,&mesh.ebo);
            glBindVertexArray(mesh.vao);glBindBuffer(GL_ARRAY_BUFFER,mesh.vbo);
            glBufferData(GL_ARRAY_BUFFER,GLsizeiptr(vertices.size()*sizeof(Vertex)),vertices.data(),GL_STATIC_DRAW);
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,mesh.ebo);glBufferData(GL_ELEMENT_ARRAY_BUFFER,GLsizeiptr(indices.size()*sizeof(unsigned)),indices.data(),GL_STATIC_DRAW);
            glEnableVertexAttribArray(0);glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(offsetof(Vertex,p)));
            glEnableVertexAttribArray(1);glVertexAttribPointer(1,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(offsetof(Vertex,n)));
            glEnableVertexAttribArray(2);glVertexAttribPointer(2,2,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(offsetof(Vertex,uv)));
            triangles+=unsigned(indices.size()/3);
        }
        // First-person arms (CC0 rig by para, posed on this rifle in Blender by
        // asset_pipeline/prepare_fp_arms.py). They are stored in the rifle file's
        // own coordinates, so the very same transform puts the hands on the grips
        // and they follow every recoil, sprint and reload motion of the rifle.
        const fs::path armsPath="assets/models/weapons/fp_arms/arms.glb";
        if(hdModel && fs::exists(armsPath)) {
            Assimp::Importer armsImporter;
            const auto* arms=armsImporter.ReadFile(armsPath.string(),aiProcess_Triangulate|aiProcess_JoinIdenticalVertices|aiProcess_GenSmoothNormals|aiProcess_PreTransformVertices|aiProcess_ValidateDataStructure);
            if(arms && arms->HasMeshes()) {
                const unsigned firstMaterial=unsigned(materials.size());
                for(unsigned i=0;i<arms->mNumMaterials;++i) {
                    auto* m=arms->mMaterials[i]; Material mat; aiColor4D color(1,1,1,1);
                    if(m->Get(AI_MATKEY_BASE_COLOR,color)!=AI_SUCCESS)m->Get(AI_MATKEY_COLOR_DIFFUSE,color);
                    mat.color={color.r,color.g,color.b}; m->Get(AI_MATKEY_ROUGHNESS_FACTOR,mat.roughness); mat.metallic=0.0f;
                    aiString name; unsigned uv=0;
                    if((m->GetTexture(aiTextureType_BASE_COLOR,0,&name,nullptr,&uv)==AI_SUCCESS||m->GetTexture(aiTextureType_DIFFUSE,0,&name,nullptr,&uv)==AI_SUCCESS)&&uv==0) mat.base=texture(arms,armsPath.parent_path(),name,true);
                    if(!mat.base){ const unsigned char white[]={255,255,255,255}; mat.base=upload(white,1,1,true); }
                    materials.push_back(mat);
                }
                unsigned armTriangles=0;
                for(unsigned i=0;i<arms->mNumMeshes;++i) {
                    const auto* m=arms->mMeshes[i]; std::vector<Vertex> vertices; std::vector<unsigned> indices;
                    for(unsigned j=0;j<m->mNumVertices;++j) {
                        glm::vec3 p=rotate(vec(m->mVertices[j])-center)*scale+meshOffset;
                        glm::vec3 n=m->HasNormals()?rotate(vec(m->mNormals[j])):glm::vec3(0,1,0);
                        glm::vec2 uv(0); if(m->HasTextureCoords(0)) uv={m->mTextureCoords[0][j].x,m->mTextureCoords[0][j].y};
                        vertices.push_back({p,glm::length(n)>0.00001f?glm::normalize(n):glm::vec3(0,1,0),uv});
                    }
                    for(unsigned j=0;j<m->mNumFaces;++j) if(m->mFaces[j].mNumIndices==3) indices.insert(indices.end(),m->mFaces[j].mIndices,m->mFaces[j].mIndices+3);
                    if(indices.empty()) continue;
                    meshes.emplace_back(); auto& mesh=meshes.back(); mesh.count=GLsizei(indices.size()); mesh.material=firstMaterial+m->mMaterialIndex;
                    glGenVertexArrays(1,&mesh.vao);glGenBuffers(1,&mesh.vbo);glGenBuffers(1,&mesh.ebo);
                    glBindVertexArray(mesh.vao);glBindBuffer(GL_ARRAY_BUFFER,mesh.vbo);
                    glBufferData(GL_ARRAY_BUFFER,GLsizeiptr(vertices.size()*sizeof(Vertex)),vertices.data(),GL_STATIC_DRAW);
                    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,mesh.ebo);glBufferData(GL_ELEMENT_ARRAY_BUFFER,GLsizeiptr(indices.size()*sizeof(unsigned)),indices.data(),GL_STATIC_DRAW);
                    glEnableVertexAttribArray(0);glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(offsetof(Vertex,p)));
                    glEnableVertexAttribArray(1);glVertexAttribPointer(1,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(offsetof(Vertex,n)));
                    glEnableVertexAttribArray(2);glVertexAttribPointer(2,2,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(offsetof(Vertex,uv)));
                    armTriangles+=unsigned(indices.size()/3);
                }
                hasArms=armTriangles>0;
                std::cout<<"First-person arms ready: "<<armTriangles<<" triangles.\n";
            }
        }
        std::cout<<"Textured viewmodel ready ("<<root.string()<<"): "<<triangles<<" triangles, "<<textured<<" textured materials.\n";
    }
};
