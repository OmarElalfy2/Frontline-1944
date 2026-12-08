#include <glad/gl.h>

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <iostream>
#include "shader.h"
#include <stdexcept>
#include "texture.h"
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include "ground.h"
// Window dimensions
const int WIDTH = 1280;
const int HEIGHT = 720;

// Adjust rendering area when the window is resized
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

    // Create the game window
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
              << glGetString(GL_VERSION) << '\n';

    std::cout << "GPU: "
              << glGetString(GL_RENDERER) << '\n';

    // Configure viewport
    int width, height;
    glfwGetFramebufferSize(window, &width, &height);

    glViewport(0, 0, width, height);

    glfwSetFramebufferSizeCallback(
        window, framebufferSizeCallback
    );

    // Enable depth testing for 3D rendering
    glEnable(GL_DEPTH_TEST);

    // Enable VSync
    glfwSwapInterval(1);
    try
    {
        // Load shader program
        Shader shader(
            "shaders/basic.vert",
            "shaders/basic.frag"
        );

        // Create ground geometry
        Ground ground;

        // Load the actual cobblestone texture
        unsigned int groundTexture = loadTexture(
            "assets/textures/ground.jpg"
        );

        shader.use();

        glUniform1i(
            glGetUniformLocation(
                shader.ID, "diffuseTexture"
            ),
            0
        );

        // Main rendering loop
        while (!glfwWindowShouldClose(window))
        {
            if (glfwGetKey(window, GLFW_KEY_ESCAPE)
                == GLFW_PRESS)
            {
                glfwSetWindowShouldClose(window, true);
            }

            int width, height;

            glfwGetFramebufferSize(
                window, &width, &height
            );

            if (width == 0 || height == 0)
            {
                glfwWaitEvents();
                continue;
            }

            glViewport(0, 0, width, height);

            // Clear screen
            glClearColor(
                0.48f, 0.65f, 0.82f, 1.0f
            );

            glClear(
                GL_COLOR_BUFFER_BIT |
                GL_DEPTH_BUFFER_BIT
            );

            // Model matrix
            glm::mat4 model = glm::mat4(1.0f);

            // Static camera
            glm::mat4 view = glm::lookAt(
                glm::vec3(0.0f, 2.0f, 8.0f),
                glm::vec3(0.0f, 0.0f, -5.0f),
                glm::vec3(0.0f, 1.0f, 0.0f)
            );

            // Perspective projection
            glm::mat4 projection = glm::perspective(
                glm::radians(70.0f),
                static_cast<float>(width) / height,
                0.1f,
                100.0f
            );

            shader.use();

            // Send matrices to the GPU
            glUniformMatrix4fv(
                glGetUniformLocation(
                    shader.ID, "model"
                ),
                1, GL_FALSE,
                glm::value_ptr(model)
            );

            glUniformMatrix4fv(
                glGetUniformLocation(
                    shader.ID, "view"
                ),
                1, GL_FALSE,
                glm::value_ptr(view)
            );

            glUniformMatrix4fv(
                glGetUniformLocation(
                    shader.ID, "projection"
                ),
                1, GL_FALSE,
                glm::value_ptr(projection)
            );

            // Activate the cobblestone texture
            glActiveTexture(GL_TEXTURE0);

            glBindTexture(
                GL_TEXTURE_2D,
                groundTexture
            );

            // Render the ground
            ground.draw();

            glfwSwapBuffers(window);
            glfwPollEvents();
        }

        // Release OpenGL resources
        glDeleteTextures(1, &groundTexture);

        ground.destroy();
        shader.destroy();
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';

        glfwDestroyWindow(window);
        glfwTerminate();

        return -1;
    }

    glfwDestroyWindow(window);
    glfwTerminate();

    return 0;
}