#include "soldier_animation.h"
#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <glm/gtc/type_ptr.hpp>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <stdexcept>

namespace {
int joint(const std::vector<SoldierJoint>& rig,const std::string& name){
    for(size_t i=0;i<rig.size();++i)if(rig[i].name==name)return int(i);
    throw std::runtime_error("Missing joint "+name);
}
void check(bool ok,const char* what){if(!ok)throw std::runtime_error(what);}
// Skin the actual meshes on the CPU to measure contact with the floor.
glm::vec2 heightRange(const aiScene& scene,const std::vector<SoldierJoint>& rig,
                      const std::vector<glm::mat4>& pose){
    glm::vec2 bounds(10000,-10000);
    for(unsigned m=0;m<scene.mNumMeshes;++m){
        const auto& mesh=*scene.mMeshes[m];std::vector<float> heights(mesh.mNumVertices);
        for(unsigned i=0;i<mesh.mNumBones;++i){
            const auto& bone=*mesh.mBones[i];int j=joint(rig,bone.mName.C_Str());
            auto matrix=pose[j]*rig[j].bind*glm::transpose(glm::make_mat4(&bone.mOffsetMatrix.a1));
            for(unsigned w=0;w<bone.mNumWeights;++w){
                auto weight=bone.mWeights[w];auto v=mesh.mVertices[weight.mVertexId];
                heights[weight.mVertexId]+=(matrix*glm::vec4(v.x,v.y,v.z,1)).y*weight.mWeight;
            }
        }
        for(float y:heights){bounds.x=std::min(bounds.x,y);bounds.y=std::max(bounds.y,y);}
    }
    return bounds;
}
}
int main() try {
    std::cout<<std::unitbuf;
    const char* path="assets/lowpolysoldier/LowpolySoldier/LowpolySoldier.fbx";
    if(!std::filesystem::exists(path)){std::cout<<"Local soldier FBX required\n";return 77;}
    Assimp::Importer importer;auto* scene=importer.ReadFile(path,0);
    check(scene!=nullptr,"Soldier import failed");
    auto rig=readSoldierRig(*scene->mRootNode);
    SoldierAnimation clips;check(clips.load("assets/animations/soldier-motion.glb",rig,*scene),"Clip import failed");
    std::vector<glm::mat4> pose(rig.size(),glm::mat4(1));
    const auto rest=heightRange(*scene,rig,pose);
    float worst=0;
    for(int i=0;i<6;++i){
        auto action=SoldierAction(i);float seconds=clips.duration(action);
        check(seconds>.1f,"Empty animation");
        std::vector<glm::mat4> initial;float movement=0;
        for(int k=0;k<=60;++k)for(float pitch:{-55.f,0.f,55.f}){
            float f=float(k)/60;
            SoldierPose state{action,f*6*(action==SoldierAction::Run?1.95f:1.25f),
                              f*(action==SoldierAction::Shoot?.17f:seconds),pitch};
            clips.sample(state,rig,pose);
            auto socket=clips.grip(state,rig,pose);
            for(bool left:{false,true}){
                std::string side=left?"Left":"Right";
                int hand=joint(rig,side+"Hand"),middle=joint(rig,side+"HandMiddle1");
                glm::vec4 palm=glm::mix(rig[hand].bind[3],rig[middle].bind[3],.8f);
                float error=glm::distance(pose[hand]*palm,socket*glm::vec4(0,0,left?22.f:0.f,1));
                check(std::isfinite(error),"Non-finite palm transform");worst=std::max(worst,error);
            }
            if(pitch!=0)continue;
            if(k==0)initial=pose;
            for(size_t j=0;j<rig.size();++j){
                float change=glm::distance(initial[j]*rig[j].bind[3],pose[j]*rig[j].bind[3]);
                check(std::isfinite(change),"Non-finite joint transform");movement=std::max(movement,change);
            }
            if(action==SoldierAction::Dead && k==60){
                auto fallen=heightRange(*scene,rig,pose);
                std::cout<<"Rest floor / fallen bounds in cm: "<<rest.x<<" / "<<fallen.x<<" to "<<fallen.y<<'\n';
                check(std::abs(fallen.x-rest.x)<4.f && fallen.y<52.f,"Death pose floor contact");
                state.time+=4;clips.sample(state,rig,pose);clips.grip(state,rig,pose);
                check(glm::distance(fallen,heightRange(*scene,rig,pose))<.01f,"Death must hold its last frame");
            }
        }
        check(movement>.35f,"Static clip");
        std::cout<<"State "<<i<<" duration "<<seconds<<" seconds, max joint travel "<<movement<<" cm\n";
    }
    std::cout<<"Maximum two-hand contact error in cm: "<<worst<<std::endl;
    check(worst<.2f,"Rifle grip exceeded 2 mm");
} catch(const std::exception& error){
    std::cerr<<error.what()<<'\n';return 1;
}
