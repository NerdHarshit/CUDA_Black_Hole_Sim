#include <glad/glad.h>

#include <cuda_runtime.h>
#include <cuda_gl_interop.h>

#include <cstdio>
#include <cmath>

// ==================================================
// CUDA ERROR CHECKING
// ==================================================

#define CUDA_CHECK(call)                               \
{                                                      \
    cudaError_t err = call;                            \
    if (err != cudaSuccess)                            \
    {                                                  \
        printf("CUDA ERROR: %s at line %d\n",          \
               cudaGetErrorString(err), __LINE__);     \
        return;                                        \
    }                                                  \
}

// ==================================================
// SIMULATION PARAMETERS
// ==================================================

#define RS              1.0f
#define CAMERA_DISTANCE 20.0f
#define ESCAPE_RADIUS   200.0f

#define MAX_STEPS       12000
#define MAX_DPSI        0.01f
#define MAX_DU          0.02f

#define PI              3.14159265359f

// ==================================================
// ORBIT EQUATION
// ==================================================

struct OrbitState
{
    float u;
    float v;
};

__device__ OrbitState orbitDerivative(OrbitState s)
{
    OrbitState result;

    result.u = s.v;

    result.v =
        -s.u +
        1.5f * RS * s.u * s.u;

    return result;
}

// ==================================================
// RK4 INTEGRATION
// ==================================================

__device__ OrbitState rk4Step(
    OrbitState state,
    float h)
{
    OrbitState k1 = orbitDerivative(state);

    OrbitState s2;

    s2.u = state.u + 0.5f * h * k1.u;
    s2.v = state.v + 0.5f * h * k1.v;

    OrbitState k2 = orbitDerivative(s2);

    OrbitState s3;

    s3.u = state.u + 0.5f * h * k2.u;
    s3.v = state.v + 0.5f * h * k2.v;

    OrbitState k3 = orbitDerivative(s3);

    OrbitState s4;

    s4.u = state.u + h * k3.u;
    s4.v = state.v + h * k3.v;

    OrbitState k4 = orbitDerivative(s4);

    OrbitState result;

    result.u = state.u +
        (h / 6.0f) *
        (k1.u + 2.0f*k2.u + 2.0f*k3.u + k4.u);

    result.v = state.v +
        (h / 6.0f) *
        (k1.v + 2.0f*k2.v + 2.0f*k3.v + k4.v);

    return result;
}

// ==================================================
// HASH FUNCTION FOR STAR FIELD
// ==================================================

__device__ unsigned int hash2D(int x, int y)
{
    unsigned int n =
        x * 374761393u +
        y * 668265263u;

    n = (n ^ (n >> 13)) * 1274126177u;

    return n ^ (n >> 16);
}

// ==================================================
// BACKGROUND STAR FIELD
// ==================================================

__device__ float smoothStep(float edge0, float edge1, float x)
{
    float t = fminf(1.0f, fmaxf(0.0f,
        (x - edge0) / (edge1 - edge0)));

    return t * t * (3.0f - 2.0f * t);
}

/* older sky function 
__device__ uchar4 sampleSky(float3 direction)
{
    // Convert direction into spherical coordinates.

    float u =
        atan2f(direction.y, direction.x) /
        (2.0f * PI) + 0.5f;

    float v =
        asinf(fminf(1.0f, fmaxf(-1.0f, direction.z))) /
        PI + 0.5f;

    u -= floorf(u);

    // Star grid.

    float gx = u * 600.0f;
    float gy = v * 300.0f;

    int ix = (int)floorf(gx);
    int iy = (int)floorf(gy);

    float fx = gx - ix;
    float fy = gy - iy;

    unsigned int hash = hash2D(ix, iy);

    float randomValue =
        (hash & 0x00FFFFFF) / 16777215.0f;

    // Dark space background.

    float r = 2.0f;
    float g = 3.0f;
    float b = 8.0f;

    // Generate sparse stars.

    if (randomValue > 0.9965f)
    {
        float dx = fx - 0.5f;
        float dy = fy - 0.5f;

        float distance = sqrtf(dx*dx + dy*dy);

        if (distance < 0.18f)
        {
            float brightness =
                100.0f + randomValue * 155.0f;

            r += brightness * 0.85f;
            g += brightness * 0.90f;
            b += brightness;
        }
    }

    return make_uchar4(
        (unsigned char)fminf(r, 255.0f),
        (unsigned char)fminf(g, 255.0f),
        (unsigned char)fminf(b, 255.0f),
        255
    );
}*/

