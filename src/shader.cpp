#include "shader.h"

#include <fstream>
#include <sstream>
#include <stdexcept>
#include <iostream>

std::string Shader::readFile(const char* path)
{
    std::ifstream file(path);

    if (!file.is_open())
    {
        throw std::runtime_error(
            std::string("Cannot open shader: ") + path
        );
    }

    std::stringstream buffer;
    buffer << file.rdbuf();

    return buffer.str();
}

unsigned int Shader::compile(
    unsigned int type,
    const char* source)
{
    unsigned int shader = glCreateShader(type);

    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);

    int success;

    glGetShaderiv(
        shader, GL_COMPILE_STATUS, &success
    );

    if (!success)
    {
        char log[2048];

        glGetShaderInfoLog(
            shader, sizeof(log), nullptr, log
        );

        glDeleteShader(shader);

        throw std::runtime_error(log);
    }

    return shader;
}

Shader::Shader(
    const char* vertexPath,
    const char* fragmentPath)
{
    std::string vertexCode = readFile(vertexPath);
    std::string fragmentCode = readFile(fragmentPath);

    unsigned int vertex = compile(
        GL_VERTEX_SHADER,
        vertexCode.c_str()
    );

    unsigned int fragment = compile(
        GL_FRAGMENT_SHADER,
        fragmentCode.c_str()
    );

    ID = glCreateProgram();

    glAttachShader(ID, vertex);
    glAttachShader(ID, fragment);
    glLinkProgram(ID);

    glDeleteShader(vertex);
    glDeleteShader(fragment);

    int success;

    glGetProgramiv(
        ID, GL_LINK_STATUS, &success
    );

    if (!success)
    {
        char log[2048];

        glGetProgramInfoLog(
            ID, sizeof(log), nullptr, log
        );

        glDeleteProgram(ID);

        throw std::runtime_error(log);
    }

    std::cout << "Shader program compiled successfully\n";
}

void Shader::use() const
{
    glUseProgram(ID);
}

void Shader::destroy()
{
    glDeleteProgram(ID);
    ID = 0;
}