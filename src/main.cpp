#include <iostream>
#include <fstream>
#include <sstream>
#include <string>

#include <algorithm>
#include "Camera/Camera.h"
#include "Cuda/CameraParams.cuh"

#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"

#include "GPU/GPUInfo.h"

#ifdef _WIN32
#include <windows.h>
extern "C"
{
    __declspec(dllexport) unsigned long NvOptimusEnablement = 0x00000001;
}
#endif

#include <glad/glad.h>
#include <GLFW/glfw3.h>

#include <cuda_runtime.h>
#include <cuda_gl_interop.h>

// --------------------------------------------------
// CUDA FUNCTION DECLARATIONS
// --------------------------------------------------

extern "C" void registerTexture(
    GLuint texture,
    cudaGraphicsResource **resource);

extern "C" void renderCUDA(
    cudaGraphicsResource *resource,
    int width,
    int height,
    CameraParams camera);

extern "C" void unregisterTexture(
    cudaGraphicsResource *resource);

extern "C" void printCUDADevice();

extern "C" int checkGLInterop();

extern "C" void runPhysicsValidation();

// --------------------------------------------------
// SHADER LOADER
// --------------------------------------------------

std::string loadShader(const std::string &path)
{
    std::ifstream file(path);

    if (!file.is_open())
    {
        std::cerr << "Failed to open: " << path << "\n";
        return "";
    }

    std::stringstream buffer;
    buffer << file.rdbuf();

    return buffer.str();
}

// --------------------------------------------------
// SHADER COMPILATION
// --------------------------------------------------

GLuint compileShader(GLenum type, const std::string &source)
{
    GLuint shader = glCreateShader(type);

    const char *src = source.c_str();

    glShaderSource(shader, 1, &src, nullptr);
    glCompileShader(shader);

    GLint success;

    glGetShaderiv(shader, GL_COMPILE_STATUS, &success);

    if (!success)
    {
        char log[512];

        glGetShaderInfoLog(shader, 512, nullptr, log);

        std::cerr << "Shader error:\n"
                  << log << "\n";

        glDeleteShader(shader);
        return 0;
    }

    return shader;
}

// --------------------------------------------------
// SHADER PROGRAM CREATION
// --------------------------------------------------

GLuint createShaderProgram(
    const std::string &vertexPath,
    const std::string &fragmentPath)
{
    std::string vertexSource = loadShader(vertexPath);
    std::string fragmentSource = loadShader(fragmentPath);

    if (vertexSource.empty() || fragmentSource.empty())
        return 0;

    GLuint vertexShader =
        compileShader(GL_VERTEX_SHADER, vertexSource);

    GLuint fragmentShader =
        compileShader(GL_FRAGMENT_SHADER, fragmentSource);

    if (!vertexShader || !fragmentShader)
    {
        if (vertexShader)
            glDeleteShader(vertexShader);

        if (fragmentShader)
            glDeleteShader(fragmentShader);

        return 0;
    }

    GLuint program = glCreateProgram();

    glAttachShader(program, vertexShader);
    glAttachShader(program, fragmentShader);

    glLinkProgram(program);

    GLint success;

    glGetProgramiv(program, GL_LINK_STATUS, &success);

    if (!success)
    {
        char log[512];

        glGetProgramInfoLog(program, 512, nullptr, log);

        std::cerr << "Linking error:\n"
                  << log << "\n";

        glDeleteProgram(program);
        program = 0;
    }

    glDeleteShader(vertexShader);
    glDeleteShader(fragmentShader);

    return program;
}

// =============================================
// CAMERA
// =============================================

Camera camera;

float deltaTime = 0.0f;
float lastFrame = 0.0f;

float lastX = 640.0f;
float lastY = 360.0f;

bool firstMouse = true;
bool mouseCaptured = true;

void mouseCallback(
    GLFWwindow *window,
    double xpos,
    double ypos)
{
    if (!mouseCaptured)
        return;

    if (firstMouse)
    {
        lastX = xpos;
        lastY = ypos;

        firstMouse = false;
    }

    float xOffset = xpos - lastX;
    float yOffset = lastY - ypos;

    lastX = xpos;
    lastY = ypos;

    camera.ProcessMouseMovement(
        xOffset,
        yOffset);
}

void mouseButtonCallback(
    GLFWwindow *window,
    int button,
    int action,
    int mods)
{
    if (button == GLFW_MOUSE_BUTTON_RIGHT &&
        action == GLFW_PRESS &&
        !mouseCaptured)
    {
        // Don't capture if ImGui needs the mouse
        if (ImGui::GetIO().WantCaptureMouse)
            return;

        mouseCaptured = true;

        glfwSetInputMode(
            window,
            GLFW_CURSOR,
            GLFW_CURSOR_DISABLED);

        firstMouse = true;
    }
}

