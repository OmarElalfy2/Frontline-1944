#include <glad/gl.h>

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include "shader.h"
#include "texture.h"
#include "ground.h"
#include "camera.h"
#include "house.h"

#include <iostream>
#include <stdexcept>
#include <algorithm>
#include <string>
#include <vector>

const int WIDTH = 1280;
const int HEIGHT = 720;

const unsigned int SHADOW_WIDTH = 2048;
const unsigned int SHADOW_HEIGHT = 2048;

struct HousePlacement
{
    glm::vec3 position;
    float rotation;
    bool plaster;
};

void framebufferSizeCallback(
    GLFWwindow*, int width, int height)
{
    glViewport(0, 0, width, height);
}

// =============================================
// MATERIAL LOADING
// =============================================

MaterialMaps loadMaterial(const std::string& name)
{
    std::string base =
        "assets/textures/" + name;

    MaterialMaps material;

    material.diffuse = loadTexture(
        (base + ".jpg").c_str()
    );

    material.normal = loadTexture(
        (base + "_normal.jpg").c_str()
    );

    material.roughness = loadTexture(
        (base + "_roughness.jpg").c_str()
    );

    return material;
}

// =============================================
// SHADER HELPERS
// =============================================

void setMatrix(
    unsigned int shaderID,
    const char* name,
    const glm::mat4& matrix)
{
    glUniformMatrix4fv(
        glGetUniformLocation(shaderID, name),
        1,
        GL_FALSE,
        glm::value_ptr(matrix)
    );
}

void setVector(
    unsigned int shaderID,
    const char* name,
    const glm::vec3& vector)
{
    glUniform3fv(
        glGetUniformLocation(shaderID, name),
        1,
        glm::value_ptr(vector)
    );
}

void setFloat(
    unsigned int shaderID,
    const char* name,
    float value)
{
    glUniform1f(
        glGetUniformLocation(shaderID, name),
        value
    );
}

void setInt(
    unsigned int shaderID,
    const char* name,
    int value)
{
    glUniform1i(
        glGetUniformLocation(shaderID, name),
        value
    );
}

// Calculate building transformation
glm::mat4 getHouseModel(
    const HousePlacement& placement)
{
    glm::mat4 model = glm::translate(
        glm::mat4(1.0f),
        placement.position
    );

    model = glm::rotate(
        model,
        glm::radians(placement.rotation),
        glm::vec3(0.0f, 1.0f, 0.0f)
    );

    return model;
}

