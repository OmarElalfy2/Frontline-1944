// GLAD must be included before GLFW so OpenGL function pointers are loaded cleanly.
#include <glad/glad.h>
#include <GLFW/glfw3.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include "shader.h"

#include <cstddef>
#include <iostream>

namespace {

constexpr int INITIAL_WINDOW_WIDTH = 1280;
constexpr int INITIAL_WINDOW_HEIGHT = 720;
constexpr const char* WINDOW_TITLE = "Frontline 1944";

// Tracks the current framebuffer size so the projection aspect ratio updates on resize.
struct WindowState
{
    int width = INITIAL_WINDOW_WIDTH;
    int height = INITIAL_WINDOW_HEIGHT;
};

void glfwErrorCallback(int errorCode, const char* description)
{
    std::cerr << "GLFW Error (" << errorCode << "): " << description << '\n';
}

// Called automatically by GLFW whenever the window framebuffer is resized.
void framebufferSizeCallback(GLFWwindow* window, int width, int height)
{
    // Update the OpenGL viewport so rendered output fills the new window dimensions.
    glViewport(0, 0, width, height);

    auto* state = static_cast<WindowState*>(glfwGetWindowUserPointer(window));
    if (state != nullptr)
    {
        state->width = width;
        state->height = height;
    }
}

void processInput(GLFWwindow* window)
{
    // Close the window when the Escape key is pressed.
    if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
    {
        glfwSetWindowShouldClose(window, GLFW_TRUE);
    }
}

// Helper to create a VAO + VBO pair for interleaved [x, y, z, r, g, b] vertex data.
void createColoredMeshBuffers(const float* vertices, std::size_t byteSize, GLuint& outVao, GLuint& outVbo)
{
    // A VAO (Vertex Array Object) stores the vertex attribute layout configuration.
    glGenVertexArrays(1, &outVao);
    // A VBO (Vertex Buffer Object) stores raw vertex data in GPU memory.
    glGenBuffers(1, &outVbo);

    glBindVertexArray(outVao);
    glBindBuffer(GL_ARRAY_BUFFER, outVbo);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(byteSize), vertices, GL_STATIC_DRAW);

    constexpr GLsizei stride = 6 * sizeof(float);

    // Attribute 0: 3D position (x, y, z).
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void*>(0));
    glEnableVertexAttribArray(0);

    // Attribute 1: RGB color (r, g, b), starting after the 3 position floats.
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void*>(3 * sizeof(float)));
    glEnableVertexAttribArray(1);

    // Unbind VAO first so subsequent state changes do not accidentally modify it.
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

} // namespace

