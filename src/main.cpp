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

const int WIDTH = 1280;
const int HEIGHT = 720;

void framebufferSizeCallback(
    GLFWwindow* window, int width, int height)
{
    glViewport(0, 0, width, height);
}

int main()
{
    // Initialize GLFW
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

    // Enable multisampling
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

    // Load OpenGL functions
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
        // SHADER
        // =====================================

        Shader shader(
            "shaders/basic.vert",
            "shaders/basic.frag"
        );

        // =====================================
        // LOAD ENVIRONMENT TEXTURES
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
        // CREATE ENVIRONMENT
        // =====================================

        Ground ground;

        House house(
            wallTexture,
            roofTexture,
            woodTexture,
            plasterTexture
        );

        // =====================================
        // SHADER UNIFORMS
        // =====================================

        shader.use();

        int modelLocation = glGetUniformLocation(
            shader.ID, "model"
        );

        int viewLocation = glGetUniformLocation(
            shader.ID, "view"
        );

        int projectionLocation = glGetUniformLocation(
            shader.ID, "projection"
        );

        int tintLocation = glGetUniformLocation(
            shader.ID, "tint"
        );

        int useTextureLocation = glGetUniformLocation(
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
            0.0f, 1.7f, 13.0f
        );

        glfwSetInputMode(
            window,
            GLFW_CURSOR,
            GLFW_CURSOR_DISABLED
        );

        double lastFrame = glfwGetTime();

        std::cout << "European house initialized\n";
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

            double currentFrame = glfwGetTime();

            float deltaTime = std::min(
                static_cast<float>(
                    currentFrame - lastFrame
                ),
                0.05f
            );

            lastFrame = currentFrame;

            glfwGetFramebufferSize(
                window, &width, &height
            );

            if (width == 0 || height == 0)
            {
                glfwWaitEvents();
                continue;
            }

            // Update movement and camera
            camera.update(window, deltaTime);

            glViewport(0, 0, width, height);

            // Clear the screen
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
                    static_cast<float>(width) / height,
                    0.1f,
                    150.0f
                );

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
            // RENDER COBBLESTONE GROUND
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
            // RENDER EUROPEAN HOUSE
            // =================================

            model = glm::translate(
                glm::mat4(1.0f),
                glm::vec3(
                    0.0f, 0.0f, -3.0f
                )
            );

            glUniformMatrix4fv(
                modelLocation,
                1, GL_FALSE,
                glm::value_ptr(model)
            );

            house.draw(shader.ID);

            // Display frame
            glfwSwapBuffers(window);
        }

        // =====================================
        // RESOURCE CLEANUP
        // =====================================

        house.destroy();
        ground.destroy();

        unsigned int textures[] = {
            groundTexture,
            wallTexture,
            roofTexture,
            plasterTexture,
            woodTexture
        };

        glDeleteTextures(5, textures);

        shader.destroy();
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