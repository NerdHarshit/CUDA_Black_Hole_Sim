# Handoff --- CUDA + OpenGL Black Hole Simulator

## 1. Purpose and project-management direction

Continue the existing **CUDA + OpenGL Black Hole Simulator** from its
current state. The goal is to build the actual simulator, not to keep
creating unrelated graphics or CUDA mini-projects.

The user wants collaborative, educational, incremental guidance, but the
project should now converge quickly on the main deliverable.

**Important instruction: reduce the number of long mini-experiments.**
Debugging has taught useful lessons, but do not introduce extra demos or
detours unless they directly unblock the simulator or teach a concept
that will immediately be used in it.

If the essential CUDA, OpenGL, C++, and physics foundations are already
covered, proceed with the remaining necessary theory and start building
the black-hole renderer.

## 2. Ultimate project goal

Build a visually compelling black-hole simulator using: - **CUDA** for
computationally intensive per-pixel ray tracing and numerical
calculations. - **OpenGL** for texture presentation, shaders, and
eventual visual post-processing. - **C++** for application structure,
resource management, and integration. - **Physics** for Schwarzschild
black-hole geometry, photon trajectories, gravitational lensing, and the
event horizon.

The immediate target is a Schwarzschild black-hole visualization.
Progress toward physically motivated ray paths and recognizable
gravitational lensing rather than stopping at a procedural visual
effect.

## 3. Current environment

-   OS: Windows.
-   GPU: NVIDIA GeForce RTX 4050 Laptop GPU.
-   Compute capability: 8.9.
-   Dedicated GPU memory reported by CUDA: 6.00 GB.
-   CUDA Toolkit: 13.2.
-   Compiler/toolchain: MSVC 2019 Build Tools, CMake, NMAKE.
-   OpenGL: 3.3 core context.
-   Dependencies: GLFW, GLAD, GLM, OpenGL, CUDA Runtime.
-   Build system: CMake.
-   Project folder: `C:\Users\HARSHIT\Desktop\BlackHoleSimulator`.
-   Executable used in the latest successful run:
    `.\build\BlackHoleSimulator.exe`.

The folder was renamed from `Black Hole Simulator` to
`BlackHoleSimulator` earlier to avoid path-related NVCC/MSVC build
issues.

## 4. GPU-selection fix --- critical context

The laptop has hybrid graphics. Initially: - CUDA detected the NVIDIA
RTX 4050. - OpenGL created its context on Intel UHD Graphics. -
CUDA--OpenGL interop failed during resource mapping with
`invalid resource handle`.

The executable path had changed after the project folder rename, so the
new executable had not been selected in Windows' per-app graphics
preference.

The issue was resolved by:

1.  Adding the **current executable** (`build\BlackHoleSimulator.exe`)
    to Windows Settings → System → Display → Graphics.
2.  Selecting **High performance --- NVIDIA GeForce RTX 4050**.
3.  Adding the following NVIDIA Optimus selection hint in `main.cpp`:

``` cpp
#ifdef _WIN32
#include <windows.h>

extern "C" {
    __declspec(dllexport) unsigned long NvOptimusEnablement = 0x00000001;
}
#endif
```

Do not remove this without a reason. If the executable path changes
again, verify that Windows Graphics preferences target the new
executable.

### Successful diagnostic output

``` text
OpenGL Renderer: NVIDIA GeForce RTX 4050 Laptop GPU/PCIe/SSE2
OpenGL Version: 3.3.0 NVIDIA 610.91
CUDA Devices Found: 1
Device 0: NVIDIA GeForce RTX 4050 Laptop GPU
Compute Capability: 8.9
Total Global Memory: 6.00 GB
OpenGL Renderer: NVIDIA GeForce RTX 4050 Laptop GPU/PCIe/SSE2
OpenGL Vendor: NVIDIA Corporation
CUDA devices associated with OpenGL: 1
Interop Device: NVIDIA GeForce RTX 4050 Laptop GPU
OpenGL texture registered with CUDA!
```

This confirms CUDA detects the RTX 4050, OpenGL uses the RTX 4050, and
the CUDA device associated with the OpenGL context is the RTX 4050.

The user also observed visible NVIDIA GPU activity and a
smoother-looking texture after this fix.

**Do not assume full rendering stability solely from this log.** It
confirms device association and registration, but the next chat should
first verify that mapping, surface creation, kernel execution,
synchronization, and unmapping all succeed continuously.

## 5. Current architecture

The intended pipeline:

