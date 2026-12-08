#pragma once

#include <glad/gl.h>
#include <glm/glm.hpp>
#include <vector>

#include "texture.h"

enum class LandmarkType
{
    Church,
    Fountain
};

class Landmark
{
public:
    Landmark(
        LandmarkType type,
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
    unsigned int VAO = 0;
    unsigned int VBO = 0;

    int vertexCount = 0;

    struct Part
    {
        unsigned int texture;
        glm::vec3 tint;
        int first;
        int count;
    };

    std::vector<Part> parts;
};