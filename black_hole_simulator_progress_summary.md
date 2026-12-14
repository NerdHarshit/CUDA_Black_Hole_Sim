# Black Hole Simulator --- CUDA--OpenGL Integration Milestone

## Project context

The long-term goal is a visually compelling black-hole simulator using
**CUDA for computationally intensive ray tracing** and **OpenGL for
presentation**. The intended destination is a Schwarzschild black-hole
visualization with gravitational lensing and photon trajectories---not a
collection of disconnected graphics experiments.

This milestone moves the project from learning CUDA and OpenGL
separately to connecting them in one GPU-resident rendering pipeline.

## Objective

Make a CUDA kernel write pixels directly into an OpenGL texture, then
display that texture on a fullscreen quad.

The intended path:

1.  OpenGL creates a texture.
2.  CUDA registers it as a graphics resource.
3.  CUDA maps the resource and obtains its underlying CUDA array.
4.  A CUDA surface object is created from that array.
5.  A CUDA kernel writes pixel data into the surface.
6.  CUDA unmaps the resource.
7.  OpenGL samples and displays the texture.

This is the foundation for the eventual black-hole renderer: CUDA
calculates each output pixel while OpenGL handles presentation.

## Challenges and debugging journey

### 1. CUDA headers in a `.cpp` file

The project uses `main.cpp` for application/OpenGL setup and
`renderer.cu` for CUDA kernels and interop implementation. Visual Studio
IntelliSense complained that `main.cpp` could not find CUDA headers such
as `cuda_runtime.h` and `cuda_gl_interop.h`.

The important lesson: a `.cpp` file **can include CUDA runtime headers
and call CUDA Runtime APIs**. The `.cu` extension is needed for CUDA
device code such as `__global__` kernels, not every file that interacts
with CUDA. The project already linked the CUDA runtime through CMake, so
the right approach was to verify CMake configuration and distinguish
IntelliSense warnings from actual compiler failures---not rename
`main.cpp`.

### 2. C++ linkage and kernel declaration order

Host functions exposed from `renderer.cu` to `main.cpp` use `extern "C"`
declarations, wrapped in an `#ifdef __cplusplus` block. GLAD was
included so OpenGL types were known.

A compile error later reported `generateGradient` as undefined because
the kernel launch appeared before the compiler had seen its declaration.
A forward declaration for the `__global__` kernel was added before the
host function that launches it.

Keep these concepts distinct: - `extern "C"` controls C++ name mangling
for host functions exposed to the C++ application. - `__global__`
identifies a CUDA kernel callable from host code and executed on the
GPU. - The gradient kernel itself does not need C linkage because it is
launched inside `renderer.cu`.

### 3. The kernel launch was initially missing

The code registered the OpenGL texture, but the actual launch had been
omitted:

``` cpp
generateGradient<<<gridSize, blockSize>>>(surface, width, height);
```

Without that launch, the kernel never executed and wrote no pixels.
Registering a texture alone does not produce an image; the kernel launch
performs the GPU computation.

### 4. The major issue: Windows selected the integrated GPU

Initial diagnostics showed:

``` text
OpenGL Renderer: Intel(R) UHD Graphics
OpenGL Vendor: Intel
CUDA Devices Found: 1
Device 0: NVIDIA GeForce RTX 4050 Laptop GPU
Compute Capability: 8.9
Total Global Memory: 6.00 GB
```

CUDA detected the RTX 4050, but OpenGL created its context on Intel UHD
Graphics. CUDA--OpenGL interoperability was therefore being attempted
across different GPUs. Registration appeared to succeed, but mapping
failed with `invalid resource handle`. `cudaGLGetDevices()` also failed
while the OpenGL context was on Intel.

The key lesson: CUDA detecting an NVIDIA device does not mean the OpenGL
context belongs to that device. Both APIs need to be associated with the
same GPU for this interop design.

### 5. Fixing GPU selection on Windows

The project folder had been renamed from `Black Hole Simulator` to
`BlackHoleSimulator` to avoid path-related NVCC/MSVC build issues. This
changed the executable path. Windows' per-app graphics preference still
referred to the old executable, so the new executable was running on the
integrated GPU.

The issue was resolved by: - Adding the **new executable path**
(`BlackHoleSimulator.exe` inside the build directory) to Windows
Settings → System → Display → Graphics. - Selecting **High performance
--- NVIDIA GeForce RTX 4050**. - Adding NVIDIA's Optimus GPU-selection
hint to `main.cpp`:

``` cpp
#ifdef _WIN32
#include <windows.h>
extern "C" {
    __declspec(dllexport) unsigned long NvOptimusEnablement = 0x00000001;
}
#endif
```

This is an NVIDIA-specific GPU-selection hint. The Windows graphics
preference was also updated for the new executable path.

## What we achieved

The successful diagnostic output:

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

