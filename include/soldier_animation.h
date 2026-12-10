#pragma once
#include "soldier_pose.h"
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <array>
#include <string>
#include <vector>

struct SoldierJoint {
    std::string name;
    int parent;
    glm::mat4 bind; // Model-space transform in the soldier's original T-pose.
};

struct aiNode;
struct aiScene;
std::vector<SoldierJoint> readSoldierRig(const aiNode& root);

class SoldierAnimation {
public:
    bool load(const std::string& path,const std::vector<SoldierJoint>& rig,const aiScene& character);
    void sample(const SoldierPose& pose,const std::vector<SoldierJoint>& rig,
                std::vector<glm::mat4>& deformation) const;
    // Places both palms on one rigid rifle after the body clip has been sampled.
    // Returns the rifle socket in the FBX's model units.
    glm::mat4 grip(const SoldierPose& pose,const std::vector<SoldierJoint>& rig,
                   std::vector<glm::mat4>& deformation,bool firstPerson=false) const;
    float duration(SoldierAction action) const;
private:
    struct Frame {
        std::vector<glm::quat> turns;
        glm::vec3 hipOffset{};
        float floorCorrection=0;
    };
    struct Clip {
        std::vector<Frame> frames;
        float seconds=0;
    };
    struct Samples { const Frame& first;const Frame& second;float fraction; };
    Samples keys(SoldierAction action,float time,float stride) const;
    std::array<Clip,6> clips;
    struct Arm { int upper,lower,hand,middle; std::vector<int> fingers; };
    std::array<Arm,2> arms;
    int chest=-1;
    int hips=-1,head=-1,leftAnkle=-1,rightAnkle=-1;
};