__device__ uchar4 sampleSky(float3 direction)
{
    // =============================================
    // 1. SPHERICAL ENVIRONMENT MAPPING
    // =============================================

    float u = atan2f(direction.y, direction.x)
              / (2.0f * PI) + 0.5f;

    float v = asinf(fminf(1.0f,
                  fmaxf(-1.0f, direction.z)))
              / PI + 0.5f;

    u -= floorf(u);

    // =============================================
    // 2. COLOURFUL NEBULA BACKGROUND
    // =============================================

    float wave1 = 0.5f + 0.5f *
        sinf(2.0f * PI * (u * 2.0f + v * 1.5f));

    float wave2 = 0.5f + 0.5f *
        sinf(2.0f * PI * (u * 3.0f - v * 2.0f));

    float wave3 = 0.5f + 0.5f *
        cosf(2.0f * PI * (u * 1.5f + v * 3.0f));

    float r = 12.0f + 13.0f * wave1;
    float g = 15.0f + 20.0f * wave2;
    float b = 30.0f + 30.0f * wave3;

    // Purple / blue / green colour variation.

    r += 8.0f * wave3;
    g += 10.0f * wave1;
    b += 12.0f * wave2;

    // =============================================
    // 3. SPHERICAL GRID
    // =============================================

    // 24 longitude divisions.

    float lon = u * 24.0f;
    float lonFraction = lon - floorf(lon);

    float lonDistance =
        fminf(lonFraction, 1.0f - lonFraction);

    // 18 latitude divisions.

    float lat = v * 18.0f;
    float latFraction = lat - floorf(lat);

    float latDistance =
        fminf(latFraction, 1.0f - latFraction);

    // Thin grid lines.

    float lonLine =
        1.0f - smoothStep(0.025f, 0.065f, lonDistance);

    float latLine =
        1.0f - smoothStep(0.025f, 0.065f, latDistance);

    float grid = fmaxf(lonLine, latLine);

    // Slightly stronger major divisions.

    float majorLon = lon * (1.0f / 6.0f);
    float majorLonFraction =
        majorLon - floorf(majorLon);

    float majorLonDistance =
        fminf(majorLonFraction, 1.0f - majorLonFraction);

    float majorLat = lat * (1.0f / 3.0f);
    float majorLatFraction =
        majorLat - floorf(majorLat);

    float majorLatDistance =
        fminf(majorLatFraction, 1.0f - majorLatFraction);

    float majorGrid = fmaxf(
        1.0f - smoothStep(0.012f, 0.035f,
                         majorLonDistance),
        1.0f - smoothStep(0.012f, 0.035f,
                         majorLatDistance)
    );

    // Teal and lavender grid colours.

    r += grid * 12.0f + majorGrid * 12.0f;
    g += grid * 35.0f + majorGrid * 35.0f;
    b += grid * 45.0f + majorGrid * 55.0f;

    // =============================================
    // 4. DENSE STAR FIELD
    // =============================================

    float gx = u * 600.0f;
    float gy = v * 300.0f;

    int ix = (int)floorf(gx);
    int iy = (int)floorf(gy);

    float fx = gx - ix;
    float fy = gy - iy;

    unsigned int hash = hash2D(ix, iy);

    float randomValue =
        (hash & 0x00FFFFFF) / 16777215.0f;

    // Sparse but significantly denser than before.

    if (randomValue > 0.990f)
    {
        float dx = fx - 0.5f;
        float dy = fy - 0.5f;

        float distance = sqrtf(dx*dx + dy*dy);

        float radius = 0.12f;

        // Rare brighter, larger stars.

        if (randomValue > 0.998f)
            radius = 0.24f;

        if (distance < radius)
        {
            float brightness =
                100.0f + randomValue * 155.0f;

            // Slight variation in star colour.

            float starTint =
                ((hash >> 24) & 255) / 255.0f;

            r += brightness * (0.75f + 0.25f * starTint);
            g += brightness * 0.90f;
            b += brightness * (0.85f + 0.15f * (1.0f - starTint));
        }
    }

    // =============================================
    // 5. OUTPUT
    // =============================================

    return make_uchar4(
        (unsigned char)fminf(r, 255.0f),
        (unsigned char)fminf(g, 255.0f),
        (unsigned char)fminf(b, 255.0f),
        255
    );
}

