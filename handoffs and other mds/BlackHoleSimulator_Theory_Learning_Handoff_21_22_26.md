# Learning Handoff — Black Hole Simulator
**Purpose:** Learn the physics, numerical methods, and CUDA implementation already used in the Black Hole Simulator codebase.

**Project status:** Version 1.0 is complete and working. This document is a guided learning plan, not a request to rebuild the simulator.

---

## 1. How to use this handoff

When starting a learning session:

1. Upload the current project source files to the Project Sources, especially `renderer.cu`, `CameraParams.cuh`, and whichever supporting files are relevant.
2. Ask to continue the **Black Hole Simulator theory walkthrough** from this handoff.
3. Study one topic at a time. The goal is to understand the existing implementation, not to add features or turn the sessions into coding labs.
4. For each topic, explain the physical or computational idea first, then trace how the current code represents it.
5. Use small numerical examples and diagrams/equations where useful. Do not ask the user to rewrite working code just to prove understanding.

The user already has separate notes on OpenGL and shaders. Keep this handoff focused on the physics, numerical integration, CUDA, and CUDA–OpenGL interoperability.

### Teaching style requested

- Start from intuition, then build the mathematics gradually.
- Define every symbol and state the assumptions behind each equation.
- Derive important equations rather than presenting them as facts.
- Connect every major concept to the actual code: function, variables, and data flow.
- Distinguish exact physics from approximations and visual choices.
- Avoid unrelated theory, new experiments, and unnecessary refactoring.
- Periodically ask short conceptual questions to check understanding, but do not turn the whole process into a quiz.

---

# Part A — Physics behind the simulator

## 2. Establish the physical model and its limits

Start by explaining what the simulator represents.

The project models light rays around a **non-rotating, spherically symmetric black hole** using the Schwarzschild spacetime model. It is not a full astrophysical simulation and does not model a rotating Kerr black hole, plasma dynamics, magnetic fields, or a complete radiative-transfer calculation.

Important assumptions to make explicit:

- The black hole is described by the Schwarzschild solution.
- The ray paths are treated as null geodesics (lightlike paths through spacetime).
- The renderer uses a reduced orbit equation and numerical integration.
- `RS` is set to `1.0f`, so the code uses normalized units where the Schwarzschild radius is the unit length.
- The accretion disk is a simplified, thin equatorial emitting surface.
- The disk colour and brightness are a visual mapping inspired by a thin-disk temperature profile, not a calibrated spectrum or full relativistic emission model.

Teach what these assumptions mean and what the simulator can and cannot claim.

## 3. Schwarzschild radius, event horizon, and coordinate conventions

Teach:

- What mass does to spacetime in general relativity.
- The meaning of the Schwarzschild radius:
  \[
  R_s = \frac{2GM}{c^2}
  \]
- Why the event horizon is at `r = RS` in the chosen radial coordinate.
- Why the code sets `RS = 1.0f` and uses dimensionless / normalized radii.
- The difference between the event horizon, photon sphere, and black-hole shadow.
- Why the horizon is not a physical solid surface.

Code connection:
- `#define RS 1.0f`
- `tracePhoton()` event-horizon test:
  `state.u >= 1.0f / RS`
- Explain why the code uses `u = 1/r`, so the horizon condition becomes `u >= 1/RS`.

Clarify that Schwarzschild coordinate radius is not a direct visual measurement of proper radial distance.

## 4. Why light bends: geodesics and gravitational lensing

Build the intuition before the equations:

- In general relativity, gravity is represented by spacetime geometry.
- Light follows null geodesics; it is not being pulled by a Newtonian force in the ordinary sense.
- Spherical symmetry allows each photon trajectory to lie in a plane.
- Explain why the ray can be reduced to a two-dimensional orbit within its own plane even though the rendered scene is three-dimensional.
- Explain what gravitational lensing means for the background and disk.

Then introduce the Schwarzschild metric and explain its terms:
\[
ds^2 = -\left(1-\frac{R_s}{r}\right)c^2dt^2
+\left(1-\frac{R_s}{r}\right)^{-1}dr^2
+r^2(d\theta^2+\sin^2\theta\,d\phi^2)
\]

For light, `ds² = 0`. Do not jump directly from the metric to the code: explain the role of conserved energy and angular momentum, the orbital plane, and the reduction to an orbit equation.

