#include "props.h"
#include "world_models.h"

#include <glm/gtc/type_ptr.hpp>
#include <cmath>

Props::Props(
    unsigned int wood,
    unsigned int stone,
    unsigned int plaster)
{
    using glm::vec3;

    constexpr float PI = 3.14159265359f;

    const vec3 woodenColor(0.85f, 0.72f, 0.52f);
    const vec3 darkWood(0.52f, 0.40f, 0.28f);
    const vec3 metal(0.22f, 0.23f, 0.22f);
    const vec3 sand(0.80f, 0.74f, 0.55f);
    const vec3 glass(0.72f, 0.76f, 0.65f);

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
                    float tile = 1.0f)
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

        vertex(a, 0, 0);
        vertex(b, 1, 0);
        vertex(c, 0.5f, 1);

        parts.push_back({
            texture, tint, first, 3
        });
    };

    // =========================================
    // RECTANGULAR BOX
    // =========================================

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

    // =========================================
    // CYLINDRICAL GEOMETRY
    // =========================================

    auto circlePoint = [&](vec3 base,
                           float radius,
                           float height,
                           float angle)
    {
        return base + vec3(
            radius * std::cos(angle),
            height,
            radius * std::sin(angle)
        );
    };

    auto cylinder = [&](vec3 base,
                        float bottomRadius,
                        float topRadius,
                        float height,
                        unsigned int texture,
                        vec3 tint,
                        int segments = 24)
    {
        for (int i = 0; i < segments; i++)
        {
            float a =
                2.0f * PI * i / segments;

            float b =
                2.0f * PI * (i+1) / segments;

            vec3 p1 = circlePoint(
                base, bottomRadius, 0, a
            );

            vec3 p2 = circlePoint(
                base, bottomRadius, 0, b
            );

            vec3 p3 = circlePoint(
                base, topRadius, height, b
            );

            vec3 p4 = circlePoint(
                base, topRadius, height, a
            );

            quad(
                p2, p1, p4, p3,
                texture, tint
            );

            triangle(
                base + vec3(0, height, 0),
                p3, p4,
                texture, tint
            );

            triangle(
                base,
                p1, p2,
                texture, tint
            );
        }
    };

    // =========================================
    // 1. WOODEN CRATE
    // =========================================

    auto crate = [&](vec3 base, float size)
    {
        float half = size * 0.5f;
        float beam = size * 0.11f;

        vec3 center =
            base + vec3(0, half, 0);

        // Main wooden box
        box(
            center,
            vec3(size),
            wood,
            woodenColor
        );

        // Front and rear wooden braces
        for (float side : {-1.0f, 1.0f})
        {
            float z =
                side * (half + beam * 0.25f);

            for (float y : {-1.0f, 1.0f})
            {
                box(
                    center + vec3(
                        0,
                        y * (half - beam * 0.5f),
                        z
                    ),
                    {size, beam, beam * 0.6f},
                    wood, darkWood
                );
            }

            for (float x : {-1.0f, 1.0f})
            {
                box(
                    center + vec3(
                        x * (half - beam * 0.5f),
                        0, z
                    ),
                    {beam, size, beam * 0.6f},
                    wood, darkWood
                );
            }
        }

        // Side braces
        for (float side : {-1.0f, 1.0f})
        {
            float x =
                side * (half + beam * 0.25f);

            for (float y : {-1.0f, 1.0f})
            {
                box(
                    center + vec3(
                        x,
                        y * (half - beam * 0.5f),
                        0
                    ),
                    {beam * 0.6f, beam, size},
                    wood, darkWood
                );
            }
        }

        // Wooden seams on the front
        for (int i = 1; i < 4; i++)
        {
            float y =
                -half + size * i / 4.0f;

            box(
                center + vec3(
                    0, y, half + 0.004f
                ),
                {size * 0.78f, 0.012f, 0.012f},
                0, darkWood
            );
        }

        // Top reinforcement planks
        for (float x : {-0.32f, 0.32f})
        {
            box(
                center + vec3(
                    x * size,
                    half + 0.02f,
                    0
                ),
                {
                    beam,
                    beam * 0.5f,
                    size
                },
                wood, darkWood
            );
        }
    };

    // =========================================
    // 2. WOODEN BARREL
    // =========================================

    auto barrel = [&](vec3 base)
    {
        constexpr int segments = 24;

        const float heights[] = {
            0.0f, 0.15f, 0.40f,
            0.65f, 0.90f, 1.0f
        };

        const float radii[] = {
            0.32f, 0.36f, 0.40f,
            0.40f, 0.36f, 0.32f
        };

        // Curved wooden barrel body
        for (int j = 0; j < 5; j++)
        {
            for (int i = 0; i < segments; i++)
            {
                float a =
                    2.0f * PI * i / segments;

                float b =
                    2.0f * PI * (i+1) / segments;

                quad(
                    circlePoint(
                        base, radii[j],
                        heights[j], b
                    ),
                    circlePoint(
                        base, radii[j],
                        heights[j], a
                    ),
                    circlePoint(
                        base, radii[j+1],
                        heights[j+1], a
                    ),
                    circlePoint(
                        base, radii[j+1],
                        heights[j+1], b
                    ),
                    wood, woodenColor, 0.65f
                );
            }
        }

        // Metal hoops
        cylinder(
            base + vec3(0, 0.10f, 0),
            0.36f, 0.38f, 0.07f,
            0, metal
        );

        cylinder(
            base + vec3(0, 0.46f, 0),
            0.414f, 0.414f, 0.08f,
            0, metal
        );

        cylinder(
            base + vec3(0, 0.83f, 0),
            0.385f, 0.37f, 0.07f,
            0, metal
        );

        // Wooden lid
        cylinder(
            base + vec3(0, 0.96f, 0),
            0.325f, 0.325f, 0.04f,
            wood, darkWood
        );

        // Barrel lid support
        box(
            base + vec3(0, 1.015f, 0),
            {0.47f, 0.03f, 0.10f},
            wood, woodenColor
        );
    };

    // =========================================
    // 3. ROUNDED SANDBAG
    // =========================================

    auto sandbag = [&](vec3 center, vec3 size)
    {
        constexpr int rings = 8;
        constexpr int segments = 16;

        // Rounded rectangular shape
        auto shape = [](float value)
        {
            return std::copysign(
                std::pow(std::abs(value), 0.65f),
                value
            );
        };

        auto point = [&](float latitude,
                         float longitude)
        {
            float c = std::cos(latitude);

            return center + vec3(
                size.x * 0.5f *
                    shape(c * std::cos(longitude)),

                size.y * 0.5f *
                    shape(std::sin(latitude)),

                size.z * 0.5f *
                    shape(c * std::sin(longitude))
            );
        };

        for (int j = 0; j < rings; j++)
        {
            float a =
                -PI * 0.5f + PI * j / rings;

            float b =
                -PI * 0.5f + PI * (j+1) / rings;

            for (int i = 0; i < segments; i++)
            {
                float u =
                    2.0f * PI * i / segments;

                float v =
                    2.0f * PI * (i+1) / segments;

                vec3 p1 = point(a, u);
                vec3 p2 = point(a, v);
                vec3 p3 = point(b, v);
                vec3 p4 = point(b, u);

                // Avoid degenerate pole triangles
                if (j == 0)
                {
                    triangle(
                        p1, p4, p3,
                        plaster, sand
                    );
                }
                else if (j == rings - 1)
                {
                    triangle(
                        p1, p3, p2,
                        plaster, sand
                    );
                }
                else
                {
                    quad(
                        p2, p1, p4, p3,
                        plaster, sand, 0.5f
                    );
                }
            }
        }
    };

    // Stack multiple rows of sandbags
    auto barricade = [&](vec3 base, int length)
    {
        constexpr float bagLength = 0.80f;

        for (int row = 0; row < 3; row++)
        {
            int count = length - (row % 2);

            for (int i = 0; i < count; i++)
            {
                float x =
                    (i - (count - 1) * 0.5f)
                    * bagLength;

                sandbag(
                    base + vec3(
                        x,
                        0.16f + row * 0.27f,
                        0
                    ),
                    {0.85f, 0.32f, 0.55f}
                );
            }
        }
    };

    // =========================================
    // 4. VINTAGE STREET LAMP
    // =========================================

    auto lamp = [&](vec3 base)
    {
        // Stone foundation
        box(
            base + vec3(0, 0.10f, 0),
            {0.55f, 0.20f, 0.55f},
            stone, vec3(0.8f)
        );

        // Metal base
        cylinder(
            base + vec3(0, 0.20f, 0),
            0.14f, 0.09f, 0.50f,
            0, metal, 16
        );

        // Main lamp post
        cylinder(
            base + vec3(0, 0.70f, 0),
            0.065f, 0.045f, 2.10f,
            0, metal, 16
        );

        // Decorative support
        cylinder(
            base + vec3(0, 2.75f, 0),
            0.06f, 0.18f, 0.15f,
            0, metal, 16
        );

        // Lantern bottom
        box(
            base + vec3(0, 2.90f, 0),
            {0.36f, 0.08f, 0.36f},
            0, metal
        );

        // Opaque glass placeholder
        box(
            base + vec3(0, 3.15f, 0),
            {0.26f, 0.43f, 0.26f},
            0, glass
        );

        // Lantern frame
        for (float x : {-0.15f, 0.15f})
        {
            for (float z : {-0.15f, 0.15f})
            {
                box(
                    base + vec3(x, 3.15f, z),
                    {0.035f, 0.50f, 0.035f},
                    0, metal
                );
            }
        }

        // Lantern top
        box(
            base + vec3(0, 3.42f, 0),
            {0.40f, 0.08f, 0.40f},
            0, metal
        );

        // Decorative pointed cap
        cylinder(
            base + vec3(0, 3.46f, 0),
            0.22f, 0.04f, 0.23f,
            0, metal, 8
        );
    };

    // =========================================
    // 5. PLACE PROPS THROUGHOUT THE VILLAGE
    // =========================================

    // Left-side crate stack
    if (!importedWorldHas("crate")) crate({-7.8f, 0, 8.0f}, 1.1f);
    if (!importedWorldHas("crate")) crate({-6.6f, 0, 8.0f}, 0.9f);
    if (!importedWorldHas("crate")) crate({-7.8f, 1.155f, 8.0f}, 0.7f);

    // Right-side crate stack
    if (!importedWorldHas("crate")) crate({7.5f, 0, -6.5f}, 1.2f);
    if (!importedWorldHas("crate")) crate({6.2f, 0, -6.5f}, 0.9f);
    if (!importedWorldHas("crate")) crate({7.5f, 1.26f, -6.5f}, 0.8f);

    // Near the church
    if (!importedWorldHas("crate")) crate({-4.8f, 0, -13.0f}, 1.1f);
    if (!importedWorldHas("crate")) crate({-6.0f, 0, -13.0f}, 0.8f);

    // Additional courtyard crates
    if (!importedWorldHas("crate")) crate({7.4f, 0, 9.5f}, 1.0f);
    if (!importedWorldHas("crate")) crate({6.3f, 0, 9.5f}, 0.8f);

    // Barrels
    if (!importedWorldHas("barrels")) barrel({-7.5f, 0, -3.0f});
    if (!importedWorldHas("barrels")) barrel({-6.6f, 0, -3.3f});

    if (!importedWorldHas("barrels")) barrel({7.5f, 0, 2.5f});
    if (!importedWorldHas("barrels")) barrel({6.6f, 0, 2.9f});

    if (!importedWorldHas("barrels")) barrel({4.8f, 0, -12.0f});
    if (!importedWorldHas("barrels")) barrel({5.7f, 0, -12.3f});

    if (!importedWorldHas("barrels")) barrel({-7.8f, 0, 12.0f});
    if (!importedWorldHas("barrels")) barrel({-6.9f, 0, 12.3f});

    // Sandbag barricades
    // TASK_31_2_BATTLEFIELD_ASSETS
    if (!importedWorldHas("sandbag_cover")) {
        barricade({-4.8f, 0, -5.0f}, 4);
        barricade({4.8f, 0, 5.0f}, 4);
        barricade({-3.0f, 0, 11.0f}, 3);
        barricade({3.0f, 0, -10.0f}, 3);
    }
    // Street lamps
    lamp({-5.0f, 0, -9.0f});
    lamp({5.0f, 0, -9.0f});
    lamp({-5.0f, 0, 21.0f});
    lamp({5.0f, 0, 21.0f});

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
                part.texture,
                part.tint,
                0, 0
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
        batches[i].first =
            optimized.size() / 5;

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
    // UPLOAD GEOMETRY TO GPU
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

void Props::draw(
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

void Props::drawDepth() const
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

void Props::destroy()
{
    glDeleteVertexArrays(1, &VAO);
    glDeleteBuffers(1, &VBO);

    VAO = 0;
    VBO = 0;
}