#pragma once
// Height of the countryside outside the village walls (unscaled plan units).
// Shared by the terrain mesh (scenery.cpp) and the background buildings
// (world_models.cpp) so distant houses sit exactly on the hills.
#include <algorithm>
#include <cmath>

inline float countrysideHeight(float x, float z)
{
    float distance = std::max(std::abs(x), std::abs(z));
    float blend = std::clamp((distance - 28.0f) / 22.0f, 0.0f, 1.0f);
    float hills = 1.3f + 1.4f * std::sin(x * 0.085f) + 1.2f * std::cos(z * 0.095f) +
                  0.6f * std::sin((x + z) * 0.13f);
    return -0.025f + blend * hills;
}
