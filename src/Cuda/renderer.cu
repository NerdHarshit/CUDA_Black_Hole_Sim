#include <glad/glad.h>

#include <cuda_runtime.h>
#include <cuda_gl_interop.h>

#include "CameraParams.cuh"

#include <cstdio>
#include <cmath>

// ==================================================
// CUDA ERROR CHECKING
// ==================================================

#define CUDA_CHECK(call)                               \
    {                                                  \
        cudaError_t err = call;                        \
        if (err != cudaSuccess)                        \
        {                                              \
            printf("CUDA ERROR: %s at line %d\n",      \
                   cudaGetErrorString(err), __LINE__); \
            return;                                    \
        }                                              \
    }

// ==================================================
// SIMULATION PARAMETERS
// ==================================================

#define RS 1.0f
#define CAMERA_DISTANCE 20.0f
#define ESCAPE_RADIUS 200.0f

#define MAX_STEPS 12000
#define MAX_DPSI 0.01f
#define MAX_DU 0.02f

#define PI 3.14159265359f

// ==================================================
// ACCRETION DISK PARAMETERS
// ==================================================

#define DISK_INNER_RADIUS 3.0f
#define DISK_OUTER_RADIUS 12.0f
#define DISK_THICKNESS 0.15f

// ==================================================
// ORBIT EQUATION
// ==================================================

struct OrbitState
{
    float u;
    float v;
};

enum RayResult
{
    RAY_CAPTURED,
    RAY_ESCAPED,
    RAY_UNRESOLVED,
    RAY_INVALID
};

struct PhysicsTestResults
{
    int captureResult;
    int escapeResult;

    float photonSphereUError;
    float photonSphereVError;
    float criticalImpactParameter;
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
                   (k1.u + 2.0f * k2.u + 2.0f * k3.u + k4.u);

    result.v = state.v +
               (h / 6.0f) *
                   (k1.v + 2.0f * k2.v + 2.0f * k3.v + k4.v);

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

__device__ uchar4 sampleSky(float3 direction)
{
    // =============================================
    // 1. SPHERICAL ENVIRONMENT MAPPING
    // =============================================

    float u = atan2f(direction.y, direction.x) / (2.0f * PI) + 0.5f;

    float v = asinf(fminf(1.0f,
                          fmaxf(-1.0f, direction.z))) /
                  PI +
              0.5f;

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
                          majorLatDistance));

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

        float distance = sqrtf(dx * dx + dy * dy);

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
        255);
}

// ==================================================
// ACCRETION DISK EMISSION MODEL
// ==================================================

__device__ float3 mixColor(float3 a, float3 b, float t)
{
    return make_float3(
        a.x + (b.x - a.x) * t,
        a.y + (b.y - a.y) * t,
        a.z + (b.z - a.z) * t);
}

__device__ uchar4 sampleAccretionDisk(float radius)
{
    // =============================================
    // 1. NORMALIZED RADIAL POSITION
    // =============================================

    float inner = DISK_INNER_RADIUS;
    float outer = DISK_OUTER_RADIUS;

    float x = inner / radius;

    // =============================================
    // 2. APPROXIMATE THIN-DISK TEMPERATURE PROFILE
    // =============================================

    float flux =
        x * x * x * (1.0f - sqrtf(x));

    // Maximum temperature occurs at r = 49/36 * inner.

    float peakX = 36.0f / 49.0f;

    float peakFlux =
        peakX * peakX * peakX *
        (1.0f - sqrtf(peakX));

    float temperature = powf(
        fmaxf(flux / peakFlux, 0.0f),
        0.25f);

    temperature = fminf(temperature, 1.0f);

    // =============================================
    // 3. TEMPERATURE-BASED COLOUR MAPPING
    // =============================================

    float3 darkRed = make_float3(
        168.0f, 21.0f, 2.0f);

    float3 orange = make_float3(
        210.0f, 69.0f, 2.0f);

    float3 gold = make_float3(
        250.0f, 135.0f, 10.0f);

    float3 hotWhite = make_float3(
        255.0f, 231.0f, 140.0f);

    float3 color;

    if (temperature < 0.45f)
    {
        float t = temperature / 0.45f;

        color = mixColor(darkRed, orange, t);
    }
    else if (temperature < 0.80f)
    {
        float t = (temperature - 0.45f) / 0.35f;

        color = mixColor(orange, gold, t);
    }
    else
    {
        float t = (temperature - 0.80f) / 0.20f;

        color = mixColor(gold, hotWhite, t);
    }

    // =============================================
    // 4. EMISSION INTENSITY
    // =============================================

    float brightness =
        0.40f + 0.60f * powf(temperature, 0.7f);

    // =============================================
    // 5. RADIAL EDGE FADING
    // =============================================

    float innerFade = smoothStep(
        inner,
        inner * 1.08f,
        radius);

    float outerFade = 1.0f - smoothStep(
                                 outer * 0.88f,
                                 outer,
                                 radius);

    // Preserve a minimum amount of warm emission.
    float edgeFade =
        0.30f + 0.70f * innerFade * outerFade;

    brightness *= edgeFade;

    // =============================================
    // 6. FINAL COLOUR
    // =============================================

    color.x *= brightness;
    color.y *= brightness;
    color.z *= brightness;

    return make_uchar4(
        (unsigned char)fminf(color.x, 255.0f),
        (unsigned char)fminf(color.y, 255.0f),
        (unsigned char)fminf(color.z, 255.0f),
        255);
}

