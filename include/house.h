#pragma once

#include <glad/gl.h>
#include <glm/glm.hpp>
#include <vector>

#include "texture.h"

class House
{
public:
    House(
        unsigned int stone,
        unsigned int roof,
        unsigned int wood,
        unsigned int plaster
    );

    void draw(
        unsigned int shaderID,
        const std::vector<MaterialMaps>& materials
    ) const;

    void drawDepth() const;

    void destroy();

private:
    unsigned int VAO;
    unsigned int VBO;

    struct Part
    {
        unsigned int texture;
        glm::vec3 tint;
        int first;
        int count;
    };

    std::vector<Part> parts;
};