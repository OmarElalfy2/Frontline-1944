#include "soldier_animation.h"
#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <cmath>
#include <iostream>
#include <limits>
#include <functional>
#include <glm/gtc/type_ptr.hpp>

namespace {
glm::mat4 translate(glm::vec3 p){return glm::translate(glm::mat4(1),p);}
glm::mat4 align(glm::vec3 from,glm::vec3 to){
    return glm::mat4_cast(glm::quat(glm::normalize(from),glm::normalize(to)));
}
}

namespace {
struct SourceJoint {
    std::string name;
    int parent;
    aiVector3D translation;
    aiQuaternion rotation;
    glm::quat bindRotation;
    glm::vec3 bindPosition;
};
glm::quat quat(const aiQuaternion& q){return glm::normalize(glm::quat(q.w,q.x,q.y,q.z));}
glm::vec3 vec(const aiVector3D& v){return {v.x,v.y,v.z};}
void readRig(const aiNode& node,int parent,std::vector<SourceJoint>& source){
    SourceJoint joint; joint.name=node.mName.C_Str();joint.parent=parent;
    aiVector3D scale;
    node.mTransformation.Decompose(scale,joint.rotation,joint.translation);
    joint.bindRotation=quat(joint.rotation);joint.bindPosition=vec(joint.translation);
    if(parent>=0){
        joint.bindPosition=source[parent].bindPosition+source[parent].bindRotation*joint.bindPosition;
        joint.bindRotation=source[parent].bindRotation*joint.bindRotation;
    }
    int index=int(source.size());source.push_back(joint);
    for(unsigned i=0;i<node.mNumChildren;++i)readRig(*node.mChildren[i],index,source);
}
template<class Key> int interval(const Key* keys,int count,double time){
    auto next=std::upper_bound(keys,keys+count,time,[](double t,const Key& k){return t<k.mTime;});
    return std::clamp(int(next-keys)-1,0,count-1);
}
float fraction(double time,double a,double b){
    return b>a?float(std::clamp((time-a)/(b-a),0.0,1.0)):0.f;
}
glm::quat rotation(const aiNodeAnim* channel,const SourceJoint& joint,double time){
    if(!channel||!channel->mNumRotationKeys)return quat(joint.rotation);
    const auto* keys=channel->mRotationKeys;
    int a=interval(keys,channel->mNumRotationKeys,time),b=std::min(a+1,int(channel->mNumRotationKeys)-1);
    return glm::slerp(quat(keys[a].mValue),quat(keys[b].mValue),fraction(time,keys[a].mTime,keys[b].mTime));
}
glm::vec3 translation(const aiNodeAnim* channel,const SourceJoint& joint,double time){
    if(!channel||!channel->mNumPositionKeys)return vec(joint.translation);
    const auto* keys=channel->mPositionKeys;
    int a=interval(keys,channel->mNumPositionKeys,time),b=std::min(a+1,int(channel->mNumPositionKeys)-1);
    return glm::mix(vec(keys[a].mValue),vec(keys[b].mValue),fraction(time,keys[a].mTime,keys[b].mTime));
}
template<class Joint> int indexOf(const std::vector<Joint>& joints,const std::string& name){
    for(size_t i=0;i<joints.size();++i)if(joints[i].name==name)return int(i);
    return -1;
}
// Only used at load time. Measure the weighted mesh because an ankle joint
// does not mark the bottom of a rotated boot, helmet or shoulder.
float lowestPoint(const aiScene& character,const std::vector<SoldierJoint>& rig,
                  const std::vector<glm::mat4>& deformation){
    float lowest=std::numeric_limits<float>::max();
    for(unsigned m=0;m<character.mNumMeshes;++m){
        const aiMesh& mesh=*character.mMeshes[m];
        std::vector<float> heights(mesh.mNumVertices,0.f);
        for(unsigned b=0;b<mesh.mNumBones;++b){
            const auto& bone=*mesh.mBones[b];
            int j=indexOf(rig,bone.mName.C_Str());
            if(j<0)continue;
            auto skin=deformation[j]*rig[j].bind*glm::transpose(glm::make_mat4(&bone.mOffsetMatrix.a1));
            for(unsigned i=0;i<bone.mNumWeights;++i){
                const auto& w=bone.mWeights[i];
                heights[w.mVertexId]+=w.mWeight*(skin*glm::vec4(vec(mesh.mVertices[w.mVertexId]),1)).y;
            }
        }
        for(float y:heights)lowest=std::min(lowest,y);
    }
    return lowest;
}
const char* names[]={"Idle_A","Walking_A","Running_A","Ranged_2H_Aiming","Ranged_2H_Shoot","Death_A"};
}

