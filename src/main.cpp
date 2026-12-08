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

const int WIDTH = 1280;
const int HEIGHT = 720;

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

        // =====================================
        // ENVIRONMENT TEXTURES
        // =====================================

        unsigned int groundTexture = loadTexture(
            "assets/textures/ground.jpg"
        );

        unsigned int wallTexture = loadTexture(
            "assets/textures/wall.jpg"
        );

        unsigned int roofTexture = loadTexture(
            "assets/textures/roof.jpg"
        );

        unsigned int plasterTexture = loadTexture(
            "assets/textures/plaster.jpg"
        );

        unsigned int woodTexture = loadTexture(
            "assets/textures/wood.jpg"
        );

        // =====================================
        // HDR SKY
        // =====================================

        unsigned int skyTexture = loadHDRTexture(
            "assets/skybox/sky.hdr"
        );

        // Core Profile requires a VAO,
        // even when vertices come from the shader.
        unsigned int skyVAO;

        glGenVertexArrays(1, &skyVAO);

        skyShader.use();

        glUniform1i(
            glGetUniformLocation(
                skyShader.ID, "skyTexture"
            ),
            0
        );

        glUniform1f(
            glGetUniformLocation(
                skyShader.ID, "exposure"
            ),
            1.0f
        );

        int skyProjectionLocation =
            glGetUniformLocation(
                skyShader.ID, "inverseProjection"
            );

        int skyRotationLocation =
            glGetUniformLocation(
                skyShader.ID, "inverseViewRotation"
            );

        // =====================================
        // CREATE ENVIRONMENT
        // =====================================

        Ground ground;

        House stoneHouse(
            wallTexture,
            roofTexture,
            woodTexture,
            plasterTexture
        );

        House plasterHouse(
            plasterTexture,
            roofTexture,
            woodTexture,
            wallTexture
        );

        // =====================================
        // VILLAGE LAYOUT
        // =====================================

        const HousePlacement village[] = {
            {{-12.0f, 0.0f, -10.0f}, 90.0f, false},
            {{-12.0f, 0.0f,   0.0f}, 90.0f, true},
            {{-12.0f, 0.0f,  10.0f}, 90.0f, false},

            {{12.0f, 0.0f, -10.0f}, -90.0f, true},
            {{12.0f, 0.0f,   0.0f}, -90.0f, false},
            {{12.0f, 0.0f,  10.0f}, -90.0f, true},

            {{0.0f, 0.0f, -15.0f}, 0.0f, false}
        };

        // =====================================
        // ENVIRONMENT SHADER UNIFORMS
        // =====================================

        shader.use();

        int modelLocation =
            glGetUniformLocation(
                shader.ID, "model"
            );

        int viewLocation =
            glGetUniformLocation(
                shader.ID, "view"
            );

        int projectionLocation =
            glGetUniformLocation(
                shader.ID, "projection"
            );

        int tintLocation =
            glGetUniformLocation(
                shader.ID, "tint"
            );

        int useTextureLocation =
            glGetUniformLocation(
                shader.ID, "useTexture"
            );

        glUniform1i(
            glGetUniformLocation(
                shader.ID, "diffuseTexture"
            ),
            0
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

        double lastFrame = glfwGetTime();
        double lastFPSUpdate = glfwGetTime();

        int frameCount = 0;

        std::cout << "Village initialized\n";
        std::cout << "Buildings: 7\n";
        std::cout << "HDR sky initialized\n";
        std::cout << "WASD: Move\n";
        std::cout << "Mouse: Look around\n";
        std::cout << "ESC: Exit\n";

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

            // Frame timing
            double currentFrame = glfwGetTime();

            float deltaTime = std::min(
                static_cast<float>(
                    currentFrame - lastFrame
                ),
                0.05f
            );

            lastFrame = currentFrame;

            // FPS counter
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

            camera.update(window, deltaTime);

            glViewport(0, 0, width, height);

            glClearColor(
                0.48f, 0.65f, 0.82f, 1.0f
            );

            glClear(
                GL_COLOR_BUFFER_BIT |
                GL_DEPTH_BUFFER_BIT
            );

            // =================================
            // CAMERA MATRICES
            // =================================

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
            // RENDER SKY
            // =================================

            // Sky must not write to the depth buffer.
            glDisable(GL_DEPTH_TEST);
            glDepthMask(GL_FALSE);

            skyShader.use();

            glm::mat4 inverseProjection =
                glm::inverse(projection);

            // Remove camera position from the sky.
            glm::mat3 inverseViewRotation =
                glm::transpose(glm::mat3(view));

            glUniformMatrix4fv(
                skyProjectionLocation,
                1,
                GL_FALSE,
                glm::value_ptr(inverseProjection)
            );

            glUniformMatrix3fv(
                skyRotationLocation,
                1,
                GL_FALSE,
                glm::value_ptr(inverseViewRotation)
            );

            glActiveTexture(GL_TEXTURE0);

            glBindTexture(
                GL_TEXTURE_2D, skyTexture
            );

            glBindVertexArray(skyVAO);

            glDrawArrays(GL_TRIANGLES, 0, 3);

            glBindVertexArray(0);

            // Restore depth testing for 3D objects.
            glDepthMask(GL_TRUE);
            glEnable(GL_DEPTH_TEST);

            // =================================
            // ENVIRONMENT SHADER
            // =================================

            shader.use();

            glUniformMatrix4fv(
                viewLocation,
                1, GL_FALSE,
                glm::value_ptr(view)
            );

            glUniformMatrix4fv(
                projectionLocation,
                1, GL_FALSE,
                glm::value_ptr(projection)
            );

            // =================================
            // RENDER GROUND
            // =================================

            glm::mat4 model(1.0f);

            glUniformMatrix4fv(
                modelLocation,
                1, GL_FALSE,
                glm::value_ptr(model)
            );

            glUniform3f(
                tintLocation,
                1.0f, 1.0f, 1.0f
            );

            glUniform1i(
                useTextureLocation, 1
            );

            glActiveTexture(GL_TEXTURE0);

            glBindTexture(
                GL_TEXTURE_2D,
                groundTexture
            );

            ground.draw();

            // =================================
            // RENDER VILLAGE BUILDINGS
            // =================================

            for (const HousePlacement& placement
                 : village)
            {
                model = glm::translate(
                    glm::mat4(1.0f),
                    placement.position
                );

                model = glm::rotate(
                    model,
                    glm::radians(
                        placement.rotation
                    ),
                    glm::vec3(0.0f, 1.0f, 0.0f)
                );

                glUniformMatrix4fv(
                    modelLocation,
                    1, GL_FALSE,
                    glm::value_ptr(model)
                );

                if (placement.plaster)
                {
                    plasterHouse.draw(shader.ID);
                }
                else
                {
                    stoneHouse.draw(shader.ID);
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

        glDeleteVertexArrays(1, &skyVAO);

        unsigned int textures[] = {
            groundTexture,
            wallTexture,
            roofTexture,
            plasterTexture,
            woodTexture,
            skyTexture
        };

        glDeleteTextures(6, textures);

        shader.destroy();
        skyShader.destroy();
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