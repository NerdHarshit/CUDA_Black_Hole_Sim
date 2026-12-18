#pragma once

#include <string>
#include <cstdint>

struct GPUStats
{
    std::string name;

    unsigned int utilization = 0;

    uint64_t memoryUsed = 0;
    uint64_t memoryTotal = 0;

    bool valid = false;
};

bool initializeGPUInfo(
    int cudaDevice,
    GPUStats& stats
);

bool updateGPUStats(
    GPUStats& stats
);

void shutdownGPUInfo();