std::vector<SoldierJoint> readSoldierRig(const aiNode& root){
    std::vector<SoldierJoint> rig;
    std::function<void(const aiNode&,int,glm::mat4)> visit=[&](const aiNode& n,int parent,glm::mat4 global){
        global*=glm::transpose(glm::make_mat4(&n.mTransformation.a1));
        int index=int(rig.size());
        rig.push_back({n.mName.C_Str(),parent,global});
        for(unsigned i=0;i<n.mNumChildren;++i)visit(*n.mChildren[i],index,global);
    };
    visit(root,-1,glm::mat4(1));
    return rig;
}

bool SoldierAnimation::load(const std::string& path,const std::vector<SoldierJoint>& rig,const aiScene& character){
    Assimp::Importer importer;
    const auto* scene=importer.ReadFile(path,0);
    if(!scene || !scene->mRootNode){std::cerr<<"Soldier animation: "<<importer.GetErrorString()<<'\n';return false;}
    std::vector<SourceJoint> source;readRig(*scene->mRootNode,-1,source);
    // Both assets use Y-up, +Z-forward. Transfer rest-relative rotations in this
    // common frame; copying raw local rotations would twist dissimilar bone axes.
    const char* pairs[][2]={{"Hips","hips"},{"Spine","spine"},{"Spine2","chest"},{"Head","head"},
        {"LeftArm","upperarm.l"},{"LeftForeArm","lowerarm.l"},{"LeftHand","wrist.l"},
        {"RightArm","upperarm.r"},{"RightForeArm","lowerarm.r"},{"RightHand","wrist.r"},
        {"LeftUpLeg","upperleg.l"},{"LeftLeg","lowerleg.l"},{"LeftFoot","foot.l"},{"LeftToeBase","toes.l"},
        {"RightUpLeg","upperleg.r"},{"RightLeg","lowerleg.r"},{"RightFoot","foot.r"},{"RightToeBase","toes.r"}};
    std::vector<int> mapped(rig.size(),-1);
    for(auto& pair:pairs){
        int target=indexOf(rig,pair[0]),original=indexOf(source,pair[1]);
        if(target<0||original<0){std::cerr<<"Missing retarget joint "<<pair[0]<<" / "<<pair[1]<<'\n';return false;}
        mapped[target]=original;
    }
    chest=indexOf(rig,"Spine2");
    for(int side=0;side<2;++side){
        std::string prefix=side==0?"Right":"Left";
        Arm& arm=arms[side];
        arm.upper=indexOf(rig,prefix+"Arm");arm.lower=indexOf(rig,prefix+"ForeArm");
        arm.hand=indexOf(rig,prefix+"Hand");arm.middle=indexOf(rig,prefix+"HandMiddle1");
        if(arm.middle<0)return false;
        arm.fingers.clear();
        for(size_t j=arm.hand+1;j<rig.size();++j)
            if(rig[j].name.find(prefix+"Hand")==0)arm.fingers.push_back(int(j));
    }
    head=indexOf(rig,"Head"); leftAnkle=indexOf(rig,"LeftFoot"); rightAnkle=indexOf(rig,"RightFoot");
    hips=indexOf(rig,"Hips");int sourceHips=mapped[hips];
    int leg=indexOf(rig,"LeftUpLeg"),ankle=indexOf(rig,"LeftFoot");
    float legScale=(rig[leg].bind[3].y-rig[ankle].bind[3].y)/
                   (source[mapped[leg]].bindPosition.y-source[mapped[ankle]].bindPosition.y);
    for(int action=0;action<6;++action){
        const aiAnimation* anim=nullptr;
        for(unsigned i=0;i<scene->mNumAnimations;++i)
            if(scene->mAnimations[i]->mName.C_Str()==std::string(names[action]))anim=scene->mAnimations[i];
        if(!anim || anim->mTicksPerSecond<=0 || anim->mDuration<=0){
            std::cerr<<"Missing or empty soldier clip "<<names[action]<<'\n';return false;
        }
        Clip& clip=clips[action];
        clip.seconds=float(anim->mDuration/anim->mTicksPerSecond);
        const int steps=std::max(1,int(std::round(clip.seconds*30.f)));
        clip.frames.resize(steps+1);
        std::vector<const aiNodeAnim*> channels(source.size());
        for(unsigned c=0;c<anim->mNumChannels;++c){
            auto* channel=anim->mChannels[c];int j=indexOf(source,channel->mNodeName.C_Str());
            if(j>=0)channels[j]=channel;
        }
        std::vector<glm::quat> sourceWorld(source.size()),turn(rig.size());
        std::vector<glm::vec3> position(source.size());
        for(int k=0;k<=steps;++k){
            double t=anim->mDuration*k/steps;
            for(size_t j=0;j<source.size();++j){
                int p=source[j].parent;
                glm::quat local=rotation(channels[j],source[j],t);
                glm::vec3 offset=translation(channels[j],source[j],t);
                sourceWorld[j]=p<0?local:sourceWorld[p]*local;
                position[j]=p<0?offset:position[p]+sourceWorld[p]*offset;
            }
            Frame& frame=clip.frames[k];frame.turns.resize(rig.size());
            frame.hipOffset=legScale*(position[sourceHips]-source[sourceHips].bindPosition);
            for(size_t j=0;j<rig.size();++j){
                int s=mapped[j],parent=rig[j].parent;
                glm::quat inherited=parent>=0?turn[parent]:glm::quat(1,0,0,0);
                turn[j]=s>=0?sourceWorld[s]*glm::inverse(source[s].bindRotation):inherited;
                frame.turns[j]=glm::normalize(glm::inverse(inherited)*turn[j]);
            }
        }
        // Game collision owns forward travel. Remove net translation over a gait
        // cycle and retain its side-to-side weight transfer and vertical movement.
        if(action==int(SoldierAction::Walk)||action==int(SoldierAction::Run)){
            auto drift=clip.frames.back().hipOffset-clip.frames.front().hipOffset;drift.y=0;
            for(int k=0;k<=steps;++k)clip.frames[k].hipOffset-=drift*(float(k)/steps);
        }
    }
    std::vector<glm::mat4> pose(rig.size(),glm::mat4(1));
    float floor=lowestPoint(character,rig,pose);
    auto& death=clips[int(SoldierAction::Dead)];
    std::vector<float> correction(death.frames.size());
    for(size_t k=0;k<death.frames.size();++k){
        float phase=float(k)/(death.frames.size()-1);
        SoldierPose state{SoldierAction::Dead,0,phase*death.seconds};
        sample(state,rig,pose);grip(state,rig,pose);
        float gap=floor-lowestPoint(character,rig,pose);
        correction[k]=gap>=0?gap:gap*glm::smoothstep(.48f,.70f,phase);
    }
    for(size_t k=0;k<correction.size();++k)death.frames[k].floorCorrection=correction[k];
    return true;
}

