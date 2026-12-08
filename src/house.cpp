#include "house.h"
#include "world_models.h"

#include <glm/gtc/type_ptr.hpp>

House::House(
    unsigned int stone,
    unsigned int roof,
    unsigned int wood,
    unsigned int plaster)
{
    using glm::vec3;

    std::vector<float> vertices;

    const vec3 white(1.0f);
    const vec3 darkWood(0.65f, 0.55f, 0.45f);
    const vec3 shutterColor(0.65f, 0.72f, 0.48f);
    const vec3 glass(0.09f, 0.12f, 0.15f);

    // Store one vertex: position and UV coordinates.
    auto vertex = [&](vec3 p, float u, float v)
    {
        vertices.insert(vertices.end(), {
            p.x, p.y, p.z, u, v
        });
    };

    // Create a rectangular surface using two triangles.
    auto quad = [&](vec3 a, vec3 b, vec3 c, vec3 d,
                    unsigned int texture, vec3 tint,
                    float tileSize)
    {
        int first = static_cast<int>(
            vertices.size() / 5
        );

        float u = glm::length(b - a) / tileSize;
        float v = glm::length(d - a) / tileSize;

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

    // Create a triangular surface.
    auto triangle = [&](vec3 a, vec3 b, vec3 c,
                        unsigned int texture,
                        vec3 tint)
    {
        int first = static_cast<int>(
            vertices.size() / 5
        );

        vertex(a, 0, 0);
        vertex(b, glm::length(b - a) / 2.0f, 0);

        vertex(c,
            glm::length(b - a) / 4.0f,
            (c.y - a.y) / 2.0f
        );

        parts.push_back({
            texture, tint, first, 3
        });
    };

    // Construct a solid rectangular box.
    auto box = [&](vec3 center, vec3 size,
                   unsigned int texture, vec3 tint,
                   float tileSize)
    {
        vec3 a = center - size * 0.5f;
        vec3 b = center + size * 0.5f;

        // Front
        quad(
            {a.x, a.y, b.z},
            {b.x, a.y, b.z},
            {b.x, b.y, b.z},
            {a.x, b.y, b.z},
            texture, tint, tileSize
        );

        // Back
        quad(
            {b.x, a.y, a.z},
            {a.x, a.y, a.z},
            {a.x, b.y, a.z},
            {b.x, b.y, a.z},
            texture, tint * 0.82f, tileSize
        );

        // Left
        quad(
            {a.x, a.y, a.z},
            {a.x, a.y, b.z},
            {a.x, b.y, b.z},
            {a.x, b.y, a.z},
            texture, tint * 0.88f, tileSize
        );

        // Right
        quad(
            {b.x, a.y, b.z},
            {b.x, a.y, a.z},
            {b.x, b.y, a.z},
            {b.x, b.y, b.z},
            texture, tint * 0.92f, tileSize
        );

        // Top
        quad(
            {a.x, b.y, b.z},
            {b.x, b.y, b.z},
            {b.x, b.y, a.z},
            {a.x, b.y, a.z},
            texture, tint, tileSize
        );

        // Bottom
        quad(
            {a.x, a.y, a.z},
            {b.x, a.y, a.z},
            {b.x, a.y, b.z},
            {a.x, a.y, b.z},
            texture, tint * 0.65f, tileSize
        );
    };

    // ==========================================
    // 1. MAIN STONE BUILDING
    // ==========================================

    box(
        {0.0f, 2.6f, 0.0f},
        {7.0f, 5.2f, 5.5f},
        stone, white, 2.0f
    );

    // Raised stone foundation
    box(
        {0.0f, 0.2f, 0.0f},
        {7.15f, 0.4f, 5.65f},
        stone, vec3(0.72f), 2.0f
    );

    // Decorative horizontal band
    box(
        {0.0f, 2.8f, 0.0f},
        {7.1f, 0.15f, 5.6f},
        plaster, vec3(0.85f), 2.0f
    );

    // ==========================================
    // 2. TRIANGULAR GABLES
    // ==========================================

    triangle(
        {-3.5f, 5.2f, 2.75f},
        { 3.5f, 5.2f, 2.75f},
        { 0.0f, 7.0f, 2.75f},
        stone, white
    );

    triangle(
        { 3.5f, 5.2f, -2.75f},
        {-3.5f, 5.2f, -2.75f},
        { 0.0f, 7.0f, -2.75f},
        stone, vec3(0.85f)
    );

    // ==========================================
    // 3. SLOPED TERRACOTTA ROOF
    // ==========================================

    const vec3 leftFront(-3.8f, 5.05f, 3.05f);
    const vec3 leftBack(-3.8f, 5.05f, -3.05f);

    const vec3 rightFront(3.8f, 5.05f, 3.05f);
    const vec3 rightBack(3.8f, 5.05f, -3.05f);

    const vec3 ridgeFront(0, 7.0f, 3.05f);
    const vec3 ridgeBack(0, 7.0f, -3.05f);

    quad(
        leftFront, leftBack,
        ridgeBack, ridgeFront,
        roof, white, 2.0f
    );

    quad(
        rightBack, rightFront,
        ridgeFront, ridgeBack,
        roof, vec3(0.85f), 2.0f
    );

    // Roof fascia gives the roof visible thickness.
    auto fascia = [&](vec3 a, vec3 b)
    {
        vec3 down(0, -0.13f, 0);

        quad(
            a + down, b + down,
            b, a,
            wood, darkWood, 2.0f
        );
    };

    fascia(leftFront, ridgeFront);
    fascia(ridgeFront, rightFront);
    fascia(leftBack, ridgeBack);
    fascia(ridgeBack, rightBack);
    fascia(leftFront, leftBack);
    fascia(rightFront, rightBack);

    // Roof ridge
    box(
        {0, 7.02f, 0},
        {0.18f, 0.13f, 6.15f},
        roof, white, 2.0f
    );

    // ==========================================
    // 4. CHIMNEY
    // ==========================================

    box(
        {1.8f, 6.95f, -1.0f},
        {0.65f, 1.8f, 0.65f},
        stone, vec3(0.85f), 1.0f
    );

    box(
        {1.8f, 7.87f, -1.0f},
        {0.82f, 0.16f, 0.82f},
        plaster, vec3(0.8f), 1.0f
    );

    // ==========================================
    // 5. FACADE DETAILS
    // ==========================================

    // Position details on any of the four walls.
    // 0 = front, 1 = right, 2 = back, 3 = left.
    auto panel = [&](int side, float x, float y,
                     float depthOffset, vec3 size,
                     unsigned int texture,
                     vec3 tint, float tileSize)
    {
        float wallDepth =
            (side % 2 == 0) ? 2.75f : 3.5f;

        float z = wallDepth + depthOffset;

        vec3 position(x, y, z);

        if (side == 1)
        {
            position = vec3(z, y, -x);
        }
        else if (side == 2)
        {
            position = vec3(-x, y, -z);
        }
        else if (side == 3)
        {
            position = vec3(-z, y, x);
        }

        if (side % 2 != 0)
        {
            float temp = size.x;
            size.x = size.z;
            size.z = temp;
        }

        box(position, size, texture, tint, tileSize);
    };

    // ==========================================
    // 6. WINDOWS AND SHUTTERS
    // ==========================================

    auto window = [&](int side, float x, float y)
    {
        // Outer stone frame
        panel(
            side, x, y, 0.04f,
            {1.10f, 1.45f, 0.12f},
            plaster, vec3(0.85f), 1.0f
        );

        // Dark opaque window pane
        panel(
            side, x, y, 0.11f,
            {0.86f, 1.20f, 0.04f},
            0, glass, 1.0f
        );

        // Wooden vertical divider
        panel(
            side, x, y, 0.15f,
            {0.055f, 1.20f, 0.06f},
            wood, darkWood, 1.0f
        );

        // Wooden horizontal divider
        panel(
            side, x, y, 0.15f,
            {0.86f, 0.055f, 0.06f},
            wood, darkWood, 1.0f
        );

        // Left shutter
        panel(
            side, x - 0.79f, y, 0.08f,
            {0.42f, 1.25f, 0.10f},
            wood, shutterColor, 1.0f
        );

        // Right shutter
        panel(
            side, x + 0.79f, y, 0.08f,
            {0.42f, 1.25f, 0.10f},
            wood, shutterColor, 1.0f
        );

        // Horizontal wooden shutter slats
        for (int i = 0; i < 6; i++)
        {
            float slatY = y - 0.5f + i * 0.2f;

            panel(
                side, x - 0.79f, slatY, 0.15f,
                {0.40f, 0.035f, 0.04f},
                wood, shutterColor * 0.72f, 1.0f
            );

            panel(
                side, x + 0.79f, slatY, 0.15f,
                {0.40f, 0.035f, 0.04f},
                wood, shutterColor * 0.72f, 1.0f
            );
        }

        // Stone window sill
        panel(
            side, x, y - 0.75f, 0.15f,
            {1.2f, 0.14f, 0.32f},
            plaster, white, 1.0f
        );
    };

    // Front ground-floor windows
    window(0, -2.15f, 1.55f);
    window(0,  2.15f, 1.55f);

    // Front upper-floor windows
    window(0, -2.15f, 3.95f);
    window(0,  0.00f, 3.95f);
    window(0,  2.15f, 3.95f);

    // Rear windows
    window(2, -2.15f, 1.55f);
    window(2,  2.15f, 1.55f);

    window(2, -2.15f, 3.95f);
    window(2,  0.00f, 3.95f);
    window(2,  2.15f, 3.95f);

    // Side windows
    for (int side : {1, 3})
    {
        window(side, -1.45f, 1.55f);
        window(side,  1.45f, 1.55f);

        window(side, -1.45f, 3.95f);
        window(side,  1.45f, 3.95f);
    }

    // ==========================================
    // 7. WOODEN FRONT DOOR
    // ==========================================

    // Stone door frame
    panel(
        0, 0, 1.18f, 0.05f,
        {1.5f, 2.36f, 0.15f},
        plaster, white, 1.0f
    );

    // Wooden door
    panel(
        0, 0, 1.10f, 0.14f,
        {1.22f, 2.20f, 0.10f},
        wood, darkWood, 1.0f
    );

    // Wooden door braces
    for (float y : {0.45f, 1.75f})
    {
        panel(
            0, 0, y, 0.21f,
            {1.12f, 0.14f, 0.07f},
            wood, vec3(0.45f), 1.0f
        );
    }

    // Brass-colored door handle
    panel(
        0, 0.44f, 1.1f, 0.24f,
        {0.10f, 0.08f, 0.10f},
        0, vec3(0.65f, 0.47f, 0.22f), 1.0f
    );

    // Entrance step
    box(
        {0, 0.07f, 3.03f},
        {1.75f, 0.14f, 0.65f},
        stone, white, 1.0f
    );

    // ==========================================
    // 8. UPLOAD GEOMETRY TO GPU
    // ==========================================
    // Group surfaces that share the same material.
    // This reduces the number of OpenGL draw calls.

    std::vector<Part> batches;
    std::vector<std::vector<float>> batchVertices;

    for (const Part& part : parts)
    {
        int index = -1;

        for (int i = 0; i < static_cast<int>(batches.size()); i++)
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
            index = static_cast<int>(batches.size());

            batches.push_back({
                part.texture,
                part.tint,
                0,
                0
            });

            batchVertices.emplace_back();
        }

        auto begin = vertices.begin() + part.first * 5;
        auto end = begin + part.count * 5;

        batchVertices[index].insert(
            batchVertices[index].end(),
            begin,
            end
        );
    }

    std::vector<float> optimizedVertices;

    for (int i = 0; i < static_cast<int>(batches.size()); i++)
    {
        batches[i].first =
            static_cast<int>(optimizedVertices.size() / 5);

        batches[i].count =
            static_cast<int>(batchVertices[i].size() / 5);

        optimizedVertices.insert(
            optimizedVertices.end(),
            batchVertices[i].begin(),
            batchVertices[i].end()
        );
    }

    vertices.swap(optimizedVertices);
    parts.swap(batches);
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

void House::draw(
    unsigned int shaderID,
    const std::vector<MaterialMaps>& materials
) const
{
    if (importedWorldHas("houses")) return;
    int tintLocation = glGetUniformLocation(
        shaderID, "tint"
    );

    glBindVertexArray(VAO);

    for (const Part& part : parts)
    {
        // Set material tint
        glUniform3fv(
            tintLocation,
            1,
            glm::value_ptr(part.tint)
        );

        // Bind diffuse, normal and roughness maps
        bindMaterialMaps(
            shaderID,
            part.texture,
            materials
        );

        // Render material batch
        glDrawArrays(
            GL_TRIANGLES,
            part.first,
            part.count
        );
    }

    glBindVertexArray(0);
}

void House::destroy()
{
    glDeleteVertexArrays(1, &VAO);
    glDeleteBuffers(1, &VBO);

    VAO = 0;
    VBO = 0;
}
void House::drawDepth() const
{
    if (importedWorldHas("houses")) return;
    if (parts.empty())
        return;

    int vertexCount =
        parts.back().first +
        parts.back().count;

    glBindVertexArray(VAO);

    glDrawArrays(
        GL_TRIANGLES,
        0,
        vertexCount
    );

    glBindVertexArray(0);
}