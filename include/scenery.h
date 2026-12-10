#pragma once

#include <glad/gl.h>
#include <glm/glm.hpp>
#include <vector>
#include "texture.h"

class Scenery
{
public:
    Scenery(
        unsigned int cobble,
        unsigned int grass,
        unsigned int bark,
        unsigned int leaf,
        unsigned int stone,
        unsigned int plaster
    );

    void draw(
        unsigned int shaderID,
        const std::vector<MaterialMaps>& materials
    ) const;

    void drawDepth(
        unsigned int shaderID,
        unsigned int leafTexture
    ) const;
    void destroy();

private:
    unsigned int VAO = 0;
    unsigned int VBO = 0;

    struct Part
    {
        unsigned int texture;
        glm::vec3 tint;
        int first;
        int count;
        bool castsShadow;
        bool terrain = false;
    };

    std::vector<Part> parts;
};
