#pragma once

#include <vector>

struct MaterialMaps
{
    unsigned int diffuse;
    unsigned int normal;
    unsigned int roughness;
    // HD materials pack AO (R), roughness (G) and metalness (B) into one map.
    bool packedARM = false;
};

unsigned int loadTexture(const char* path);

// Loads an equirectangular HDR sky with mipmaps (blurry mips = ambient light).
// If sunDirection is given, it receives the direction of the brightest
// pixel, so the shadow-casting sun matches the sun visible in the sky.
unsigned int loadHDRTexture(const char* path, float* sunDirection = nullptr);

void bindMaterialMaps(
    unsigned int shaderID,
    unsigned int diffuseTexture,
    const std::vector<MaterialMaps>& materials
);