#include "camera.h"

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <cmath>

Camera::Camera()
{
    position = glm::vec3(0.0f, 1.7f, 8.0f);

    yaw = -90.0f;
    pitch = -8.0f;

    speed = 4.0f;
    sensitivity = 0.1f;

    lastX = 0.0;
    lastY = 0.0;

    firstMouse = true;

    updateVectors();
}

void Camera::updateVectors()
{
    glm::vec3 direction;

    direction.x = cos(glm::radians(yaw))
                * cos(glm::radians(pitch));

    direction.y = sin(glm::radians(pitch));

    direction.z = sin(glm::radians(yaw))
                * cos(glm::radians(pitch));

    front = glm::normalize(direction);

    right = glm::normalize(
        glm::cross(front, glm::vec3(0, 1, 0))
    );

    up = glm::normalize(
        glm::cross(right, front)
    );
}

void Camera::update(GLFWwindow* window, float deltaTime)
{
    // Mouse movement
    double mouseX, mouseY;

    glfwGetCursorPos(window, &mouseX, &mouseY);

    if (firstMouse)
    {
        lastX = mouseX;
        lastY = mouseY;
        firstMouse = false;
    }

    float offsetX = static_cast<float>(mouseX - lastX);
    float offsetY = static_cast<float>(lastY - mouseY);

    lastX = mouseX;
    lastY = mouseY;

    yaw += offsetX * sensitivity;
    pitch += offsetY * sensitivity;

    pitch = std::clamp(pitch, -89.0f, 89.0f);

    updateVectors();

    // Horizontal forward direction
    glm::vec3 forward = glm::normalize(
        glm::vec3(front.x, 0.0f, front.z)
    );

    glm::vec3 movement(0.0f);

    if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS)
        movement += forward;

    if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS)
        movement -= forward;

    if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS)
        movement -= right;

    if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS)
        movement += right;

    // Prevent faster diagonal movement
    if (glm::length(movement) > 0.0f)
    {
        position += glm::normalize(movement)
                  * speed * deltaTime;
    }
}

glm::mat4 Camera::getViewMatrix() const
{
    return glm::lookAt(
        position,
        position + front,
        up
    );
}