``` text
CPU / C++ application
        |
        v
GLFW creates OpenGL context
        |
        v
OpenGL creates RGBA texture
        |
        v
CUDA registers OpenGL texture
        |
        v
CUDA maps graphics resource
        |
        v
Obtain CUDA array
        |
        v
Create CUDA surface object
        |
        v
CUDA kernel computes/writes pixels
        |
        v
Destroy surface object
        |
        v
Unmap graphics resource
        |
        v
OpenGL shader samples texture
        |
        v
Fullscreen quad displays result
```

The current CUDA gradient kernel is only a bring-up test. The next major
implementation should replace it with black-hole ray tracing.

## 6. Current source/project organization

CMake currently uses this general configuration:

``` cmake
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
    src/cuda/renderer.cu
)

set_target_properties(BlackHoleSimulator PROPERTIES
    CUDA_SEPARABLE_COMPILATION ON
)

target_link_libraries(BlackHoleSimulator PRIVATE
    glfw
    glm::glm
    glad::glad
    OpenGL::GL
    CUDA::cudart
)

file(COPY ${CMAKE_SOURCE_DIR}/shaders DESTINATION ${CMAKE_BINARY_DIR})
```

The actual CUDA source directory casing in the latest compiler error was
`src\Cuda\renderer.cu`; verify the real directory spelling before
changing CMake paths. Windows is usually case-insensitive, but keep the
project's actual names consistent.

### `main.cpp`

Responsibilities: - GLFW initialization and window creation. - GLAD
initialization. - OpenGL renderer/vendor/version diagnostics. - Shader
compilation and linking. - Fullscreen quad VAO/VBO setup. - OpenGL
texture creation. - CUDA interop function declarations and calls. -
Drawing the CUDA-written texture through the screen shader. - Resource
cleanup in the correct order.

The NVIDIA Optimus export described above is included near the top of
`main.cpp`.

CUDA headers can be included from `.cpp` files when the file calls CUDA
Runtime APIs. The `.cu` extension is needed for CUDA device code such as
`__global__` kernels.

### `renderer.cu`

Responsibilities: - CUDA/OpenGL interop registration. -
Mapping/unmapping the graphics resource. - Obtaining the CUDA array. -
Creating/destroying the CUDA surface object. - CUDA kernel
implementation and launch. - CUDA error reporting.

The kernel declaration must appear before a host function that launches
it:

``` cpp
__global__ void generateGradient(
    cudaSurfaceObject_t surface,
    int width,
    int height
);
```

The kernel itself is defined later in the same `.cu` file.

The C-linkage host functions exposed to `main.cpp` are declared using an
`#ifdef __cplusplus` / `extern "C"` block. `generateGradient` itself
does not need C linkage because it is launched within `renderer.cu`.

### Existing OpenGL shaders

-   `vertex.glsl`: fullscreen quad vertex shader, with position at
    attribute location 0 and texture coordinates at attribute location
    1.
-   `fragment.glsl`: samples `uniform sampler2D screenTexture` using
    interpolated texture coordinates.
-   Earlier experiments also created procedural and Gaussian blur
    shaders and two FBOs. Those are part of the OpenGL foundation, but
    the most recent interop test intentionally bypassed the FBO/blur
    chain to isolate CUDA texture output.

Keep the existing shader/FBO/blur work available. Do not delete it;
reintroduce post-processing when useful for the black-hole image.

## 7. Current CUDA kernel and pixel format

The initial kernel generates a gradient and writes to a CUDA surface.

The OpenGL texture is expected to use an RGBA8-compatible layout, and
CUDA writes `uchar4` pixels. The surface write uses byte offset
`x * sizeof(uchar4)` and row coordinate `y`.

A typical launch uses 16×16 threads per block:

``` cpp
dim3 blockSize(16, 16);

dim3 gridSize(
    (width + blockSize.x - 1) / blockSize.x,
    (height + blockSize.y - 1) / blockSize.y
);

generateGradient<<<gridSize, blockSize>>>(
    surface, width, height
);
```

The kernel must actually be launched; registering a texture without
launching a kernel does not write pixels.

The CUDA graphics resource registration must use a flag compatible with
surface writes:

``` cpp
cudaGraphicsRegisterFlagsSurfaceLoadStore
```

Do not revert to `cudaGraphicsRegisterFlagsWriteDiscard` alone for a
surface-writing implementation.

## 8. Error handling

A `CUDA_CHECK` macro was added during debugging. It prints the CUDA
error string and source line and returns from the current function on
failure.

The user previously saw `CUDA ERROR: invalid resource handle` while
OpenGL was on Intel and CUDA was on NVIDIA. The GPU-selection fix
subsequently associated both APIs with the RTX 4050.

The current error macro is suitable for initial diagnostics but may
return early without cleaning up mapped resources or surface objects.
Once the pipeline is confirmed working, improve it so cleanup occurs
correctly on failures.

