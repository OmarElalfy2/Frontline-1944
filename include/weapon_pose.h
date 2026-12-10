#pragma once
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <cmath>

// Field of view of the separate first-person (viewmodel) camera. It is
// narrower than the world camera (70 deg) so the rifle and hands appear at a
// natural size without stretching at the screen edges. Rifle, hands and
// muzzle flash all use this same projection, so they stay attached.
inline constexpr float VIEWMODEL_FOV = 54.0f;

struct WeaponPose {
    float aim=0, sprint=0, movement=0, stride=0;
    void update(float dt,float travel,bool running,bool aiming){
        float speed=dt>0 ? travel/dt : 0;
        float blend=std::min(1.f,dt*12);
        movement+=blend*(std::clamp(speed/3.f,0.f,1.f)-movement);
        aim+=blend*((aiming?1.f:0.f)-aim);
        sprint+=blend*((running && speed>.2f?1.f:0.f)-sprint);
        stride=std::fmod(stride+travel*5.f,6.2831853f);
    }
    glm::mat4 transform(float kick,float reload) const {
        float sway=movement*(1-.87f*aim);
        glm::vec3 position=glm::mix(glm::vec3(.22f,-.215f,-.52f),glm::vec3(.0068f,-.106f,-.39f),aim);
        position+=glm::vec3(.013f*std::sin(stride)*sway,.010f*std::cos(2*stride)*sway-.09f*reload-.065f*sprint,.065f*kick);
        auto model=glm::translate(glm::mat4(1),position);
        model=glm::rotate(model,glm::radians(-3.f*(1-aim)+4.5f*kick-8*reload),glm::vec3(1,0,0));
        model=glm::rotate(model,glm::radians(6*(1-aim)+21*sprint-13*reload),glm::vec3(0,1,0));
        return glm::rotate(model,glm::radians(15*reload+11*sprint),glm::vec3(0,0,1));
    }
};
