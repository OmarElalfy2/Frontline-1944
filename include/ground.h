#pragma once

#include <glad/gl.h>

class Ground
{
public:
    unsigned int VAO;
    unsigned int VBO;

    Ground();

    void draw() const;
    void destroy();
};