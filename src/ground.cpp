#include "ground.h"

Ground::Ground()
{
    // Each vertex contains:
    // Position: X, Y, Z
    // Texture coordinates: U, V

    float vertices[] = {
        -20.0f, 0.0f, -20.0f,  0.0f, 20.0f,
        -20.0f, 0.0f,  20.0f,  0.0f,  0.0f,
         20.0f, 0.0f,  20.0f, 20.0f,  0.0f,

        -20.0f, 0.0f, -20.0f,  0.0f, 20.0f,
         20.0f, 0.0f,  20.0f, 20.0f,  0.0f,
         20.0f, 0.0f, -20.0f, 20.0f, 20.0f
    };

    glGenVertexArrays(1, &VAO);
    glGenBuffers(1, &VBO);

    glBindVertexArray(VAO);

    glBindBuffer(GL_ARRAY_BUFFER, VBO);

    glBufferData(
        GL_ARRAY_BUFFER,
        sizeof(vertices),
        vertices,
        GL_STATIC_DRAW
    );

    // Position attribute
    glVertexAttribPointer(
        0, 3, GL_FLOAT, GL_FALSE,
        5 * sizeof(float),
        nullptr
    );

    glEnableVertexAttribArray(0);

    // Texture coordinate attribute
    glVertexAttribPointer(
        1, 2, GL_FLOAT, GL_FALSE,
        5 * sizeof(float),
        (void*)(3 * sizeof(float))
    );

    glEnableVertexAttribArray(1);

    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

void Ground::draw() const
{
    glBindVertexArray(VAO);

    glDrawArrays(GL_TRIANGLES, 0, 6);

    glBindVertexArray(0);
}

void Ground::destroy()
{
    glDeleteVertexArrays(1, &VAO);
    glDeleteBuffers(1, &VBO);
}