glm::mat4 SoldierAnimation::grip(const SoldierPose& pose,const std::vector<SoldierJoint>& rig,
                                 std::vector<glm::mat4>& deformation,bool firstPerson) const{
    auto raised=[](SoldierAction a){return a==SoldierAction::Aim || a==SoldierAction::Shoot?1.f:0.f;};
    float aim=raised(pose.action);
    if(pose.transitioning)aim=glm::mix(raised(pose.previousAction),aim,glm::smoothstep(0.f,SoldierPose::blendSeconds,pose.time));
    const auto torso=deformation[chest];
    glm::vec3 grip(-12,glm::mix(123.f,143.f,aim),glm::mix(23.f,20.f,aim));
    glm::vec3 forward=glm::normalize(glm::vec3(.12f,glm::mix(-.24f,std::tan(glm::radians(glm::clamp(pose.aimPitch,-55.f,55.f))),aim),1));
    if(!firstPerson){
        if(pose.action==SoldierAction::Dead){
            grip=glm::vec3(torso*glm::vec4(grip,1));
            float fall=glm::smoothstep(.05f,.65f,pose.time);
            forward=glm::normalize(glm::mat3(torso)*glm::mix(forward,glm::vec3(.4f,.88f,.22f),fall));
        }else{
            int arm=arms[0].upper;
            glm::vec3 shoulder(deformation[arm]*rig[arm].bind[3]);
            grip=shoulder+glm::vec3(5,glm::mix(-23.f,-2.f,aim),glm::mix(25.f,21.f,aim));
        }
    }
    // A palm point is slightly beyond each wrist. Solve to those points so the
    // mesh contacts both grips even though the two characters have different arms.
    float separation=firstPerson?18.f:22.f;
    // Project the shared grip into both arm reaches before bending either elbow.
    auto palm=[&](const Arm& arm){
        glm::vec3 wrist(rig[arm.hand].bind[3]), fingers(rig[arm.middle].bind[3]);
        return firstPerson?wrist:glm::mix(wrist,fingers,.8f);
    };
    for(int pass=0;pass<4;++pass)for(bool left:{false,true}){
        const Arm& arm=arms[left?1:0];int upper=arm.upper;
        glm::vec3 a(rig[upper].bind[3]),b(rig[arm.lower].bind[3]);
        glm::vec3 base(deformation[upper]*glm::vec4(a,1));
        if(left)base-=forward*separation;
        glm::vec3 reach=grip-base;
        float limit=glm::length(b-a)+glm::length(palm(arm)-b)-.3f;
        if(glm::length(reach)>limit)grip=base+glm::normalize(reach)*limit;
    }
    for(bool left:{false,true}) {
        const Arm& arm=arms[left?1:0];
        int upper=arm.upper, lower=arm.lower, hand=arm.hand;
        glm::vec3 a(rig[upper].bind[3]), b(rig[lower].bind[3]), c=palm(arm);
        glm::vec3 shoulder(deformation[upper]*glm::vec4(a,1));
        glm::vec3 target=grip+(left?forward*separation:glm::vec3(0));
        glm::vec3 axis=glm::normalize(target-shoulder);
        float u=glm::length(b-a), v=glm::length(c-b);
        float distance=glm::clamp(glm::distance(shoulder,target),std::abs(u-v)+.01f,u+v-.01f);
        float along=(u*u-v*v+distance*distance)/(2*distance);
        glm::vec3 pole(left?.7f:-.7f,-1,-.4f);
        if(pose.action==SoldierAction::Dead)pole=glm::mat3(torso)*pole;
        else if(!firstPerson){
            glm::vec3 clipElbow(deformation[lower]*glm::vec4(b,1));
            pole=glm::mix(glm::normalize(pole),glm::normalize(clipElbow-shoulder),.45f);
        }
        glm::vec3 bend=pole-axis*glm::dot(pole,axis);
        if(glm::dot(bend,bend)<.00001f)bend=glm::cross(axis,glm::vec3(1,0,0));
        glm::vec3 elbow=shoulder+along*axis+std::sqrt(std::max(0.f,u*u-along*along))*glm::normalize(bend);
        glm::vec3 wrist=shoulder+distance*axis;
        deformation[upper]=translate(shoulder)*align(b-a,elbow-shoulder)*translate(-a);
        deformation[lower]=translate(elbow)*align(c-b,wrist-elbow)*translate(-b);
        deformation[hand]=deformation[lower];
        for(int i:arm.fingers){
            const auto& finger=rig[i];
            glm::vec3 pivot(finger.bind[3]);
            float curl=(left?-1.f:1.f)*(finger.name.find("Thumb")!=std::string::npos?.24f:.56f);
            deformation[i]=deformation[finger.parent]*translate(pivot)*
                glm::rotate(glm::mat4(1),curl,glm::vec3(0,0,1))*translate(-pivot);
        }
        if(!left) grip=wrist;
    }
    return translate(grip)*align({0,0,1},forward);
}

