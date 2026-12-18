# Project Handoff — CUDA + OpenGL Black Hole Simulator
**Updated:** 18 December 2026  
**Purpose:** Continue in a fresh chat without repeating completed work.

## 1. Project goal

Build a real-time, visually compelling Schwarzschild black-hole simulator using:

- **CUDA** for per-pixel ray tracing and numerical computation.
- **OpenGL** for displaying CUDA output and visual post-processing.
- **C++** for application logic, camera, controls, and UI integration.
- **Physics** for Schwarzschild photon trajectories, gravitational lensing, the event horizon, photon sphere, and accretion-disk appearance.

The project is intended to become a technically substantial YouTube video:

> **I Have a Black Hole in My Laptop Thanks to CUDA**

This is not a generic game engine. Keep implementation focused on finishing the simulator.

## 2. Development environment

- OS: Windows.
- GPU: NVIDIA GeForce RTX 4050 Laptop GPU.
- Compute capability: 8.9; approximately 6 GB VRAM.
- CUDA Toolkit: 13.2.
- OpenGL: 3.3 core.
- Compiler/toolchain: MSVC 2019 Build Tools, CMake, NMAKE.
- Dependencies: GLFW, GLAD, GLM, CUDA Runtime.
- UI: Dear ImGui (GLFW and OpenGL3 backends).
- GPU monitoring: NVML.
- Project directory: `C:\Users\HARSHIT\Desktop\BlackHoleSimulator`.
- Executable: `build\BlackHoleSimulator.exe`.

The project uses the RTX 4050 for both OpenGL and CUDA. The Windows per-app graphics preference and NVIDIA Optimus hint were previously needed to resolve hybrid-GPU selection issues. Do not casually remove that setup.

## 3. Completed physics and renderer milestones

### Schwarzschild photon trajectories

The project has progressed beyond the initial CUDA gradient / interop test and contains a physically motivated Schwarzschild ray-tracing implementation.

Completed and validated:
- Schwarzschild photon orbit equation and numerical integration.
- RK4-based photon trajectory integration.
- Photon sphere validation for \(R_s = 1\): \(r_{ph} = 1.5\).
- Theoretical critical impact parameter: \(b_c = 3\sqrt{3}/2 \approx 2.598076\).
- Numerical critical impact parameter: `2.59807730`.
- The numerical value agrees closely with theory.
- Ray classification logic for captured / escaping rays and invalid or unresolved cases.
- Procedural environment / background sampling used by the renderer.

Do not casually change coordinate conventions, integration equations, or classification thresholds without checking the existing implementation and validation results.

### CUDA / OpenGL rendering pipeline

The general pipeline is:

```text
C++ application / GLFW
        |
        v
OpenGL context and output texture
        |
        v
CUDA registers the OpenGL texture
        |
        v
CUDA maps the graphics resource
        |
        v
CUDA obtains the mapped array and creates a surface
        |
        v
CUDA kernel traces rays and writes output pixels
        |
        v
CUDA destroys the surface and unmaps the resource
        |
        v
OpenGL shader samples the texture
        |
        v
Fullscreen quad displays the result
```

CUDA/OpenGL interop has been configured to use the same NVIDIA GPU. The earlier `invalid resource handle` issue was caused by OpenGL running on the integrated GPU while CUDA used the RTX 4050. It was resolved by selecting the high-performance NVIDIA GPU for the current executable and retaining the Optimus selection hint.

### Camera integration — complete

A movable camera has been integrated with the renderer.

Current functionality:
- Position and orientation.
- Keyboard movement and mouse-look.
- Movement-speed control.
- Field-of-view control.
- Camera reset.
- Display of camera coordinates and radial distance in the UI.

The user tested movement from multiple viewpoints and confirmed the lensing scene remains coherent as the camera moves.

Input handling must preserve the distinction between:
- Cursor captured for camera mouse-look.
- Cursor visible for ImGui interaction.