## 5. The inverse-radius substitution and the orbit ODE

This is one of the most important code concepts.

Explain:
- Why use \(u=1/r\), rather than integrate radius directly.
- What the angular coordinate \(\psi\) represents along the photon orbit.
- Why the code stores `u` and its derivative `v`.
- How the second-order orbit equation is represented as two first-order state variables.

The code implements:
\[
\frac{d^2u}{d\psi^2}+u=\frac{3}{2}R_su^2
\]

Its first-order form is:
\[
\frac{du}{d\psi}=v
\]
\[
\frac{dv}{d\psi}=-u+\frac{3}{2}R_su^2
\]

Code connection:
- `struct OrbitState { float u; float v; };`
- `orbitDerivative(OrbitState s)`
- `state.u` and `state.v` in `tracePhoton()`

Explain each term, units, sign conventions, and why the nonlinear \(u^2\) term produces strong-field bending. Compare conceptually with the Newtonian weak-field limit without implying the code is a Newtonian simulation.

## 6. Photon sphere and critical impact parameter

Teach these carefully and derive their meaning.

For a Schwarzschild black hole:
\[
r_{\mathrm{ph}}=\frac{3}{2}R_s
\]

For the critical impact parameter:
\[
b_c=\frac{3\sqrt{3}}{2}R_s
\]

Explain:
- What the photon sphere is (an unstable circular photon orbit).
- Why it is outside the event horizon.
- Why it is unstable: a small perturbation sends a photon inward or outward.
- What impact parameter means geometrically.
- Why rays below the critical value are captured and rays above it can escape, with the caveat that initial direction and setup matter.
- Why the critical value is not the photon-sphere radius.

Code connection:
- `physicsValidationKernel()`
- Photon-sphere initial state: `u = 2/(3*RS)`, `v = 0`.
- Capture test uses `bCapture = 2.4`.
- Escape test uses `bEscape = 3.0`.
- Binary search between `2.4` and `3.0`.
- `results->criticalImpactParameter`.
- `runPhysicsValidation()` prints the theoretical and numerical values.

Use the known validation result as a checkpoint:
`Numerical critical impact parameter: 2.59807730` (theoretical value for `RS=1`: approximately `2.598076`).

Explain what the validation does prove and what it does not prove. It validates this orbit solver and this test setup; it is not a proof that every aspect of the full renderer is physically exact.

## 7. Initial conditions and impact parameter

Trace the mapping from the camera ray to the orbit initial conditions.

Code connection in `renderBlackHole()`:
- `direction`: normalized world-space ray from the camera.
- `er`: unit radial vector from black-hole centre to camera.
- `nr = dot(direction, er)`: radial component.
- `t = direction - nr*er`: tangential component.
- `nt = length(t)`.
- `et = t/nt`: unit tangential direction in the ray's orbital plane.
- `cameraRadius`.
- `fCamera = 1 - RS/cameraRadius`.
- `impactParameter = cameraRadius*nt/sqrt(fCamera)`.

Then trace `tracePhoton()` initialization:
- `u = 1/D`
- `v = -sqrt(fCamera)*nr/(D*nt)`

Explain the geometric decomposition and the role of the local Schwarzschild factor. Explain why a nearly radial ray (`nt` near zero) needs special handling; the renderer has an explicit radial-ray branch before dividing by `nt`.

Do not silently assume that all coordinate components are interchangeable with locally measured physical components. Discuss the conventions used by this implementation.

## 8. Numerical integration: RK4 and adaptive angular step

Teach numerical integration from the actual function.

Code connection:
- `rk4Step(OrbitState state, float h)`
- `orbitDerivative()`
- `MAX_STEPS`, `MAX_DPSI`, `MAX_DU`
- `tracePhoton()` integration loop.

Explain the four RK4 stages:
\[
k_1=f(y_n),\quad
k_2=f(y_n+\tfrac{h}{2}k_1),\quad
k_3=f(y_n+\tfrac{h}{2}k_2),\quad
k_4=f(y_n+hk_3)
\]
\[
y_{n+1}=y_n+\frac{h}{6}(k_1+2k_2+2k_3+k_4)
\]

Explain that the state is a pair `(u,v)`, so the derivative function returns both derivatives.

