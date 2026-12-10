#pragma once
// One shared description of the scene lighting for the current frame.
// main.cpp fills it once per frame; the soldier and first-person weapon
// renderers read it, so every object is lit by the same sun and sky.
#include <glm/glm.hpp>

struct SceneLighting
{
    glm::vec3 sunDirection{-0.6f, 0.9f, 0.4f};   // world space, towards the sun
    glm::vec3 sunColor{1.0f, 0.94f, 0.82f};
    float sunStrength = 1.0f;
    float ambientStrength = 1.0f;
    float skyIntensity = 1.0f;
    float exposure = 1.0f;
    glm::vec3 cameraPosition{0.0f};
    glm::mat4 view{1.0f};                        // used to move the sun into view space
    glm::mat4 lightSpaceMatrix{1.0f};            // world (scaled) -> shadow map
    bool shadowsEnabled = true;
    unsigned int skyTexture = 0;                 // HDR panorama (OpenGL texture id)
    unsigned int shadowTexture = 0;              // current sun shadow map (depth, compare mode)
    float muzzleFlash = 0.0f;                    // 0..1, lights the rifle and hands when firing

    glm::vec3 viewSunDirection() const
    {
        return glm::normalize(glm::vec3(view * glm::vec4(sunDirection, 0.0f)));
    }
};

inline SceneLighting& sceneLighting()
{
    static SceneLighting lighting;
    return lighting;
}
