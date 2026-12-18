#pragma once

#include <cuda_runtime.h>

struct CameraParams
{
    float3 position;

    float3 forward;
    float3 right;
    float3 up;

    float fov;
};