#include <iostream>
#include <vector>
#include <fstream>
#include <sstream>
#include <string>

#include <glad/glad.h>
#include <GLFW/glfw3.h>

// --------------------------------------------------
// Shader loader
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
// Shader compilation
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
// Shader program creation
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

    glDetachShader(program, vertexShader);
    glDetachShader(program, fragmentShader);

    glDeleteShader(vertexShader);
    glDeleteShader(fragmentShader);

    return program;
}

// --------------------------------------------------
// Main
// --------------------------------------------------

int main()
{
    const int WIDTH = 1280;
    const int HEIGHT = 720;

    // GLFW initialization

    if (!glfwInit())
        return -1;

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow *window = glfwCreateWindow(
        WIDTH, HEIGHT,
        "Framebuffer Experiment",
        nullptr, nullptr);

    if (!window)
    {
        glfwTerminate();
        return -1;
    }

    glfwMakeContextCurrent(window);

    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress))
    {
        glfwTerminate();
        return -1;
    }

    std::cout << "Renderer: "
              << glGetString(GL_RENDERER) << "\n";

    glViewport(0, 0, WIDTH, HEIGHT);

    // --------------------------------------------------
    // Create shader programs
    // --------------------------------------------------

    GLuint screenShader = createShaderProgram(
        "shaders/vertex.glsl",
        "shaders/fragment.glsl");

    GLuint proceduralShader = createShaderProgram(
        "shaders/vertex.glsl",
        "shaders/procedural.glsl");

    GLuint blurShader = createShaderProgram(
        "shaders/vertex.glsl",
        "shaders/blur.glsl");

    if (!screenShader || !proceduralShader || !blurShader)
    {
        glfwTerminate();
        return -1;
    }

    // --------------------------------------------------
    // Fullscreen rectangle
    // --------------------------------------------------

    float vertices[] =
        {
            // Position              // UV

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

    glVertexAttribPointer(
        0, 3, GL_FLOAT, GL_FALSE,
        5 * sizeof(float), (void *)0);

    glEnableVertexAttribArray(0);

    glVertexAttribPointer(
        1, 2, GL_FLOAT, GL_FALSE,
        5 * sizeof(float),
        (void *)(3 * sizeof(float)));

    glEnableVertexAttribArray(1);

    // --------------------------------------------------
    // Create framebuffer texture
    // --------------------------------------------------

    GLuint framebufferTexture;

    glGenTextures(1, &framebufferTexture);

    glBindTexture(GL_TEXTURE_2D, framebufferTexture);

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

    // --------------------------------------------------
    // Create framebuffer object
    // --------------------------------------------------

    GLuint FBO;

    glGenFramebuffers(1, &FBO);

    glBindFramebuffer(GL_FRAMEBUFFER, FBO);

    glFramebufferTexture2D(
        GL_FRAMEBUFFER,
        GL_COLOR_ATTACHMENT0,
        GL_TEXTURE_2D,
        framebufferTexture,
        0);

    // Check framebuffer completeness

    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
    {
        std::cerr << "Framebuffer is incomplete!\n";
        return -1;
    }

    std::cout << "Framebuffer created successfully!\n";

    // Return to default framebuffer

    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    // make the second framebuffer object!
    //  --------------------------------------------------
    // Create second framebuffer and texture
    // --------------------------------------------------

    GLuint FBO2;
    GLuint framebufferTexture2;

    glGenFramebuffers(1, &FBO2);
    glGenTextures(1, &framebufferTexture2);

    glBindTexture(GL_TEXTURE_2D, framebufferTexture2);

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

    glBindFramebuffer(GL_FRAMEBUFFER, FBO2);

    glFramebufferTexture2D(
        GL_FRAMEBUFFER,
        GL_COLOR_ATTACHMENT0,
        GL_TEXTURE_2D,
        framebufferTexture2,
        0);

    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
    {
        std::cerr << "Second framebuffer is incomplete!\n";
    }

    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    // --------------------------------------------------
    // Render loop
    // --------------------------------------------------

    // --------------------------------------------------
    // Render loop
    // --------------------------------------------------

    while (!glfwWindowShouldClose(window))
    {
        // ==============================================
        // PASS 1: Generate procedural image into FBO1
        // ==============================================

        glBindFramebuffer(GL_FRAMEBUFFER, FBO);

        glViewport(0, 0, WIDTH, HEIGHT);

        glClear(GL_COLOR_BUFFER_BIT);

        glUseProgram(proceduralShader);

        glBindVertexArray(VAO);

        glDrawArrays(GL_TRIANGLES, 0, 6);

        // ==============================================
        // PASS 2: Horizontal blur -> FBO2
        // ==============================================

        glBindFramebuffer(GL_FRAMEBUFFER, FBO2);

        glClear(GL_COLOR_BUFFER_BIT);

        glUseProgram(blurShader);

        glActiveTexture(GL_TEXTURE0);

        glBindTexture(GL_TEXTURE_2D, framebufferTexture);

        glUniform1i(
            glGetUniformLocation(blurShader, "screenTexture"),
            0);

        glUniform1i(
            glGetUniformLocation(blurShader, "horizontal"),
            GL_TRUE);

        glBindVertexArray(VAO);

        glDrawArrays(GL_TRIANGLES, 0, 6);

        // ==============================================
        // PASS 3: Vertical blur -> Default framebuffer
        // ==============================================

        glBindFramebuffer(GL_FRAMEBUFFER, 0);

        glViewport(0, 0, WIDTH, HEIGHT);

        glClear(GL_COLOR_BUFFER_BIT);

        glUseProgram(blurShader);

        glActiveTexture(GL_TEXTURE0);

        glBindTexture(GL_TEXTURE_2D, framebufferTexture2);

        glUniform1i(
            glGetUniformLocation(blurShader, "screenTexture"),
            0);

        glUniform1i(
            glGetUniformLocation(blurShader, "horizontal"),
            GL_FALSE);

        glBindVertexArray(VAO);

        glDrawArrays(GL_TRIANGLES, 0, 6);

        glfwSwapBuffers(window);

        glfwPollEvents();
    }

    // --------------------------------------------------
    // Cleanup
    // --------------------------------------------------

    glDeleteFramebuffers(1, &FBO);

    glDeleteTextures(1, &framebufferTexture);

    glDeleteBuffers(1, &VBO);

    glDeleteVertexArrays(1, &VAO);

    glDeleteProgram(screenShader);
    glDeleteProgram(proceduralShader);

    glDeleteFramebuffers(1, &FBO2);

    glDeleteTextures(1, &framebufferTexture2);

    glDeleteProgram(blurShader);

    glfwDestroyWindow(window);

    glfwTerminate();

    return 0;
}