For each frame, check: 1. `cudaGraphicsMapResources` 2.
`cudaGraphicsSubResourceGetMappedArray` 3. `cudaCreateSurfaceObject` 4.
Kernel launch followed by `cudaGetLastError` 5. `cudaDeviceSynchronize`
(acceptable for initial correctness, though it serializes work) 6.
`cudaDestroySurfaceObject` 7. `cudaGraphicsUnmapResources`

Avoid printing the same error every frame indefinitely. On a fatal
interop error, stop or disable rendering and report it once.

## 9. What has already been learned / done

Do not repeat these topics unless a concrete issue requires it.

### CUDA

-   CUDA project setup and compilation with CMake.
-   Kernel launch syntax and 2D thread/block indexing.
-   CUDA runtime use from C++.
-   CUDA surface objects and `surf2Dwrite`.
-   CUDA/OpenGL resource registration and mapping basics.
-   Device discovery and diagnostics.
-   Error checking using CUDA Runtime API.

### OpenGL

-   GLFW context creation.
-   GLAD initialization.
-   Shader compilation/linking.
-   Fullscreen quad with VAO/VBO.
-   Texture creation and sampling.
-   Framebuffer objects (FBOs).
-   Procedural fragment shader experiments.
-   Gaussian blur using horizontal and vertical passes.
-   CUDA-produced texture displayed through an OpenGL shader.

### C++ / build system

-   CMake with C++ and CUDA enabled.
-   MSVC/NVCC build integration.
-   C++ linkage (`extern "C"`).
-   Forward declarations.
-   Separating `.cpp` application code from `.cu` kernel code.

### Debugging lessons

-   Distinguish IntelliSense errors from actual compiler errors.
-   Confirm the CUDA kernel launch is present.
-   Confirm the OpenGL context GPU, not just CUDA device discovery.
-   Verify Windows per-executable GPU preferences after moving/renaming
    an executable.
-   CUDA and OpenGL interoperability must be associated with the same
    GPU for this design.

## 10. Immediate next steps

### Step A --- Final stability check (short, not another experiment)

Ask the user to confirm: - The gradient stays visible continuously. -
The window runs for 30--60 seconds without crashing. - There are no
repeated CUDA errors. - NVIDIA activity is visible.

If necessary, add concise error reporting around map, surface creation,
kernel launch, synchronization, and unmap.

Do not spend a long time benchmarking the gradient or tuning its
performance. It is only an interop validation.

### Step B --- Transition directly to the black-hole renderer

The next substantial work should be the first physically motivated
Schwarzschild ray-tracing implementation.

Before coding, explain only the physics and numerical method required
for the first working version. Avoid a broad general-relativity lecture.

A sensible progression: 1. Define the camera and image-plane ray for
each pixel. 2. Define black-hole parameters and units, including
Schwarzschild radius. 3. Explain the Schwarzschild metric only as needed
to derive photon trajectory equations. 4. Implement a first-order
numerical integration method for photon paths (for example, an
appropriate Runge--Kutta method) in CUDA. 5. Determine whether each ray
escapes, intersects the event horizon, or bends around the black hole.
6. Map ray outcomes to a simple visual background/star field. 7.
Validate lensing geometry and improve the visual output. 8. Add an
accretion disk and more advanced shading only after basic ray tracing
works. 9. Restore useful OpenGL post-processing such as the existing
blur pipeline if it improves the result.

Choose the mathematical formulation and coordinate choices deliberately
before implementation. Keep units and sign conventions explicit. Do not
present a physically inaccurate shortcut as a Schwarzschild solution.

### Step C --- Keep the project focused

The user explicitly wants fewer lengthy mini-experiments. Apply this
rule: - Every new concept should directly support the black-hole
simulator. - Prefer small tests embedded in the real renderer over
separate toy projects. - Teach theory just before it is needed. - Do not
revisit completed CUDA/OpenGL foundations. - Do not expand into
unrelated graphics APIs, elaborate engine architecture, or optional
optimizations prematurely. - Prioritize a working end-to-end black-hole
image over polishing infrastructure.

## 11. Collaboration style

The user likes to understand why code works and prefers incremental
development over unexplained code dumps.

For each major step: 1. State the immediate objective. 2. Explain the
essential theory briefly but accurately. 3. Show relevant code changes.
4. Explain the new/important lines. 5. Give a focused test and expected
result. 6. Debug only failures that block the next milestone.

Be encouraging but technically precise. Do not claim the black-hole
simulator is already working; the current achievement is the
CUDA--OpenGL interoperability foundation.

## 12. Definition of the next milestone

The next meaningful milestone is **a first recognizable Schwarzschild
black-hole rendering generated by CUDA and displayed through the
existing OpenGL texture pipeline**.

The gradient is not the goal. It has served its purpose. Move toward the
black hole.
