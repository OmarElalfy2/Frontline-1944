#include "texture.h"

#include <glad/gl.h>

#define STB_IMAGE_IMPLEMENTATION

#if __has_include(<stb/stb_image.h>)
    #include <stb/stb_image.h>
#else
    #include <stb_image.h>
#endif

#include <iostream>
#include <stdexcept>
#include <string>

unsigned int loadTexture(const char* path)
{
    int width, height, channels;

    // Match OpenGL's texture coordinate orientation
    stbi_set_flip_vertically_on_load(true);

    // Read image from disk
    unsigned char* data = stbi_load(
        path,
        &width,
        &height,
        &channels,
        0
    );

    if (!data)
    {
        throw std::runtime_error(
            std::string("Failed to load texture: ") + path
        );
    }

    // Determine image format
    GLenum format;
    GLenum internalFormat;

    switch (channels)
    {
        case 1:
            format = GL_RED;
            internalFormat = GL_R8;
            break;

        case 2:
            format = GL_RG;
            internalFormat = GL_RG8;
            break;

        case 3:
            format = GL_RGB;
            internalFormat = GL_RGB8;
            break;

        case 4:
            format = GL_RGBA;
            internalFormat = GL_RGBA8;
            break;

        default:
            stbi_image_free(data);
            throw std::runtime_error(
                "Unsupported texture format"
            );
    }

    // Create an OpenGL texture
    unsigned int textureID;

    glGenTextures(1, &textureID);
    glBindTexture(GL_TEXTURE_2D, textureID);

    // Repeat the texture across large surfaces
    glTexParameteri(
        GL_TEXTURE_2D,
        GL_TEXTURE_WRAP_S,
        GL_REPEAT
    );

    glTexParameteri(
        GL_TEXTURE_2D,
        GL_TEXTURE_WRAP_T,
        GL_REPEAT
    );

    // Texture filtering
    glTexParameteri(
        GL_TEXTURE_2D,
        GL_TEXTURE_MIN_FILTER,
        GL_LINEAR_MIPMAP_LINEAR
    );

    glTexParameteri(
        GL_TEXTURE_2D,
        GL_TEXTURE_MAG_FILTER,
        GL_LINEAR
    );

    // Handle image row alignment
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);

    // Upload image to GPU memory
    glTexImage2D(
        GL_TEXTURE_2D,
        0,
        internalFormat,
        width,
        height,
        0,
        format,
        GL_UNSIGNED_BYTE,
        data
    );

    // Generate smaller versions of the texture
    glGenerateMipmap(GL_TEXTURE_2D);

    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);

    // Free CPU memory
    stbi_image_free(data);

    if (glGetError() != GL_NO_ERROR)
    {
        glDeleteTextures(1, &textureID);

        throw std::runtime_error(
            std::string("GPU texture upload failed: ") + path
        );
    }

    glBindTexture(GL_TEXTURE_2D, 0);

    std::cout << "Texture loaded: " << path
              << " | " << width << "x" << height
              << " | Channels: " << channels
              << '\n';

    return textureID;
}
unsigned int loadHDRTexture(const char* path)
{
    int width, height, channels;

    stbi_set_flip_vertically_on_load(true);

    // HDR images use floating-point pixel values
    float* data = stbi_loadf(
        path,
        &width,
        &height,
        &channels,
        3
    );

    if (!data)
    {
        throw std::runtime_error(
            std::string("Failed to load HDR: ") + path
        );
    }

    unsigned int textureID;

    glGenTextures(1, &textureID);
    glBindTexture(GL_TEXTURE_2D, textureID);

    glTexImage2D(
        GL_TEXTURE_2D,
        0,
        GL_RGB16F,
        width,
        height,
        0,
        GL_RGB,
        GL_FLOAT,
        data
    );

    glTexParameteri(
        GL_TEXTURE_2D,
        GL_TEXTURE_WRAP_S,
        GL_REPEAT
    );

    glTexParameteri(
        GL_TEXTURE_2D,
        GL_TEXTURE_WRAP_T,
        GL_CLAMP_TO_EDGE
    );

    glTexParameteri(
        GL_TEXTURE_2D,
        GL_TEXTURE_MIN_FILTER,
        GL_LINEAR
    );

    glTexParameteri(
        GL_TEXTURE_2D,
        GL_TEXTURE_MAG_FILTER,
        GL_LINEAR
    );

    stbi_image_free(data);

    if (glGetError() != GL_NO_ERROR)
    {
        glDeleteTextures(1, &textureID);

        throw std::runtime_error(
            "HDR texture upload failed"
        );
    }

    glBindTexture(GL_TEXTURE_2D, 0);

    std::cout << "HDR sky loaded: "
              << width << "x" << height
              << '\n';

    return textureID;
}
void bindMaterialMaps(
    unsigned int shaderID,
    unsigned int diffuseTexture,
    const std::vector<MaterialMaps>& materials)
{
    unsigned int normal = 0;
    unsigned int roughness = 0;

    // Find maps belonging to the diffuse texture
    for (const MaterialMaps& material : materials)
    {
        if (material.diffuse == diffuseTexture)
        {
            normal = material.normal;
            roughness = material.roughness;
            break;
        }
    }

    bool useTexture = diffuseTexture != 0;

    bool hasMaps =
        useTexture &&
        normal != 0 &&
        roughness != 0;

    glUniform1i(
        glGetUniformLocation(
            shaderID, "useTexture"
        ),
        useTexture
    );

    glUniform1i(
        glGetUniformLocation(
            shaderID, "hasMaterialMaps"
        ),
        hasMaps
    );

    // Diffuse texture: unit 0
    glActiveTexture(GL_TEXTURE0);

    glBindTexture(
        GL_TEXTURE_2D,
        diffuseTexture
    );

    // Normal texture: unit 1
    glActiveTexture(GL_TEXTURE1);

    glBindTexture(
        GL_TEXTURE_2D,
        normal
    );

    // Roughness texture: unit 2
    glActiveTexture(GL_TEXTURE2);

    glBindTexture(
        GL_TEXTURE_2D,
        roughness
    );

    // Restore default texture unit
    glActiveTexture(GL_TEXTURE0);
}