This confirms: - CUDA detects the RTX 4050. - OpenGL is using the RTX
4050. - `cudaGLGetDevices()` reports the RTX 4050 as associated with the
current OpenGL context. - The OpenGL texture can be registered with
CUDA.

The user also reported that the texture looked smoother/better after the
GPU-selection fix and that NVIDIA GPU utilization became visible while
Intel GPU activity returned to normal levels.

**Precision note:** the final log confirms device selection and texture
registration. It does not, by itself, prove that every frame's map →
surface creation → kernel launch → synchronization → unmap sequence is
error-free. The next validation should confirm sustained rendering
without CUDA errors or crashes.

## Why this milestone matters

Before this work, CUDA and OpenGL were functioning as separate pieces.
Now the project has the essential architecture for a GPU-driven
renderer: - CUDA can perform per-pixel computation. - OpenGL can display
the output texture. - The two APIs are associated with the same physical
GPU. - The application is no longer unintentionally creating its OpenGL
context on the integrated GPU.

This is a meaningful systems-integration milestone, not just a cosmetic
gradient demo. The same texture path can become the output target for
the black-hole ray tracer.

## Suggested YouTube narrative

### Possible titles

-   **I Put a CUDA-Powered Renderer Inside My Laptop --- Building a
    Black Hole Simulator**
-   **Making CUDA and OpenGL Talk: The First Step Towards My Black Hole
    Simulator**

### Story structure

1.  **The ambition:** Build a black-hole simulator with CUDA and OpenGL.
2.  **The architecture:** CUDA computes pixels; OpenGL displays them.
3.  **The first working gradient:** Show the texture and explain CUDA
    surface writing.
4.  **The confusing failure:** CUDA detected the RTX 4050 while OpenGL
    was using Intel UHD.
5.  **The debugging breakthrough:** Explain the stale Windows graphics
    preference after the executable path changed, plus the NVIDIA
    GPU-selection hint.
6.  **The proof:** Show final logs identifying the RTX 4050 as both the
    OpenGL renderer and CUDA interop device.
7.  **The next step:** Replace the gradient kernel with Schwarzschild
    ray tracing.

Be precise: this is the GPU interoperability foundation, not yet a
black-hole simulation.

## Potential LinkedIn post

A draft to adapt once a screenshot or short clip of the working output
is available:

> **A small but important milestone in my CUDA + OpenGL black-hole
> simulator project.**
>
> I've been working towards building a black-hole renderer where CUDA
> handles the computationally intensive per-pixel calculations and
> OpenGL handles visualization.
>
> The first challenge was getting the two APIs to share a rendering
> resource. I created an OpenGL texture, registered it with CUDA, mapped
> it to a CUDA array, and used a CUDA surface object to write pixel data
> directly into it.
>
> The most frustrating bug wasn't actually in the kernel.
>
> My laptop was running CUDA on the NVIDIA RTX 4050 while creating the
> OpenGL context on the integrated Intel GPU. CUDA could detect the RTX
> 4050, but CUDA--OpenGL interoperability was failing because the
> graphics context belonged to a different GPU.
>
> The eventual fix was to explicitly select the new executable in
> Windows' per-app high-performance graphics settings and add NVIDIA's
> Optimus GPU-selection hint.
>
> The final diagnostics now confirm that both OpenGL and CUDA are
> associated with the RTX 4050 (compute capability 8.9).
>
> This is still an early rendering test---not the black-hole simulation
> itself---but it establishes the GPU-compute-to-graphics pipeline that
> the simulator will use.
>
> Next: replacing the gradient kernel with Schwarzschild ray tracing and
> gravitational lensing.
>
> #CUDA #OpenGL #GPUComputing #ComputerGraphics #CPlusPlus #NVIDIA
> #Simulation

## Technical facts to preserve

-   GPU: NVIDIA GeForce RTX 4050 Laptop GPU.
-   Compute capability: 8.9.
-   Dedicated global memory reported by CUDA: 6.00 GB.
-   OpenGL version in successful log: 3.3.0 NVIDIA 610.91.
-   Environment: Windows, CMake, MSVC, CUDA 13.2, GLFW, GLAD, GLM.
-   Project uses a `.cpp` application entry point and `.cu` CUDA
    implementation.
-   The CUDA texture uses an RGBA8-compatible pixel layout; CUDA writes
    `uchar4` values through a surface object.
-   The current gradient is an interop bring-up test. The goal remains a
    black-hole simulator.

## Immediate next validation

Before moving on: 1. Run the application for at least 30--60 seconds. 2.
Confirm the gradient remains visible and the window does not crash. 3.
Confirm there are no repeated CUDA errors from mapping, surface
creation, kernel launch, synchronization, or unmapping. 4. If stable,
treat CUDA--OpenGL interop as established and move directly toward the
first black-hole ray-tracing implementation.
