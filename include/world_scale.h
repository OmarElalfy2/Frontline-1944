#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <string_view>

// 1.0 = original size
// 1.25 = 25% larger
// 1.5 = 50% larger
// 2.0 = twice the original size

inline constexpr float WORLD_SCALE = 1.5f;

inline glm::mat4 scaleWorldModel(
    const glm::mat4& model)
{
    return glm::scale(
        glm::mat4(1.0f),
        glm::vec3(WORLD_SCALE)
    ) * model;
}

inline glm::mat4 scaleWorldUniform(
    std::string_view name,
    const glm::mat4& matrix)
{
    if (name == "model")
    {
        return scaleWorldModel(matrix);
    }

    // Keep shadow projection aligned with
    // the enlarged environment.
    if (name == "lightSpaceMatrix")
    {
        return matrix * glm::scale(
            glm::mat4(1.0f),
            glm::vec3(1.0f / WORLD_SCALE)
        );
    }

    return matrix;
}
