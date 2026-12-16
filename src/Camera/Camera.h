#pragma once

#include <glad/glad.h>
#include <GLFW/glfw3.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

class Camera
{
public:

    // Camera position

    glm::vec3 Position;

    // Camera orientation

    glm::vec3 Front;
    glm::vec3 Up;
    glm::vec3 Right;
    glm::vec3 WorldUp;

    // Euler angles

    float Yaw;
    float Pitch;

    // Camera settings

    float MovementSpeed;
    float MouseSensitivity;
    float Fov;

    // Constructor

    Camera(
        glm::vec3 position = glm::vec3(-20.0f, 0.0f, 0.0f),
        glm::vec3 worldUp = glm::vec3(0.0f, 1.0f, 0.0f),
        float yaw = 0.0f,
        float pitch = 0.0f
    );

    // Camera matrix

    glm::mat4 GetViewMatrix();

    // Camera movement

    void ProcessKeyboard(
        int direction,
        float deltaTime
    );

    // Mouse movement

    void ProcessMouseMovement(
        float xOffset,
        float yOffset
    );

    // Scroll wheel

    void ProcessMouseScroll(
        float yOffset
    );

    // Update camera orientation

    void UpdateCameraVectors();

    // Reset camera

    void Reset();

private:

    glm::vec3 InitialPosition;

};