// ==================================================
// TRACE A SINGLE PHOTON
// ==================================================
__device__ RayResult tracePhoton(
    float nr,
    float nt,
    float cameraRadius,
    float3 er,
    float3 et,
    float &finalPsi,
    float &finalU,
    bool &diskHit,
    float &diskRadius)
{
    float D = cameraRadius;

    float fCamera = 1.0f - RS / D;

    OrbitState state;

    state.u = 1.0f / D;

    state.v =
        -sqrtf(fCamera) * nr /
        (D * nt);

    float psi = 0.0f;

    diskHit = false;
    diskRadius = 0.0f;

    float previousZ =
        (er.z * cosf(psi) + et.z * sinf(psi)) / state.u;

    for (int i = 0; i < MAX_STEPS; i++)
    {
        float h = fminf(
            MAX_DPSI,
            MAX_DU / (fabsf(state.v) + 0.05f));

        OrbitState previous = state;

        OrbitState next = rk4Step(state, h);

        if (!isfinite(next.u) ||
            !isfinite(next.v))
        {
            return RAY_INVALID;
        }

        float nextPsi = psi + h;

        // =====================================
        // ACCRETION DISK INTERSECTION
        // =====================================

        float nextZ =
            (er.z * cosf(nextPsi) +
             et.z * sinf(nextPsi)) /
            next.u;

        if (!diskHit &&
            previousZ * nextZ <= 0.0f &&
            previousZ != nextZ)
        {
            float alpha =
                previousZ / (previousZ - nextZ);

            float hitU =
                previous.u +
                alpha * (next.u - previous.u);

            float hitPsi =
                psi + alpha * h;

            if (hitU > 0.0f)
            {
                float hitR = 1.0f / hitU;

                float cosHit = cosf(hitPsi);
                float sinHit = sinf(hitPsi);

                float hitX =
                    hitR *
                    (er.x * cosHit + et.x * sinHit);

                float hitY =
                    hitR *
                    (er.y * cosHit + et.y * sinHit);

                float cylindricalRadius =
                    sqrtf(hitX * hitX + hitY * hitY);

                if (cylindricalRadius >= DISK_INNER_RADIUS &&
                    cylindricalRadius <= DISK_OUTER_RADIUS)
                {
                    diskHit = true;
                    diskRadius = cylindricalRadius;
                }
            }
        }

        previousZ = nextZ;

        state = next;
        psi = nextPsi;

        // =====================================
        // EVENT HORIZON
        // =====================================

        if (state.u >= 1.0f / RS)
        {
            return RAY_CAPTURED;
        }

        // =====================================
        // ESCAPE
        // =====================================

        if (state.u <= 1.0f / ESCAPE_RADIUS &&
            state.v < 0.0f)
        {
            finalPsi = psi;
            finalU = state.u;

            return RAY_ESCAPED;
        }
    }

    return RAY_UNRESOLVED;
}

