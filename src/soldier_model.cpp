#include "soldier_model.h"
#include "scene_lighting.h"
#include "shader.h"
#include <assimp/Importer.hpp>
#include <assimp/postprocess.h>
#include <assimp/scene.h>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtc/type_ptr.hpp>
#if __has_include(<stb/stb_image.h>)
#include <stb/stb_image.h>
#else
#include <stb_image.h>
#endif
#include <algorithm>
#include <cstddef>
#include <cmath>
#include <iostream>
#include <limits>

namespace {
struct Vertex {
    glm::vec3 position, normal;
    glm::vec2 uv;
    glm::ivec4 bones{0};
    glm::vec4 weights{0};
};
glm::mat4 matrix(const aiMatrix4x4& m) {
    return glm::transpose(glm::make_mat4(&m.a1));
}
glm::vec3 vector(const aiVector3D& v) { return {v.x,v.y,v.z}; }
glm::mat4 translate(glm::vec3 p) { return glm::translate(glm::mat4(1),p); }
}

SoldierModel::~SoldierModel() {
    glDeleteTextures(1,&texture);
    glDeleteVertexArrays(1,&vao);
    glDeleteBuffers(1,&vbo);
    if(program) glDeleteProgram(program);
}
int SoldierModel::findJoint(const std::string& name) const {
    for(size_t i=0;i<joints.size();++i) if(joints[i].name==name) return int(i);
    return -1;
}
bool SoldierModel::load() {
    Assimp::Importer importer;
    const auto* scene=importer.ReadFile("assets/lowpolysoldier/LowpolySoldier/LowpolySoldier.fbx",
        aiProcess_Triangulate|aiProcess_GenSmoothNormals|aiProcess_LimitBoneWeights);
    if(!scene || !scene->HasMeshes()) return false;
    joints=readSoldierRig(*scene->mRootNode);
    if(!animations.load("assets/animations/soldier-motion.glb",joints,*scene))return false;
    deformation.resize(joints.size(),glm::mat4(1));
    std::vector<Vertex> triangles,arms;
    glm::vec3 lo(std::numeric_limits<float>::max()), hi(-lo);
    for(unsigned i=0;i<scene->mNumMeshes;++i) {
        const aiMesh& mesh=*scene->mMeshes[i];
        std::vector<Vertex> vertices(mesh.mNumVertices);
        for(unsigned b=0;b<mesh.mNumBones;++b) {
            const aiBone& bone=*mesh.mBones[b];
            int joint=findJoint(bone.mName.C_Str());
            if(joint<0 || bones.size()>=60) return false;
            int index=int(bones.size());
            bones.push_back({joint,matrix(bone.mOffsetMatrix)});
            for(unsigned w=0;w<bone.mNumWeights;++w) {
                auto weight=bone.mWeights[w];
                auto& v=vertices[weight.mVertexId];
                for(int slot=0;slot<4;++slot) if(v.weights[slot]==0) {
                    v.weights[slot]=weight.mWeight; v.bones[slot]=index; break;
                }
            }
        }
        for(unsigned j=0;j<vertices.size();++j) {
            auto& v=vertices[j];
            v.position=vector(mesh.mVertices[j]); v.normal=vector(mesh.mNormals[j]);
            if(mesh.HasTextureCoords(0)) v.uv=glm::vec2(vector(mesh.mTextureCoords[0][j]));
            float total=glm::dot(v.weights,glm::vec4(1));
            if(total<=0) return false;
            v.weights/=total;
            glm::vec4 rest(0);
            for(int k=0;k<4;++k) {
                const Bone& b=bones[v.bones[k]];
                rest+=v.weights[k]*(joints[b.joint].bind*b.inverseBind*glm::vec4(v.position,1));
            }
            lo=glm::min(lo,glm::vec3(rest)); hi=glm::max(hi,glm::vec3(rest));
        }
        for(unsigned f=0;f<mesh.mNumFaces;++f){
            const auto& face=mesh.mFaces[f];
            if(face.mNumIndices!=3)continue;
            bool sleeve=true;
            for(unsigned k=0;k<3;++k){
                const auto& v=vertices[face.mIndices[k]];
                triangles.push_back(v);
                float armWeight=0;
                for(int slot=0;slot<4;++slot){
                    const auto& name=joints[bones[v.bones[slot]].joint].name;
                    if(name.find("Hand")!=std::string::npos || name.find("ForeArm")!=std::string::npos)
                        armWeight+=v.weights[slot];
                }
                sleeve=sleeve && armWeight>.22f;
            }
            if(sleeve)arms.insert(arms.end(),triangles.end()-3,triangles.end());
        }
    }
    if(triangles.empty() || hi.y<=lo.y) return false;
    fit=glm::scale(glm::mat4(1),glm::vec3(1.8f/(hi.y-lo.y)))*translate(-(hi+lo)*.5f);
    Shader shader("shaders/soldier.vert","shaders/soldier.frag"); program=shader.ID;
    glGenVertexArrays(1,&vao); glGenBuffers(1,&vbo); glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER,vbo);
    count=GLsizei(triangles.size());handCount=GLsizei(arms.size());
    triangles.insert(triangles.end(),arms.begin(),arms.end());
    glBufferData(GL_ARRAY_BUFFER,triangles.size()*sizeof(Vertex),triangles.data(),GL_STATIC_DRAW);
    for(int a=0;a<5;++a) glEnableVertexAttribArray(a);
    glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),(void*)offsetof(Vertex,position));
    glVertexAttribPointer(1,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),(void*)offsetof(Vertex,normal));
    glVertexAttribPointer(2,2,GL_FLOAT,GL_FALSE,sizeof(Vertex),(void*)offsetof(Vertex,uv));
    glVertexAttribIPointer(3,4,GL_INT,sizeof(Vertex),(void*)offsetof(Vertex,bones));
    glVertexAttribPointer(4,4,GL_FLOAT,GL_FALSE,sizeof(Vertex),(void*)offsetof(Vertex,weights));
    int width,height,channels;
    stbi_set_flip_vertically_on_load(1);
    auto* pixels=stbi_load("assets/lowpolysoldier/LowpolySoldier/LowpolySoldier_Texture.png",&width,&height,&channels,4);
    if(pixels) {
        glGenTextures(1,&texture); glBindTexture(GL_TEXTURE_2D,texture);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,width,height,0,GL_RGBA,GL_UNSIGNED_BYTE,pixels);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
        glGenerateMipmap(GL_TEXTURE_2D); stbi_image_free(pixels);
    }
    std::cout<<"Soldier: "<<bones.size()<<" skin matrices; 6 KayKit clips retargeted; atlas "
             <<(texture?"loaded":"missing")<<".\n";
    return true;
}

