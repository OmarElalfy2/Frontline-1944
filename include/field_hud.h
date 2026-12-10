#pragma once
#include "combat_core.h"
#include "enemy_core.h"
#include "weapon_pose.h"
#include <glad/gl.h>
#include <glm/glm.hpp>
#include <string>
#include <vector>

// Coordinates are logical pixels measured from the top-left of the framebuffer.
class FieldHud {
public:
    float width=960,height=540,scale=1;
    FieldHud()=default;
    FieldHud(const FieldHud&)=delete;
    ~FieldHud();
    void begin(int framebufferWidth,int framebufferHeight);
    void rect(float x,float y,float w,float h,glm::vec4 color);
    void text(float x,float y,const std::string& value,float pixel,glm::vec4 color);
    void centered(float y,const std::string& value,float pixel,glm::vec4 color);
    void flush();
    void combat(const combat::Weapon& weapon,const combat::PlayerLife& player,
                const WeaponPose& pose,int kills,float hit);
private:
    struct Vertex{glm::vec2 position;glm::vec4 color;};
    GLuint vao=0,vbo=0,program=0;
    std::vector<Vertex> vertices;
};
