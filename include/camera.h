#pragma once

#include <glm/glm.hpp>

struct GLFWwindow;

class Camera
{
public:
    glm::vec3 position;
    glm::vec3 front;
    glm::vec3 up;
    glm::vec3 right;

    float yaw;
    float pitch;

    float speed;
    float sensitivity;

    Camera();

    void update(GLFWwindow* window, float deltaTime);

    void resetLook(float horizontal,float vertical){yaw=horizontal;pitch=vertical;firstMouse=true;updateVectors();}
    void releaseMouse(){firstMouse=true;}
    glm::mat4 getViewMatrix() const;

private:
    double lastX;
    double lastY;

    bool firstMouse;

    void updateVectors();
};