int main()
{
    // 1. Initialize GLFW and request an OpenGL 3.3 Core Profile context.
    glfwSetErrorCallback(glfwErrorCallback);
    if (!glfwInit())
    {
        std::cerr << "Failed to initialize GLFW.\n";
        return 1;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
#ifdef __APPLE__
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
#endif

    // 2. Create the application window and make its OpenGL context current.
    GLFWwindow* window = glfwCreateWindow(INITIAL_WINDOW_WIDTH, INITIAL_WINDOW_HEIGHT, WINDOW_TITLE, nullptr, nullptr);
    if (window == nullptr)
    {
        std::cerr << "Failed to create GLFW window.\n";
        glfwTerminate();
        return 1;
    }

    glfwMakeContextCurrent(window);
    glfwSwapInterval(1); // Enable VSync to cap frame rate to the monitor refresh rate.

    WindowState windowState{};
    glfwGetFramebufferSize(window, &windowState.width, &windowState.height);
    glfwSetWindowUserPointer(window, &windowState);
    glfwSetFramebufferSizeCallback(window, framebufferSizeCallback);

    // 3. Initialize GLAD to load OpenGL 3.3 function pointers from the GPU driver.
    if (!gladLoadGLLoader(reinterpret_cast<GLADloadproc>(glfwGetProcAddress)))
    {
        std::cerr << "Failed to initialize GLAD.\n";
        glfwDestroyWindow(window);
        glfwTerminate();
        return 1;
    }

    glViewport(0, 0, windowState.width, windowState.height);

    // Enable depth testing (Z-buffer) so closer 3D faces properly occlude farther ones.
    glEnable(GL_DEPTH_TEST);

    // 4. Load and link our vertex and fragment shaders.
    GLuint shaderProgram = createShaderProgram("shaders/basic.vert", "shaders/basic.frag");
    if (shaderProgram == 0)
    {
        glfwDestroyWindow(window);
        glfwTerminate();
        return 1;
    }

    // 5. Define vertex data using a muted WWII military-style color palette.
    // Flat ground plane at y = 0.0 (two triangles covering [-10, 10] in X and Z).
    const float groundVertices[] = {
        // Position (x, y, z)      // Color (muted field olive-brown)
        -10.0f, 0.0f, -10.0f,      0.24f, 0.27f, 0.20f,
         10.0f, 0.0f, -10.0f,      0.24f, 0.27f, 0.20f,
         10.0f, 0.0f,  10.0f,      0.24f, 0.27f, 0.20f,

        -10.0f, 0.0f, -10.0f,      0.24f, 0.27f, 0.20f,
         10.0f, 0.0f,  10.0f,      0.24f, 0.27f, 0.20f,
        -10.0f, 0.0f,  10.0f,      0.24f, 0.27f, 0.20f
    };

    // Unit cube centered at the origin, with distinct muted tones per face
    // so 3D depth is clearly visible even before adding lighting in later phases.
    const float cubeVertices[] = {
        // Back face (dark olive drab)
        -0.5f, -0.5f, -0.5f,       0.27f, 0.31f, 0.22f,
         0.5f, -0.5f, -0.5f,       0.27f, 0.31f, 0.22f,
         0.5f,  0.5f, -0.5f,       0.27f, 0.31f, 0.22f,
         0.5f,  0.5f, -0.5f,       0.27f, 0.31f, 0.22f,
        -0.5f,  0.5f, -0.5f,       0.27f, 0.31f, 0.22f,
        -0.5f, -0.5f, -0.5f,       0.27f, 0.31f, 0.22f,

        // Front face (standard olive drab)
        -0.5f, -0.5f,  0.5f,       0.38f, 0.43f, 0.30f,
         0.5f, -0.5f,  0.5f,       0.38f, 0.43f, 0.30f,
         0.5f,  0.5f,  0.5f,       0.38f, 0.43f, 0.30f,
         0.5f,  0.5f,  0.5f,       0.38f, 0.43f, 0.30f,
        -0.5f,  0.5f,  0.5f,       0.38f, 0.43f, 0.30f,
        -0.5f, -0.5f,  0.5f,       0.38f, 0.43f, 0.30f,

        // Left face (muted khaki)
        -0.5f,  0.5f,  0.5f,       0.46f, 0.43f, 0.32f,
        -0.5f,  0.5f, -0.5f,       0.46f, 0.43f, 0.32f,
        -0.5f, -0.5f, -0.5f,       0.46f, 0.43f, 0.32f,
        -0.5f, -0.5f, -0.5f,       0.46f, 0.43f, 0.32f,
        -0.5f, -0.5f,  0.5f,       0.46f, 0.43f, 0.32f,
        -0.5f,  0.5f,  0.5f,       0.46f, 0.43f, 0.32f,

        // Right face (gunmetal slate)
         0.5f,  0.5f,  0.5f,       0.33f, 0.36f, 0.34f,
         0.5f,  0.5f, -0.5f,       0.33f, 0.36f, 0.34f,
         0.5f, -0.5f, -0.5f,       0.33f, 0.36f, 0.34f,
         0.5f, -0.5f, -0.5f,       0.33f, 0.36f, 0.34f,
         0.5f, -0.5f,  0.5f,       0.33f, 0.36f, 0.34f,
         0.5f,  0.5f,  0.5f,       0.33f, 0.36f, 0.34f,

        // Bottom face (dark earth)
        -0.5f, -0.5f, -0.5f,       0.20f, 0.20f, 0.17f,
         0.5f, -0.5f, -0.5f,       0.20f, 0.20f, 0.17f,
         0.5f, -0.5f,  0.5f,       0.20f, 0.20f, 0.17f,
         0.5f, -0.5f,  0.5f,       0.20f, 0.20f, 0.17f,
        -0.5f, -0.5f,  0.5f,       0.20f, 0.20f, 0.17f,
        -0.5f, -0.5f, -0.5f,       0.20f, 0.20f, 0.17f,

        // Top face (light field khaki)
        -0.5f,  0.5f, -0.5f,       0.54f, 0.52f, 0.40f,
         0.5f,  0.5f, -0.5f,       0.54f, 0.52f, 0.40f,
         0.5f,  0.5f,  0.5f,       0.54f, 0.52f, 0.40f,
         0.5f,  0.5f,  0.5f,       0.54f, 0.52f, 0.40f,
        -0.5f,  0.5f,  0.5f,       0.54f, 0.52f, 0.40f,
        -0.5f,  0.5f, -0.5f,       0.54f, 0.52f, 0.40f
    };

    GLuint groundVao = 0;
    GLuint groundVbo = 0;
    createColoredMeshBuffers(groundVertices, sizeof(groundVertices), groundVao, groundVbo);

    GLuint cubeVao = 0;
    GLuint cubeVbo = 0;
    createColoredMeshBuffers(cubeVertices, sizeof(cubeVertices), cubeVao, cubeVbo);

    // Look up uniform locations once after linking the shader program.
    const GLint modelLoc = glGetUniformLocation(shaderProgram, "uModel");
    const GLint viewLoc = glGetUniformLocation(shaderProgram, "uView");
    const GLint projectionLoc = glGetUniformLocation(shaderProgram, "uProjection");

    // Static camera positioned diagonally above the ground looking toward the cube.
    const glm::mat4 viewMatrix = glm::lookAt(
        glm::vec3(2.8f, 2.2f, 4.2f), // Camera position in world space
        glm::vec3(0.0f, 0.9f, 0.0f), // Target point (center of the cube)
        glm::vec3(0.0f, 1.0f, 0.0f)  // World up vector
    );

    // Ground stays at the world origin (y = 0.0).
    const glm::mat4 groundModel = glm::mat4(1.0f);

    // Position the cube clearly above the ground plane (bottom at y = 0.5, center at y = 1.0)
    // and angle it slightly so multiple faces are visible from the static camera.
    glm::mat4 cubeModel = glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, 1.0f, 0.0f));
    cubeModel = glm::rotate(cubeModel, glm::radians(25.0f), glm::vec3(0.0f, 1.0f, 0.0f));

    // 6. Main render loop.
    while (!glfwWindowShouldClose(window))
    {
        processInput(window);

        // Clear the screen with a muted overcast wartime sky color and reset the depth buffer.
        glClearColor(0.20f, 0.24f, 0.27f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        // Skip projection math if the window is minimized (height == 0).
        if (windowState.width > 0 && windowState.height > 0)
        {
            const float aspectRatio = static_cast<float>(windowState.width) /
                                      static_cast<float>(windowState.height);
            const glm::mat4 projectionMatrix = glm::perspective(
                glm::radians(60.0f), // Vertical field of view
                aspectRatio,         // Aspect ratio matches current framebuffer
                0.1f,                // Near clipping plane
                100.0f               // Far clipping plane
            );

            glUseProgram(shaderProgram);
            glUniformMatrix4fv(viewLoc, 1, GL_FALSE, glm::value_ptr(viewMatrix));
            glUniformMatrix4fv(projectionLoc, 1, GL_FALSE, glm::value_ptr(projectionMatrix));

            // Draw the flat ground plane.
            glUniformMatrix4fv(modelLoc, 1, GL_FALSE, glm::value_ptr(groundModel));
            glBindVertexArray(groundVao);
            glDrawArrays(GL_TRIANGLES, 0, 6);

            // Draw the 3D cube above the ground.
            glUniformMatrix4fv(modelLoc, 1, GL_FALSE, glm::value_ptr(cubeModel));
            glBindVertexArray(cubeVao);
            glDrawArrays(GL_TRIANGLES, 0, 36);

            glBindVertexArray(0);
        }

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    // 7. Clean up all GPU and windowing resources before exiting.
    glDeleteVertexArrays(1, &cubeVao);
    glDeleteBuffers(1, &cubeVbo);
    glDeleteVertexArrays(1, &groundVao);
    glDeleteBuffers(1, &groundVbo);
    glDeleteProgram(shaderProgram);

    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