Then explain the implementation's step selection:
\[
h=\min\left(\text{MAX\_DPSI},
\frac{\text{MAX\_DU}}{|v|+0.05}\right)
\]

Discuss why it limits angular step size and tries to limit changes in `u`, but is a practical heuristic rather than a rigorous local-error controller. Explain trade-offs between accuracy, number of iterations, and GPU runtime.

## 9. Ray outcomes and numerical termination

Code connection:
- `enum RayResult`
- `RAY_CAPTURED`
- `RAY_ESCAPED`
- `RAY_UNRESOLVED`
- `RAY_INVALID`

Teach:
- Captured: the inverse radius crosses the horizon threshold.
- Escaped: the ray reaches the chosen `ESCAPE_RADIUS` while moving outward (`v < 0`).
- Unresolved: maximum integration steps are exhausted without a terminal condition.
- Invalid: numerical values become non-finite.

Explain why an escape radius is a numerical cutoff, not a physical boundary of space. Discuss why the renderer uses magenta/orange diagnostic colours for unresolved/invalid rays and why these should not be confused with physical output.

## 10. Reconstructing the bent ray in 3D

After integrating the orbit in its plane, the renderer reconstructs a final direction.

Code connection in `renderBlackHole()`:
- `erFinal = er*cos(psi) + et*sin(psi)`
- `etFinal = -er*sin(psi) + et*cos(psi)`
- `f = 1 - RS*finalU`
- `radialComponent`
- `tangentialComponent`
- `finalDirection`
- `sampleSky(finalDirection)`

Explain:
- Why `er` and `et` form a basis for the ray's orbital plane.
- Why the basis rotates through the integrated angle.
- How radial and tangential components reconstruct the outgoing direction.
- Why the final direction is used to sample a distant environment.
- What approximations are implicit in this reconstruction and what the code does not model (for example, full time-dependent radiative transfer).

This topic should connect the mathematical orbit to the visible gravitationally distorted background.

## 11. Accretion disk geometry and emission

Teach the implementation as a simplified visual disk model.

### Geometry
- The disk lies in the world-space equatorial plane `z=0`.
- The orbit plane of an individual photon is spanned by `er` and `et`.
- The ray's position is reconstructed as a function of orbit angle and inverse radius.
- The code detects a sign change in the ray's `z` coordinate to locate a crossing of the equatorial plane.
- It interpolates between integration steps to estimate the crossing.
- It calculates cylindrical radius from the crossing's `x` and `y` coordinates.
- A hit is accepted between `DISK_INNER_RADIUS` and `DISK_OUTER_RADIUS`.

Code connection:
- `DISK_INNER_RADIUS`, `DISK_OUTER_RADIUS`, `DISK_THICKNESS`
- `previousZ`, `nextZ`, `alpha`, `hitU`, `hitPsi`
- `cylindricalRadius`
- `diskHit`, `diskRadius`

Be explicit that `DISK_THICKNESS` is currently defined but is not used by the shown intersection logic: the current implementation is a thin equatorial plane crossing, not a finite-thickness volume.

### Emission profile
The code uses:
\[
F(r)\propto \frac{1}{r^3}\left(1-\sqrt{\frac{r_{\mathrm{in}}}{r}}\right)
\]
and maps a normalized fourth-root quantity to a colour temperature:
\[
T_{\mathrm{norm}}(r)=
\left(\frac{F(r)}{F_{\max}}\right)^{1/4}
\]

Explain the intuition: the profile rises from the inner edge, peaks outside it, then decreases outward. The implementation uses the peak location \(r=(49/36)r_{\mathrm{in}}\) to normalize the profile.

Then explain:
- `mixColor()` for interpolation between RGB colours.
- `darkRed`, `orange`, `gold`, `hotWhite`.
- Brightness shaping and edge fading.
- Why RGB values are 0–255 in the returned `uchar4`.
- Why this is an artistic colour mapping inspired by a thin-disk flux profile, not a true blackbody spectrum, measured temperature, or relativistic transfer calculation.

### Lensing interaction
Explain why disk intersection is checked during the same integrated ray path, and why `diskHit` takes priority over the eventual captured/escaped classification. A photon can cross the emitting disk and then continue inward or outward; the first detected disk crossing is the visible source for that pixel in this simplified model.

