#include <iostream>
#include <vector>

#include <glad/glad.h>
#include <GLFW/glfw3.h>

#include <fstream>
#include <sstream>
#include <string>

// shader loading function

std::string loadShader(const std::string &path)
{
    std::ifstream file(path);

    if (!file.is_open())
    {
        std::cerr << "failed to open the shader" << path << std::endl;
        return "";
    }

    std::stringstream buffer;
    buffer << file.rdbuf();

    return buffer.str();
}

// shader compiler function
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
        char infoLog[512];

        glGetShaderInfoLog(shader, 512, nullptr, infoLog);
        std::cerr << "shader compilation failed\n"
                  << infoLog << std::endl;

        glDeleteShader(shader);
        return 0;
    }

    return shader;
}

// shader program and liking

GLuint createShaderProgram()
{

    // loading and compiling both the shaders and checking for errors
    std::string vertexSource = loadShader("shaders/vertex.glsl");
    std::cout << "loaded vertex shader" << std::endl;

    std::string fragmentSource = loadShader("shaders/fragment.glsl");
    std::cout << "loaded vertex shader" << std::endl;

    if (vertexSource.empty() || fragmentSource.empty())
    {
        std::cout << "empty shader string returned" << std::endl;
        return 0;
    }

    GLuint vertexShader = compileShader(GL_VERTEX_SHADER, vertexSource);
    GLuint fragmentShader = compileShader(GL_FRAGMENT_SHADER, fragmentSource);

    if (!vertexShader || !fragmentShader)
    {
        std::cout << "couldnt compile the shaders" << std::endl;

        // discard the other shader as well
        if (vertexShader)
        {
            glDeleteShader(vertexShader);
        }

        if (fragmentShader)
        {
            glDeleteShader(fragmentShader);
        }

        return 0;
    }

    // linking the shaders using a shader program
    GLuint program = glCreateProgram();

    glAttachShader(program, vertexShader);
    glAttachShader(program, fragmentShader);

    glLinkProgram(program);

    GLint success;

    glGetProgramiv(program, GL_LINK_STATUS, &success);
    if (!success)
    {
        char info[512];

        glGetProgramInfoLog(program, 512, nullptr, info);

        std::cerr << "failed to link shaders to program\n"
                  << info << std::endl;

        glDeleteProgram(program);
        program = 0;
    }

    // we can safely discard the shaders once the linking is done since now the code representation needed by gpu is already present in the final executable
    // if the linking was properly done so no need to keep them .
    // keeping them too isnt a big deal its just an optim technique here
    glDeleteShader(vertexShader);
    glDeleteShader(fragmentShader);

    return program;
}

std::vector<unsigned char> createSampleTexture()
{
    const int textureHeight = 512;
    const int textureWidth = 512;

    std::vector<unsigned char> pixels(textureHeight * textureWidth * 4); // Height * width * 4 cause rgba so need 4 values per pixel

    // generate a gradient texture using cpu for now

    for (int y = 0; y < textureHeight; y++)
    {
        for (int x = 0; x < textureWidth; x++)
        {
            int index = (y * textureWidth + x) * 4;

            pixels[index + 0] =
                static_cast<unsigned char>(
                    255.0f * x / textureWidth);

            pixels[index + 1] =
                static_cast<unsigned char>(
                    255.0f * y / textureHeight);

            pixels[index + 2] = 180;

            pixels[index + 3] = 255;
        }
    }

    return pixels;
}

int main()
{
    // init glfw
    if (!glfwInit())
    {
        std::cerr << "failed to init glfw!!" << std::endl;
        return -1;
    }

    // create the window
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow *window = glfwCreateWindow(1280, 720, "texture rendering", nullptr, nullptr);

    if (!window)
    {
        std::cerr << "Failed to create window\n";
        glfwTerminate();
        return -1;
    }

    glfwMakeContextCurrent(window);

    // init the glad
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress))
    {
        std::cerr << "GLad init failed" << std::endl;
        glfwTerminate();
        return -1;
    }

    std::cout << "renderer: " << glGetString(GL_RENDERER) << std::endl;

    glViewport(0, 0, 1280, 720);

    // call the shader program method to load compile and link the shaders
    GLuint shaderProgram = createShaderProgram();

    if (!shaderProgram)
    {
        std::cerr << "Failed to create shader program\n";
        glfwTerminate();
        return -1;
    }

    // defining the vertices
    float vertices[] = {// Position              // Texture coordinates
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

    // enabling the access for the vertex and texture attributes for the points
    // position attribute
    glVertexAttribPointer(
        0, 3, GL_FLOAT, GL_FALSE,
        5 * sizeof(float),
        (void *)0);

    glEnableVertexAttribArray(0);

    // texture coordinate attribute

    glVertexAttribPointer(
        1, 2, GL_FLOAT, GL_FALSE,
        5 * sizeof(float),
        (void *)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);

    // creating a sample texture on the cpu
    std::vector<unsigned char> pixData;
    pixData = createSampleTexture();

    GLuint texture;

    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);

    glTexImage2D(
        GL_TEXTURE_2D,
        0,
        GL_RGBA8,
        512, 512, // texture height and width ,
        0,
        GL_RGBA,
        GL_UNSIGNED_BYTE,
        pixData.data());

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

    // rendering loop
    // glUseProgram(shaderProgram);

    // glUniform1i(glGetUniformLocation(shaderProgram,"screenTexture"),0);

    glUseProgram(shaderProgram);

    int textureLocation =
        glGetUniformLocation(shaderProgram, "screenTexture");

    std::cout << "Texture uniform location: "
              << textureLocation << std::endl;

    glUniform1i(textureLocation, 0);

    while (!glfwWindowShouldClose(window))
    {
        glClearColor(0.02f, 0.02f, 0.04f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);

        // activate texture unit 0

        glActiveTexture(GL_TEXTURE0);

        glBindTexture(GL_TEXTURE_2D, texture);

        // draw triangle

        glBindVertexArray(VAO);
        glDrawArrays(GL_TRIANGLES, 0, 6);

        glfwSwapBuffers(window);

        glfwPollEvents();
    }

    // cleanup
    glDeleteTextures(1, &texture);

    glDeleteBuffers(1, &VBO);

    glDeleteVertexArrays(1, &VAO);

    glDeleteProgram(shaderProgram);

    glfwDestroyWindow(window);

    glfwTerminate();

    return 0;
}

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