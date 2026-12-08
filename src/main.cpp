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

#include <iostream>
#include <stdexcept>
#include <algorithm>

// Window dimensions
const int WIDTH = 1280;
const int HEIGHT = 720;

// Framebuffer resize callback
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

    // Configure OpenGL 3.3 Core Profile
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);

    glfwWindowHint(
        GLFW_OPENGL_PROFILE,
        GLFW_OPENGL_CORE_PROFILE
    );

    // Create game window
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

    // Initialize GLAD 2
    if (!gladLoadGL(
        (GLADloadfunc)glfwGetProcAddress))
    {
        std::cerr << "Failed to initialize GLAD\n";

        glfwDestroyWindow(window);
        glfwTerminate();

        return -1;
    }

    // Print GPU information
    std::cout << "OpenGL: "
              << glGetString(GL_VERSION)
              << '\n';

    std::cout << "GPU: "
              << glGetString(GL_RENDERER)
              << '\n';

    // Configure initial viewport
    int width, height;

    glfwGetFramebufferSize(
        window,
        &width,
        &height
    );

    glViewport(0, 0, width, height);

    glfwSetFramebufferSizeCallback(
        window,
        framebufferSizeCallback
    );

    // Enable depth testing
    glEnable(GL_DEPTH_TEST);

    // Enable VSync
    glfwSwapInterval(1);

    try
    {
        // =========================================
        // SHADER INITIALIZATION
        // =========================================

        Shader shader(
            "shaders/basic.vert",
            "shaders/basic.frag"
        );

        // =========================================
        // GROUND INITIALIZATION
        // =========================================

        Ground ground;

        unsigned int groundTexture = loadTexture(
            "assets/textures/ground.jpg"
        );

        shader.use();

        glUniform1i(
            glGetUniformLocation(
                shader.ID,
                "diffuseTexture"
            ),
            0
        );

        // =========================================
        // FIRST-PERSON CAMERA
        // =========================================

        Camera camera;

        // Capture mouse cursor for FPS controls
        glfwSetInputMode(
            window,
            GLFW_CURSOR,
            GLFW_CURSOR_DISABLED
        );

        // Frame timing
        double lastFrame = glfwGetTime();

        std::cout << "First-person camera initialized\n";
        std::cout << "WASD: Move\n";
        std::cout << "Mouse: Look around\n";
        std::cout << "ESC: Exit\n";

        // =========================================
        // MAIN GAME LOOP
        // =========================================

        while (!glfwWindowShouldClose(window))
        {
            // Process input events
            glfwPollEvents();

            // Exit using Escape
            if (glfwGetKey(window, GLFW_KEY_ESCAPE)
                == GLFW_PRESS)
            {
                glfwSetWindowShouldClose(
                    window,
                    true
                );
            }

            // Calculate delta time
            double currentFrame = glfwGetTime();

            float deltaTime = std::min(
                static_cast<float>(
                    currentFrame - lastFrame
                ),
                0.05f
            );

            lastFrame = currentFrame;

            // Get current framebuffer dimensions
            glfwGetFramebufferSize(
                window,
                &width,
                &height
            );

            // Handle minimized window
            if (width == 0 || height == 0)
            {
                glfwWaitEvents();
                continue;
            }

            // Update camera movement and rotation
            camera.update(window, deltaTime);

            // Update viewport
            glViewport(0, 0, width, height);

            // Clear background with sky-blue color
            glClearColor(
                0.48f,
                0.65f,
                0.82f,
                1.0f
            );

            glClear(
                GL_COLOR_BUFFER_BIT |
                GL_DEPTH_BUFFER_BIT
            );

            // =====================================
            // TRANSFORMATION MATRICES
            // =====================================

            // Model matrix
            glm::mat4 model =
                glm::mat4(1.0f);

            // View matrix from first-person camera
            glm::mat4 view =
                camera.getViewMatrix();

            // Perspective projection matrix
            glm::mat4 projection =
                glm::perspective(
                    glm::radians(70.0f),
                    static_cast<float>(width)
                        / height,
                    0.1f,
                    100.0f
                );

            // Activate shader program
            shader.use();

            // Send model matrix
            glUniformMatrix4fv(
                glGetUniformLocation(
                    shader.ID,
                    "model"
                ),
                1,
                GL_FALSE,
                glm::value_ptr(model)
            );

            // Send view matrix
            glUniformMatrix4fv(
                glGetUniformLocation(
                    shader.ID,
                    "view"
                ),
                1,
                GL_FALSE,
                glm::value_ptr(view)
            );

            // Send projection matrix
            glUniformMatrix4fv(
                glGetUniformLocation(
                    shader.ID,
                    "projection"
                ),
                1,
                GL_FALSE,
                glm::value_ptr(projection)
            );

            // =====================================
            // RENDER GROUND
            // =====================================

            glActiveTexture(GL_TEXTURE0);

            glBindTexture(
                GL_TEXTURE_2D,
                groundTexture
            );

            ground.draw();

            // Display rendered frame
            glfwSwapBuffers(window);
        }

        // =========================================
        // RESOURCE CLEANUP
        // =========================================

        glDeleteTextures(1, &groundTexture);

        ground.destroy();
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