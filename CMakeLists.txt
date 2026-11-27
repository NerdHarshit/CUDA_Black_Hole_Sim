cmake_minimum_required(VERSION 3.20)

project(BlackHoleSimulator LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(OpenGL REQUIRED)
find_package(glfw3 CONFIG REQUIRED)
find_package(glm CONFIG REQUIRED)
find_package(glad CONFIG REQUIRED)

add_executable(BlackHoleSimulator
    src/main.cpp
)

target_link_libraries(BlackHoleSimulator PRIVATE
    glfw
    glm::glm
    glad::glad
    OpenGL::GL
)

file(COPY ${CMAKE_SOURCE_DIR}/shaders
     DESTINATION ${CMAKE_BINARY_DIR})