glm::mat4 SoldierModel::animate(const SoldierPose& pose,bool handsOnly) {
    // The first-person sleeves use their original camera-space grip. World actors
    // use the authored clip; the rifle constraints below affect only their arms.
    if(handsOnly)std::fill(deformation.begin(),deformation.end(),glm::mat4(1));
    else animations.sample(pose,joints,deformation);
    auto socket=animations.grip(pose,joints,deformation,handsOnly);
    socket[3]=fit*socket[3];
    return socket;
}

bool SoldierModel::draw(const glm::mat4& vp,const glm::mat4& world,const SoldierPose& pose,
                        bool hit,glm::mat4& rifleSocket,bool handsOnly) {
    GLint active,oldTexture;
    glGetIntegerv(GL_ACTIVE_TEXTURE,&active); glActiveTexture(GL_TEXTURE0);
    glGetIntegerv(GL_TEXTURE_BINDING_2D,&oldTexture);
    if(!attempted){attempted=true; if(!load()) std::cerr<<"Soldier rig unavailable. Using articulated field dummy.\n";}
    if(count) {
        glm::mat4 socket=animate(pose,handsOnly);
        rifleSocket=world*socket;
        // In first person the rifle is the parent. Invert the same grip socket
        // to carry both animated arms through recoil, sprint and reload.
        glm::mat4 placement=world;
        if(handsOnly){
            placement=glm::translate(world,{.030f,-.025f,.033f})*
                glm::rotate(glm::mat4(1),glm::radians(180.f),glm::vec3(0,1,0))*glm::inverse(socket);
        }
        glm::mat4 palette[60];
        for(size_t i=0;i<bones.size();++i) {
            const auto& b=bones[i];
            palette[i]=fit*deformation[b.joint]*joints[b.joint].bind*b.inverseBind;
        }
        glUseProgram(program);
        glUniformMatrix4fv(glGetUniformLocation(program,"palette"),GLsizei(bones.size()),GL_FALSE,glm::value_ptr(palette[0]));
        glUniformMatrix4fv(glGetUniformLocation(program,"vp"),1,GL_FALSE,glm::value_ptr(vp));
        glUniformMatrix4fv(glGetUniformLocation(program,"world"),1,GL_FALSE,glm::value_ptr(placement));
        glUniform1i(glGetUniformLocation(program,"atlas"),0);
        glUniform1i(glGetUniformLocation(program,"textured"),texture!=0);
        glUniform1i(glGetUniformLocation(program,"hit"),hit);
        // HD remaster: world soldiers share the scene's sun, sky and shadow map.
        const SceneLighting& light=sceneLighting();
        auto vec3Uniform=[&](const char* name,glm::vec3 v){glUniform3fv(glGetUniformLocation(program,name),1,glm::value_ptr(v));};
        auto floatUniform=[&](const char* name,float v){glUniform1f(glGetUniformLocation(program,name),v);};
        glUniform1i(glGetUniformLocation(program,"hdrOutput"),!handsOnly);
        glUniform1i(glGetUniformLocation(program,"shadowsEnabled"),light.shadowsEnabled);
        glUniform1i(glGetUniformLocation(program,"shadowMap"),3);
        glUniform1i(glGetUniformLocation(program,"skyTexture"),4);
        vec3Uniform("sunDirection",light.sunDirection);
        vec3Uniform("sunColor",light.sunColor);
        vec3Uniform("cameraPosition",light.cameraPosition);
        vec3Uniform("viewSunDirection",light.viewSunDirection());
        floatUniform("sunStrength",light.sunStrength);
        floatUniform("skyIntensity",light.skyIntensity);
        floatUniform("ambientStrength",light.ambientStrength);
        floatUniform("exposure",light.exposure);
        floatUniform("muzzleFlash",light.muzzleFlash);
        glm::mat3 viewToWorld=glm::transpose(glm::mat3(light.view));
        glUniformMatrix3fv(glGetUniformLocation(program,"viewToWorld"),1,GL_FALSE,glm::value_ptr(viewToWorld));
        glUniformMatrix4fv(glGetUniformLocation(program,"lightSpaceMatrix"),1,GL_FALSE,glm::value_ptr(light.lightSpaceMatrix));
        glBindTexture(GL_TEXTURE_2D,texture); glBindVertexArray(vao); glDrawArrays(GL_TRIANGLES,handsOnly?count:0,handsOnly?handCount:count);
    }
    glBindTexture(GL_TEXTURE_2D,oldTexture); glActiveTexture(active);
    return count>0;
}
