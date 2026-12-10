#include "texture.h"

#include <glad/gl.h>

#define STB_IMAGE_IMPLEMENTATION

#if __has_include(<stb/stb_image.h>)
    #include <stb/stb_image.h>
#else
    #include <stb_image.h>
#endif

#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string>


// Detect anisotropic texture filtering support.
static float getTextureAnisotropy()
{
    static const float level = []() -> float
    {
        GLint major = 0;
        GLint minor = 0;

        glGetIntegerv(GL_MAJOR_VERSION, &major);
        glGetIntegerv(GL_MINOR_VERSION, &minor);

        bool supported =
            major > 4 || (major == 4 && minor >= 6);

        GLint count = 0;
        glGetIntegerv(GL_NUM_EXTENSIONS, &count);

        for (int i = 0; i < count && !supported; i++)
        {
            const char* name =
                reinterpret_cast<const char*>(
                    glGetStringi(GL_EXTENSIONS, i)
                );

            if (!name)
                continue;

            std::string extension(name);

            if (extension == "GL_EXT_texture_filter_anisotropic" ||
                extension == "GL_ARB_texture_filter_anisotropic")
            {
                supported = true;
            }
        }

        if (!supported)
            return 1.0f;

        constexpr GLenum MAX_ANISOTROPY = 0x84FF;

        float maximum = 1.0f;

        glGetFloatv(MAX_ANISOTROPY, &maximum);

        float selected =
            maximum < 16.0f ? maximum : 16.0f;

        std::cout << "Anisotropic filtering: "
                  << selected << "x" << std::endl;

        return selected;
    }();

    return level;
}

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

    // Improve texture sharpness at viewing angles.
    float anisotropy = getTextureAnisotropy();

    if (anisotropy > 1.0f)
    {
        constexpr GLenum TEXTURE_ANISOTROPY = 0x84FE;

        glTexParameterf(
            GL_TEXTURE_2D,
            TEXTURE_ANISOTROPY,
            anisotropy
        );
    }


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
unsigned int loadHDRTexture(const char* path, float* sunDirection)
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

    // Find the sun first (before clamping): the brightest pixel above the horizon.
    if (sunDirection)
    {
        float brightest = 0.0f;
        int bestX = 0, bestY = 0;
        for (int y = height / 2; y < height; ++y)
        {
            for (int x = 0; x < width; ++x)
            {
                const float* p = data + (static_cast<size_t>(y) * width + x) * 3;
                float luminance = 0.2126f * p[0] + 0.7152f * p[1] + 0.0722f * p[2];
                if (luminance > brightest) { brightest = luminance; bestX = x; bestY = y; }
            }
        }
        // Inverse of the panorama mapping used in the shaders.
        const float PI = 3.14159265359f;
        float u = (bestX + 0.5f) / width, v = (bestY + 0.5f) / height;
        float phi = (u - 0.5f) * 2.0f * PI;
        float theta = (v - 0.5f) * PI;
        sunDirection[0] = std::cos(theta) * std::cos(phi);
        sunDirection[1] = std::sin(theta);
        sunDirection[2] = std::cos(theta) * std::sin(phi);
        std::cout << "HDR sun: luminance " << brightest << " elevation "
                  << theta * 180.0f / PI << " deg\n";
    }

    // The sun disc in a real HDR photo can be brighter than a 16-bit float
    // can store (max 65504), which would become "infinity" and poison the
    // blurred mipmaps. The sun's energy is already provided by the direct
    // light, so clamp each pixel's brightness (keeping its colour).
    const float MAX_SKY_LUMINANCE = 40.0f;
    for (size_t i = 0; i < static_cast<size_t>(width) * height; ++i)
    {
        float* p = data + i * 3;
        float luminance = 0.2126f * p[0] + 0.7152f * p[1] + 0.0722f * p[2];
        if (luminance > MAX_SKY_LUMINANCE)
            for (int c = 0; c < 3; ++c) p[c] *= MAX_SKY_LUMINANCE / luminance;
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

    // Mipmaps: each level is a blurrier sky. Shaders read high levels as
    // cheap pre-filtered diffuse and rough-specular environment lighting.
    glGenerateMipmap(GL_TEXTURE_2D);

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
    bool packedARM = false;

    // Find maps belonging to the diffuse texture
    for (const MaterialMaps& material : materials)
    {
        if (material.diffuse == diffuseTexture)
        {
            normal = material.normal;
            roughness = material.roughness;
            packedARM = material.packedARM;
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

    glUniform1i(
        glGetUniformLocation(shaderID, "packedARM"),
        packedARM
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