#pragma once
#include "mesh_collision.h"

#include <glm/glm.hpp>
#include <algorithm>
#include <cmath>
#include <vector>
#include <stdexcept>

class CollisionWorld
{
public:

    // Player dimensions stay independent
    // of the environment scale.
    static constexpr float PLAYER_RADIUS = 0.32f;

    // TASK_28_3_GRAVITY

    static constexpr float GRAVITY = 16.0f;

    static constexpr float MAX_FALL_SPEED = 35.0f;

    static constexpr float GROUND_EPSILON = 0.015f;

    static constexpr float MAX_STEP = 0.08f;

    explicit CollisionWorld(float boundary)
        : boundary(boundary)
    {
    }

    // Construct an oriented bounding box
    // using the model's rendering matrix.
    void addBox(
        const glm::vec3& low,
        const glm::vec3& high,
        const glm::mat4& model)
    {
        glm::vec3 center =
            (low + high) * 0.5f;

        glm::vec3 half =
            (high - low) * 0.5f;

        glm::vec3 worldCenter =
            glm::vec3(
                model * glm::vec4(center, 1.0f)
            );

        glm::vec2 axisX(
            model[0].x,
            model[0].z
        );

        glm::vec2 axisZ(
            model[2].x,
            model[2].z
        );

        float scaleX = glm::length(axisX);
        float scaleZ = glm::length(axisZ);

        if (scaleX < 0.0001f ||
            scaleZ < 0.0001f)
            return;

        Box box;

        box.center = {
            worldCenter.x,
            worldCenter.z
        };

        box.axisX = axisX / scaleX;
        box.axisZ = axisZ / scaleZ;

        box.halfSize = {
            half.x * scaleX,
            half.z * scaleZ
        };

        boxes.push_back(box);
    }

    // Test the player's circular footprint
    // against every nearby obstacle.
    void addMeshTriangle(
        glm::vec3 a,
        glm::vec3 b,
        glm::vec3 c)
    {
        meshGrid.addTriangle(a,b,c);
    }

    size_t meshCellCount() const
    {
        return meshGrid.count();
    }

    bool blocked(const glm::vec3& position) const
    {
        return blocked(
            position,
            position.y-MeshCollisionGrid::EYE_HEIGHT
        );
    }

    bool blocked(
        const glm::vec3& position,
        float previousFeet) const
    {
        if (meshGrid.blocked(
                position,
                PLAYER_RADIUS,
                previousFeet))
            return true;

        // Keep the player inside the village.
        if (std::abs(position.x) +
                PLAYER_RADIUS > boundary ||
            std::abs(position.z) +
                PLAYER_RADIUS > boundary)
        {
            return true;
        }

        glm::vec2 point(
            position.x,
            position.z
        );

        for (const Box& box : boxes)
        {
            glm::vec2 difference =
                point - box.center;

            // Transform the player position
            // into the obstacle's local axes.
            glm::vec2 local(
                glm::dot(difference, box.axisX),
                glm::dot(difference, box.axisZ)
            );

            glm::vec2 nearest = glm::clamp(
                local,
                -box.halfSize,
                box.halfSize
            );

            glm::vec2 separation =
                local - nearest;

            if (glm::dot(separation, separation) <
                PLAYER_RADIUS * PLAYER_RADIUS)
            {
                return true;
            }
        }

        return false;
    }

    // Resolve movement in small increments.
    // Separate X and Z movement allows sliding.



    // TASK_28_4_MOVEMENT

    static constexpr float FALL_START_SPEED = 1.5f;

    static constexpr float GROUND_SNAP = 0.10f;

    static constexpr float STEP_TOLERANCE = 0.14f;

    static constexpr float SUPPORT_RADIUS = 0.10f;

    // Check several points under the player's feet.
    // This reduces snagging on uneven surfaces.

    float supportHeight(
        glm::vec3 position,
        float maximumHeight) const
    {
        const glm::vec3 offsets[] = {
            {0.0f, 0.0f, 0.0f},

            { SUPPORT_RADIUS, 0.0f, 0.0f},
            {-SUPPORT_RADIUS, 0.0f, 0.0f},

            {0.0f, 0.0f,  SUPPORT_RADIUS},
            {0.0f, 0.0f, -SUPPORT_RADIUS}
        };

        float ground = 0.0f;

        for (const auto& offset : offsets)
        {
            ground = std::max(
                ground,
                meshGrid.groundHeight(
                    position + offset,
                    maximumHeight
                )
            );
        }

        return ground;
    }

