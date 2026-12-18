#include "GPUInfo.h"

#include <cuda_runtime.h>
#include <nvml.h>

#include <iostream>

static nvmlDevice_t gpuHandle;

static bool nvmlInitialized = false;


// =============================================
// INITIALIZE GPU MONITORING
// =============================================

bool initializeGPUInfo(
    int cudaDevice,
    GPUStats& stats)
{
    // Initialize NVML

    nvmlReturn_t result = nvmlInit_v2();

    if (result != NVML_SUCCESS)
    {
        std::cerr << "NVML initialization failed: "
                  << nvmlErrorString(result) << "\n";

        return false;
    }

    nvmlInitialized = true;


    // =========================================
    // GET CUDA DEVICE PCI BUS ID
    // =========================================

    char pciBusId[32];

    cudaError_t cudaResult = cudaDeviceGetPCIBusId(
        pciBusId,
        sizeof(pciBusId),
        cudaDevice
    );

    if (cudaResult != cudaSuccess)
    {
        std::cerr << "Failed to get CUDA PCI Bus ID: "
                  << cudaGetErrorString(cudaResult) << "\n";

        return false;
    }


    // =========================================
    // MATCH CUDA DEVICE WITH NVML DEVICE
    // =========================================

    result = nvmlDeviceGetHandleByPciBusId_v2(
        pciBusId,
        &gpuHandle
    );

    if (result != NVML_SUCCESS)
    {
        std::cerr << "NVML device matching failed: "
                  << nvmlErrorString(result) << "\n";

        return false;
    }


    // =========================================
    // GET GPU NAME
    // =========================================

    char name[NVML_DEVICE_NAME_BUFFER_SIZE];

    result = nvmlDeviceGetName(
        gpuHandle,
        name,
        sizeof(name)
    );

    if (result != NVML_SUCCESS)
    {
        std::cerr << "Failed to get GPU name\n";
        return false;
    }

    stats.name = name;

    std::cout << "\nNVML Monitoring Initialized!\n";
    std::cout << "GPU: " << stats.name << "\n";
    std::cout << "PCI Bus ID: " << pciBusId << "\n";

    return updateGPUStats(stats);
}


// =============================================
// UPDATE GPU STATISTICS
// =============================================

bool updateGPUStats(GPUStats& stats)
{
    if (!nvmlInitialized)
        return false;

    // GPU utilization

    nvmlUtilization_t utilization;

    nvmlReturn_t result =
        nvmlDeviceGetUtilizationRates(
            gpuHandle,
            &utilization
        );

    if (result != NVML_SUCCESS)
        return false;


    // VRAM information

    nvmlMemory_t memory;

    result = nvmlDeviceGetMemoryInfo(
        gpuHandle,
        &memory
    );

    if (result != NVML_SUCCESS)
        return false;


    stats.utilization = utilization.gpu;

    stats.memoryUsed = memory.used;
    stats.memoryTotal = memory.total;

    stats.valid = true;

    return true;
}


// =============================================
// SHUTDOWN NVML
// =============================================

void shutdownGPUInfo()
{
    if (nvmlInitialized)
    {
        nvmlShutdown();
        nvmlInitialized = false;
    }
}