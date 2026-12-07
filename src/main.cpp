// GLAD must be included before GLFW so OpenGL function pointers are loaded cleanly.
#include <glad/glad.h>
#include <GLFW/glfw3.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include "shader.h"

#include <cstddef>
#include <filesystem>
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

void keyCallback(GLFWwindow* window, int key, int /*scancode*/, int action, int /*mods*/)
{
    // Close the window when the Escape key is pressed.
    if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS)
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

int main(int argc, char* argv[])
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

    // 3. Initialize GLAD to load OpenGL 3.3 function pointers from the GPU driver.
    if (!gladLoadGLLoader(reinterpret_cast<GLADloadproc>(glfwGetProcAddress)))
    {
        std::cerr << "Failed to initialize GLAD.\n";
        glfwDestroyWindow(window);
        glfwTerminate();
        return 1;
    }
    std::cout << "OpenGL " << glGetString(GL_VERSION) << " | " << glGetString(GL_RENDERER) << '\n';

    WindowState windowState{};
    glfwGetFramebufferSize(window, &windowState.width, &windowState.height);
    glViewport(0, 0, windowState.width, windowState.height);
    glfwSetWindowUserPointer(window, &windowState);
    glfwSetFramebufferSizeCallback(window, framebufferSizeCallback);
    glfwSetKeyCallback(window, keyCallback);

    // Enable depth testing (Z-buffer) so closer 3D faces properly occlude farther ones.
    glEnable(GL_DEPTH_TEST);

    // 4. Load and link our vertex and fragment shaders.
    // CMake places shaders beside the executable. Use its launch path even if the
    // terminal or IDE has a different working directory.
    const std::filesystem::path executablePath = argc > 0 ? argv[0] : "";
    const auto shaderDirectory = executablePath.parent_path() / "shaders";
    const GLuint shaderProgram = createShaderProgram(shaderDirectory / "basic.vert", shaderDirectory / "basic.frag");
    if (shaderProgram == 0)
    {
        glfwDestroyWindow(window);
        glfwTerminate();
        return 1;
    }

    // 5. Define vertex data using a muted WWII military-style color palette.
    // Two triangles cover the ground at y = 0. Vertices run counterclockwise
    // when seen from above, just as each cube face does when seen from outside.
    const float groundVertices[] = {
        // Position (x, y, z)      // Color (muted field olive-brown)
        -10.0f, 0.0f, -10.0f,      0.24f, 0.27f, 0.20f,
         10.0f, 0.0f,  10.0f,      0.24f, 0.27f, 0.20f,
         10.0f, 0.0f, -10.0f,      0.24f, 0.27f, 0.20f,

        -10.0f, 0.0f, -10.0f,      0.24f, 0.27f, 0.20f,
        -10.0f, 0.0f,  10.0f,      0.24f, 0.27f, 0.20f,
         10.0f, 0.0f,  10.0f,      0.24f, 0.27f, 0.20f
    };

    // Unit cube centered at the origin, with distinct muted tones per face
    // so 3D depth is clearly visible even before adding lighting in later phases.
    const float cubeVertices[] = {
        // Back face (dark olive drab)
        -0.5f, -0.5f, -0.5f,       0.27f, 0.31f, 0.22f,
         0.5f,  0.5f, -0.5f,       0.27f, 0.31f, 0.22f,
         0.5f, -0.5f, -0.5f,       0.27f, 0.31f, 0.22f,
         0.5f,  0.5f, -0.5f,       0.27f, 0.31f, 0.22f,
        -0.5f, -0.5f, -0.5f,       0.27f, 0.31f, 0.22f,
        -0.5f,  0.5f, -0.5f,       0.27f, 0.31f, 0.22f,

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
         0.5f, -0.5f, -0.5f,       0.33f, 0.36f, 0.34f,
         0.5f,  0.5f, -0.5f,       0.33f, 0.36f, 0.34f,
         0.5f, -0.5f, -0.5f,       0.33f, 0.36f, 0.34f,
         0.5f,  0.5f,  0.5f,       0.33f, 0.36f, 0.34f,
         0.5f, -0.5f,  0.5f,       0.33f, 0.36f, 0.34f,

        // Bottom face (dark earth)
        -0.5f, -0.5f, -0.5f,       0.20f, 0.20f, 0.17f,
         0.5f, -0.5f, -0.5f,       0.20f, 0.20f, 0.17f,
         0.5f, -0.5f,  0.5f,       0.20f, 0.20f, 0.17f,
         0.5f, -0.5f,  0.5f,       0.20f, 0.20f, 0.17f,
        -0.5f, -0.5f,  0.5f,       0.20f, 0.20f, 0.17f,
        -0.5f, -0.5f, -0.5f,       0.20f, 0.20f, 0.17f,

        // Top face (light field khaki)
        -0.5f,  0.5f, -0.5f,       0.54f, 0.52f, 0.40f,
         0.5f,  0.5f,  0.5f,       0.54f, 0.52f, 0.40f,
         0.5f,  0.5f, -0.5f,       0.54f, 0.52f, 0.40f,
         0.5f,  0.5f,  0.5f,       0.54f, 0.52f, 0.40f,
        -0.5f,  0.5f, -0.5f,       0.54f, 0.52f, 0.40f,
        -0.5f,  0.5f,  0.5f,       0.54f, 0.52f, 0.40f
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
        glm::vec3(2.8f, 2.6f, 3.8f), // See the front, right, and top faces.
        glm::vec3(0.0f, 0.8f, 0.0f), // Aim slightly below the cube's center.
        glm::vec3(0.0f, 1.0f, 0.0f)  // World up vector
    );

    // Ground stays at the world origin (y = 0.0).
    const glm::mat4 groundModel = glm::mat4(1.0f);

    // The unit cube extends half a unit from its center, so its bottom sits at y = 0.5.
    const glm::mat4 cubeModel = glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, 1.0f, 0.0f));

    glUseProgram(shaderProgram);
    glUniformMatrix4fv(viewLoc, 1, GL_FALSE, glm::value_ptr(viewMatrix));
    glClearColor(0.20f, 0.24f, 0.27f, 1.0f);

    // 6. Main render loop.
    while (!glfwWindowShouldClose(window))
    {
        // A minimized window can have zero pixels. Sleep until the next event
        // so we avoid dividing by zero or rendering frames that nobody can see.
        if (glfwGetWindowAttrib(window, GLFW_ICONIFIED) || windowState.width == 0 || windowState.height == 0)
        {
            glfwWaitEvents();
            continue;
        }

        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        const float aspectRatio = static_cast<float>(windowState.width) / windowState.height;
        const glm::mat4 projectionMatrix = glm::perspective(glm::radians(48.0f), aspectRatio, 0.1f, 100.0f);
        glUniformMatrix4fv(projectionLoc, 1, GL_FALSE, glm::value_ptr(projectionMatrix));

        // Each mesh uses the same camera and projection but has its own model matrix.
        glUniformMatrix4fv(modelLoc, 1, GL_FALSE, glm::value_ptr(groundModel));
        glBindVertexArray(groundVao);
        glDrawArrays(GL_TRIANGLES, 0, 6);

        glUniformMatrix4fv(modelLoc, 1, GL_FALSE, glm::value_ptr(cubeModel));
        glBindVertexArray(cubeVao);
        glDrawArrays(GL_TRIANGLES, 0, 36);

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    // 7. Clean up all GPU and windowing resources before exiting.
    glUseProgram(0);
    glDeleteVertexArrays(1, &cubeVao);
    glDeleteBuffers(1, &cubeVbo);
    glDeleteVertexArrays(1, &groundVao);
    glDeleteBuffers(1, &groundVbo);
    glDeleteProgram(shaderProgram);

    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
