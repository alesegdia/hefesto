#pragma once

// Main RHI header that includes all interfaces

#include "RHITypes.h"
#include "Device.h"
#include "Buffer.h"
#include "Texture.h"
#include "Swapchain.h"
#include "CommandBuffer.h"
#include "Pipeline.h"
#include "RenderPass.h"
#include "Shader.h"
#include "Sampler.h"
#include "Synchronization.h"

namespace rhi {

// Version information
constexpr uint32_t RHI_VERSION_MAJOR = 1;
constexpr uint32_t RHI_VERSION_MINOR = 0;
constexpr uint32_t RHI_VERSION_PATCH = 0;

// Utility to check if a format is a depth format
inline bool isDepthFormat(Format format) {
    switch (format) {
        case Format::D16_UNORM:
        case Format::D24_UNORM_S8_UINT:
        case Format::D32_FLOAT:
        case Format::D32_FLOAT_S8_UINT:
            return true;
        default:
            return false;
    }
}

// Utility to check if a format has stencil component
inline bool hasStencilComponent(Format format) {
    switch (format) {
        case Format::D24_UNORM_S8_UINT:
        case Format::D32_FLOAT_S8_UINT:
            return true;
        default:
            return false;
    }
}

// Get bytes per pixel for a format
inline uint32_t getBytesPerPixel(Format format) {
    switch (format) {
        case Format::R8_UNORM:
            return 1;
        case Format::R8G8_UNORM:
        case Format::R16_FLOAT:
        case Format::D16_UNORM:
            return 2;
        case Format::R8G8B8_UNORM:
            return 3;
        case Format::R8G8B8A8_UNORM:
        case Format::R8G8B8A8_SRGB:
        case Format::B8G8R8A8_UNORM:
        case Format::B8G8R8A8_SRGB:
        case Format::R16G16_FLOAT:
        case Format::R32_FLOAT:
        case Format::D24_UNORM_S8_UINT:
        case Format::D32_FLOAT:
            return 4;
        case Format::R16G16B16_FLOAT:
            return 6;
        case Format::R16G16B16A16_FLOAT:
        case Format::R32G32_FLOAT:
        case Format::D32_FLOAT_S8_UINT:
            return 8;
        case Format::R32G32B32_FLOAT:
            return 12;
        case Format::R32G32B32A32_FLOAT:
            return 16;
        default:
            return 0;
    }
}

} // namespace rhi
