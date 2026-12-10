#pragma once
#include <glad/gl.h>
#include <glm/glm.hpp>
#include <string>
#include <vector>

#include "soldier_animation.h"

class SoldierModel {
public:
    SoldierModel() = default;
    SoldierModel(const SoldierModel&) = delete;
    ~SoldierModel();
    // The socket is returned in world coordinates for the attached rifle.
    bool draw(const glm::mat4& vp, const glm::mat4& world, const SoldierPose& pose,
              bool hit, glm::mat4& rifleSocket,bool handsOnly=false);
private:
    SoldierAnimation animations;
    struct Bone { int joint; glm::mat4 inverseBind; };
    std::vector<SoldierJoint> joints;
    std::vector<Bone> bones;
    std::vector<glm::mat4> deformation;
    glm::mat4 fit{1};
    GLuint vao=0, vbo=0, texture=0, program=0;
    GLsizei count=0,handCount=0;
    bool attempted=false;
    bool load();
    int findJoint(const std::string& name) const;
    glm::mat4 animate(const SoldierPose& pose,bool handsOnly);
};
