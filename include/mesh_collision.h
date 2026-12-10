#pragma once
#include "combat_core.h"

// TASK_28_2_WALKABLE

#include <glm/glm.hpp>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstddef>
#include <unordered_map>
#include <vector>

class MeshCollisionGrid
{
public:

    static constexpr float CELL_SIZE = 0.5f;

    static constexpr float EYE_HEIGHT = 1.7f;

    static constexpr float STEP_HEIGHT = 0.40f;

    static constexpr float HEAD_CLEARANCE = 0.12f;

    static constexpr float SKIN = 0.025f;

    void addTriangle(
        glm::vec3 a,
        glm::vec3 b,
        glm::vec3 c)
    {
        glm::vec3 normal =
            glm::cross(b-a,c-a);

        float length = glm::length(normal);

        if (length < 0.0000001f)
            return;

        Triangle triangle;

        triangle.a = a;
        triangle.b = b;
        triangle.c = c;

        triangle.low =
            glm::min(a,glm::min(b,c));

        triangle.high =
            glm::max(a,glm::max(b,c));

        // Floors, ramps and nearly horizontal
        // objects are potential walking surfaces.
        triangle.walkable =
            std::abs(normal.y)/length >= 0.65f;

        std::size_t id = triangles.size();

        triangles.push_back(triangle);

        for (int x=cell(triangle.low.x);
             x<=cell(triangle.high.x); ++x)
        {
            for (int z=cell(triangle.low.z);
                 z<=cell(triangle.high.z); ++z)
            {
                cells[key(x,z)].push_back(id);
            }
        }
    }

    // ====================================
    // FIND GROUND HEIGHT
    // ====================================

    float groundHeight(
        glm::vec3 position,
        float maximumHeight) const
    {
        // Original village ground.
        float best = 0.0f;

        auto it = cells.find(
            key(cell(position.x),
                cell(position.z))
        );

        if (it == cells.end())
            return best;

        glm::vec2 p(position.x,position.z);

        for (std::size_t id : it->second)
        {
            const auto& t = triangles[id];

            if (!t.walkable)
                continue;

            if (t.low.y > maximumHeight)
                continue;

            glm::vec2 a(t.a.x,t.a.z);
            glm::vec2 b(t.b.x,t.b.z);
            glm::vec2 c(t.c.x,t.c.z);

            float area = cross2(b-a,c-a);

            if (std::abs(area)<0.0000001f)
                continue;

            float u =
                cross2(p-a,c-a)/area;

            float v =
                cross2(b-a,p-a)/area;

            if (u < -0.0001f ||
                v < -0.0001f ||
                u+v > 1.0001f)
                continue;

            float height =
                t.a.y +
                u*(t.b.y-t.a.y) +
                v*(t.c.y-t.a.y);

            if (height <= maximumHeight &&
                height > best)
            {
                best = height;
            }
        }

        return best;
    }

    // ====================================
    // CHECK PLAYER BODY COLLISION
    // ====================================

    bool blocked(
        glm::vec3 position,
        float radius,
        float previousFeet,
        float eyeHeight = EYE_HEIGHT) const
    {
        float feet =
            position.y-eyeHeight;

        // Allow the player to approach
        // low objects and step onto them.
        float bottom = std::max(
            feet+SKIN,
            previousFeet+STEP_HEIGHT+SKIN
        );

        float top =
            position.y+HEAD_CLEARANCE;

        glm::vec2 p(position.x,position.z);

        std::vector<std::size_t> nearby;

        for (int x=cell(p.x-radius);
             x<=cell(p.x+radius); ++x)
        {
            for (int z=cell(p.y-radius);
                 z<=cell(p.y+radius); ++z)
            {
                auto it = cells.find(key(x,z));

                if (it != cells.end())
                {
                    nearby.insert(
                        nearby.end(),
                        it->second.begin(),
                        it->second.end()
                    );
                }
            }
        }

        // Remove duplicate triangles.
        std::sort(nearby.begin(),nearby.end());

        nearby.erase(
            std::unique(
                nearby.begin(),nearby.end()
            ),
            nearby.end()
        );

        for (std::size_t id : nearby)
        {
            const auto& t = triangles[id];

            if (t.high.y < bottom ||
                t.low.y > top)
                continue;

            if (t.high.x < p.x-radius ||
                t.low.x > p.x+radius ||
                t.high.z < p.y-radius ||
                t.low.z > p.y+radius)
                continue;

            std::vector<glm::vec3> polygon{
                t.a,t.b,t.c
            };

            polygon = clip(
                polygon,bottom,true
            );

            polygon = clip(
                polygon,top,false
            );

            if (polygon.size()<3)
                continue;

            if (intersectsCircle(
                    polygon,p,radius))
                return true;
        }

        return false;
    }

