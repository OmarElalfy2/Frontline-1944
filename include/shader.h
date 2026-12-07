#ifndef FRONTLINE_SHADER_H
#define FRONTLINE_SHADER_H

#include <glad/glad.h>
#include <filesystem>

// Reads a vertex shader and fragment shader from disk, compiles both,
// links them into an OpenGL shader program, and returns the program ID.
// Returns 0 if loading, compilation, or linking fails.
GLuint createShaderProgram(const std::filesystem::path& vertexPath, const std::filesystem::path& fragmentPath);

#endif // FRONTLINE_SHADER_H
