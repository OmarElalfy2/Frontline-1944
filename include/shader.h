#pragma once

#include <glad/gl.h>
#include <string>

class Shader
{
public:
    unsigned int ID;

    Shader(const char* vertexPath,
           const char* fragmentPath);

    void use() const;
    void destroy();

private:
    std::string readFile(const char* path);

    unsigned int compile(
        unsigned int type,
        const char* source
    );
};