The user adjusted the recapture interaction to avoid accidental GUI interaction. Check the latest uploaded `main.cpp` before modifying callbacks or mouse behavior.

## 4. UI and GPU diagnostics — completed 18 December 2026

### Dear ImGui

Dear ImGui is integrated into the GLFW/OpenGL application. The user confirmed that the UI renders over the CUDA output and camera controls work.

The project includes ImGui core source files and GLFW/OpenGL3 backend source files under its external ImGui directory.

The application follows the normal ImGui lifecycle:
- Create ImGui context after OpenGL / GLAD initialization.
- Initialize GLFW and OpenGL3 backends.
- Start a new ImGui frame each render loop.
- Build the control panel.
- Render ImGui draw data.
- Shut down backends and destroy the context during cleanup.

Current panel:
- Camera movement-speed slider.
- FOV slider.
- Reset Camera button.
- Camera position (X, Y, Z).
- Camera radial distance.
- GPU diagnostics.

Do not duplicate ImGui initialization or add a second UI framework.

### NVML GPU monitoring

NVML integration is complete and verified at runtime.

Displayed information:
- GPU name / rendering device.
- GPU utilization.
- VRAM used.
- Total VRAM.

The user confirmed that the app launched and the readings matched Windows Task Manager.

Important:
- NVML utilization and memory values are **device-wide**, not process-specific to this simulator.
- Readings are updated periodically rather than queried on every rendered frame.
- `nvml.lib` must be linked at build time, and `nvml.dll` must be discoverable at runtime.

### NVML linker issue already resolved

The initial build failed with unresolved symbols including `nvmlInit_v2`, `nvmlShutdown`, `nvmlDeviceGetName`, `nvmlDeviceGetMemoryInfo`, and `nvmlDeviceGetUtilizationRates`.

Cause: `nvml.lib` was missing from the linker command. CMake was updated to find the NVML include directory and library and link the library to the executable. Once `nvml.lib` appeared in the linker command, the project compiled and linked. The application then launched and displayed valid GPU readings.

### Scope issue already resolved

The panel function originally attempted to access `gpuStats` and `gpuMonitoringAvailable` that were local variables in `main()`. The function was changed to receive those values as parameters. A mismatched `currentTime` variable was also corrected to use the time variable declared in the render loop.

Do not reintroduce these scope errors.

## 5. Current status

| Area | Status |
|---|---|
| CUDA / OpenGL interop | Complete and working |
| NVIDIA GPU selection | Complete and working |
| Schwarzschild photon trajectory integration | Implemented and numerically validated |
| Photon sphere and critical impact parameter | Validated |
| Basic gravitational lensing renderer | Working |
| Movable camera | Complete and tested |
| Camera controls in ImGui | Complete and tested |
| ImGui integration | Complete and working |
| NVML GPU utilization / VRAM panel | Complete and runtime-verified |
| Accretion disk | Remaining |
| Richer background / star distortion | Further development and visual validation |
| Doppler / redshift appearance | Remaining, where feasible |
| Bloom / glow / final post-processing | Remaining |
| Final UI polish | Remaining |
| Performance profiling / optimization | Later, after visual features |

## 6. Remaining work — recommended order

The older handoff's next-step list is outdated: camera integration, ImGui, and NVML are already complete, and the project has progressed beyond the gradient into Schwarzschild ray tracing. Continue from the current renderer, not from the old gradient milestone.

### Milestone 1 — Accretion disk (next major task)

1. Inspect the current ray integration and determine how to test whether a photon path intersects the disk plane / disk volume.
2. Define disk inner and outer radii using the project's existing Schwarzschild-radius units.
3. Add a simple, controlled emission model.
4. Map disk radius / temperature to colour and intensity.
5. Integrate disk interaction into the existing ray path so the disk is distorted by the same gravitational lensing calculation.
6. Test from the current camera and several alternate camera positions.

Start with a simple but coherent disk model. Do not implement every relativistic emission effect at once.

