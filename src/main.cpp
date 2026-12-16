#include <iostream>
#include <fstream>
#include <sstream>
#include <string>

#ifdef _WIN32
#include <windows.h>
extern "C" {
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
    int height);

extern "C" void unregisterTexture(
    cudaGraphicsResource *resource);

extern "C" void printCUDADevice();

extern "C" void checkGLInterop();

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

    checkGLInterop();

    runPhysicsValidation();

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
        // ------------------------------------------
        // PASS 1: CUDA GENERATES THE IMAGE
        // ------------------------------------------

        renderCUDA(
            cudaResource,
            WIDTH,
            HEIGHT);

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

        // ------------------------------------------
        // SWAP BUFFERS
        // ------------------------------------------

        glfwSwapBuffers(window);

        glfwPollEvents();
    }

    // ==============================================
    // 9. CLEANUP
    // ==============================================

    unregisterTexture(cudaResource);

    glDeleteTextures(1, &cudaTexture);

    glDeleteBuffers(1, &VBO);

    glDeleteVertexArrays(1, &VAO);

    glDeleteProgram(screenShader);

    glfwDestroyWindow(window);

    glfwTerminate();

    return 0;
}