#include <glad/gl.h>

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <iostream>
#include "shader.h"
#include <stdexcept>
#include "texture.h"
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
    Shader shader(
        "shaders/basic.vert",
        "shaders/basic.frag"
    );
const char* textures[] = {
    "assets/textures/ground.jpg",
    "assets/textures/ground_normal.jpg",
    "assets/textures/ground_roughness.jpg",

    "assets/textures/wall.jpg",
    "assets/textures/wall_normal.jpg",
    "assets/textures/wall_roughness.jpg",

    "assets/textures/roof.jpg",
    "assets/textures/roof_normal.jpg",
    "assets/textures/roof_roughness.jpg",

    "assets/textures/plaster.jpg",
    "assets/textures/plaster_normal.jpg",
    "assets/textures/plaster_roughness.jpg"
};

for (const char* path : textures)
{
    unsigned int texture = loadTexture(path);

    // Delete after testing to release GPU memory
    glDeleteTextures(1, &texture);
}

std::cout << "All 12 textures loaded successfully\n";
    shader.destroy();

}
catch (const std::exception& error)
{
    std::cerr << error.what() << '\n';

    glfwDestroyWindow(window);
    glfwTerminate();

    return -1;
}
    // Main game loop
    while (!glfwWindowShouldClose(window))
    {
        // Close game using Escape
        if (glfwGetKey(window, GLFW_KEY_ESCAPE)
            == GLFW_PRESS)
        {
            glfwSetWindowShouldClose(window, true);
        }

        // Clear screen with a sky-blue color
        glClearColor(0.48f, 0.65f, 0.82f, 1.0f);

        glClear(
            GL_COLOR_BUFFER_BIT |
            GL_DEPTH_BUFFER_BIT
        );

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    // Clean up resources
    glfwDestroyWindow(window);
    glfwTerminate();

    return 0;
}