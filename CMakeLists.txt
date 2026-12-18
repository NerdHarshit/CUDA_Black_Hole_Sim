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

# NVIDIA Management Library
set(NVML_ROOT "C:/Program Files/NVIDIA GPU Computing Toolkit/CUDA/v13.2")

find_path(NVML_INCLUDE_DIR
    nvml.h
    PATHS "${NVML_ROOT}/include"
    REQUIRED
)

find_library(NVML_LIBRARY
    NAMES nvml
    PATHS "${NVML_ROOT}/lib/x64"
    REQUIRED
)

add_executable(BlackHoleSimulator
    src/main.cpp

    src/Cuda/renderer.cu 

    src/Camera/Camera.cpp 

    external/imgui/imgui.cpp 
    external/imgui/imgui_draw.cpp 
    external/imgui/imgui_tables.cpp 
    external/imgui/imgui_widgets.cpp 

    external/imgui/backends/imgui_impl_glfw.cpp 
    external/imgui/backends/imgui_impl_opengl3.cpp 

    src/GPU/GPUInfo.cpp
)

set_target_properties(BlackHoleSimulator PROPERTIES CUDA_SEPARABLE_COMPILATION ON )



target_link_libraries(BlackHoleSimulator PRIVATE
    glfw
    glm::glm
    glad::glad
    OpenGL::GL
    CUDA::cudart 
    ${NVML_LIBRARY}
)

target_link_libraries(BlackHoleSimulator PRIVATE
    ${NVML_LIBRARY}
)

target_include_directories(BlackHoleSimulator PRIVATE
    ${NVML_INCLUDE_DIR}
)

target_include_directories(BlackHoleSimulator PRIVATE

    external/imgui
    external/imgui/backends
)

target_include_directories(BlackHoleSimulator PRIVATE
    ${NVML_INCLUDE_DIR}
)

file(COPY ${CMAKE_SOURCE_DIR}/shaders
     DESTINATION ${CMAKE_BINARY_DIR})


# =============================================
# NVIDIA MANAGEMENT LIBRARY
# =============================================

find_path(NVML_INCLUDE_DIR
    nvml.h
    HINTS "${CUDAToolkit_INCLUDE_DIRS}"
    REQUIRED
)

find_library(NVML_LIBRARY
    NAMES nvml
    HINTS
        "${CUDAToolkit_LIBRARY_ROOT}/lib/x64"
        "${CUDAToolkit_ROOT}/lib/x64"
    REQUIRED
)