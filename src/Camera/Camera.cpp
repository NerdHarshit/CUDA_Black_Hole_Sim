#include "Camera.h"

#include <algorithm>
#include <cmath>

Camera::Camera(
    glm::vec3 position,
    glm::vec3 worldUp,
    float yaw,
    float pitch
)
{
    InitialPosition = position;

    Position = position;

    WorldUp = worldUp;

    Yaw = yaw;
    Pitch = pitch;

    MovementSpeed = 8.0f;
    MouseSensitivity = 0.1f;

    Fov = 60.0f;

    UpdateCameraVectors();
}


// =============================================
// VIEW MATRIX
// =============================================

glm::mat4 Camera::GetViewMatrix()
{
    return glm::lookAt(
        Position,
        Position + Front,
        Up
    );
}


// =============================================
// KEYBOARD MOVEMENT
// =============================================

void Camera::ProcessKeyboard(
    int direction,
    float deltaTime
)
{
    float velocity = MovementSpeed * deltaTime;

    switch (direction)
    {
        case GLFW_KEY_W:
            Position += Front * velocity;
            break;

        case GLFW_KEY_S:
            Position -= Front * velocity;
            break;

        case GLFW_KEY_A:
            Position -= Right * velocity;
            break;

        case GLFW_KEY_D:
            Position += Right * velocity;
            break;

        case GLFW_KEY_SPACE:
            Position += WorldUp * velocity;
            break;

        case GLFW_KEY_LEFT_CONTROL:
            Position -= WorldUp * velocity;
            break;
    }
}


// =============================================
// MOUSE MOVEMENT
// =============================================

void Camera::ProcessMouseMovement(
    float xOffset,
    float yOffset
)
{
    xOffset *= MouseSensitivity;
    yOffset *= MouseSensitivity;

    Yaw += xOffset;
    Pitch += yOffset;

    Pitch = std::clamp(
        Pitch,
        -89.0f,
        89.0f
    );

    UpdateCameraVectors();
}


// =============================================
// SCROLL WHEEL
// =============================================

void Camera::ProcessMouseScroll(
    float yOffset
)
{
    Fov -= yOffset;

    Fov = std::clamp(
        Fov,
        20.0f,
        90.0f
    );
}


// =============================================
// UPDATE CAMERA BASIS
// =============================================

void Camera::UpdateCameraVectors()
{
    glm::vec3 front;

    front.x = cos(glm::radians(Yaw)) *
              cos(glm::radians(Pitch));

    front.y = sin(glm::radians(Pitch));

    front.z = sin(glm::radians(Yaw)) *
              cos(glm::radians(Pitch));

    Front = glm::normalize(front);

    Right = glm::normalize(
        glm::cross(Front, WorldUp)
    );

    Up = glm::normalize(
        glm::cross(Right, Front)
    );
}


// =============================================
// RESET CAMERA
// =============================================

void Camera::Reset()
{
    Position = InitialPosition;

    Yaw = 0.0f;
    Pitch = 0.0f;

    Fov = 60.0f;

    UpdateCameraVectors();
}