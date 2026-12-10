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
        const glm::mat4& model, bool walkableTop = true)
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

        // TASK_31_FINITE_BOX: transformed vertical extent of the local bounds.
        const float halfY = std::abs(model[0].y) * half.x +
                            std::abs(model[1].y) * half.y +
                            std::abs(model[2].y) * half.z;
        box.minY = worldCenter.y - halfY;
        box.maxY = worldCenter.y + halfY;
        // A box top is a flat support surface only for upright geometry.
        box.walkableTop = walkableTop &&
            std::abs(model[0].y) < 0.0001f && std::abs(model[2].y) < 0.0001f;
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
        float previousFeet,
        float eyeHeight = MeshCollisionGrid::EYE_HEIGHT) const
    {
        if (meshGrid.blocked(
                position,
                PLAYER_RADIUS,
                previousFeet,
                eyeHeight))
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

        // Use the current eye height so crouching and jumping share the same body.
        const float feet = position.y - eyeHeight;
        const float head = position.y + MeshCollisionGrid::HEAD_CLEARANCE;
        for (const Box& box : boxes)
        {
            if (feet + 0.001f >= box.maxY || head <= box.minY)
                continue;
            if (overlapsBoxXZ(box, point, PLAYER_RADIUS))
                return true;
        }

        return false;
    }

    // Resolve movement in small increments.
    // Separate X and Z movement allows sliding.



    // TASK_28_4_MOVEMENT

    static constexpr float FALL_START_SPEED = 1.5f;

    // TASK_29_JUMP: height in world metres.
    static constexpr float JUMP_HEIGHT = 0.90f;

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

    // TASK_29_1_SAFE_MOVEMENT
    // Check the player's full body using the active standing/crouching height.
    bool bodyBlocked(
        const glm::vec3& p,
        float eyeHeight = MeshCollisionGrid::EYE_HEIGHT) const
    {
        return blocked(
            p,
            p.y - eyeHeight - MeshCollisionGrid::STEP_HEIGHT,
            eyeHeight
        );
    }

    // Test whether the player can extend from the current height to a target
    // height while keeping the feet at exactly the same world position.
    bool canOccupyAtEyeHeight(
        const glm::vec3& currentPosition,
        float currentEyeHeight,
        float targetEyeHeight) const
    {
        targetEyeHeight = std::clamp(
            targetEyeHeight,
            0.80f,
            MeshCollisionGrid::EYE_HEIGHT
        );

        glm::vec3 candidate = currentPosition;
        candidate.y += targetEyeHeight - currentEyeHeight;

        return !bodyBlocked(candidate, targetEyeHeight);
    }

    // Sample the footprint, including its rim. This helps the player
    // step onto low debris before the body touches its vertical edge.
    float footprintGround(glm::vec3 p, float maxHeight) const
    {
        float ground = supportHeight(p, maxHeight);
        constexpr float rim = PLAYER_RADIUS * 0.98f;
        constexpr float pi = 3.14159265358979323846f;
        for (int i = 0; i < 16; ++i)
        {
            float a = 2.0f * pi * float(i) / 16.0f;
            glm::vec3 offset(rim * std::cos(a), 0.0f, rim * std::sin(a));
            ground = std::max(ground, meshGrid.groundHeight(p + offset, maxHeight));
        }
        for (const Box& box : boxes)
        {
            if (box.walkableTop && box.maxY <= maxHeight &&
                overlapsBoxXZ(box, glm::vec2(p.x, p.z), PLAYER_RADIUS))
                ground = std::max(ground, box.maxY);
        }
        return ground;
    }

    glm::vec3 resolve(const glm::vec3& previous,
                      const glm::vec3& desired,
                      float deltaTime, bool jumpDown,
                      float eyeHeight = MeshCollisionGrid::EYE_HEIGHT)
    {
        const float eye = std::clamp(eyeHeight, 0.80f, MeshCollisionGrid::EYE_HEIGHT);
        constexpr float stepHeight = MeshCollisionGrid::STEP_HEIGHT;
        constexpr float verticalStep = 0.025f;
        const float dt = std::clamp(deltaTime, 0.0f, 0.05f);
        const bool jumpPressed = jumpDown && !jumpWasDown;
        jumpWasDown = jumpDown;
        glm::vec3 current = previous;

        // Recover from an invalid position, e.g. an old spawn or a
        // numerical overlap. Never record an overlapping position.
        if (bodyBlocked(current, eye))
        {
            bool recovered = false;
            if (hasLastSafePosition && !bodyBlocked(lastSafePosition, eye))
            {
                current = lastSafePosition;
                recovered = true;
            }
            else
            {
                // Search nearby free positions without crossing the map.
                for (int ring = 1; ring <= 40 && !recovered; ++ring)
                {
                    for (int i = 0; i < 24 && !recovered; ++i)
                    {
                        float angle = 6.28318530718f * float(i) / 24.0f;
                        float r = float(ring) * 0.08f;
                        glm::vec3 p = previous + glm::vec3(
                            r * std::cos(angle), 0.0f, r * std::sin(angle));
                        if (!bodyBlocked(p, eye))
                        {
                            current = p;
                            recovered = true;
                        }
                    }
                }
            }
            if (!recovered) return previous;
            verticalVelocity = 0.0f;
            jumpActive = false;
        }

        auto remember = [&]() {
            lastSafePosition = current;
            hasLastSafePosition = true;
        };
        remember();

        auto groundBelow = [&](glm::vec3 p) {
            return footprintGround(p, p.y - eye + GROUND_EPSILON);
        };
        float feet = current.y - eye;
        float support = groundBelow(current);
        bool onGround = std::abs(feet - support) <= GROUND_EPSILON &&
                        verticalVelocity <= 0.0f;
        if (onGround)
        {
            verticalVelocity = 0.0f;
            jumpActive = false;
        }
        if (jumpPressed && onGround)
        {
            verticalVelocity = std::sqrt(2.0f * GRAVITY * JUMP_HEIGHT);
            jumpActive = true;
        }

        // Horizontal sweep. Every accepted position is fully clear.
        glm::vec3 movement = desired - previous;
        movement.y = 0.0f;
        int steps = std::max(1, static_cast<int>(
            std::ceil(glm::length(glm::vec2(movement.x, movement.z)) / 0.04f)));
        glm::vec3 step = movement / static_cast<float>(steps);

        auto tryMove = [&](glm::vec3 p) {
            float oldFeet = current.y - eye;
            float oldGround = groundBelow(current);
            bool canStep = !jumpActive && verticalVelocity <= 0.0f &&
                verticalVelocity >= -2.5f &&
                oldFeet - oldGround <= STEP_TOLERANCE;
            if (canStep)
            {
                float nextGround = footprintGround(p, oldGround + stepHeight);
                if (nextGround > oldFeet + GROUND_EPSILON)
                {
                    // Check upward clearance at the old position as well.
                    // Then check the horizontal movement at the raised height.
                    float targetY = nextGround + eye;
                    float rise = targetY - current.y;
                    int n = std::max(1, static_cast<int>(std::ceil(rise / verticalStep)));
                    bool clear = true;
                    for (int j = 1; j <= n; ++j)
                    {
                        glm::vec3 lifted = current;
                        lifted.y += rise * float(j) / float(n);
                        if (bodyBlocked(lifted, eye)) { clear = false; break; }
                    }
                    if (clear)
                    {
                        glm::vec3 raised = p;
                        raised.y = targetY;
                        if (!bodyBlocked(raised, eye))
                        {
                            current = raised;
                            verticalVelocity = 0.0f;
                            remember();
                            return;
                        }
                    }
                }
            }
            if (!bodyBlocked(p, eye))
            {
                current = p;
                remember();
            }
        };
        for (int i = 0; i < steps; ++i)
        {
            if (std::abs(step.x) > 0.000001f)
            {
                glm::vec3 p = current;
                p.x += step.x;
                tryMove(p);
            }
            if (std::abs(step.z) > 0.000001f)
            {
                glm::vec3 p = current;
                p.z += step.z;
                tryMove(p);
            }
        }

        // Settle onto a nearby surface only while not moving upward.
        feet = current.y - eye;
        support = groundBelow(current);
        float gap = feet - support;
        if (verticalVelocity <= 0.0f &&
            (gap <= GROUND_EPSILON ||
             (!jumpActive && gap <= GROUND_SNAP && verticalVelocity >= -2.5f)))
        {
            glm::vec3 landed = current;
            landed.y = support + eye;
            // Check the entire snap path, not only its endpoint.
            float change = landed.y - current.y;
            int n = std::max(1, static_cast<int>(std::ceil(std::abs(change) / verticalStep)));
            bool clear = true;
            for (int j = 1; j <= n; ++j)
            {
                glm::vec3 p = current;
                p.y += change * float(j) / float(n);
                if (bodyBlocked(p, eye)) { clear = false; break; }
            }
            if (clear)
            {
                current = landed;
                verticalVelocity = 0.0f;
                jumpActive = false;
                remember();
                return current;
            }
        }

        // Sweep BOTH upwards and downwards. Split the time interval so
        // the jump apex and landing are handled even during slow frames.
        if (!jumpActive && verticalVelocity >= -0.001f)
            verticalVelocity = -FALL_START_SPEED;
        int timeSteps = std::max(1, static_cast<int>(std::ceil(dt / 0.008f)));
        float h = dt / float(timeSteps);
        bool floorKnown = false;
        float floor = 0.0f;
        for (int i = 0; i < timeSteps; ++i)
        {
            float vNext = std::max(verticalVelocity - GRAVITY * h, -MAX_FALL_SPEED);
            float dy = (verticalVelocity + vNext) * 0.5f * h;
            float oldFeet = current.y - eye;
            glm::vec3 candidate = current;
            candidate.y += dy;
            bool landing = false;
            if (dy <= 0.0f)
            {
                if (!floorKnown)
                {
                    floor = groundBelow(current);
                    floorKnown = true;
                }
                if (candidate.y - eye <= floor && floor <= oldFeet + GROUND_EPSILON)
                {
                    candidate.y = floor + eye;
                    landing = true;
                }
            }
            // Subdivide again to limit spatial collision sweeps to 2.5 cm.
            float displacement = candidate.y - current.y;
            int slices = std::max(1, static_cast<int>(std::ceil(std::abs(displacement) / verticalStep)));
            bool hit = false;
            glm::vec3 origin = current;
            for (int j = 1; j <= slices; ++j)
            {
                glm::vec3 p = origin;
                p.y += displacement * float(j) / float(slices);
                if (bodyBlocked(p, eye))
                {
                    hit = true;
                    break;
                }
                current = p;
                remember();
            }
            if (hit)
            {
                // Refine the safe contact height instead of leaving a
                // visible gap. No colliding position is ever accepted.
                float lo = 0.0f;
                float hi = displacement / float(slices);
                glm::vec3 base = current;
                for (int k = 0; k < 8; ++k)
                {
                    float mid = (lo + hi) * 0.5f;
                    glm::vec3 p = base;
                    p.y += mid;
                    if (bodyBlocked(p, eye)) hi = mid;
                    else lo = mid;
                }
                current.y = base.y + lo;
                remember();
                verticalVelocity = 0.0f;
                if (dy <= 0.0f)
                {
                    jumpActive = false;
                    break;
                }
                // Ceiling hit: remain airborne and start falling.
                continue;
            }
            verticalVelocity = vNext;
            if (landing)
            {
                verticalVelocity = 0.0f;
                jumpActive = false;
                break;
            }
        }
        return current;
    }

    // TASK_34_ENEMY: clear player motion after respawn; keep all world geometry.
    void resetPlayerMotion() {
        verticalVelocity=0.0f; jumpWasDown=false; jumpActive=false;
        hasLastSafePosition=false;
    }

    float getVerticalVelocity() const
    {
        return verticalVelocity;
    }

    // Avoid spawning inside an imported model.
    glm::vec3 safeSpawn(glm::vec3 preferred) const
    {
        preferred.y =
            footprintGround(preferred, MeshCollisionGrid::STEP_HEIGHT) + MeshCollisionGrid::EYE_HEIGHT;

        if (!bodyBlocked(preferred))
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
                        footprintGround(candidate, MeshCollisionGrid::STEP_HEIGHT) + MeshCollisionGrid::EYE_HEIGHT;

                    if (!bodyBlocked(candidate))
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
    // TASK_33_COMBAT: read-only hitscan query; movement logic is unchanged.
    float combatRayDistance(glm::vec3 origin, glm::vec3 direction, float limit) const
    {
        float nearest = limit;
        if (direction.y < -0.000001f && origin.y >= 0.0f)
            nearest = std::min(nearest, -origin.y / direction.y);
        for (const auto& box : boxes)
        {
            const glm::vec2 offset = glm::vec2(origin.x,origin.z) - box.center;
            const glm::vec2 dir(direction.x,direction.z);
            nearest = combat::rayBox(
                {glm::dot(offset,box.axisX),origin.y,glm::dot(offset,box.axisZ)},
                {glm::dot(dir,box.axisX),direction.y,glm::dot(dir,box.axisZ)},
                {-box.halfSize.x,box.minY,-box.halfSize.y},
                {box.halfSize.x,box.maxY,box.halfSize.y},nearest);
        }
        return meshGrid.combatRayDistance(origin,direction,nearest);
    }


private:

    struct Box
    {
        glm::vec2 center;
        glm::vec2 axisX;
        glm::vec2 axisZ;
        glm::vec2 halfSize;
        float minY = 0.0f;
        float maxY = 0.0f;
        bool walkableTop = true;
    };

    static bool overlapsBoxXZ(const Box& box, glm::vec2 point, float radius)
    {
        const glm::vec2 difference = point - box.center;
        const glm::vec2 local(glm::dot(difference, box.axisX),
                              glm::dot(difference, box.axisZ));
        const glm::vec2 nearest = glm::clamp(local, -box.halfSize, box.halfSize);
        const glm::vec2 separation = local - nearest;
        return glm::dot(separation, separation) < radius * radius;
    }

    float boundary;

    std::vector<Box> boxes;

    MeshCollisionGrid meshGrid;

    float verticalVelocity = 0.0f;
    bool jumpWasDown = false;
    bool jumpActive = false;
    bool hasLastSafePosition = false;
    glm::vec3 lastSafePosition{0.0f};
};