__global__ void physicsValidationKernel(
    PhysicsTestResults *results)
{
    if (threadIdx.x != 0 || blockIdx.x != 0)
        return;

    // =========================================
    // TEST 1: PHOTON SPHERE
    // =========================================

    OrbitState photonSphere;

    photonSphere.u = 2.0f / (3.0f * RS);
    photonSphere.v = 0.0f;

    float initialU = photonSphere.u;

    // Integrate for many angular steps.

    for (int i = 0; i < 10000; i++)
    {
        photonSphere = rk4Step(
            photonSphere,
            0.01f);
    }

    results->photonSphereUError =
        fabsf(photonSphere.u - initialU);

    results->photonSphereVError =
        fabsf(photonSphere.v);

    // =========================================
    // TEST 2: CAPTURED PHOTON
    // =========================================

    float D = CAMERA_DISTANCE;

    float f = 1.0f - RS / D;

    // Deliberately below critical impact parameter.

    float bCapture = 2.4f;

    float ntCapture =
        bCapture * sqrtf(f) / D;

    float nrCapture =
        -sqrtf(1.0f - ntCapture * ntCapture);

    float psi = 0.0f;
    float u = 0.0f;

    float3 testEr = make_float3(0, 0, 1);
    float3 testEt = make_float3(1, 0, 0);

    bool diskHit = false;
    float diskRadius = 0.0f;

    RayResult captureResult = tracePhoton(
        nrCapture,
        ntCapture,
        CAMERA_DISTANCE,
        testEr, testEt,
        psi,
        u,
        diskHit,
        diskRadius);

    results->captureResult = (int)captureResult;

    // =========================================
    // TEST 3: ESCAPING PHOTON
    // =========================================

    // Deliberately above critical impact parameter.

    float bEscape = 3.0f;

    float ntEscape =
        bEscape * sqrtf(f) / D;

    float nrEscape =
        -sqrtf(1.0f - ntEscape * ntEscape);

    psi = 0.0f;
    u = 0.0f;

    RayResult escapeResult = tracePhoton(
        nrEscape,
        ntEscape,
        CAMERA_DISTANCE,
        testEr, testEt,
        psi,
        u,
        diskHit,
        diskRadius);

    results->escapeResult = (int)escapeResult;

    // =========================================
    // TEST 4: NUMERICAL CRITICAL IMPACT PARAMETER
    // =========================================

    float low = 2.4f;
    float high = 3.0f;

    for (int i = 0; i < 24; i++)
    {
        float mid = 0.5f * (low + high);

        float nt =
            mid * sqrtf(f) / D;

        float nr =
            -sqrtf(1.0f - nt * nt);

        float testPsi = 0.0f;
        float testU = 0.0f;

        RayResult result = tracePhoton(
            nr,
            nt,
            CAMERA_DISTANCE,
            testEr, testEt,
            testPsi,
            testU,
            diskHit,
            diskRadius);

        if (result == RAY_CAPTURED)
            low = mid;
        else
            high = mid;
    }

    results->criticalImpactParameter =
        0.5f * (low + high);
}

// ==================================================
// CUDA BLACK HOLE RENDERER
// ==================================================