    std::size_t count() const
    {
        return cells.size();
    }
    // TASK_33_COMBAT: raycast the existing world-space triangles.
    float combatRayDistance(glm::vec3 origin, glm::vec3 direction, float limit) const
    {
        const auto o = combat::from(origin), d = combat::from(direction);
        float nearest = limit;
        for (const auto& t : triangles)
        {
            if (combat::rayBox(o,d,combat::from(t.low),combat::from(t.high),nearest) >= nearest)
                continue;
            nearest = combat::rayTriangle(o,d,combat::from(t.a),combat::from(t.b),combat::from(t.c),nearest);
        }
        return nearest;
    }


private:

    struct Triangle
    {
        glm::vec3 a,b,c;
        glm::vec3 low,high;
        bool walkable;
    };

    std::vector<Triangle> triangles;

    std::unordered_map<
        std::uint64_t,
        std::vector<std::size_t>
    > cells;

    static int cell(float value)
    {
        return static_cast<int>(
            std::floor(value/CELL_SIZE)
        );
    }

    static std::uint64_t key(int x,int z)
    {
        return
            (std::uint64_t(
                std::uint32_t(x)
            ) << 32) |
            std::uint32_t(z);
    }

    static float cross2(
        glm::vec2 a,
        glm::vec2 b)
    {
        return a.x*b.y-a.y*b.x;
    }

    static glm::vec2 project(glm::vec3 p)
    {
        return {p.x,p.z};
    }

    static std::vector<glm::vec3> clip(
        const std::vector<glm::vec3>& input,
        float height,
        bool keepAbove)
    {
        std::vector<glm::vec3> output;

        if (input.empty())
            return output;

        auto inside = [&](glm::vec3 p)
        {
            return keepAbove
                ? p.y>=height
                : p.y<=height;
        };

        for (std::size_t i=0;
             i<input.size(); ++i)
        {
            glm::vec3 a = input[i];

            glm::vec3 b =
                input[(i+1)%input.size()];

            bool inA = inside(a);
            bool inB = inside(b);

            if (inA)
                output.push_back(a);

            if (inA != inB)
            {
                float t =
                    (height-a.y)/(b.y-a.y);

                output.push_back(
                    a+(b-a)*t
                );
            }
        }

        return output;
    }

    static bool intersectsCircle(
        const std::vector<glm::vec3>& polygon,
        glm::vec2 p,
        float radius)
    {
        bool positive = false;
        bool negative = false;

        float area = 0.0f;

        for (std::size_t i=0;
             i<polygon.size(); ++i)
        {
            glm::vec2 a =
                project(polygon[i]);

            glm::vec2 b =
                project(
                    polygon[(i+1)%polygon.size()]
                );

            glm::vec2 edge = b-a;

            area += cross2(a,b);

            float side = cross2(edge,p-a);

            if (side>0.00001f)
                positive = true;

            if (side<-0.00001f)
                negative = true;

            float length2 =
                glm::dot(edge,edge);

            float t = 0.0f;

            if (length2>0.00000001f)
            {
                t = glm::clamp(
                    glm::dot(p-a,edge)/length2,
                    0.0f,1.0f
                );
            }

            glm::vec2 nearest = a+t*edge;

            glm::vec2 difference =
                p-nearest;

            if (glm::dot(
                    difference,difference
                ) < radius*radius)
                return true;
        }

        // Player center inside a projected
        // non-degenerate polygon.
        return std::abs(area)>0.000001f &&
            !(positive && negative);
    }
};