float SoldierAnimation::duration(SoldierAction action) const{return clips[int(action)].seconds;}
SoldierAnimation::Samples SoldierAnimation::keys(SoldierAction action,float time,float stride) const{
    const Clip& clip=clips[int(action)];
    float phase=time/clip.seconds;
    if(action==SoldierAction::Walk || action==SoldierAction::Run){
        // Distances cover a complete left-right stride on this 1.8 m character.
        float metres=stride/6.f;
        phase=metres/(action==SoldierAction::Walk?1.25f:1.95f);
    }
    if(action==SoldierAction::Aim){
        phase=.20f+.54f*(.5f-.5f*std::cos(6.2831853f*phase));
    }
    if(action==SoldierAction::Shoot)phase=.23f+.38f*std::clamp(time/.17f,0.f,1.f);
    if(action==SoldierAction::Dead||action==SoldierAction::Shoot)phase=std::clamp(phase,0.f,1.f);
    else phase-=std::floor(phase);
    float key=phase*(clip.frames.size()-1);
    size_t a=size_t(key),b=std::min(a+1,clip.frames.size()-1);
    float f=key-float(a);
    return {clip.frames[a],clip.frames[b],f};
}
void SoldierAnimation::sample(const SoldierPose& pose,const std::vector<SoldierJoint>& rig,
                              std::vector<glm::mat4>& deformation) const{
    const auto current=keys(pose.action,pose.time,pose.stride);
    const auto previous=pose.transitioning?keys(pose.previousAction,pose.previousTime,pose.stride):current;
    float blend=pose.transitioning?glm::smoothstep(0.f,SoldierPose::blendSeconds,pose.time):1.f;
    glm::vec3 offset=glm::mix(current.first.hipOffset,current.second.hipOffset,current.fraction);
    if(pose.transitioning){
        auto old=glm::mix(previous.first.hipOffset,previous.second.hipOffset,previous.fraction);
        offset=glm::mix(old,offset,blend);
    }
    if(pose.action==SoldierAction::Shoot)offset.z*=.30f;
    // KayKit's short-legged mannequin jumps upward during its back fall.
    // Limit upward hip travel on the taller target while preserving its descent.
    if(pose.action==SoldierAction::Dead)offset.y=std::min(offset.y,0.f)+
        glm::mix(current.first.floorCorrection,current.second.floorCorrection,current.fraction);
    deformation.resize(rig.size());
    for(size_t j=0;j<rig.size();++j){
        glm::vec3 pivot(rig[j].bind[3]);
        auto parent=rig[j].parent<0?glm::mat4(1):deformation[rig[j].parent];
        if(int(j)==hips)parent=glm::translate(parent,offset);
        auto turn=glm::slerp(current.first.turns[j],current.second.turns[j],current.fraction);
        if(pose.transitioning){
            auto old=glm::slerp(previous.first.turns[j],previous.second.turns[j],previous.fraction);
            turn=glm::slerp(old,turn,blend);
        }
        deformation[j]=glm::translate(parent,pivot)*glm::mat4_cast(turn)*glm::translate(glm::mat4(1),-pivot);
    }
    float phase=pose.time/duration(pose.action);
    if(pose.action==SoldierAction::Dead && phase>.35f){
        // Settle the longer torso onto its back. The heels and back of the head
        // should end near the same floor even though the source proportions differ.
        glm::vec3 heel=(glm::vec3(deformation[leftAnkle]*rig[leftAnkle].bind[3])+
                        glm::vec3(deformation[rightAnkle]*rig[rightAnkle].bind[3]))*.5f;
        glm::vec3 neck(deformation[head]*rig[head].bind[3]);
        float angle=std::atan2(heel.y-neck.y+5.f,std::max(1.f,heel.z-neck.z));
        angle=glm::clamp(angle,-.65f,0.f)*glm::smoothstep(.35f,.75f,phase);
        auto settle=glm::translate(glm::mat4(1),heel)*glm::rotate(glm::mat4(1),angle,{1,0,0})*
                    glm::translate(glm::mat4(1),-heel);
        for(auto& transform:deformation)transform=settle*transform;
    }
}