    glm::vec3 resolve(
        const glm::vec3& previous,
        const glm::vec3& desired,
        float deltaTime)
    {
        float dt = std::clamp(
            deltaTime, 0.0f, 0.05f
        );

        constexpr float eye =
            MeshCollisionGrid::EYE_HEIGHT;

        constexpr float stepHeight =
            MeshCollisionGrid::STEP_HEIGHT;

        glm::vec3 current = previous;

        glm::vec3 movement =
            desired - previous;

        float distance = glm::length(
            glm::vec2(
                movement.x,
                movement.z
            )
        );

        int steps = std::max(
            1,
            static_cast<int>(
                std::ceil(distance / MAX_STEP)
            )
        );

        glm::vec3 step =
            movement / static_cast<float>(steps);

        // =================================
        // HORIZONTAL MOVEMENT AND STEP-UP
        // =================================

        auto tryMove = [&](glm::vec3 candidate)
        {
            float feet = current.y - eye;

            float support = supportHeight(
                current,
                feet + GROUND_EPSILON
            );

            // Permit step-up on uneven ground,
            // even during small downward movements.

            bool nearGround =
                feet - support <= STEP_TOLERANCE &&
                verticalVelocity <= 0.0f &&
                verticalVelocity >= -2.5f;

            float maximumGround =
                nearGround
                ? support + stepHeight
                : feet + GROUND_EPSILON;

            float nextGround = supportHeight(
                candidate,
                maximumGround
            );

            candidate.y = current.y;

            bool steppedUp = false;

            // Automatically climb low debris,
            // broken doors and stairs.

            if (nearGround &&
                nextGround > feet)
            {
                candidate.y = nextGround + eye;

                steppedUp = true;
            }

            float collisionFeet =
                nearGround
                ? support
                : feet - stepHeight;

            if (!blocked(candidate, collisionFeet))
            {
                current = candidate;

                if (steppedUp)
                    verticalVelocity = 0.0f;
            }
        };

        for (int i = 0; i < steps; ++i)
        {
            if (std::abs(step.x) > 0.000001f)
            {
                glm::vec3 candidate = current;

                candidate.x += step.x;

                tryMove(candidate);
            }

            if (std::abs(step.z) > 0.000001f)
            {
                glm::vec3 candidate = current;

                candidate.z += step.z;

                tryMove(candidate);
            }
        }

        // =================================
        // VERTICAL MOVEMENT
        // =================================

        float feet = current.y - eye;

        float ground = supportHeight(
            current,
            feet + GROUND_EPSILON
        );

        float gap = feet - ground;

        // Standing firmly on a surface.

        if (gap <= GROUND_EPSILON &&
            verticalVelocity <= 0.0f)
        {
            current.y = ground + eye;

            verticalVelocity = 0.0f;

            return current;
        }

        // Snap down only very small steps.
        // Prevent repeated falling over tiny
        // gaps and uneven debris.

        if (gap <= GROUND_SNAP &&
            verticalVelocity <= 0.0f &&
            verticalVelocity >= -2.5f)
        {
            current.y = ground + eye;

            verticalVelocity = 0.0f;

            return current;
        }

        // =================================
        // RESPONSIVE FALLING
        // =================================

        // Start falling immediately when
        // walking off an unsupported ledge.

        if (verticalVelocity >= -0.001f)
        {
            verticalVelocity =
                -FALL_START_SPEED;
        }

        float previousVelocity =
            verticalVelocity;

        verticalVelocity = std::max(
            verticalVelocity - GRAVITY * dt,
            -MAX_FALL_SPEED
        );

        float nextFeet =
            feet +
            (previousVelocity +
             verticalVelocity) * 0.5f * dt;

        // Stop when reaching the ground.

        if (nextFeet <= ground)
        {
            nextFeet = ground;

            verticalVelocity = 0.0f;
        }

        current.y = nextFeet + eye;

        return current;
    }

    float getVerticalVelocity() const
    {
        return verticalVelocity;
    }

    // Avoid spawning inside an imported model.
    glm::vec3 safeSpawn(glm::vec3 preferred) const
    {
        preferred.y =
            meshGrid.groundHeight(
                preferred,
                MeshCollisionGrid::STEP_HEIGHT
            ) + MeshCollisionGrid::EYE_HEIGHT;

        if (!blocked(preferred))
            return preferred;

        for (int ring = 1; ring <= 24; ++ring)
        {
            for (int x = -ring; x <= ring; ++x)
            {
                for (int z = -ring; z <= ring; ++z)
                {
                    if (std::abs(x) != ring &&
                        std::abs(z) != ring)
                        continue;

                    glm::vec3 candidate =
                        preferred + glm::vec3(
                            x * 0.5f,
                            0.0f,
                            z * 0.5f
                        );

                    candidate.y =
                        meshGrid.groundHeight(
                            candidate,
                            MeshCollisionGrid::STEP_HEIGHT
                        ) + MeshCollisionGrid::EYE_HEIGHT;

                    if (!blocked(candidate))
                        return candidate;
                }
            }
        }

        throw std::runtime_error(
            "No free player spawn found"
        );
    }

    size_t count() const
    {
        return boxes.size();
    }

private:

    struct Box
    {
        glm::vec2 center;
        glm::vec2 axisX;
        glm::vec2 axisZ;
        glm::vec2 halfSize;
    };

    float boundary;

    std::vector<Box> boxes;

    MeshCollisionGrid meshGrid;

    float verticalVelocity = 0.0f;
};
