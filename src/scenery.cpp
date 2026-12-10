#include "scenery.h"
#include "maple_model.h"
#include "terrain_height.h"

#include <glm/gtc/type_ptr.hpp>
#include <cmath>
#include <algorithm>
#include <random>
#include <iostream>

Scenery::Scenery(
    unsigned int cobble,
    unsigned int grass,
    unsigned int bark,
    unsigned int leaf,
    unsigned int stone,
    unsigned int plaster)
{
    using glm::vec2;
    using glm::vec3;

    constexpr float PI = 3.14159265359f;

    const vec3 white(1.0f);
    const vec3 stoneColor(0.83f, 0.81f, 0.74f);
    const vec3 barkColor(0.88f, 0.82f, 0.72f);

    std::mt19937 rng(1944);

    auto random = [&](float a, float b)
    {
        return std::uniform_real_distribution<float>(a, b)(rng);
    };

    struct Batch
    {
        unsigned int texture;
        vec3 tint;
        bool castsShadow;
        std::vector<float> vertices;
    };

    std::vector<Batch> batches;

    auto getBatch = [&](unsigned int texture,
                        vec3 tint,
                        bool castsShadow) -> Batch&
    {
        for (auto& batch : batches)
        {
            if (batch.texture == texture &&
                batch.tint == tint &&
                batch.castsShadow == castsShadow)
            {
                return batch;
            }
        }

        batches.push_back({
            texture, tint, castsShadow, {}
        });

        return batches.back();
    };

    auto vertex = [](Batch& batch, vec3 p, vec2 uv)
    {
        batch.vertices.insert(
            batch.vertices.end(),
            {p.x, p.y, p.z, uv.x, uv.y}
        );
    };

    auto triangle = [&](vec3 a, vec3 b, vec3 c,
                        unsigned int texture,
                        vec3 tint,
                        bool castsShadow = true)
    {
        auto& batch = getBatch(texture, tint, castsShadow);

        vertex(batch, a, {0.0f, 0.0f});
        vertex(batch, b, {1.0f, 0.0f});
        vertex(batch, c, {0.5f, 1.0f});
    };

    auto quad = [&](vec3 a, vec3 b,
                    vec3 c, vec3 d,
                    unsigned int texture,
                    vec3 tint,
                    float tile = 2.0f,
                    bool castsShadow = true)
    {
        auto& batch = getBatch(texture, tint, castsShadow);

        float u = glm::length(b - a) / tile;
        float v = glm::length(d - a) / tile;

        vertex(batch, a, {0.0f, 0.0f});
        vertex(batch, b, {u, 0.0f});
        vertex(batch, c, {u, v});

        vertex(batch, a, {0.0f, 0.0f});
        vertex(batch, c, {u, v});
        vertex(batch, d, {0.0f, v});
    };

    auto box = [&](vec3 center, vec3 size,
                   unsigned int texture,
                   vec3 tint)
    {
        vec3 a = center - size * 0.5f;
        vec3 b = center + size * 0.5f;

        quad({a.x,a.y,b.z}, {b.x,a.y,b.z}, {b.x,b.y,b.z}, {a.x,b.y,b.z}, texture, tint);
        quad({b.x,a.y,a.z}, {a.x,a.y,a.z}, {a.x,b.y,a.z}, {b.x,b.y,a.z}, texture, tint);
        quad({a.x,a.y,a.z}, {a.x,a.y,b.z}, {a.x,b.y,b.z}, {a.x,b.y,a.z}, texture, tint);
        quad({b.x,a.y,b.z}, {b.x,a.y,a.z}, {b.x,b.y,a.z}, {b.x,b.y,b.z}, texture, tint);
        quad({a.x,b.y,b.z}, {b.x,b.y,b.z}, {b.x,b.y,a.z}, {a.x,b.y,a.z}, texture, tint);
        quad({a.x,a.y,a.z}, {b.x,a.y,a.z}, {b.x,a.y,b.z}, {a.x,a.y,b.z}, texture, tint);
    };

    auto terrainHeight = [](float x, float z)
    {
        return countrysideHeight(x, z);
    };

    // =========================================
    // SURROUNDING TERRAIN
    // =========================================


    // Extended village ground and countryside.

    for (int x = -124; x < 124; x += 4)
    {
        for (int z = -124; z < 124; z += 4)
        {
            // Original ground already covers this.
            if (x >= -20 && x < 20 &&
                z >= -20 && z < 20)
            {
                continue;
            }

            bool insideVillage =
                x >= -28 && x < 28 &&
                z >= -28 && z < 28;

            auto& batch = getBatch(
                insideVillage ? cobble : grass,
                white,
                false
            );

            auto point = [&](float px, float pz)
            {
                return vec3(
                    px,
                    insideVillage
                        ? 0.0f
                        : terrainHeight(px, pz),
                    pz
                );
            };

            vec3 a = point(x, z);
            vec3 b = point(x, z + 4);
            vec3 c = point(x + 4, z + 4);
            vec3 d = point(x + 4, z);

            auto uv = [](vec3 p)
            {
                return vec2(
                    (p.x + 20.0f) / 2.0f,
                    (p.z + 20.0f) / 2.0f
                );
            };

            vertex(batch, a, uv(a));
            vertex(batch, b, uv(b));
            vertex(batch, c, uv(c));

            vertex(batch, a, uv(a));
            vertex(batch, c, uv(c));
            vertex(batch, d, uv(d));
        }
    }

    // =========================================
    // PERIMETER WALLS
    // =========================================

    for (float side : {-1.0f, 1.0f})
    {
        float x = side * 27.2f;

        box({x, 1.05f, 0}, {0.65f, 2.1f, 55.0f}, stone, stoneColor);
        box({x, 2.18f, 0}, {0.85f, 0.18f, 55.0f}, plaster, white);

        for (int z = -24; z <= 24; z += 6)
        {
            box({x, 1.20f, z}, {0.95f, 2.4f, 0.95f}, stone, stoneColor);
            box({x, 2.45f, z}, {1.15f, 0.18f, 1.15f}, plaster, white);
        }
    }

    for (float side : {-1.0f, 1.0f})
    {
        float z = side * 27.2f;

        box({0, 1.05f, z}, {55.0f, 2.1f, 0.65f}, stone, stoneColor);
        box({0, 2.18f, z}, {55.0f, 0.18f, 0.85f}, plaster, white);

        for (int x = -24; x <= 24; x += 6)
        {
            box({x, 1.20f, z}, {0.95f, 2.4f, 0.95f}, stone, stoneColor);
            box({x, 2.45f, z}, {1.15f, 0.18f, 1.15f}, plaster, white);
        }
    }


    // =========================================
    // IMPORTED MAPLE TREES
    // =========================================

    const auto models = loadMapleModels(
        "assets/models/vegetation/maple/maple_pack.glb",
        {
            "Acer_large_3_LOD1",
            "Acer_large_3_LOD2",

            "Acer_medium_2_LOD1",
            "Acer_medium_2_LOD2",

            "Acer_medium_3_LOD1",
            "Acer_medium_3_LOD2",

            "Acer_small_1_LOD1",
            "Acer_small_1_LOD2"
        }
    );

    auto placeTree = [&](float x, float z,
                         int variant,
                         float height,
                         bool distant)
    {
        const ImportedTree& model =
            models.at(
                variant * 2 + (distant ? 1 : 0)
            );

        float angle = random(0.0f, 2.0f * PI);

        float cosine = std::cos(angle);
        float sine = std::sin(angle);

        float y = terrainHeight(x, z) - 0.18f;

        bool castsShadow = !distant;

        auto appendMesh =
            [&](const std::vector<float>& geometry,
                unsigned int texture,
                vec3 tint)
        {
            auto& batch = getBatch(
                texture,
                tint,
                castsShadow
            );

            for (size_t i = 0;
                 i + 4 < geometry.size(); i += 5)
            {
                float px = geometry[i] * height;

                float py = geometry[i + 1] * height;

                float pz = geometry[i + 2] * height;

                vec3 position(
                    x + cosine * px + sine * pz,
                    y + py,
                    z - sine * px + cosine * pz
                );

                vec2 uv(
                    geometry[i + 3],
                    geometry[i + 4]
                );

                vertex(batch, position, uv);
            }
        };

        // Preserve the artist's original textures.
        appendMesh(
            model.bark,
            bark,
            vec3(1.0f)
        );

        appendMesh(
            model.foliage,
            leaf,
            vec3(1.0f)
        );
    };

    int treeCount = 0;

    auto plant = [&](float x, float z, bool distant)
    {
        int variant =
            static_cast<int>(rng() % 4);

        float heights[] = {
            15.0f,
            9.0f,
            8.0f,
            5.5f
        };

        float height =
            heights[variant] *
            random(0.85f, 1.15f);

        placeTree(
            x, z, variant, height, distant
        );

        treeCount++;
    };

    // Nearby woodland surrounding the village.
    for (float side : {-1.0f, 1.0f})
    {
        for (int i = 0; i < 7; i++)
        {
            plant(
                side * random(32.0f, 39.0f),
                -30.0f + i * 10.0f +
                    random(-1.5f, 1.5f),
                false
            );

            plant(
                -30.0f + i * 10.0f +
                    random(-1.5f, 1.5f),
                side * random(33.0f, 40.0f),
                false
            );
        }
    }

    // Distant trees use lower polygon counts.
    for (int i = 0; i < 24; i++)
    {
        float angle =
            2.0f * PI * i / 24.0f +
            random(-0.12f, 0.12f);

        float distance =
            random(42.0f, 75.0f);

        plant(
            std::cos(angle) * distance,
            std::sin(angle) * distance,
            true
        );
    }

    std::cout
        << "Imported maple trees placed: "
        << treeCount << '\n';

    // =========================================
    // UPLOAD
    // =========================================

    std::vector<float> vertices;

    for (const Batch& batch : batches)
    {
        Part part;
        part.texture = batch.texture;
        part.tint = batch.tint;
        part.castsShadow = batch.castsShadow;
        // Ground tiles are shaded by the blended terrain material system.
        part.terrain = (batch.texture == cobble || batch.texture == grass) &&
                       !batch.castsShadow;
        part.first = static_cast<int>(vertices.size() / 5);
        part.count = static_cast<int>(batch.vertices.size() / 5);

        vertices.insert(
            vertices.end(),
            batch.vertices.begin(),
            batch.vertices.end()
        );

        parts.push_back(part);
    }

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

    glVertexAttribPointer(
        0, 3, GL_FLOAT, GL_FALSE,
        5 * sizeof(float), nullptr
    );
    glEnableVertexAttribArray(0);

    glVertexAttribPointer(
        1, 2, GL_FLOAT, GL_FALSE,
        5 * sizeof(float),
        (void*)(3 * sizeof(float))
    );
    glEnableVertexAttribArray(1);

    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

void Scenery::draw(
    unsigned int shaderID,
    const std::vector<MaterialMaps>& materials
) const
{
    int tintLocation = glGetUniformLocation(shaderID, "tint");

    glBindVertexArray(VAO);

    for (const Part& part : parts)
    {
        glUniform3fv(
            tintLocation,
            1,
            glm::value_ptr(part.tint)
        );

        bindMaterialMaps(shaderID, part.texture, materials);
        glUniform1i(glGetUniformLocation(shaderID, "surfaceType"), part.terrain ? 1 : 0);

        glDrawArrays(
            GL_TRIANGLES,
            part.first,
            part.count
        );
    }

    glUniform1i(glGetUniformLocation(shaderID, "surfaceType"), 0);
    glBindVertexArray(0);
}


void Scenery::drawDepth(
    unsigned int shaderID,
    unsigned int leafTexture
) const
{
    GLint alphaLocation = glGetUniformLocation(
        shaderID, "alphaCutout"
    );

    GLint samplerLocation = glGetUniformLocation(
        shaderID, "shadowAlphaTexture"
    );

    glUniform1i(samplerLocation, 0);

    glActiveTexture(GL_TEXTURE0);
    glBindVertexArray(VAO);

    for (const Part& part : parts)
    {
        if (!part.castsShadow)
            continue;

        bool foliage =
            part.texture == leafTexture;

        glUniform1i(alphaLocation, foliage);

        if (foliage)
        {
            glBindTexture(
                GL_TEXTURE_2D,
                leafTexture
            );
        }

        glDrawArrays(
            GL_TRIANGLES,
            part.first,
            part.count
        );
    }

    glUniform1i(alphaLocation, 0);

    glBindTexture(GL_TEXTURE_2D, 0);
    glBindVertexArray(0);
}

void Scenery::destroy()
{
    glDeleteVertexArrays(1, &VAO);
    glDeleteBuffers(1, &VBO);

    VAO = 0;
    VBO = 0;
}
