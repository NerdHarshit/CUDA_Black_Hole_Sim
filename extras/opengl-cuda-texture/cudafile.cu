// 1. Include your OpenGL header FIRST (use whichever loader your project uses)
#include <glad/glad.h> // or  or <GL/gl.h>

// 2. Include CUDA headers AFTER OpenGL
#include <cuda_runtime.h>
#include <cuda_gl_interop.h>
#include <cstdio>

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


__global__ void generateGradient(
    cudaSurfaceObject_t surface,
    int width,
    int height
);


// 3. Use an extern "C" block (cleaner for both nvcc and IDE IntelliSense)
#ifdef __cplusplus
extern "C"
{
#endif

    // registering the texture with cuda
    void registerTexture(GLuint texture, cudaGraphicsResource **resource)
    {
        //cudaGraphicsGLRegisterImage(
           // resource, texture, GL_TEXTURE_2D, cudaGraphicsRegisterFlagsSurfaceLoadStore);

        CUDA_CHECK(cudaGraphicsGLRegisterImage(
        resource, texture, GL_TEXTURE_2D, cudaGraphicsRegisterFlagsSurfaceLoadStore));
    }

    // generating the image using cuda
    extern "C" void renderCUDA(cudaGraphicsResource *resource, int width, int height)
    {
        // map the opengl resource for cuda access
        // cudaGraphicsMapResources(1,&resource);
        CUDA_CHECK(cudaGraphicsMapResources(1, &resource));

        // obtain the cuda array associated with the opengl texture
        cudaArray_t array;

        CUDA_CHECK(cudaGraphicsSubResourceGetMappedArray(
            &array, resource, 0, 0));

        /*cudaGraphicsSubResourceGetMappedArray(
            &array,
            resource,
            0,0
        );*/

        // create the cuda surface object
        cudaResourceDesc desc = {};

        desc.resType = cudaResourceTypeArray;
        desc.res.array.array = array;

        cudaSurfaceObject_t surface;

        // cudaCreateSurfaceObject(&surface,&desc);
        CUDA_CHECK(cudaCreateSurfaceObject(&surface, &desc));

        // define the cuda exe config
        dim3 blockSize(16, 16);
        dim3 gridSize(
            (width + blockSize.x - 1) / blockSize.x,
            (height + blockSize.y - 1) / blockSize.y);

        generateGradient<<<gridSize, blockSize>>>(surface, width, height);

        // cudaDeviceSynchronize();

        // destroy surface object
        // cudaDestroySurfaceObject(surface);

        // release resources back to opengl
        // cudaGraphicsUnmapResources(1,&resource);

        CUDA_CHECK(cudaGetLastError());
        CUDA_CHECK(cudaDeviceSynchronize());

        CUDA_CHECK(cudaDestroySurfaceObject(surface));

        CUDA_CHECK(cudaGraphicsUnmapResources(1, &resource));
    }

    // unregister the texture when finished
    extern "C" void unregisterTexture(cudaGraphicsResource *resource)
    {
        cudaGraphicsUnregisterResource(resource);
    }

    extern "C" void printCUDADevice()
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
                   prop.totalGlobalMem / (1024.0 * 1024.0 * 1024.0));
        }
    }

    extern "C" void checkGLInterop()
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

    printf("CUDA devices associated with OpenGL: %u\n", count);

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

__global__ void generateGradient(cudaSurfaceObject_t surface, int width, int height)
{
    int x = blockIdx.x * blockDim.x + threadIdx.x;
    int y = blockIdx.y * blockDim.y + threadIdx.y;

    if (x >= width || y >= height)
    {
        return;
    }

    float u = (float)x / (width - 1);
    float v = (float)y / (height - 1);

    uchar4 pixel;
    pixel.x = (unsigned char)(u * 255.0f);
    pixel.y = (unsigned char)(v * 255.0f);
    pixel.z = 100;
    pixel.w = 255;

    surf2Dwrite(pixel, surface, x * sizeof(uchar4), y);
}