__global__ void renderBlackHole(
    cudaSurfaceObject_t surface,
    int width,
    int height,
    CameraParams camera)
{

    int x = blockIdx.x * blockDim.x + threadIdx.x;
    int y = blockIdx.y * blockDim.y + threadIdx.y;

    if (x >= width || y >= height)
        return;

    // =============================================
    // 1. PIXEL COORDINATES
    // =============================================

    float px =
        2.0f * (x + 0.5f) / width - 1.0f;

    float py =
        1.0f - 2.0f * (y + 0.5f) / height;

    float aspect = (float)width / height;

    float tanHalfFov =
        tanf(camera.fov * 0.5f * PI / 180.0f);

    // =============================================
    // 2. GENERATE WORLD-SPACE CAMERA RAY
    // =============================================

    float3 direction;

    direction.x =
        camera.forward.x +
        px * aspect * tanHalfFov * camera.right.x +
        py * tanHalfFov * camera.up.x;

    direction.y =
        camera.forward.y +
        px * aspect * tanHalfFov * camera.right.y +
        py * tanHalfFov * camera.up.y;

    direction.z =
        camera.forward.z +
        px * aspect * tanHalfFov * camera.right.z +
        py * tanHalfFov * camera.up.z;

    float invLength = rsqrtf(
        direction.x * direction.x +
        direction.y * direction.y +
        direction.z * direction.z);

    direction.x *= invLength;
    direction.y *= invLength;
    direction.z *= invLength;

    // =============================================
    // 3. CAMERA POSITION AND RADIAL BASIS
    // =============================================

    float3 er;

    er.x = camera.position.x;
    er.y = camera.position.y;
    er.z = camera.position.z;

    float cameraRadius = sqrtf(
        er.x * er.x +
        er.y * er.y +
        er.z * er.z);

    er.x /= cameraRadius;
    er.y /= cameraRadius;
    er.z /= cameraRadius;

    // =============================================
    // 4. RADIAL COMPONENT OF PHOTON
    // =============================================

    float nr =
        direction.x * er.x +
        direction.y * er.y +
        direction.z * er.z;

    // =============================================
    // 5. TANGENTIAL COMPONENT
    // =============================================

    float tx = direction.x - nr * er.x;
    float ty = direction.y - nr * er.y;
    float tz = direction.z - nr * er.z;

    float nt = sqrtf(
        tx * tx +
        ty * ty +
        tz * tz);

    // =============================================
    // 6. RADIAL RAYS
    // =============================================

    if (nt < 0.00001f)
    {
        uchar4 pixel;

        if (nr < 0.0f)
        {
            pixel = make_uchar4(0, 0, 0, 255);
        }
        else
        {
            pixel = make_uchar4(2, 3, 8, 255);
        }

        surf2Dwrite(
            pixel,
            surface,
            x * sizeof(uchar4),
            y);

        return;
    }

    // =============================================
    // 7. NORMALIZED TANGENTIAL BASIS
    // =============================================

    float3 et;

    et.x = tx / nt;
    et.y = ty / nt;
    et.z = tz / nt;

    // =============================================
    // 8. IMPACT PARAMETER
    // =============================================

    float fCamera =
        1.0f - RS / cameraRadius;

    float impactParameter =
        cameraRadius * nt / sqrtf(fCamera);

    // =============================================
    // 9. INTEGRATE PHOTON
    // =============================================

    float finalPsi = 0.0f;
    float finalU = 0.0f;

    bool diskHit = false;
    float diskRadius = 0.0f;

    RayResult result = tracePhoton(
        nr,
        nt,
        cameraRadius,
        er, et,
        finalPsi,
        finalU,
        diskHit,
        diskRadius);

    uchar4 pixel;

    // =============================================
    // 10. accreation disk and ray classification
    // disk emission takes priority . photon can intersect disk b4 eventually falling into blackhole or escaping
    // =============================================

    if (diskHit)
    {
        pixel = sampleAccretionDisk(diskRadius);
    }

    else if (result == RAY_CAPTURED)
    {
        pixel = make_uchar4(0, 0, 0, 255);
    }

    else if (result == RAY_UNRESOLVED)
    {
        pixel = make_uchar4(255, 0, 255, 255);
    }

    else if (result == RAY_INVALID)
    {
        pixel = make_uchar4(255, 100, 0, 255);
    }

    else
    {
        // =========================================
        // 11. RECONSTRUCT FINAL PHOTON DIRECTION
        // =========================================

        float cosPsi = cosf(finalPsi);
        float sinPsi = sinf(finalPsi);

        float3 erFinal;

        erFinal.x =
            er.x * cosPsi +
            et.x * sinPsi;

        erFinal.y =
            er.y * cosPsi +
            et.y * sinPsi;

        erFinal.z =
            er.z * cosPsi +
            et.z * sinPsi;

        float3 etFinal;

        etFinal.x =
            -er.x * sinPsi +
            et.x * cosPsi;

        etFinal.y =
            -er.y * sinPsi +
            et.y * cosPsi;

        etFinal.z =
            -er.z * sinPsi +
            et.z * cosPsi;

        // =========================================
        // 12. FINAL RADIAL AND TANGENTIAL COMPONENTS
        // =========================================

        float f =
            1.0f - RS * finalU;

        float radialComponent = sqrtf(
            fmaxf(
                0.0f,
                1.0f -
                    impactParameter * impactParameter *
                        finalU * finalU * f));

        float tangentialComponent =
            impactParameter * finalU;

        // =========================================
        // 13. FINAL WORLD-SPACE DIRECTION
        // =========================================

        float3 finalDirection;

        finalDirection.x =
            radialComponent * erFinal.x +
            tangentialComponent * etFinal.x;

        finalDirection.y =
            radialComponent * erFinal.y +
            tangentialComponent * etFinal.y;

        finalDirection.z =
            radialComponent * erFinal.z +
            tangentialComponent * etFinal.z;

        // =========================================
        // 14. SAMPLE ENVIRONMENT
        // =========================================

        pixel = sampleSky(finalDirection);
    }

    // =============================================
    // 15. WRITE PIXEL
    // =============================================

    surf2Dwrite(
        pixel,
        surface,
        x * sizeof(uchar4),
        y);

    // end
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
            cudaGraphicsRegisterFlagsSurfaceLoadStore));
    }

    void renderCUDA(
        cudaGraphicsResource *resource,
        int width,
        int height, CameraParams camera)
    {
        CUDA_CHECK(cudaGraphicsMapResources(
            1,
            &resource));

        cudaArray_t array;

        CUDA_CHECK(cudaGraphicsSubResourceGetMappedArray(
            &array,
            resource,
            0,
            0));

        cudaResourceDesc desc = {};

        desc.resType = cudaResourceTypeArray;
        desc.res.array.array = array;

        cudaSurfaceObject_t surface;

        CUDA_CHECK(cudaCreateSurfaceObject(
            &surface,
            &desc));

        dim3 blockSize(16, 16);

        dim3 gridSize(
            (width + 15) / 16,
            (height + 15) / 16);

        renderBlackHole<<<gridSize, blockSize>>>(
            surface,
            width,
            height,
            camera);

        CUDA_CHECK(cudaGetLastError());

        CUDA_CHECK(cudaDeviceSynchronize());

        CUDA_CHECK(cudaDestroySurfaceObject(surface));

        CUDA_CHECK(cudaGraphicsUnmapResources(
            1,
            &resource));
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

    int checkGLInterop()
    {
        unsigned int count = 0;

        int devices[8];

        cudaError_t err = cudaGLGetDevices(
            &count,
            devices,
            8,
            cudaGLDeviceListAll);

        if (err != cudaSuccess)
        {
            printf("cudaGLGetDevices failed: %s\n",
                   cudaGetErrorString(err));

            return -1;
        }

        printf("CUDA devices associated with OpenGL: %u\n",
               count);

        if (count == 0)
        {
            printf("No compatible CUDA device found!\n");
            return -1;
        }

        // Select the first device associated with OpenGL

        int selectedDevice = devices[0];

        err = cudaSetDevice(selectedDevice);

        if (err != cudaSuccess)
        {
            printf("CUDA device selection failed: %s\n",
                   cudaGetErrorString(err));

            return -1;
        }

        cudaDeviceProp prop;

        cudaGetDeviceProperties(
            &prop,
            selectedDevice);

        printf("\n========== RENDERING GPU ==========\n");

        printf("CUDA Device ID: %d\n", selectedDevice);
        printf("GPU Name: %s\n", prop.name);

        printf("==================================\n");

        return selectedDevice;
    }

    void runPhysicsValidation()
    {
        PhysicsTestResults *deviceResults = nullptr;

        PhysicsTestResults hostResults{};

        cudaError_t err = cudaMalloc(
            &deviceResults,
            sizeof(PhysicsTestResults));

        if (err != cudaSuccess)
        {
            printf("Physics validation allocation failed: %s\n",
                   cudaGetErrorString(err));
            return;
        }

        physicsValidationKernel<<<1, 1>>>(deviceResults);

        err = cudaGetLastError();

        if (err == cudaSuccess)
            err = cudaDeviceSynchronize();

        if (err == cudaSuccess)
        {
            err = cudaMemcpy(
                &hostResults,
                deviceResults,
                sizeof(PhysicsTestResults),
                cudaMemcpyDeviceToHost);
        }

        cudaFree(deviceResults);

        if (err != cudaSuccess)
        {
            printf("Physics validation failed: %s\n",
                   cudaGetErrorString(err));
            return;
        }

        printf("\n========== PHYSICS VALIDATION ==========\n");

        printf("Photon sphere radius: %.6f\n",
               1.5f * RS);

        printf("Critical impact parameter: %.6f\n",
               1.5f * sqrtf(3.0f) * RS);

        printf("\nPhoton sphere integration:\n");

        printf("U error: %.10e\n",
               hostResults.photonSphereUError);

        printf("V error: %.10e\n",
               hostResults.photonSphereVError);

        printf("\nCapture test (b = 2.4): %d\n",
               hostResults.captureResult);

        printf("Escape test (b = 3.0): %d\n",
               hostResults.escapeResult);

        printf("Numerical critical impact parameter: %.8f\n",
               hostResults.criticalImpactParameter);

        printf("========================================\n\n");
    }

#ifdef __cplusplus
}
#endif