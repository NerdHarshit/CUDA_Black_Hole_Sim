cmake_minimum_required(VERSION 3.20)

project(BlackHoleSimulator LANGUAGES CXX CUDA)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CUDA_ARCHITECTURES 89)

find_package(OpenGL REQUIRED)
find_package(glfw3 CONFIG REQUIRED)
find_package(glm CONFIG REQUIRED)
find_package(glad CONFIG REQUIRED)
find_package(CUDAToolkit REQUIRED)

add_executable(BlackHoleSimulator
    src/main.cpp
    src/Cuda/renderer.cu 
    src/Camera/Camera.cpp 
)

set_target_properties(BlackHoleSimulator PROPERTIES CUDA_SEPARABLE_COMPILATION ON )



target_link_libraries(BlackHoleSimulator PRIVATE
    glfw
    glm::glm
    glad::glad
    OpenGL::GL
    CUDA::cudart 
)

file(COPY ${CMAKE_SOURCE_DIR}/shaders
     DESTINATION ${CMAKE_BINARY_DIR})