void scrollCallback(
    GLFWwindow *window,
    double xOffset,
    double yOffset)
{
    camera.ProcessMouseScroll(
        static_cast<float>(yOffset));
}

void processInput(GLFWwindow *window)
{
    static bool escapePressed = false;

    bool escapeDown =
        glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS;

    if (escapeDown && !escapePressed)
    {
        mouseCaptured = !mouseCaptured;

        glfwSetInputMode(
            window,
            GLFW_CURSOR,
            mouseCaptured
                ? GLFW_CURSOR_DISABLED
                : GLFW_CURSOR_NORMAL);

        firstMouse = true;
    }

    escapePressed = escapeDown;

    if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS)
        camera.ProcessKeyboard(GLFW_KEY_W, deltaTime);

    if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS)
        camera.ProcessKeyboard(GLFW_KEY_S, deltaTime);

    if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS)
        camera.ProcessKeyboard(GLFW_KEY_A, deltaTime);

    if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS)
        camera.ProcessKeyboard(GLFW_KEY_D, deltaTime);

    if (glfwGetKey(window, GLFW_KEY_SPACE) == GLFW_PRESS)
        camera.ProcessKeyboard(GLFW_KEY_SPACE, deltaTime);

    if (glfwGetKey(window, GLFW_KEY_LEFT_CONTROL) == GLFW_PRESS)
        camera.ProcessKeyboard(GLFW_KEY_LEFT_CONTROL, deltaTime);

    static bool rPressed = false;

    bool rDown = glfwGetKey(window, GLFW_KEY_R) == GLFW_PRESS;

    if (rDown && !rPressed)
        camera.Reset();

    rPressed = rDown;
}

void renderControlPanel(const GPUStats &gpuStats,
                        bool gpuMonitoringAvailable)
{
    ImGui::SetNextWindowPos(
        ImVec2(10, 10),
        ImGuiCond_FirstUseEver);

    ImGui::SetNextWindowSize(
        ImVec2(400, 550),
        ImGuiCond_FirstUseEver);

    ImGui::Begin("Black Hole Simulator");

    // =====================================
    // CAMERA CONTROLS
    // =====================================

    ImGui::Text("CAMERA CONTROLS");

    ImGui::Separator();

    ImGui::SliderFloat(
        "Movement Speed",
        &camera.MovementSpeed,
        1.0f,
        30.0f);

    ImGui::SliderFloat(
        "Field of View",
        &camera.Fov,
        20.0f,
        90.0f);

    if (ImGui::Button("Reset Camera"))
    {
        camera.Reset();
    }

    ImGui::Spacing();

    // =====================================
    // CAMERA INFORMATION
    // =====================================

    ImGui::Text("CAMERA INFORMATION");

    ImGui::Separator();

    ImGui::Text(
        "X: %.2f",
        camera.Position.x);

    ImGui::Text(
        "Y: %.2f",
        camera.Position.y);

    ImGui::Text(
        "Z: %.2f",
        camera.Position.z);

    float distance = glm::length(camera.Position);

    ImGui::Text(
        "Distance: %.2f",
        distance);

    // =====================================
    // GPU DIAGNOSTICS
    // =====================================

    ImGui::Spacing();

    ImGui::Text("GPU DIAGNOSTICS");

    ImGui::Separator();

    if (gpuMonitoringAvailable && gpuStats.valid)
    {
        ImGui::Text(
            "GPU: %s",
            gpuStats.name.c_str());

        ImGui::Spacing();

        // GPU utilization

        ImGui::Text(
            "GPU Utilization: %u%%",
            gpuStats.utilization);

        ImGui::ProgressBar(
            gpuStats.utilization / 100.0f,
            ImVec2(-1, 0));

        // VRAM usage

        float usedMB =
            gpuStats.memoryUsed / (1024.0f * 1024.0f);

        float totalMB =
            gpuStats.memoryTotal / (1024.0f * 1024.0f);

        float vramRatio =
            totalMB > 0.0f ? usedMB / totalMB : 0.0f;

        ImGui::Text(
            "VRAM: %.0f MB / %.0f MB",
            usedMB,
            totalMB);

        ImGui::ProgressBar(
            vramRatio,
            ImVec2(-1, 0));
    }
    else
    {
        ImGui::Text("GPU monitoring unavailable");
    }

    ImGui::End();
}

// --------------------------------------------------
// MAIN
// --------------------------------------------------

