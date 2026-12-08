#pragma once

#include <vector>

struct MaterialMaps
{
    unsigned int diffuse;
    unsigned int normal;
    unsigned int roughness;
};

unsigned int loadTexture(const char* path);

unsigned int loadHDRTexture(const char* path);

void bindMaterialMaps(
    unsigned int shaderID,
    unsigned int diffuseTexture,
    const std::vector<MaterialMaps>& materials
);