/*
blur shader
#version 330 core

in vec2 TexCoord;

out vec4 FragColor;

uniform sampler2D screenTexture;
uniform bool horizontal;

void main()
{
    vec2 texelSize = 1.0 / vec2(textureSize(screenTexture, 0));

    float weights[5] = float[](
        0.227027,
        0.1945946,
        0.1216216,
        0.054054,
        0.016216
    );

    vec3 result = texture(screenTexture, TexCoord).rgb
                  * weights[0];

    for(int i = 1; i < 5; i++)
    {
        vec2 offset;

        if(horizontal)
            offset = vec2(texelSize.x * i, 0.0);
        else
            offset = vec2(0.0, texelSize.y * i);

        result += texture(
            screenTexture,
            TexCoord + offset
        ).rgb * weights[i];

        result += texture(
            screenTexture,
            TexCoord - offset
        ).rgb * weights[i];
    }

    FragColor = vec4(result, 1.0);
}
*/

/*
fragment shader
#version 330 core

in vec2 TexCoord;

out vec4 FragColor;

uniform sampler2D screenTexture;

void main()
{
    FragColor = texture(screenTexture, TexCoord);
}
*/

/*
procedural shader

#version 330 core

in vec2 TexCoord;

out vec4 FragColor;

void main(){
    float r = TexCoord.x;
    float g = TexCoord.y;
    float b = 0.5+ 0.5* sin(TexCoord.x * 20.0);

    FragColor = vec4(r,g,b,1.0);
}

*/

/*
vertex shader

#version 330 core

layout(location = 0) in vec3 aPos;
layout(location = 1) in vec2 aTexCoord;

out vec2 TexCoord;

void main()
{
    gl_Position = vec4(aPos, 1.0);

    TexCoord = aTexCoord;
}

*/