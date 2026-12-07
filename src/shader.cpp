#include "shader.h"

#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

namespace {

// Reads an entire text file into a std::string.
bool readFileToString(const std::filesystem::path& filePath, std::string& outSource)
{
    std::ifstream file(filePath);
    if (!file.is_open())
    {
        std::cerr << "Failed to open shader file: " << filePath << '\n';
        return false;
    }

    std::stringstream buffer;
    buffer << file.rdbuf();
    outSource = buffer.str();
    return true;
}

// Compiles a single GLSL shader stage (GL_VERTEX_SHADER or GL_FRAGMENT_SHADER).
// Returns 0 if compilation fails.
GLuint compileShader(GLenum shaderType, const std::string& source, const std::filesystem::path& label)
{
    GLuint shader = glCreateShader(shaderType);
    const char* sourcePtr = source.c_str();
    glShaderSource(shader, 1, &sourcePtr, nullptr);
    glCompileShader(shader);

    GLint success = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
    if (!success)
    {
        char infoLog[512];
        glGetShaderInfoLog(shader, sizeof(infoLog), nullptr, infoLog);
        std::cerr << "Shader compilation error (" << label << "):\n" << infoLog << '\n';
        glDeleteShader(shader);
        return 0;
    }

    return shader;
}

} // namespace

GLuint createShaderProgram(const std::filesystem::path& vertexPath, const std::filesystem::path& fragmentPath)
{
    std::string vertexSource;
    std::string fragmentSource;

    if (!readFileToString(vertexPath, vertexSource) ||
        !readFileToString(fragmentPath, fragmentSource))
    {
        return 0;
    }

    GLuint vertexShader = compileShader(GL_VERTEX_SHADER, vertexSource, vertexPath);
    if (vertexShader == 0)
    {
        return 0;
    }

    GLuint fragmentShader = compileShader(GL_FRAGMENT_SHADER, fragmentSource, fragmentPath);
    if (fragmentShader == 0)
    {
        glDeleteShader(vertexShader);
        return 0;
    }

    // Link the compiled vertex and fragment stages into a single GPU program.
    GLuint program = glCreateProgram();
    glAttachShader(program, vertexShader);
    glAttachShader(program, fragmentShader);
    glLinkProgram(program);

    GLint success = 0;
    glGetProgramiv(program, GL_LINK_STATUS, &success);
    if (!success)
    {
        char infoLog[512];
        glGetProgramInfoLog(program, sizeof(infoLog), nullptr, infoLog);
        std::cerr << "Shader linking error:\n" << infoLog << '\n';
        glDeleteProgram(program);
        program = 0;
    }

    // Individual shader objects are no longer needed once linked into the program.
    glDeleteShader(vertexShader);
    glDeleteShader(fragmentShader);

    return program;
}