// ==================================================
// TRACE A SINGLE PHOTON
// ==================================================

__device__ bool tracePhoton(
    float nr,
    float nt,
    float& finalPsi,
    float& finalU,
    float impactParameter)
{
    float D = CAMERA_DISTANCE;

    float fCamera = 1.0f - RS / D;

    OrbitState state;

    state.u = 1.0f / D;

    state.v =
        -sqrtf(fCamera) * nr /
        (D * nt);

    float psi = 0.0f;

    for (int i = 0; i < MAX_STEPS; i++)
    {
        // Adaptive angular step.

        float h = fminf(
            MAX_DPSI,
            MAX_DU / (fabsf(state.v) + 0.05f)
        );

        state = rk4Step(state, h);

        psi += h;

        // Check for numerical failure.

        if (!isfinite(state.u) ||
            !isfinite(state.v))
        {
            return false;
        }

        // Event horizon.

        if (state.u >= 1.0f / RS)
        {
            return false;
        }

        // Photon escaped into distant background.

        if (state.u <= 1.0f / ESCAPE_RADIUS &&
            state.v < 0.0f)
        {
            finalPsi = psi;
            finalU = state.u;

            return true;
        }
    }

    // Unresolved trajectory: treat as captured for now.

    return false;
}

// ==================================================
// CUDA BLACK HOLE RENDERER
// ==================================================

__global__ void renderBlackHole(
    cudaSurfaceObject_t surface,
    int width,
    int height)
{
    int x = blockIdx.x * blockDim.x + threadIdx.x;
    int y = blockIdx.y * blockDim.y + threadIdx.y;

    if (x >= width || y >= height)
        return;

    // ------------------------------------------------
    // 1. GENERATE CAMERA RAY
    // ------------------------------------------------

    float px =
        2.0f * (x + 0.5f) / width - 1.0f;

    float py =
        1.0f - 2.0f * (y + 0.5f) / height;

    float aspect = (float)width / height;

    float tanHalfFov = tanf(30.0f * PI / 180.0f);

    float dx = 1.0f;

    float dy = px * aspect * tanHalfFov;

    float dz = py * tanHalfFov;

    float invLength =
        rsqrtf(dx*dx + dy*dy + dz*dz);

    dx *= invLength;
    dy *= invLength;
    dz *= invLength;

    // ------------------------------------------------
    // 2. CAMERA RADIAL AND TANGENTIAL COMPONENTS
    // ------------------------------------------------

    // Camera is at (-D, 0, 0).
    // Outward radial direction is (-1, 0, 0).

    float nr = -dx;

    float nt = sqrtf(dy*dy + dz*dz);

    // ------------------------------------------------
    // 3. RADIAL RAYS
    // ------------------------------------------------

    if (nt < 0.00001f)
    {
        uchar4 pixel;

        if (nr < 0.0f)
        {
            // Directly towards the black hole.

            pixel = make_uchar4(0, 0, 0, 255);
        }
        else
        {
            // Directly away from the black hole.

            pixel = make_uchar4(2, 3, 8, 255);
        }

        surf2Dwrite(
            pixel,
            surface,
            x * sizeof(uchar4),
            y
        );

        return;
    }

    // ------------------------------------------------
    // 4. INITIAL IMPACT PARAMETER
    // ------------------------------------------------

    float fCamera =
        1.0f - RS / CAMERA_DISTANCE;

    float impactParameter =
        CAMERA_DISTANCE * nt / sqrtf(fCamera);

    // ------------------------------------------------
    // 5. INTEGRATE PHOTON TRAJECTORY
    // ------------------------------------------------

    float finalPsi = 0.0f;
    float finalU = 0.0f;

    bool escaped = tracePhoton(
        nr,
        nt,
        finalPsi,
        finalU,
        impactParameter
    );

    uchar4 pixel;

    // ------------------------------------------------
    // 6. CAPTURED PHOTON
    // ------------------------------------------------

    if (!escaped)
    {
        pixel = make_uchar4(0, 0, 0, 255);
    }
    else
    {
        // ------------------------------------------------
        // 7. RECONSTRUCT FINAL ESCAPE DIRECTION
        // ------------------------------------------------

        float cosPsi = cosf(finalPsi);
        float sinPsi = sinf(finalPsi);

        // Initial radial basis: (-1, 0, 0).

        float3 er = make_float3(
            -cosPsi,
            (dy / nt) * sinPsi,
            (dz / nt) * sinPsi
        );

        // Initial tangential basis.

        float3 et = make_float3(
            sinPsi,
            (dy / nt) * cosPsi,
            (dz / nt) * cosPsi
        );

        float f =
            1.0f - RS * finalU;

        float radialComponent = sqrtf(
            fmaxf(
                0.0f,
                1.0f -
                impactParameter * impactParameter *
                finalU * finalU * f
            )
        );

        float tangentialComponent =
            impactParameter * finalU;

        float3 finalDirection;

        finalDirection.x =
            radialComponent * er.x +
            tangentialComponent * et.x;

        finalDirection.y =
            radialComponent * er.y +
            tangentialComponent * et.y;

        finalDirection.z =
            radialComponent * er.z +
            tangentialComponent * et.z;

        // ------------------------------------------------
        // 8. SAMPLE DISTORTED BACKGROUND
        // ------------------------------------------------

        pixel = sampleSky(finalDirection);
    }

    // ------------------------------------------------
    // 9. WRITE PIXEL TO OPENGL TEXTURE
    // ------------------------------------------------

    surf2Dwrite(
        pixel,
        surface,
        x * sizeof(uchar4),
        y
    );
}

