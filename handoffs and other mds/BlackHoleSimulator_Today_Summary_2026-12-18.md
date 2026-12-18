# Black Hole Simulator — Development Summary
**Session date:** 18 December 2026  
**Video concept:** *I Have a Black Hole in My Laptop Thanks to CUDA*

## 1. What we accomplished today

Today we completed two major application milestones:

1. **Camera integration and interactive movement**
2. **Visual control panel and live GPU diagnostics**

These build on the Schwarzschild ray-tracing work completed earlier.

### A. Camera integration

We integrated a movable camera so the black-hole scene can be explored from different positions and viewing angles.

Implemented camera functionality:
- Position and orientation control.
- Keyboard movement and mouse-look.
- Adjustable movement speed.
- Adjustable field of view.
- Camera reset.
- Display of camera coordinates and radial distance.
- A cursor workflow that separates camera mouse-look from GUI interaction.

An important usability challenge was preventing mouse capture for free-look from interfering with ImGui sliders and buttons. The input workflow was adjusted so camera navigation and GUI interaction can coexist.

**Result:** Camera movement works, and the lensing scene remains coherent as the viewpoint changes.

### B. ImGui control and information panel

Dear ImGui is integrated into the GLFW/OpenGL application and renders over the CUDA output.

The panel currently provides:
- Movement-speed slider.
- FOV slider.
- Reset-camera button.
- Camera XYZ position.
- Camera radial distance.
- GPU information and live monitoring.

The controls modify the actual camera state used by the renderer.

### C. NVIDIA GPU monitoring through NVML

We integrated NVIDIA Management Library (NVML) to display live GPU diagnostics:
- GPU name / selected rendering device.
- GPU utilization.
- VRAM used.
- Total VRAM.

The runtime values were checked against Windows Task Manager and appeared to match.

**Technical note:** NVML utilization and memory figures are device-wide measurements, not measurements exclusively for this simulator.

---

## 2. Challenges encountered and resolved

### Camera input versus GUI input
Mouse capture is useful for free-look, but the ImGui panel needs a visible cursor. We adjusted the input workflow to separate these interaction modes.

### C++ variable scope in the panel
The GPU statistics were local to `main()`, while the panel function attempted to access them directly. We fixed this by passing the GPU statistics and monitoring status into the panel function. A mismatched time-variable reference in the periodic update logic was also corrected.

### NVML linker configuration
The NVML code compiled but failed at link time with unresolved symbols such as `nvmlInit_v2` and `nvmlDeviceGetMemoryInfo`. The linker command did not contain `nvml.lib`.

We updated CMake to locate the NVML include directory and library and link the library to the executable. Once `nvml.lib` appeared in the linker command, compilation and linking succeeded.

### Runtime verification
The simulator launched successfully, GPU information appeared in the panel, and the readings were consistent with Task Manager.

---

## 3. Overall project progress

### Physics and rendering foundation completed earlier
- Schwarzschild photon trajectory equation and numerical integration.
- Photon sphere validation for \(R_s = 1\): \(r_{ph} = 1.5\).
- Theoretical critical impact parameter: \(b_c = 3\sqrt{3}/2 \approx 2.598076\).
- Numerical critical impact parameter: `2.59807730`, closely matching theory.
- Ray outcome classification, including capture / escape and invalid or unresolved cases.
- CUDA output displayed through an OpenGL texture.
- CUDA/OpenGL interop configured to use the NVIDIA RTX 4050.
- Movable camera integrated with the renderer.

### Application and usability completed today
- Dear ImGui integrated.
- Camera control panel and camera status information.
- Live NVML GPU diagnostics.
- Successful compile, link, launch, and runtime verification.

### Development environment
- Windows, NVIDIA GeForce RTX 4050 Laptop GPU (Compute Capability 8.9).
- CUDA Toolkit 13.2, OpenGL 3.3.
- C++ / CUDA, GLFW, GLAD, GLM, Dear ImGui, NVML.
- CMake with MSVC 2019 Build Tools / NMAKE.

---

## 4. What remains

The next phase should focus on completing the black-hole scene, not adding unrelated infrastructure.

1. **Accretion disk**
   - Define disk geometry and radial extent.
   - Integrate ray/disk intersection into the existing ray-tracing approach.
   - Add an emission and temperature-based colour model.
   - Ensure the disk is distorted by the gravitational lensing calculation.

2. **Background and lensing presentation**
   - Improve the background star field.
   - Make star distortion and lensing structures easy to interpret.
   - Validate the result from multiple camera positions.

3. **Relativistic appearance**
   - Add Doppler-related brightness / colour variation where feasible.
   - Add gravitational redshift where the model supports it.
   - Improve photon-ring and shadow presentation without misrepresenting the physics.

4. **Visual polish**
   - Reuse the existing OpenGL post-processing pipeline where useful.
   - Add bloom / glow and colour grading.
   - Improve the ImGui panel layout.

5. **Performance and reliability**
   - Measure FPS and frame time.
   - Profile CUDA work after the main visual features are implemented.
   - Optimize only where measurements identify a bottleneck.
   - Verify clean shutdown and stable long-duration execution.

---

## 5. Suggested YouTube narrative for this session

- **Starting point:** The CUDA-based Schwarzschild ray-tracing foundation existed, but the simulator was not yet comfortable to explore or inspect.
- **Problem 1:** A fixed viewpoint makes it difficult to understand a curved-light environment. We integrated a movable camera and interactive controls.
- **Problem 2:** A technical simulator needs controls and diagnostics, not just an image. We integrated Dear ImGui.
- **Problem 3:** We wanted to see what the GPU was doing. We integrated NVML to display GPU utilization and VRAM usage live.
- **Debugging moment:** NVML compiled but failed at link time because its import library was missing from the link configuration. We fixed CMake and compared the runtime readings with Task Manager.
- **End result:** The project now has interactive camera control, a working visual control panel, and live GPU diagnostics. The next focus is the accretion disk and visual completion.

### Suggested on-screen proof
- Move the camera around the black hole.
- Change FOV and movement speed.
- Reset the camera.
- Show GPU utilization and VRAM values changing.
- Compare the readings with Task Manager.

---

## 6. Current status in one sentence

**The Schwarzschild ray-tracing foundation is in place, and the simulator now has interactive camera controls, an ImGui control panel, and verified live NVIDIA GPU diagnostics; the next major milestone is a visually compelling, physically motivated accretion disk.**