int main()
{
    const int WIDTH = 1280;
    const int HEIGHT = 720;

    // ==============================================
    // 1. GLFW INITIALIZATION
    // ==============================================

    if (!glfwInit())
        return -1;

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow *window = glfwCreateWindow(
        WIDTH,
        HEIGHT,
        "CUDA Black Hole Simulator",
        nullptr,
        nullptr);

    if (!window)
    {
        glfwTerminate();
        return -1;
    }

    glfwMakeContextCurrent(window);

    // =============================================
    // CAMERA INPUT INITIALIZATION
    // =============================================

    glfwSetInputMode(
        window,
        GLFW_CURSOR,
        GLFW_CURSOR_DISABLED);

    glfwSetCursorPosCallback(
        window,
        mouseCallback);

    glfwSetScrollCallback(
        window,
        scrollCallback);

    glfwSetMouseButtonCallback(window, mouseButtonCallback);

    glfwSwapInterval(1);

    // ==============================================
    // 2. GLAD INITIALIZATION
    // ==============================================

    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress))
    {
        std::cerr << "Failed to initialize GLAD!\n";

        glfwDestroyWindow(window);
        glfwTerminate();

        return -1;
    }

    std::cout << "OpenGL Renderer: "
              << glGetString(GL_RENDERER) << "\n";

    std::cout << "OpenGL Version: "
              << glGetString(GL_VERSION) << "\n";

    glViewport(0, 0, WIDTH, HEIGHT);

    printCUDADevice();

    std::cout << "OpenGL Renderer: "
              << glGetString(GL_RENDERER) << std::endl;

    std::cout << "OpenGL Vendor: "
              << glGetString(GL_VENDOR) << std::endl;

    int renderingDevice = checkGLInterop();
    if (renderingDevice < 0)
    {
        std::cerr << "Failed to select rendering GPU!\n";
        return -1;
    }

    GPUStats gpuStats{};

    bool gpuMonitoringAvailable =
        initializeGPUInfo(renderingDevice, gpuStats);

    runPhysicsValidation();

    // =============================================
    // IMGUI INITIALIZATION
    // =============================================

    IMGUI_CHECKVERSION();

    ImGui::CreateContext();

    ImGuiIO &io = ImGui::GetIO();

    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;

    ImGui::StyleColorsDark();

    ImGui_ImplGlfw_InitForOpenGL(window, true);

    ImGui_ImplOpenGL3_Init("#version 330");

    // ==============================================
    // 3. CREATE SHADER PROGRAM
    // ==============================================

    GLuint screenShader = createShaderProgram(
        "shaders/vertex.glsl",
        "shaders/fragment.glsl");

    if (!screenShader)
    {
        std::cerr << "Failed to create shader program!\n";

        glfwDestroyWindow(window);
        glfwTerminate();

        return -1;
    }

    // ==============================================
    // 4. FULLSCREEN RECTANGLE
    // ==============================================

    float vertices[] =
        {
            // Position          // UV

            -1.0f, 1.0f, 0.0f, 0.0f, 1.0f,
            -1.0f, -1.0f, 0.0f, 0.0f, 0.0f,
            1.0f, -1.0f, 0.0f, 1.0f, 0.0f,

            -1.0f, 1.0f, 0.0f, 0.0f, 1.0f,
            1.0f, -1.0f, 0.0f, 1.0f, 0.0f,
            1.0f, 1.0f, 0.0f, 1.0f, 1.0f};

    GLuint VAO, VBO;

    glGenVertexArrays(1, &VAO);
    glGenBuffers(1, &VBO);

    glBindVertexArray(VAO);

    glBindBuffer(GL_ARRAY_BUFFER, VBO);

    glBufferData(
        GL_ARRAY_BUFFER,
        sizeof(vertices),
        vertices,
        GL_STATIC_DRAW);

    // Position attribute

    glVertexAttribPointer(
        0,
        3,
        GL_FLOAT,
        GL_FALSE,
        5 * sizeof(float),
        (void *)0);

    glEnableVertexAttribArray(0);

    // Texture coordinate attribute

    glVertexAttribPointer(
        1,
        2,
        GL_FLOAT,
        GL_FALSE,
        5 * sizeof(float),
        (void *)(3 * sizeof(float)));

    glEnableVertexAttribArray(1);

    // ==============================================
    // 5. CREATE OPENGL TEXTURE
    // ==============================================

    GLuint cudaTexture;

    glGenTextures(1, &cudaTexture);

    glBindTexture(GL_TEXTURE_2D, cudaTexture);

    glTexImage2D(
        GL_TEXTURE_2D,
        0,
        GL_RGBA8,
        WIDTH,
        HEIGHT,
        0,
        GL_RGBA,
        GL_UNSIGNED_BYTE,
        nullptr);

    glTexParameteri(
        GL_TEXTURE_2D,
        GL_TEXTURE_MIN_FILTER,
        GL_LINEAR);

    glTexParameteri(
        GL_TEXTURE_2D,
        GL_TEXTURE_MAG_FILTER,
        GL_LINEAR);

    glTexParameteri(
        GL_TEXTURE_2D,
        GL_TEXTURE_WRAP_S,
        GL_CLAMP_TO_EDGE);

    glTexParameteri(
        GL_TEXTURE_2D,
        GL_TEXTURE_WRAP_T,
        GL_CLAMP_TO_EDGE);

    // ==============================================
    // 6. REGISTER TEXTURE WITH CUDA
    // ==============================================

    cudaGraphicsResource *cudaResource = nullptr;

    registerTexture(cudaTexture, &cudaResource);

    std::cout << "OpenGL texture registered with CUDA!\n";

    // ==============================================
    // 7. GET TEXTURE UNIFORM LOCATION
    // ==============================================

    glUseProgram(screenShader);

    GLint textureLocation =
        glGetUniformLocation(screenShader, "screenTexture");

    glUniform1i(textureLocation, 0);

    // ==============================================
    // 8. RENDER LOOP
    // ==============================================

    while (!glfwWindowShouldClose(window))
    {

        float currentFrame = glfwGetTime();

        deltaTime = currentFrame - lastFrame;

        lastFrame = currentFrame;

        // =============================================
        // UPDATE GPU STATISTICS
        // =============================================

        static double lastGPUUpdate = 0.0;

        double now = glfwGetTime();

        if (now - lastGPUUpdate >= 0.5)
        {
            if (gpuMonitoringAvailable)
            {
                updateGPUStats(gpuStats);
            }

            lastGPUUpdate = now;
        }

        processInput(window);

        // =============================================
        // CONVERT CAMERA TO CUDA PARAMETERS
        // =============================================

        CameraParams cameraParams;

        cameraParams.position = make_float3(
            camera.Position.x,
            camera.Position.y,
            camera.Position.z);

        cameraParams.forward = make_float3(
            camera.Front.x,
            camera.Front.y,
            camera.Front.z);

        cameraParams.right = make_float3(
            camera.Right.x,
            camera.Right.y,
            camera.Right.z);

        cameraParams.up = make_float3(
            camera.Up.x,
            camera.Up.y,
            camera.Up.z);

        cameraParams.fov = camera.Fov;

        // ------------------------------------------
        // PASS 1: CUDA GENERATES THE IMAGE
        // ------------------------------------------

        renderCUDA(
            cudaResource,
            WIDTH,
            HEIGHT,
            cameraParams);

        // ------------------------------------------
        // PASS 2: OPENGL DISPLAYS THE IMAGE
        // ------------------------------------------

        glBindFramebuffer(GL_FRAMEBUFFER, 0);

        glViewport(0, 0, WIDTH, HEIGHT);

        glClear(GL_COLOR_BUFFER_BIT);

        glUseProgram(screenShader);

        glActiveTexture(GL_TEXTURE0);

        glBindTexture(GL_TEXTURE_2D, cudaTexture);

        glBindVertexArray(VAO);

        glDrawArrays(GL_TRIANGLES, 0, 6);

        // =============================================
        // IMGUI RENDERING
        // =============================================

        ImGui_ImplOpenGL3_NewFrame();

        ImGui_ImplGlfw_NewFrame();

        ImGui::NewFrame();

        renderControlPanel( gpuStats,
    gpuMonitoringAvailable);

        ImGui::Render();

        ImGui_ImplOpenGL3_RenderDrawData(
            ImGui::GetDrawData());

        // ------------------------------------------
        // SWAP BUFFERS
        // ------------------------------------------

        glfwSwapBuffers(window);

        glfwPollEvents();
    }

    // ==============================================
    // 9. CLEANUP
    // ==============================================

    shutdownGPUInfo();

    ImGui_ImplOpenGL3_Shutdown();

    ImGui_ImplGlfw_Shutdown();

    ImGui::DestroyContext();

    unregisterTexture(cudaResource);

    glDeleteTextures(1, &cudaTexture);

    glDeleteBuffers(1, &VBO);

    glDeleteVertexArrays(1, &VAO);

    glDeleteProgram(screenShader);

    glfwDestroyWindow(window);

    glfwTerminate();

    return 0;
}