// ==================================================
// CUDA / OPENGL INTEROPERABILITY
// ==================================================

#ifdef __cplusplus
extern "C"
{
#endif

void registerTexture(
    GLuint texture,
    cudaGraphicsResource **resource)
{
    CUDA_CHECK(cudaGraphicsGLRegisterImage(
        resource,
        texture,
        GL_TEXTURE_2D,
        cudaGraphicsRegisterFlagsSurfaceLoadStore
    ));
}

void renderCUDA(
    cudaGraphicsResource *resource,
    int width,
    int height)
{
    CUDA_CHECK(cudaGraphicsMapResources(
        1,
        &resource
    ));

    cudaArray_t array;

    CUDA_CHECK(cudaGraphicsSubResourceGetMappedArray(
        &array,
        resource,
        0,
        0
    ));

    cudaResourceDesc desc = {};

    desc.resType = cudaResourceTypeArray;
    desc.res.array.array = array;

    cudaSurfaceObject_t surface;

    CUDA_CHECK(cudaCreateSurfaceObject(
        &surface,
        &desc
    ));

    dim3 blockSize(16, 16);

    dim3 gridSize(
        (width + 15) / 16,
        (height + 15) / 16
    );

    renderBlackHole<<<gridSize, blockSize>>>(
        surface,
        width,
        height
    );

    CUDA_CHECK(cudaGetLastError());

    CUDA_CHECK(cudaDeviceSynchronize());

    CUDA_CHECK(cudaDestroySurfaceObject(surface));

    CUDA_CHECK(cudaGraphicsUnmapResources(
        1,
        &resource
    ));
}

void unregisterTexture(cudaGraphicsResource *resource)
{
    cudaGraphicsUnregisterResource(resource);
}

void printCUDADevice()
{
    int deviceCount = 0;

    cudaGetDeviceCount(&deviceCount);

    printf("CUDA Devices Found: %d\n", deviceCount);

    for (int i = 0; i < deviceCount; i++)
    {
        cudaDeviceProp prop;

        cudaGetDeviceProperties(&prop, i);

        printf("Device %d: %s\n", i, prop.name);

        printf("Compute Capability: %d.%d\n",
               prop.major, prop.minor);

        printf("Total Global Memory: %.2f GB\n",
               prop.totalGlobalMem /
               (1024.0 * 1024.0 * 1024.0));
    }
}

void checkGLInterop()
{
    unsigned int count = 0;

    int devices[8];

    cudaError_t err = cudaGLGetDevices(
        &count,
        devices,
        8,
        cudaGLDeviceListAll
    );

    if (err != cudaSuccess)
    {
        printf("cudaGLGetDevices failed: %s\n",
               cudaGetErrorString(err));

        return;
    }

    printf("CUDA devices associated with OpenGL: %u\n",
           count);

    for (unsigned int i = 0; i < count; i++)
    {
        cudaDeviceProp prop;

        cudaGetDeviceProperties(&prop, devices[i]);

        printf("Interop Device: %s\n", prop.name);
    }
}

#ifdef __cplusplus
}
#endif