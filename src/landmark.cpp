#include "landmark.h"

#include <glm/gtc/type_ptr.hpp>
#include <cmath>

Landmark::Landmark(
    LandmarkType type,
    unsigned int stone,
    unsigned int roof,
    unsigned int wood,
    unsigned int plaster)
{
    using glm::vec3;

    constexpr float PI = 3.14159265359f;

    const vec3 white(1.0f);
    const vec3 dark(0.10f, 0.13f, 0.15f);
    const vec3 brown(0.55f, 0.43f, 0.30f);
    const vec3 water(0.28f, 0.49f, 0.54f);

    std::vector<float> vertices;

    // =========================================
    // GEOMETRY HELPERS
    // =========================================

    auto vertex = [&](vec3 p, float u, float v)
    {
        vertices.insert(vertices.end(), {
            p.x, p.y, p.z, u, v
        });
    };

    auto quad = [&](vec3 a, vec3 b,
                    vec3 c, vec3 d,
                    unsigned int texture,
                    vec3 tint,
                    float tile = 2.0f)
    {
        int first = vertices.size() / 5;

        float u = glm::length(b - a) / tile;
        float v = glm::length(d - a) / tile;

        vertex(a, 0, 0);
        vertex(b, u, 0);
        vertex(c, u, v);

        vertex(a, 0, 0);
        vertex(c, u, v);
        vertex(d, 0, v);

        parts.push_back({
            texture, tint, first, 6
        });
    };

    auto triangle = [&](vec3 a, vec3 b, vec3 c,
                        unsigned int texture,
                        vec3 tint)
    {
        int first = vertices.size() / 5;

        vec3 edge = b - a;
        float length = glm::length(edge);

        vec3 direction = edge / length;

        float u = glm::dot(c - a, direction);

        float v = glm::length(
            c - a - direction * u
        );

        vertex(a, 0, 0);
        vertex(b, length / 2.0f, 0);
        vertex(c, u / 2.0f, v / 2.0f);

        parts.push_back({
            texture, tint, first, 3
        });
    };

    // Rectangular box
    auto box = [&](vec3 center, vec3 size,
                   unsigned int texture,
                   vec3 tint)
    {
        vec3 a = center - size * 0.5f;
        vec3 b = center + size * 0.5f;

        // Front
        quad(
            {a.x,a.y,b.z}, {b.x,a.y,b.z},
            {b.x,b.y,b.z}, {a.x,b.y,b.z},
            texture, tint
        );

        // Back
        quad(
            {b.x,a.y,a.z}, {a.x,a.y,a.z},
            {a.x,b.y,a.z}, {b.x,b.y,a.z},
            texture, tint
        );

        // Left
        quad(
            {a.x,a.y,a.z}, {a.x,a.y,b.z},
            {a.x,b.y,b.z}, {a.x,b.y,a.z},
            texture, tint
        );

        // Right
        quad(
            {b.x,a.y,b.z}, {b.x,a.y,a.z},
            {b.x,b.y,a.z}, {b.x,b.y,b.z},
            texture, tint
        );

        // Top
        quad(
            {a.x,b.y,b.z}, {b.x,b.y,b.z},
            {b.x,b.y,a.z}, {a.x,b.y,a.z},
            texture, tint
        );

        // Bottom
        quad(
            {a.x,a.y,a.z}, {b.x,a.y,a.z},
            {b.x,a.y,b.z}, {a.x,a.y,b.z},
            texture, tint
        );
    };

    // Circular geometry helper
    auto point = [&](float radius,
                     float y, float angle)
    {
        return vec3(
            radius * std::cos(angle),
            y,
            radius * std::sin(angle)
        );
    };

    // Solid cylinder
    auto cylinder = [&](float radius,
                        float bottom,
                        float top,
                        int segments,
                        unsigned int texture,
                        vec3 tint)
    {
        for (int i = 0; i < segments; i++)
        {
            float a = 2.0f * PI * i / segments;
            float b = 2.0f * PI * (i+1) / segments;

            vec3 p1 = point(radius, bottom, a);
            vec3 p2 = point(radius, bottom, b);
            vec3 p3 = point(radius, top, b);
            vec3 p4 = point(radius, top, a);

            quad(p2, p1, p4, p3,
                 texture, tint, 1.0f);

            triangle(
                {0, top, 0}, p3, p4,
                texture, tint
            );

            triangle(
                {0, bottom, 0}, p1, p2,
                texture, tint
            );
        }
    };

    // Hollow circular stone wall
    auto ring = [&](float outerRadius,
                    float innerRadius,
                    float bottom,
                    float top,
                    unsigned int texture,
                    vec3 tint)
    {
        constexpr int segments = 48;

        for (int i = 0; i < segments; i++)
        {
            float a = 2.0f * PI * i / segments;
            float b = 2.0f * PI * (i+1) / segments;

            vec3 ob1 = point(outerRadius, bottom, a);
            vec3 ob2 = point(outerRadius, bottom, b);

            vec3 ot1 = point(outerRadius, top, a);
            vec3 ot2 = point(outerRadius, top, b);

            vec3 ib1 = point(innerRadius, bottom, a);
            vec3 ib2 = point(innerRadius, bottom, b);

            vec3 it1 = point(innerRadius, top, a);
            vec3 it2 = point(innerRadius, top, b);

            // Outer surface
            quad(ob2, ob1, ot1, ot2,
                 texture, tint, 1.0f);

            // Inner surface
            quad(ib1, ib2, it2, it1,
                 texture, tint * 0.85f, 1.0f);

            // Upper rim
            quad(ot2, ot1, it1, it2,
                 texture, tint, 1.0f);
        }
    };

    // Flat circular water surface
    auto disk = [&](float radius,
                    float y,
                    vec3 color)
    {
        constexpr int segments = 48;

        for (int i = 0; i < segments; i++)
        {
            float a = 2.0f * PI * i / segments;
            float b = 2.0f * PI * (i+1) / segments;

            triangle(
                {0, y, 0},
                point(radius, y, b),
                point(radius, y, a),
                0, color
            );
        }
    };

    // Arched facade detail
    auto arch = [&](float x,
                    float bottom,
                    float z,
                    float radius,
                    float straightHeight,
                    unsigned int texture,
                    vec3 tint)
    {
        float spring = bottom + straightHeight;

        quad(
            {x-radius, bottom, z},
            {x+radius, bottom, z},
            {x+radius, spring, z},
            {x-radius, spring, z},
            texture, tint
        );

        constexpr int segments = 20;

        for (int i = 0; i < segments; i++)
        {
            float a = PI * i / segments;
            float b = PI * (i+1) / segments;

            triangle(
                {x, spring, z},
                {
                    x + radius * std::cos(a),
                    spring + radius * std::sin(a),
                    z
                },
                {
                    x + radius * std::cos(b),
                    spring + radius * std::sin(b),
                    z
                },
                texture, tint
            );
        }
    };

    // =========================================
    // CHURCH
    // =========================================

    if (type == LandmarkType::Church)
    {
        // Main church body
        box(
            {0, 2.6f, 0},
            {7.2f, 5.2f, 6.8f},
            stone, white
        );

        // Foundation
        box(
            {0, 0.18f, 0},
            {7.4f, 0.36f, 7.0f},
            stone, vec3(0.8f)
        );

        // Front gable
        triangle(
            {-3.6f, 5.2f, 3.4f},
            { 3.6f, 5.2f, 3.4f},
            {0, 7.2f, 3.4f},
            stone, white
        );

        // Rear gable
        triangle(
            { 3.6f, 5.2f, -3.4f},
            {-3.6f, 5.2f, -3.4f},
            {0, 7.2f, -3.4f},
            stone, white
        );

        // Left roof
        quad(
            {-3.9f, 5.04f, 3.7f},
            {-3.9f, 5.04f, -3.7f},
            {0, 7.2f, -3.7f},
            {0, 7.2f, 3.7f},
            roof, white
        );

        // Right roof
        quad(
            {3.9f, 5.04f, -3.7f},
            {3.9f, 5.04f, 3.7f},
            {0, 7.2f, 3.7f},
            {0, 7.2f, -3.7f},
            roof, white
        );

        // Bell tower
        box(
            {0, 4.5f, 2.5f},
            {2.8f, 9.0f, 3.0f},
            stone, white
        );

        // Decorative tower bands
        for (float y : {3.4f, 6.2f, 8.8f})
        {
            box(
                {0, y, 2.5f},
                {2.95f, 0.15f, 3.15f},
                plaster, white
            );
        }

        // Tower roof corners
        vec3 a(-1.65f, 9.0f, 4.15f);
        vec3 b( 1.65f, 9.0f, 4.15f);
        vec3 c( 1.65f, 9.0f, 0.85f);
        vec3 d(-1.65f, 9.0f, 0.85f);

        vec3 peak(0, 11.4f, 2.5f);

        triangle(a, b, peak, roof, vec3(0.8f));
        triangle(b, c, peak, roof, vec3(0.8f));
        triangle(c, d, peak, roof, vec3(0.8f));
        triangle(d, a, peak, roof, vec3(0.8f));

        // Cross on tower
        box(
            {0, 11.85f, 2.5f},
            {0.13f, 0.9f, 0.13f},
            wood, brown
        );

        box(
            {0, 12.0f, 2.5f},
            {0.65f, 0.13f, 0.13f},
            wood, brown
        );

        // Main arched entrance frame
        arch(
            0, 0.1f, 4.02f,
            0.92f, 1.65f,
            plaster, white
        );

        // Wooden door
        arch(
            0, 0.12f, 4.04f,
            0.72f, 1.55f,
            wood, brown
        );

        // Door center divider
        box(
            {0, 1.0f, 4.07f},
            {0.07f, 1.8f, 0.05f},
            wood, vec3(0.35f)
        );

        // Entrance steps
        box(
            {0, 0.09f, 4.32f},
            {2.3f, 0.18f, 0.65f},
            stone, white
        );

        // Tower arched window
        arch(
            0, 4.25f, 4.02f,
            0.67f, 1.15f,
            plaster, white
        );

        arch(
            0, 4.35f, 4.04f,
            0.49f, 1.0f,
            0, dark
        );

        // Front church windows
        for (float x : {-2.55f, 2.55f})
        {
            arch(
                x, 1.9f, 3.42f,
                0.55f, 1.4f,
                plaster, white
            );

            arch(
                x, 2.02f, 3.44f,
                0.39f, 1.2f,
                0, dark
            );
        }

        // Side windows
        for (float side : {-1.0f, 1.0f})
        {
            for (float z : {-2.0f, 0.0f, 2.0f})
            {
                box(
                    {side * 3.64f, 3.1f, z},
                    {0.12f, 2.1f, 1.2f},
                    plaster, white
                );

                box(
                    {side * 3.72f, 3.1f, z},
                    {0.05f, 1.75f, 0.9f},
                    0, dark
                );

                box(
                    {side * 3.76f, 3.1f, z},
                    {0.06f, 1.75f, 0.08f},
                    wood, brown
                );
            }
        }

        // =====================================
        // CLOCK FACE
        // =====================================

        constexpr int clockSegments = 40;

        vec3 clockCenter(0, 7.6f, 4.05f);

        for (int i = 0; i < clockSegments; i++)
        {
            float a =
                2.0f * PI * i / clockSegments;

            float b =
                2.0f * PI * (i+1) / clockSegments;

            triangle(
                clockCenter,
                clockCenter + vec3(
                    0.55f * std::cos(a),
                    0.55f * std::sin(a), 0
                ),
                clockCenter + vec3(
                    0.55f * std::cos(b),
                    0.55f * std::sin(b), 0
                ),
                0, vec3(0.88f, 0.83f, 0.71f)
            );
        }

        // Clock hour markers
        for (int i = 0; i < 12; i++)
        {
            float a = 2.0f * PI * i / 12;

            box(
                {
                    0.45f * std::cos(a),
                    7.6f + 0.45f * std::sin(a),
                    4.07f
                },
                {0.045f, 0.045f, 0.025f},
                0, dark
            );
        }

        // Minute hand
        box(
            {0, 7.77f, 4.09f},
            {0.035f, 0.34f, 0.025f},
            0, dark
        );

        // Hour hand
        box(
            {0.12f, 7.6f, 4.09f},
            {0.24f, 0.045f, 0.025f},
            0, dark
        );
    }

    // =========================================
    // FOUNTAIN
    // =========================================

    if (type == LandmarkType::Fountain)
    {
        // Circular foundation
        cylinder(
            2.35f, 0.0f, 0.15f,
            48, stone, vec3(0.85f)
        );

        // Basin floor
        cylinder(
            2.15f, 0.15f, 0.24f,
            48, stone, white
        );

        // Outer basin wall
        ring(
            2.15f, 1.85f,
            0.15f, 0.60f,
            stone, white
        );

        // Thick decorative upper rim
        ring(
            2.24f, 1.79f,
            0.58f, 0.73f,
            plaster, white
        );

        // Lower water surface
        disk(1.85f, 0.52f, water);

        // Pedestal base
        cylinder(
            0.53f, 0.24f, 0.72f,
            32, stone, white
        );

        // Central column
        cylinder(
            0.25f, 0.72f, 1.65f,
            32, stone, white
        );

        // Decorative column capital
        cylinder(
            0.39f, 1.55f, 1.72f,
            32, plaster, white
        );

        // Upper bowl floor
        cylinder(
            0.72f, 1.70f, 1.82f,
            48, stone, white
        );

        // Upper bowl wall
        ring(
            0.76f, 0.61f,
            1.80f, 2.02f,
            plaster, white
        );

        // Upper water surface
        disk(0.61f, 1.95f, water);

        // Central nozzle
        cylinder(
            0.10f, 1.82f, 2.25f,
            20, stone, white
        );

        cylinder(
            0.16f, 2.22f, 2.30f,
            20, plaster, white
        );
    }

    // =========================================
    // MATERIAL BATCHING
    // =========================================

    std::vector<Part> batches;
    std::vector<std::vector<float>> batchVertices;

    for (const Part& part : parts)
    {
        int index = -1;

        for (int i = 0; i < (int)batches.size(); i++)
        {
            if (batches[i].texture == part.texture &&
                batches[i].tint == part.tint)
            {
                index = i;
                break;
            }
        }

        if (index == -1)
        {
            index = batches.size();

            batches.push_back({
                part.texture, part.tint, 0, 0
            });

            batchVertices.emplace_back();
        }

        auto begin =
            vertices.begin() + part.first * 5;

        auto end =
            begin + part.count * 5;

        batchVertices[index].insert(
            batchVertices[index].end(),
            begin, end
        );
    }

    std::vector<float> optimized;

    for (int i = 0; i < (int)batches.size(); i++)
    {
        batches[i].first = optimized.size() / 5;

        batches[i].count =
            batchVertices[i].size() / 5;

        optimized.insert(
            optimized.end(),
            batchVertices[i].begin(),
            batchVertices[i].end()
        );
    }

    vertices.swap(optimized);
    parts.swap(batches);

    vertexCount = vertices.size() / 5;

    // =========================================
    // UPLOAD GEOMETRY
    // =========================================

    glGenVertexArrays(1, &VAO);
    glGenBuffers(1, &VBO);

    glBindVertexArray(VAO);
    glBindBuffer(GL_ARRAY_BUFFER, VBO);

    glBufferData(
        GL_ARRAY_BUFFER,
        vertices.size() * sizeof(float),
        vertices.data(),
        GL_STATIC_DRAW
    );

    // Position
    glVertexAttribPointer(
        0, 3, GL_FLOAT, GL_FALSE,
        5 * sizeof(float), nullptr
    );

    glEnableVertexAttribArray(0);

    // Texture coordinates
    glVertexAttribPointer(
        1, 2, GL_FLOAT, GL_FALSE,
        5 * sizeof(float),
        (void*)(3 * sizeof(float))
    );

    glEnableVertexAttribArray(1);

    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

// =============================================
// NORMAL RENDERING
// =============================================

void Landmark::draw(
    unsigned int shaderID,
    const std::vector<MaterialMaps>& materials
) const
{
    int tintLocation = glGetUniformLocation(
        shaderID, "tint"
    );

    glBindVertexArray(VAO);

    for (const Part& part : parts)
    {
        glUniform3fv(
            tintLocation, 1,
            glm::value_ptr(part.tint)
        );

        bindMaterialMaps(
            shaderID,
            part.texture,
            materials
        );

        glDrawArrays(
            GL_TRIANGLES,
            part.first,
            part.count
        );
    }

    glBindVertexArray(0);
}

// =============================================
// SHADOW RENDERING
// =============================================

void Landmark::drawDepth() const
{
    glBindVertexArray(VAO);

    glDrawArrays(
        GL_TRIANGLES, 0, vertexCount
    );

    glBindVertexArray(0);
}

// =============================================
// CLEANUP
// =============================================

void Landmark::destroy()
{
    glDeleteVertexArrays(1, &VAO);
    glDeleteBuffers(1, &VBO);

    VAO = 0;
    VBO = 0;
}