Discuss limitations without turning this into a fix-it session:
- The crossing test is based on a sign change and can miss a degenerate path lying in the disk plane.
- The crossing position is linearly interpolated between integration samples.
- The model records the first accepted disk crossing.
- The disk is not a volume with vertical structure.

---

# Part B — CUDA and CUDA–OpenGL implementation

## 12. CUDA mental model for this project

Explain how CUDA maps the renderer's work onto the GPU.

Code connection:
- `__device__` functions execute on the GPU and are callable from device code.
- `__global__` functions are kernels launched from the host.
- `renderBlackHole<<<gridSize, blockSize>>>()`
- `blockIdx`, `blockDim`, `threadIdx`.
- `dim3 blockSize(16,16)`.
- Grid dimensions use ceiling division:
  `(width+15)/16`, `(height+15)/16`.

Explain that each CUDA thread computes one output pixel/ray. A 16×16 block has 256 threads; the grid covers the image. Boundary checks protect pixels outside non-multiple-of-16 image dimensions.

Discuss why each thread can run an independent ray trace, why integration lengths can differ across pixels, and how that creates GPU workload divergence.

## 13. CUDA data types and device math

Explain the relevant CUDA types and functions as used here:
- `float3`, `uchar4`.
- `make_float3`, `make_uchar4`.
- `rsqrtf`, `sqrtf`, `sinf`, `cosf`, `atan2f`, `asinf`, `powf`, `fminf`, `fmaxf`.
- `isfinite`.
- Why pixels are stored as four 8-bit channels.
- Why normalization is required for camera rays and basis vectors.

Keep this tied to actual renderer operations rather than providing a generic CUDA API survey.

## 14. Device functions, kernels, and host orchestration

Walk through the call hierarchy:

- Device helpers: `orbitDerivative`, `rk4Step`, `hash2D`, `smoothStep`, `sampleSky`, `sampleAccretionDisk`, `tracePhoton`.
- Kernels: `physicsValidationKernel`, `renderBlackHole`.
- Host-callable wrappers: `registerTexture`, `renderCUDA`, `unregisterTexture`, `printCUDADevice`, `checkGLInterop`, `runPhysicsValidation`.

Explain the host/device boundary and why a `__device__` function cannot simply be called from ordinary host C++ code.

## 15. CUDA–OpenGL interoperability and surface writes

The user already has OpenGL and shader notes. Do not reteach shader basics. Focus on the resource-sharing lifecycle.

Trace this sequence in `renderer.cu`:

1. OpenGL owns/creates the 2D output texture (see `main.cpp` texture setup).
2. `registerTexture()` calls `cudaGraphicsGLRegisterImage()`.
3. Each frame, `renderCUDA()` maps the registered resource using `cudaGraphicsMapResources()`.
4. `cudaGraphicsSubResourceGetMappedArray()` obtains the mapped CUDA array.
5. A `cudaResourceDesc` describes the array.
6. `cudaCreateSurfaceObject()` creates a CUDA surface handle.
7. `renderBlackHole` writes each pixel with `surf2Dwrite()`.
8. `cudaDestroySurfaceObject()` releases the surface object.
9. `cudaGraphicsUnmapResources()` hands the resource back for OpenGL use.
10. `unregisterTexture()` releases the registration during cleanup.

Explain ownership and synchronization: OpenGL should not use the resource while CUDA has it mapped; mapping/unmapping establishes the handoff. Explain why a CUDA surface object is used for 2D pixel writes and why `x * sizeof(uchar4)` is a byte offset.

Discuss `cudaDeviceSynchronize()` in the current frame path: it makes the kernel completion explicit before the surface is destroyed and the resource unmapped. It is simple and safe but can impose synchronization cost; do not change it as part of the theory walkthrough.

## 16. GPU selection and hybrid graphics

Code connection:
- `checkGLInterop()`
- `cudaGLGetDevices()`
- `cudaSetDevice()`
- `cudaGetDeviceProperties()`
- `printCUDADevice()`

Explain why OpenGL and CUDA must use a compatible same physical GPU for this interop path. Connect this to the project's earlier integrated-GPU vs RTX 4050 issue and the NVIDIA Optimus / Windows per-app GPU selection setup. Preserve the working configuration; don't suggest removing it casually.

## 17. CUDA error handling and validation