int main()
{
    // =========================================
    // GLFW INITIALIZATION
    // =========================================

    if (!glfwInit())
    {
        std::cerr << "Failed to initialize GLFW\n";
        return -1;
    }

    glfwWindowHint(
        GLFW_CONTEXT_VERSION_MAJOR, 3
    );

    glfwWindowHint(
        GLFW_CONTEXT_VERSION_MINOR, 3
    );

    glfwWindowHint(
        GLFW_OPENGL_PROFILE,
        GLFW_OPENGL_CORE_PROFILE
    );

    glfwWindowHint(GLFW_SAMPLES, 4);

    GLFWwindow* window = glfwCreateWindow(
        WIDTH,
        HEIGHT,
        "Frontline 1944",
        nullptr,
        nullptr
    );

    if (!window)
    {
        std::cerr << "Failed to create window\n";
        glfwTerminate();
        return -1;
    }

    glfwMakeContextCurrent(window);

    // =========================================
    // GLAD INITIALIZATION
    // =========================================

    if (!gladLoadGL(
        (GLADloadfunc)glfwGetProcAddress))
    {
        std::cerr << "Failed to initialize GLAD\n";

        glfwDestroyWindow(window);
        glfwTerminate();

        return -1;
    }

    std::cout << "OpenGL: "
              << glGetString(GL_VERSION)
              << '\n';

    std::cout << "GPU: "
              << glGetString(GL_RENDERER)
              << '\n';

    int width, height;

    glfwGetFramebufferSize(
        window, &width, &height
    );

    glViewport(0, 0, width, height);

    glfwSetFramebufferSizeCallback(
        window, framebufferSizeCallback
    );

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_MULTISAMPLE);

    glfwSwapInterval(1);

    try
    {
        // =====================================
        // SHADERS
        // =====================================

        Shader shader(
            "shaders/basic.vert",
            "shaders/basic.frag"
        );

        Shader skyShader(
            "shaders/sky.vert",
            "shaders/sky.frag"
        );

        Shader shadowShader(
            "shaders/shadow.vert",
            "shaders/shadow.frag"
        );

        // =====================================
        // LOAD MATERIALS
        // =====================================

        MaterialMaps groundMaterial =
            loadMaterial("ground");

        MaterialMaps wallMaterial =
            loadMaterial("wall");

        MaterialMaps roofMaterial =
            loadMaterial("roof");

        MaterialMaps plasterMaterial =
            loadMaterial("plaster");

        MaterialMaps woodMaterial =
            loadMaterial("wood");

        const std::vector<MaterialMaps> materials = {
            groundMaterial,
            wallMaterial,
            roofMaterial,
            plasterMaterial,
            woodMaterial
        };

        // =====================================
        // HDR SKY
        // =====================================

        unsigned int skyTexture =
            loadHDRTexture(
                "assets/skybox/sky.hdr"
            );

        unsigned int skyVAO;

        glGenVertexArrays(1, &skyVAO);

        skyShader.use();

        setInt(
            skyShader.ID,
            "skyTexture", 0
        );

        setFloat(
            skyShader.ID,
            "exposure", 1.0f
        );

        // =====================================
        // CREATE ENVIRONMENT
        // =====================================

        Ground ground;

        House stoneHouse(
            wallMaterial.diffuse,
            roofMaterial.diffuse,
            woodMaterial.diffuse,
            plasterMaterial.diffuse
        );

        House plasterHouse(
            plasterMaterial.diffuse,
            roofMaterial.diffuse,
            woodMaterial.diffuse,
            wallMaterial.diffuse
        );

        const HousePlacement village[] = {

            // Left side
            {{-12.0f, 0.0f, -10.0f}, 90.0f, false},
            {{-12.0f, 0.0f,   0.0f}, 90.0f, true},
            {{-12.0f, 0.0f,  10.0f}, 90.0f, false},

            // Right side
            {{12.0f, 0.0f, -10.0f}, -90.0f, true},
            {{12.0f, 0.0f,   0.0f}, -90.0f, false},
            {{12.0f, 0.0f,  10.0f}, -90.0f, true},

            // Far end
            {{0.0f, 0.0f, -15.0f}, 0.0f, false}
        };

        // =====================================
        // SHADOW MAP FRAMEBUFFER
        // =====================================

        unsigned int shadowFBO;
        unsigned int depthMap;

        glGenFramebuffers(
            1, &shadowFBO
        );

        glGenTextures(
            1, &depthMap
        );

        glBindTexture(
            GL_TEXTURE_2D,
            depthMap
        );

        // Allocate depth texture
        glTexImage2D(
            GL_TEXTURE_2D,
            0,
            GL_DEPTH_COMPONENT24,
            SHADOW_WIDTH,
            SHADOW_HEIGHT,
            0,
            GL_DEPTH_COMPONENT,
            GL_FLOAT,
            nullptr
        );

        glTexParameteri(
            GL_TEXTURE_2D,
            GL_TEXTURE_MIN_FILTER,
            GL_NEAREST
        );

        glTexParameteri(
            GL_TEXTURE_2D,
            GL_TEXTURE_MAG_FILTER,
            GL_NEAREST
        );

        glTexParameteri(
            GL_TEXTURE_2D,
            GL_TEXTURE_WRAP_S,
            GL_CLAMP_TO_BORDER
        );

        glTexParameteri(
            GL_TEXTURE_2D,
            GL_TEXTURE_WRAP_T,
            GL_CLAMP_TO_BORDER
        );

        glTexParameteri(
            GL_TEXTURE_2D,
            GL_TEXTURE_COMPARE_MODE,
            GL_NONE
        );

        // Outside the map, assume no occluder
        float borderColor[] = {
            1.0f, 1.0f, 1.0f, 1.0f
        };

        glTexParameterfv(
            GL_TEXTURE_2D,
            GL_TEXTURE_BORDER_COLOR,
            borderColor
        );

        // Attach depth texture to framebuffer
        glBindFramebuffer(
            GL_FRAMEBUFFER,
            shadowFBO
        );

        glFramebufferTexture2D(
            GL_FRAMEBUFFER,
            GL_DEPTH_ATTACHMENT,
            GL_TEXTURE_2D,
            depthMap,
            0
        );

        // No color attachment needed
        glDrawBuffer(GL_NONE);
        glReadBuffer(GL_NONE);

        if (glCheckFramebufferStatus(
                GL_FRAMEBUFFER)
            != GL_FRAMEBUFFER_COMPLETE)
        {
            throw std::runtime_error(
                "Shadow framebuffer is incomplete"
            );
        }

        glBindFramebuffer(
            GL_FRAMEBUFFER, 0
        );

        glBindTexture(
            GL_TEXTURE_2D, 0
        );

        std::cout
            << "Shadow framebuffer initialized: "
            << SHADOW_WIDTH << "x"
            << SHADOW_HEIGHT << '\n';

        // =====================================
        // SUNLIGHT CONFIGURATION
        // =====================================

        glm::vec3 sunDirection = glm::normalize(
            glm::vec3(-0.6f, 0.9f, 0.4f)
        );

        glm::vec3 sunColor(
            1.0f, 0.94f, 0.82f
        );

        float sunStrength = 0.9f;
        float ambientStrength = 0.45f;
        float normalStrength = 1.0f;

        // =====================================
        // LIGHT-SPACE MATRIX
        // =====================================

        glm::vec3 lightTarget(
            0.0f, 0.0f, 0.0f
        );

        glm::vec3 lightPosition =
            lightTarget +
            sunDirection * 50.0f;

        glm::mat4 lightProjection =
            glm::ortho(
                -32.0f, 32.0f,
                -32.0f, 32.0f,
                1.0f, 110.0f
            );

        glm::mat4 lightView =
            glm::lookAt(
                lightPosition,
                lightTarget,
                glm::vec3(0.0f, 1.0f, 0.0f)
            );

        glm::mat4 lightSpaceMatrix =
            lightProjection * lightView;

        // =====================================
        // MATERIAL SHADER CONFIGURATION
        // =====================================

        shader.use();

        setInt(
            shader.ID, "diffuseTexture", 0
        );

        setInt(
            shader.ID, "normalTexture", 1
        );

        setInt(
            shader.ID, "roughnessTexture", 2
        );

        setInt(
            shader.ID, "shadowMap", 3
        );

        setVector(
            shader.ID,
            "sunDirection",
            sunDirection
        );

        setVector(
            shader.ID,
            "sunColor",
            sunColor
        );

        setFloat(
            shader.ID,
            "sunStrength",
            sunStrength
        );

        setFloat(
            shader.ID,
            "ambientStrength",
            ambientStrength
        );

        setMatrix(
            shader.ID,
            "lightSpaceMatrix",
            lightSpaceMatrix
        );

        // =====================================
        // FIRST-PERSON CAMERA
        // =====================================

        Camera camera;

        camera.position = glm::vec3(
            0.0f, 1.7f, 16.0f
        );

        glfwSetInputMode(
            window,
            GLFW_CURSOR,
            GLFW_CURSOR_DISABLED
        );

        // =====================================
        // FRAME TIMING AND SETTINGS
        // =====================================

        double lastFrame = glfwGetTime();
        double lastFPSUpdate = glfwGetTime();

        int frameCount = 0;

        bool normalMapping = true;
        bool shadowsEnabled = true;

        bool previousN = false;
        bool previousH = false;

        std::cout << "Village initialized\n";
        std::cout << "HDR sky initialized\n";
        std::cout << "Directional sunlight enabled\n";
        std::cout << "Normal mapping enabled\n";
        std::cout << "Shadow mapping enabled\n";

        std::cout << "WASD: Move\n";
        std::cout << "Mouse: Look around\n";
        std::cout << "N: Toggle normal mapping\n";
        std::cout << "H: Toggle shadows\n";
        std::cout << "ESC: Exit\n";

        // =====================================
        // GENERATE STATIC SHADOW MAP
        // =====================================

        // Buildings and sunlight are currently
        // stationary, so calculate the shadow
        // map only once.

        glViewport(
            0, 0,
            SHADOW_WIDTH,
            SHADOW_HEIGHT
        );

        glBindFramebuffer(
            GL_FRAMEBUFFER,
            shadowFBO
        );

        glClear(GL_DEPTH_BUFFER_BIT);

        glEnable(GL_POLYGON_OFFSET_FILL);

        glPolygonOffset(
            1.5f, 2.0f
        );

        shadowShader.use();

        setMatrix(
            shadowShader.ID,
            "lightSpaceMatrix",
            lightSpaceMatrix
        );

        // Render all buildings into depth map
        for (const HousePlacement& placement
             : village)
        {
            glm::mat4 model =
                getHouseModel(placement);

            setMatrix(
                shadowShader.ID,
                "model",
                model
            );

            if (placement.plaster)
            {
                plasterHouse.drawDepth();
            }
            else
            {
                stoneHouse.drawDepth();
            }
        }

        glDisable(GL_POLYGON_OFFSET_FILL);

        glBindFramebuffer(
            GL_FRAMEBUFFER, 0
        );

        std::cout
            << "Village shadow map generated\n";

        // =====================================
        // MAIN GAME LOOP
        // =====================================

        while (!glfwWindowShouldClose(window))
        {
            glfwPollEvents();

            if (glfwGetKey(window, GLFW_KEY_ESCAPE)
                == GLFW_PRESS)
            {
                glfwSetWindowShouldClose(
                    window, true
                );
            }

            // =================================
            // FRAME TIMING
            // =================================

            double currentFrame = glfwGetTime();

            float deltaTime = std::min(
                static_cast<float>(
                    currentFrame - lastFrame
                ),
                0.05f
            );

            lastFrame = currentFrame;

            frameCount++;

            double elapsed =
                currentFrame - lastFPSUpdate;

            if (elapsed >= 1.0)
            {
                int fps = static_cast<int>(
                    frameCount / elapsed
                );

                std::string title =
                    "Frontline 1944 | FPS: "
                    + std::to_string(fps);

                title += normalMapping
                    ? " | Normal: ON"
                    : " | Normal: OFF";

                title += shadowsEnabled
                    ? " | Shadows: ON"
                    : " | Shadows: OFF";

                glfwSetWindowTitle(
                    window, title.c_str()
                );

                frameCount = 0;
                lastFPSUpdate = currentFrame;
            }

            glfwGetFramebufferSize(
                window, &width, &height
            );

            if (width == 0 || height == 0)
            {
                glfwWaitEvents();
                continue;
            }

            // =================================
            // PLAYER INPUT
            // =================================

            camera.update(
                window, deltaTime
            );

            bool currentN =
                glfwGetKey(window, GLFW_KEY_N)
                == GLFW_PRESS;

            if (currentN && !previousN)
            {
                normalMapping = !normalMapping;

                std::cout << "Normal mapping: "
                    << (normalMapping ? "ON" : "OFF")
                    << '\n';
            }

            previousN = currentN;

            bool currentH =
                glfwGetKey(window, GLFW_KEY_H)
                == GLFW_PRESS;

            if (currentH && !previousH)
            {
                shadowsEnabled = !shadowsEnabled;

                std::cout << "Shadows: "
                    << (shadowsEnabled ? "ON" : "OFF")
                    << '\n';
            }

            previousH = currentH;

            // =================================
            // NORMAL SCREEN RENDERING
            // =================================

            glViewport(
                0, 0, width, height
            );

            glClearColor(
                0.48f, 0.65f, 0.82f, 1.0f
            );

            glClear(
                GL_COLOR_BUFFER_BIT |
                GL_DEPTH_BUFFER_BIT
            );

            glm::mat4 view =
                camera.getViewMatrix();

            glm::mat4 projection =
                glm::perspective(
                    glm::radians(70.0f),
                    static_cast<float>(width)
                        / height,
                    0.1f,
                    150.0f
                );

            // =================================
            // RENDER HDR SKY
            // =================================

            glDisable(GL_DEPTH_TEST);
            glDepthMask(GL_FALSE);

            skyShader.use();

            glm::mat4 inverseProjection =
                glm::inverse(projection);

            glm::mat3 inverseViewRotation =
                glm::transpose(glm::mat3(view));

            setMatrix(
                skyShader.ID,
                "inverseProjection",
                inverseProjection
            );

            glUniformMatrix3fv(
                glGetUniformLocation(
                    skyShader.ID,
                    "inverseViewRotation"
                ),
                1,
                GL_FALSE,
                glm::value_ptr(
                    inverseViewRotation
                )
            );

            glActiveTexture(GL_TEXTURE0);

            glBindTexture(
                GL_TEXTURE_2D,
                skyTexture
            );

            glBindVertexArray(skyVAO);

            glDrawArrays(
                GL_TRIANGLES, 0, 3
            );

            glBindVertexArray(0);

            glDepthMask(GL_TRUE);
            glEnable(GL_DEPTH_TEST);

            // =================================
            // ACTIVATE ENVIRONMENT SHADER
            // =================================

            shader.use();

            setMatrix(
                shader.ID,
                "view",
                view
            );

            setMatrix(
                shader.ID,
                "projection",
                projection
            );

            setVector(
                shader.ID,
                "cameraPosition",
                camera.position
            );

            setFloat(
                shader.ID,
                "normalStrength",
                normalMapping
                    ? normalStrength
                    : 0.0f
            );

            setInt(
                shader.ID,
                "shadowsEnabled",
                shadowsEnabled ? 1 : 0
            );

            // Shadow texture uses texture unit 3
            glActiveTexture(GL_TEXTURE3);

            glBindTexture(
                GL_TEXTURE_2D,
                depthMap
            );

            glActiveTexture(GL_TEXTURE0);

            // =================================
            // RENDER COBBLESTONE GROUND
            // =================================

            glm::mat4 model(1.0f);

            setMatrix(
                shader.ID,
                "model",
                model
            );

            setVector(
                shader.ID,
                "tint",
                glm::vec3(1.0f)
            );

            bindMaterialMaps(
                shader.ID,
                groundMaterial.diffuse,
                materials
            );

            ground.draw();

            // =================================
            // RENDER VILLAGE BUILDINGS
            // =================================

            for (const HousePlacement& placement
                 : village)
            {
                model = getHouseModel(
                    placement
                );

                setMatrix(
                    shader.ID,
                    "model",
                    model
                );

                if (placement.plaster)
                {
                    plasterHouse.draw(
                        shader.ID,
                        materials
                    );
                }
                else
                {
                    stoneHouse.draw(
                        shader.ID,
                        materials
                    );
                }
            }

            glfwSwapBuffers(window);
        }

        // =====================================
        // RESOURCE CLEANUP
        // =====================================

        stoneHouse.destroy();
        plasterHouse.destroy();
        ground.destroy();

        glDeleteVertexArrays(
            1, &skyVAO
        );

        glDeleteFramebuffers(
            1, &shadowFBO
        );

        glDeleteTextures(
            1, &depthMap
        );

        for (const MaterialMaps& material
             : materials)
        {
            unsigned int textures[] = {
                material.diffuse,
                material.normal,
                material.roughness
            };

            glDeleteTextures(
                3, textures
            );
        }

        glDeleteTextures(
            1, &skyTexture
        );

        shader.destroy();
        skyShader.destroy();
        shadowShader.destroy();
    }
    catch (const std::exception& error)
    {
        std::cerr << "Error: "
                  << error.what()
                  << '\n';

        glfwDestroyWindow(window);
        glfwTerminate();

        return -1;
    }

    glfwDestroyWindow(window);
    glfwTerminate();

    return 0;
}