**Milestone result:** a recognizable accretion disk integrated into the existing lensing renderer, rather than a flat disk drawn as an unrelated overlay.

### Milestone 2 — Improve environment and lensing presentation

- Improve the procedural background / star field.
- Ensure background features visibly distort around the black hole.
- Check the result from multiple camera positions and FOV values.
- Preserve the numerical ray-tracing validation.

### Milestone 3 — Relativistic appearance

After the disk is functioning, consider:
- Doppler-related brightness / colour asymmetry.
- Gravitational redshift, if the current model supports it accurately.
- Improved photon-ring and shadow appearance.

Keep physical assumptions explicit. Do not label an artistic colour effect as a physically accurate relativistic calculation.

### Milestone 4 — Visual polish

- Reuse existing OpenGL shader / framebuffer / blur work where useful.
- Add bloom / glow.
- Tune colour grading and intensity.
- Improve the ImGui panel layout.
- Add controls for meaningful simulation parameters only when those parameters are exposed cleanly by the renderer.

### Milestone 5 — Performance and reliability

After the core scene is visually complete:
- Add FPS and frame-time display if not already available.
- Measure CUDA rendering time separately where useful.
- Profile the CUDA kernel.
- Identify bottlenecks before optimizing.
- Consider resolution / quality controls.
- Verify stable long-duration execution and clean resource shutdown.

Do not prematurely optimize before the accretion disk and core visual output are complete.

## 7. Source files and workflow

The user maintains source files in the ChatGPT Project and updates them after local changes.

Project files have included:
- `CMakeLists.txt`
- `main.cpp`
- `CameraParams.cuh`
- `renderer.cu`
- `Camera.cpp`
- `GPUInfo.h`
- `GPUInfo.cpp`
- ImGui source / backend files
- Shader files

**Important:** Project uploads may be older snapshots than the user's latest local code. Before proposing precise edits:
1. Search Project files for the relevant source.
2. Read the latest available version.
3. If the relevant file is missing or stale, ask the user to update that specific source file in the Project.
4. Do not invent exact line numbers or assume an earlier code snippet is still identical to the local version.

The user has stated that they will update the Project source files as they make changes. Prefer those files over asking them to paste code into chat.

## 8. Collaboration and implementation rules

The user prefers:
- Incremental implementation.
- Explanations of why code works.
- Exact placement instructions.
- Building and testing after each meaningful step.
- Focus on the actual simulator.

For each major milestone:
1. State the immediate objective.
2. Explain only the essential theory needed.
3. Inspect current code before editing.
4. Provide targeted code changes and exact placement instructions.
5. Explain important new lines and design choices.
6. Give a focused build / test procedure and expected result.
7. Debug only issues that block the milestone.
8. Once verified, update the project state and move forward.

Avoid:
- Re-teaching CUDA / OpenGL fundamentals already completed.
- Replacing working renderer architecture without a clear reason.
- Introducing a large engine architecture.
- Premature CUDA optimization.
- Unrelated visual experiments.
- Implementing all relativistic effects simultaneously.

## 9. First action in the fresh chat

Start by acknowledging the updated state:

> We have completed the Schwarzschild ray-tracing foundation, validated the photon sphere and critical impact parameter, integrated a movable camera, and built an ImGui panel with working camera controls and live NVML GPU diagnostics. The next major task is the accretion disk. Before changing code, let's inspect the latest `renderer.cu`, `CameraParams.cuh`, and related camera / rendering interfaces so we can integrate disk intersection and emission into the existing ray-tracing pipeline.

Then inspect the latest source files and begin the accretion-disk milestone.

## 10. Key validated numerical reference

For \(R_s = 1\):

\[
r_{ph} = \frac{3}{2} = 1.5
\]

\[
b_c = \frac{3\sqrt{3}}{2} \approx 2.598076
\]

Numerical result previously obtained:

```text
Numerical critical impact parameter: 2.59807730
```

Preserve this as a correctness checkpoint when extending the renderer.
