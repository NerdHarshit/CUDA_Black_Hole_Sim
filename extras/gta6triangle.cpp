#include <iostream>
#include <fstream>
#include <sstream>
#include <string>

#include <glad/glad.h>
#include <GLFW/glfw3.h>

// this function reads the shader .glsl files from their paths and returns their contents as a string
#include <filesystem>

std::string loadShader(const char* path)
{
    std::filesystem::path shaderPath =
        std::filesystem::current_path() / path;

    std::ifstream file(shaderPath);

    if (!file.is_open())
    {
        std::cerr << "Cannot open shader: "
                  << shaderPath << std::endl;

        return "";
    }

    std::stringstream buffer;
    buffer << file.rdbuf();

    std::cout << "Loaded shader: "
              << shaderPath << std::endl;

    return buffer.str();
}

unsigned int compileShader(unsigned int type, const char *source)
{

    unsigned int shader = glCreateShader(type);

    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);

    int success;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &success);

    if (!success)
    {
        char infolog[512];
        glGetShaderInfoLog(shader, 512, nullptr, infolog);

        std::cerr << "shader compilation error :\n"
                  << infolog << std::endl;
    }
    else
    {
        std::cout << "shader compilation successfull" << std::endl;
    }

    return shader;
}

int main()
{

    if (!glfwInit())
    {
        std::cout << "glfw init failed!" << std::endl;
        return -1;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow *window = glfwCreateWindow(
        1280, 720, "opengl triangle redering", nullptr, nullptr);

    if (!window)
    {
        std::cout << "window creation failed" << std::endl;
        glfwTerminate();
        return -1;
    }

    glfwMakeContextCurrent(window);
    if(!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress))
    {
        std::cout<<"failed to initialize GLAD"<<std::endl;
        glfwTerminate();
        return -1;
    }

    glViewport(0,0,1280,720);

    // vertex data
    /*float vertices[] = {
        -0.5f, -0.5f,
        0.5f, -0.5f,
        0.0f, 0.5f};*/
    
     float vertices[] = { //inverted triangle 
        -0.5f, 0.5f,
        0.5f, 0.5f,
        0.0f, -0.5f};

    // create VAO and VBO

    unsigned int VAO, VBO;

    glGenVertexArrays(1, &VAO);
    glGenBuffers(1, &VBO);

    glBindVertexArray(VAO);

    glBindBuffer(GL_ARRAY_BUFFER, VBO);

    glBufferData(
        GL_ARRAY_BUFFER,
        sizeof(vertices),
        vertices,
        GL_STATIC_DRAW);

    // config vertex attributes
    glVertexAttribPointer(
        0,
        2,
        GL_FLOAT,
        GL_FALSE,
        2 * sizeof(float),
        (void *)0);

    glEnableVertexAttribArray(0);

    // load the shaders
    std::string vertexSource = loadShader("shaders/vertex.glsl");
    std::string fragmentSource = loadShader("shaders/fragment.glsl");

    if (vertexSource.empty() || fragmentSource.empty())
    {
        std::cerr << "ERROR: Shader source is empty!" << std::endl;
        return -1;
    }

    unsigned int vertexShader = compileShader(
        GL_VERTEX_SHADER,
        vertexSource.c_str());

    unsigned int fragmentShader = compileShader(
        GL_FRAGMENT_SHADER,
        fragmentSource.c_str());

    if (vertexShader == 0 || fragmentShader == 0)
    {
        std::cerr << "ERROR: Shader compilation failed!" << std::endl;
        return -1;
    }

    // link shaders into the program

    unsigned int shaderProgram = glCreateProgram();

    glAttachShader(shaderProgram, vertexShader);
    glAttachShader(shaderProgram, fragmentShader);

    glLinkProgram(shaderProgram);

    int success;

    glGetProgramiv(shaderProgram, GL_LINK_STATUS, &success);

    if (!success)
    {
        char infoLog[512];

        glGetProgramInfoLog(
            shaderProgram,
            512,
            nullptr,
            infoLog);

        std::cerr << "SHADER LINKING FAILED:\n"
                  << infoLog << std::endl;
    }
    else
    {
        std::cout << "Shader program linked successfully!"
                  << std::endl;
    }

    glDeleteShader(vertexShader);
    glDeleteShader(fragmentShader);

    // rendering loop

    while (!glfwWindowShouldClose(window))
    {
        if (glfwGetKey(window, GLFW_KEY_SPACE) == GLFW_PRESS)
        {
            glfwSetWindowShouldClose(window, true);
        }

        glClearColor(0.02f, 0.02f, 0.08f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);

        glUseProgram(shaderProgram);

        glBindVertexArray(VAO);

        glDrawArrays(GL_TRIANGLES, 0, 3);

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    // cleanup
    glDeleteProgram(shaderProgram);

    glDeleteVertexArrays(1, &VAO);
    glDeleteBuffers(1, &VBO);

    glfwDestroyWindow(window);
    glfwTerminate();

    return 0;
}

/*
//#version 330 core

//layout(location=0) in vec2 aPos;

//void main(){
    //gl_Position = vec4(aPos,0.0,1.0);
//}

#version 330 core
layout (location = 0) in vec3 aPos;

out vec3 localPos; // Send the (x, y, z) coordinate to the Rasterizer

void main()
{
    gl_Position = vec4(aPos, 1.0);
    localPos = aPos; // The Rasterizer will smoothly interpolate (x, y) for every pixel!
}
*/

/*
//fragment shader
//#version 330 core

//out vec4 FragColor;

//void main(){
    //FragColor = vec4(0.1,0.7,1.0,1.0);
//}

#version 330 core
out vec4 FragColor;
in vec3 localPos;

void main()
{
    // 1. Define your 3 colors
    vec3 color1 = vec3(101, 92, 209)/255.0; // Purple
    vec3 color2 = vec3(223, 45, 207)/255.0; //pink
    vec3 color3 = vec3(247,188, 111)/255.0; //yellow

    // Normalize Y from [-0.5, 0.5] to [0.0, 1.0] across the triangle
    float t = clamp(localPos.y + 0.5, 0.0, 1.0);

    // 2. Define two separate gradient factors (0.0 to 1.0)
    // First half of the gradient: runs from t = 0.0 to t = 0.5
    float factor1 = clamp(t * 2.0, 0.0, 1.0);
    
    // Second half of the gradient: runs from t = 0.5 to t = 1.0
    float factor2 = clamp((t - 0.5) * 2.0, 0.0, 1.0);

    // 3. Chain the two mix() calls
    vec3 firstBlend = mix(color1, color2, factor1);
    vec3 finalColor = mix(firstBlend, color3, factor2);

    FragColor = vec4(finalColor, 1.0);
}
*/