Code connection:
- `CUDA_CHECK` macro.
- `cudaGetLastError()`.
- `cudaDeviceSynchronize()`.
- `cudaMalloc()`, `cudaMemcpy()`, `cudaFree()`.
- `runPhysicsValidation()`.

Explain:
- Launch errors vs asynchronous execution errors.
- Why checking immediately after launch and synchronizing can reveal different classes of errors.
- Device memory vs host memory.
- Why the validation result struct is allocated on the device, populated by a kernel, copied back, and freed.
- Why the validation kernel uses one thread: it is a small diagnostic calculation, not the image renderer.

## 18. Camera and C++/CUDA data interface

Code connection:
- `CameraParams.cuh`:
  `position`, `forward`, `right`, `up`, `fov`.
- `main.cpp` creates/updates the camera and passes a `CameraParams` value to `renderCUDA()`.
- `renderBlackHole()` uses those values to construct one ray per pixel.

Explain the separation:
- C++ camera/input code owns user interaction and camera state.
- A compact plain-data struct transfers the camera basis and FOV to the CUDA kernel.
- CUDA uses the basis to construct rays without needing to know about GLFW or ImGui.

The user already has notes on OpenGL camera/shader concepts; focus on the interface and data flow between CPU C++ and CUDA.

## 19. Performance concepts worth understanding (not implementing now)

Explain at a conceptual level:
- Work per pixel and integration step count.
- Divergent execution when rays terminate at different times.
- Register pressure and local state.
- Memory traffic versus arithmetic.
- Why the current output texture is a natural write target.
- Why `cudaDeviceSynchronize()` each frame may limit overlap.
- Why profiling must precede optimization.
- Why a GPU utilization percentage is not itself a performance diagnosis.

Do not optimize the code during these learning sessions unless the user explicitly starts a separate optimization task.

---

# Part C — Source map

Use the uploaded current source as the authority for exact code. Current known file roles:

| File | Role |
|---|---|
| `renderer.cu` | Orbit equation, RK4, ray tracing, environment sampling, disk crossing/emission, validation kernel, CUDA–OpenGL interop |
| `CameraParams.cuh` | Plain-data camera parameters passed from C++ to CUDA |
| `main.cpp` | GLFW/OpenGL application, texture setup, camera/input, ImGui, render loop, calls into CUDA |
| `Camera.cpp` | Camera state, orientation, movement and camera basis |
| `GPUInfo.cpp` / `GPUInfo.h` | NVML-based GPU diagnostics |
| `CMakeLists.txt` | Build target, CUDA architecture, dependencies and linking |
| Shader files | OpenGL display path; already separately documented by the user |

When learning, search the current source for the relevant symbol rather than relying on line numbers from this handoff. Source snapshots can change.

---

# Part D — Recommended learning order

Work through these sessions in order:

1. **Physical model and Schwarzschild radius** — what spacetime model is represented?
2. **Photon geodesics and orbital plane** — why does a ray follow a curved path?
3. **Orbit equation and inverse radius** — understand `u`, `v`, and `psi`.
4. **Photon sphere and critical impact parameter** — derive and interpret the validation values.
5. **Camera ray initial conditions** — understand `nr`, `nt`, `er`, `et`, and `b`.
6. **RK4 and numerical termination** — understand the actual integration loop.
7. **3D ray reconstruction and lensing** — connect integrated orbit to the sampled sky.
8. **Disk crossing and emission** — understand geometry, flux-inspired profile, and visual approximations.
9. **CUDA execution model** — understand one thread per pixel and kernel layout.
10. **CUDA–OpenGL interop** — understand the texture-sharing lifecycle.
11. **Host/device boundary and diagnostics** — understand wrappers, errors, and validation.
12. **Performance concepts** — understand likely costs without changing the code.

## Final learning objective

By the end, the user should be able to explain, in their own words:

- What spacetime model the simulator approximates.
- How a photon trajectory is represented and integrated.
- Why the photon sphere and critical impact parameter matter.
- How a camera ray becomes an orbit initial condition.
- How the integrated orbit becomes a visible pixel.
- How disk intersections are detected and shaded.
- How CUDA assigns rays to threads and blocks.
- How CUDA writes into an OpenGL texture safely.
- Which parts are physically motivated, numerically approximated, or purely artistic.

**Do not turn this into a new project. The purpose is to understand the project that already exists.**
