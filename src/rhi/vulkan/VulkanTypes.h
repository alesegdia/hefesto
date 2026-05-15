#pragma once

#include <vulkan/vulkan.h>
#include "../RHITypes.h"
#include "../RenderPass.h"
#include <stdexcept>
#include <string>

namespace rhi {
namespace vulkan {

// Convert RHI types to Vulkan types

inline VkFormat toVkFormat(Format format) {
    switch (format) {
        case Format::Undefined: return VK_FORMAT_UNDEFINED;
        case Format::R8_UNORM: return VK_FORMAT_R8_UNORM;
        case Format::R8G8_UNORM: return VK_FORMAT_R8G8_UNORM;
        case Format::R8G8B8_UNORM: return VK_FORMAT_R8G8B8_UNORM;
        case Format::R8G8B8A8_UNORM: return VK_FORMAT_R8G8B8A8_UNORM;
        case Format::R8G8B8A8_SRGB: return VK_FORMAT_R8G8B8A8_SRGB;
        case Format::B8G8R8A8_UNORM: return VK_FORMAT_B8G8R8A8_UNORM;
        case Format::B8G8R8A8_SRGB: return VK_FORMAT_B8G8R8A8_SRGB;
        case Format::R16_FLOAT: return VK_FORMAT_R16_SFLOAT;
        case Format::R16G16_FLOAT: return VK_FORMAT_R16G16_SFLOAT;
        case Format::R16G16B16_FLOAT: return VK_FORMAT_R16G16B16_SFLOAT;
        case Format::R16G16B16A16_FLOAT: return VK_FORMAT_R16G16B16A16_SFLOAT;
        case Format::R32_FLOAT: return VK_FORMAT_R32_SFLOAT;
        case Format::R32G32_FLOAT: return VK_FORMAT_R32G32_SFLOAT;
        case Format::R32G32B32_FLOAT: return VK_FORMAT_R32G32B32_SFLOAT;
        case Format::R32G32B32A32_FLOAT: return VK_FORMAT_R32G32B32A32_SFLOAT;
        case Format::D16_UNORM: return VK_FORMAT_D16_UNORM;
        case Format::D24_UNORM_S8_UINT: return VK_FORMAT_D24_UNORM_S8_UINT;
        case Format::D32_FLOAT: return VK_FORMAT_D32_SFLOAT;
        case Format::D32_FLOAT_S8_UINT: return VK_FORMAT_D32_SFLOAT_S8_UINT;
        default: return VK_FORMAT_UNDEFINED;
    }
}

inline Format fromVkFormat(VkFormat format) {
    switch (format) {
        case VK_FORMAT_UNDEFINED: return Format::Undefined;
        case VK_FORMAT_R8_UNORM: return Format::R8_UNORM;
        case VK_FORMAT_R8G8_UNORM: return Format::R8G8_UNORM;
        case VK_FORMAT_R8G8B8_UNORM: return Format::R8G8B8_UNORM;
        case VK_FORMAT_R8G8B8A8_UNORM: return Format::R8G8B8A8_UNORM;
        case VK_FORMAT_R8G8B8A8_SRGB: return Format::R8G8B8A8_SRGB;
        case VK_FORMAT_B8G8R8A8_UNORM: return Format::B8G8R8A8_UNORM;
        case VK_FORMAT_B8G8R8A8_SRGB: return Format::B8G8R8A8_SRGB;
        case VK_FORMAT_R16_SFLOAT: return Format::R16_FLOAT;
        case VK_FORMAT_R16G16_SFLOAT: return Format::R16G16_FLOAT;
        case VK_FORMAT_R16G16B16_SFLOAT: return Format::R16G16B16_FLOAT;
        case VK_FORMAT_R16G16B16A16_SFLOAT: return Format::R16G16B16A16_FLOAT;
        case VK_FORMAT_R32_SFLOAT: return Format::R32_FLOAT;
        case VK_FORMAT_R32G32_SFLOAT: return Format::R32G32_FLOAT;
        case VK_FORMAT_R32G32B32_SFLOAT: return Format::R32G32B32_FLOAT;
        case VK_FORMAT_R32G32B32A32_SFLOAT: return Format::R32G32B32A32_FLOAT;
        case VK_FORMAT_D16_UNORM: return Format::D16_UNORM;
        case VK_FORMAT_D24_UNORM_S8_UINT: return Format::D24_UNORM_S8_UINT;
        case VK_FORMAT_D32_SFLOAT: return Format::D32_FLOAT;
        case VK_FORMAT_D32_SFLOAT_S8_UINT: return Format::D32_FLOAT_S8_UINT;
        default: return Format::Undefined;
    }
}

inline VkBufferUsageFlags toVkBufferUsage(BufferUsage usage) {
    VkBufferUsageFlags flags = 0;
    if ((usage & BufferUsage::VertexBuffer) != BufferUsage::None) flags |= VK_BUFFER_USAGE_VERTEX_BUFFER_BIT;
    if ((usage & BufferUsage::IndexBuffer) != BufferUsage::None) flags |= VK_BUFFER_USAGE_INDEX_BUFFER_BIT;
    if ((usage & BufferUsage::UniformBuffer) != BufferUsage::None) flags |= VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT;
    if ((usage & BufferUsage::StorageBuffer) != BufferUsage::None) flags |= VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;
    if ((usage & BufferUsage::TransferSrc) != BufferUsage::None) flags |= VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
    if ((usage & BufferUsage::TransferDst) != BufferUsage::None) flags |= VK_BUFFER_USAGE_TRANSFER_DST_BIT;
    if ((usage & BufferUsage::IndirectBuffer) != BufferUsage::None) flags |= VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT;
    return flags;
}

inline VkImageUsageFlags toVkImageUsage(TextureUsage usage) {
    VkImageUsageFlags flags = 0;
    if ((usage & TextureUsage::Sampled) != TextureUsage::None) flags |= VK_IMAGE_USAGE_SAMPLED_BIT;
    if ((usage & TextureUsage::Storage) != TextureUsage::None) flags |= VK_IMAGE_USAGE_STORAGE_BIT;
    if ((usage & TextureUsage::ColorAttachment) != TextureUsage::None) flags |= VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    if ((usage & TextureUsage::DepthStencilAttachment) != TextureUsage::None) flags |= VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
    if ((usage & TextureUsage::TransferSrc) != TextureUsage::None) flags |= VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
    if ((usage & TextureUsage::TransferDst) != TextureUsage::None) flags |= VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    return flags;
}

inline VkImageType toVkImageType(TextureType type) {
    switch (type) {
        case TextureType::Texture1D: return VK_IMAGE_TYPE_1D;
        case TextureType::Texture2D: return VK_IMAGE_TYPE_2D;
        case TextureType::Texture3D: return VK_IMAGE_TYPE_3D;
        case TextureType::TextureCube: return VK_IMAGE_TYPE_2D;
        default: return VK_IMAGE_TYPE_2D;
    }
}

inline VkImageViewType toVkImageViewType(TextureType type) {
    switch (type) {
        case TextureType::Texture1D: return VK_IMAGE_VIEW_TYPE_1D;
        case TextureType::Texture2D: return VK_IMAGE_VIEW_TYPE_2D;
        case TextureType::Texture3D: return VK_IMAGE_VIEW_TYPE_3D;
        case TextureType::TextureCube: return VK_IMAGE_VIEW_TYPE_CUBE;
        default: return VK_IMAGE_VIEW_TYPE_2D;
    }
}

inline VkPresentModeKHR toVkPresentMode(PresentMode mode) {
    switch (mode) {
        case PresentMode::Immediate: return VK_PRESENT_MODE_IMMEDIATE_KHR;
        case PresentMode::Mailbox: return VK_PRESENT_MODE_MAILBOX_KHR;
        case PresentMode::Fifo: return VK_PRESENT_MODE_FIFO_KHR;
        case PresentMode::FifoRelaxed: return VK_PRESENT_MODE_FIFO_RELAXED_KHR;
        default: return VK_PRESENT_MODE_FIFO_KHR;
    }
}

inline VkPrimitiveTopology toVkPrimitiveTopology(PrimitiveTopology topology) {
    switch (topology) {
        case PrimitiveTopology::PointList: return VK_PRIMITIVE_TOPOLOGY_POINT_LIST;
        case PrimitiveTopology::LineList: return VK_PRIMITIVE_TOPOLOGY_LINE_LIST;
        case PrimitiveTopology::LineStrip: return VK_PRIMITIVE_TOPOLOGY_LINE_STRIP;
        case PrimitiveTopology::TriangleList: return VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
        case PrimitiveTopology::TriangleStrip: return VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP;
        case PrimitiveTopology::TriangleFan: return VK_PRIMITIVE_TOPOLOGY_TRIANGLE_FAN;
        default: return VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    }
}

inline VkCullModeFlags toVkCullMode(CullMode mode) {
    switch (mode) {
        case CullMode::None: return VK_CULL_MODE_NONE;
        case CullMode::Front: return VK_CULL_MODE_FRONT_BIT;
        case CullMode::Back: return VK_CULL_MODE_BACK_BIT;
        case CullMode::FrontAndBack: return VK_CULL_MODE_FRONT_AND_BACK;
        default: return VK_CULL_MODE_NONE;
    }
}

inline VkFrontFace toVkFrontFace(FrontFace face) {
    switch (face) {
        case FrontFace::CounterClockwise: return VK_FRONT_FACE_COUNTER_CLOCKWISE;
        case FrontFace::Clockwise: return VK_FRONT_FACE_CLOCKWISE;
        default: return VK_FRONT_FACE_COUNTER_CLOCKWISE;
    }
}

inline VkCompareOp toVkCompareOp(CompareOp op) {
    switch (op) {
        case CompareOp::Never: return VK_COMPARE_OP_NEVER;
        case CompareOp::Less: return VK_COMPARE_OP_LESS;
        case CompareOp::Equal: return VK_COMPARE_OP_EQUAL;
        case CompareOp::LessOrEqual: return VK_COMPARE_OP_LESS_OR_EQUAL;
        case CompareOp::Greater: return VK_COMPARE_OP_GREATER;
        case CompareOp::NotEqual: return VK_COMPARE_OP_NOT_EQUAL;
        case CompareOp::GreaterOrEqual: return VK_COMPARE_OP_GREATER_OR_EQUAL;
        case CompareOp::Always: return VK_COMPARE_OP_ALWAYS;
        default: return VK_COMPARE_OP_ALWAYS;
    }
}

inline VkBlendFactor toVkBlendFactor(BlendFactor factor) {
    switch (factor) {
        case BlendFactor::Zero: return VK_BLEND_FACTOR_ZERO;
        case BlendFactor::One: return VK_BLEND_FACTOR_ONE;
        case BlendFactor::SrcColor: return VK_BLEND_FACTOR_SRC_COLOR;
        case BlendFactor::OneMinusSrcColor: return VK_BLEND_FACTOR_ONE_MINUS_SRC_COLOR;
        case BlendFactor::DstColor: return VK_BLEND_FACTOR_DST_COLOR;
        case BlendFactor::OneMinusDstColor: return VK_BLEND_FACTOR_ONE_MINUS_DST_COLOR;
        case BlendFactor::SrcAlpha: return VK_BLEND_FACTOR_SRC_ALPHA;
        case BlendFactor::OneMinusSrcAlpha: return VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        case BlendFactor::DstAlpha: return VK_BLEND_FACTOR_DST_ALPHA;
        case BlendFactor::OneMinusDstAlpha: return VK_BLEND_FACTOR_ONE_MINUS_DST_ALPHA;
        default: return VK_BLEND_FACTOR_ONE;
    }
}

inline VkBlendOp toVkBlendOp(BlendOp op) {
    switch (op) {
        case BlendOp::Add: return VK_BLEND_OP_ADD;
        case BlendOp::Subtract: return VK_BLEND_OP_SUBTRACT;
        case BlendOp::ReverseSubtract: return VK_BLEND_OP_REVERSE_SUBTRACT;
        case BlendOp::Min: return VK_BLEND_OP_MIN;
        case BlendOp::Max: return VK_BLEND_OP_MAX;
        default: return VK_BLEND_OP_ADD;
    }
}

inline VkShaderStageFlags toVkShaderStage(ShaderStage stage) {
    VkShaderStageFlags flags = 0;
    if ((stage & ShaderStage::Vertex) != ShaderStage::None) flags |= VK_SHADER_STAGE_VERTEX_BIT;
    if ((stage & ShaderStage::Fragment) != ShaderStage::None) flags |= VK_SHADER_STAGE_FRAGMENT_BIT;
    if ((stage & ShaderStage::Compute) != ShaderStage::None) flags |= VK_SHADER_STAGE_COMPUTE_BIT;
    if ((stage & ShaderStage::Geometry) != ShaderStage::None) flags |= VK_SHADER_STAGE_GEOMETRY_BIT;
    if ((stage & ShaderStage::TessellationControl) != ShaderStage::None) flags |= VK_SHADER_STAGE_TESSELLATION_CONTROL_BIT;
    if ((stage & ShaderStage::TessellationEvaluation) != ShaderStage::None) flags |= VK_SHADER_STAGE_TESSELLATION_EVALUATION_BIT;
    return flags;
}

inline VkShaderStageFlagBits toVkShaderStageBit(ShaderStage stage) {
    switch (stage) {
        case ShaderStage::Vertex: return VK_SHADER_STAGE_VERTEX_BIT;
        case ShaderStage::Fragment: return VK_SHADER_STAGE_FRAGMENT_BIT;
        case ShaderStage::Compute: return VK_SHADER_STAGE_COMPUTE_BIT;
        case ShaderStage::Geometry: return VK_SHADER_STAGE_GEOMETRY_BIT;
        case ShaderStage::TessellationControl: return VK_SHADER_STAGE_TESSELLATION_CONTROL_BIT;
        case ShaderStage::TessellationEvaluation: return VK_SHADER_STAGE_TESSELLATION_EVALUATION_BIT;
        default: return VK_SHADER_STAGE_VERTEX_BIT;
    }
}

inline VkIndexType toVkIndexType(IndexType type) {
    switch (type) {
        case IndexType::Uint16: return VK_INDEX_TYPE_UINT16;
        case IndexType::Uint32: return VK_INDEX_TYPE_UINT32;
        default: return VK_INDEX_TYPE_UINT32;
    }
}

inline VkFilter toVkFilter(Filter filter) {
    switch (filter) {
        case Filter::Nearest: return VK_FILTER_NEAREST;
        case Filter::Linear: return VK_FILTER_LINEAR;
        default: return VK_FILTER_LINEAR;
    }
}

inline VkSamplerMipmapMode toVkSamplerMipmapMode(Filter filter) {
    switch (filter) {
        case Filter::Nearest: return VK_SAMPLER_MIPMAP_MODE_NEAREST;
        case Filter::Linear: return VK_SAMPLER_MIPMAP_MODE_LINEAR;
        default: return VK_SAMPLER_MIPMAP_MODE_LINEAR;
    }
}

inline VkSamplerAddressMode toVkSamplerAddressMode(SamplerAddressMode mode) {
    switch (mode) {
        case SamplerAddressMode::Repeat: return VK_SAMPLER_ADDRESS_MODE_REPEAT;
        case SamplerAddressMode::MirroredRepeat: return VK_SAMPLER_ADDRESS_MODE_MIRRORED_REPEAT;
        case SamplerAddressMode::ClampToEdge: return VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        case SamplerAddressMode::ClampToBorder: return VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER;
        default: return VK_SAMPLER_ADDRESS_MODE_REPEAT;
    }
}

inline VkAttachmentLoadOp toVkAttachmentLoadOp(AttachmentLoadOp op) {
    switch (op) {
        case AttachmentLoadOp::Load: return VK_ATTACHMENT_LOAD_OP_LOAD;
        case AttachmentLoadOp::Clear: return VK_ATTACHMENT_LOAD_OP_CLEAR;
        case AttachmentLoadOp::DontCare: return VK_ATTACHMENT_LOAD_OP_DONT_CARE;
        default: return VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    }
}

inline VkAttachmentStoreOp toVkAttachmentStoreOp(AttachmentStoreOp op) {
    switch (op) {
        case AttachmentStoreOp::Store: return VK_ATTACHMENT_STORE_OP_STORE;
        case AttachmentStoreOp::DontCare: return VK_ATTACHMENT_STORE_OP_DONT_CARE;
        default: return VK_ATTACHMENT_STORE_OP_DONT_CARE;
    }
}

// Human-readable Vulkan result string
inline const char* vkResultToString(VkResult result) {
    switch (result) {
        case VK_SUCCESS:                        return "VK_SUCCESS";
        case VK_NOT_READY:                      return "VK_NOT_READY";
        case VK_TIMEOUT:                        return "VK_TIMEOUT";
        case VK_EVENT_SET:                      return "VK_EVENT_SET";
        case VK_EVENT_RESET:                    return "VK_EVENT_RESET";
        case VK_INCOMPLETE:                     return "VK_INCOMPLETE";
        case VK_ERROR_OUT_OF_HOST_MEMORY:       return "VK_ERROR_OUT_OF_HOST_MEMORY";
        case VK_ERROR_OUT_OF_DEVICE_MEMORY:     return "VK_ERROR_OUT_OF_DEVICE_MEMORY";
        case VK_ERROR_INITIALIZATION_FAILED:    return "VK_ERROR_INITIALIZATION_FAILED";
        case VK_ERROR_DEVICE_LOST:              return "VK_ERROR_DEVICE_LOST";
        case VK_ERROR_MEMORY_MAP_FAILED:        return "VK_ERROR_MEMORY_MAP_FAILED";
        case VK_ERROR_LAYER_NOT_PRESENT:        return "VK_ERROR_LAYER_NOT_PRESENT";
        case VK_ERROR_EXTENSION_NOT_PRESENT:    return "VK_ERROR_EXTENSION_NOT_PRESENT";
        case VK_ERROR_FEATURE_NOT_PRESENT:      return "VK_ERROR_FEATURE_NOT_PRESENT";
        case VK_ERROR_INCOMPATIBLE_DRIVER:      return "VK_ERROR_INCOMPATIBLE_DRIVER";
        case VK_ERROR_TOO_MANY_OBJECTS:         return "VK_ERROR_TOO_MANY_OBJECTS";
        case VK_ERROR_FORMAT_NOT_SUPPORTED:     return "VK_ERROR_FORMAT_NOT_SUPPORTED";
        case VK_ERROR_FRAGMENTED_POOL:          return "VK_ERROR_FRAGMENTED_POOL";
        case VK_ERROR_UNKNOWN:                  return "VK_ERROR_UNKNOWN";
        case VK_ERROR_SURFACE_LOST_KHR:         return "VK_ERROR_SURFACE_LOST_KHR";
        case VK_ERROR_NATIVE_WINDOW_IN_USE_KHR: return "VK_ERROR_NATIVE_WINDOW_IN_USE_KHR";
        case VK_SUBOPTIMAL_KHR:                 return "VK_SUBOPTIMAL_KHR";
        case VK_ERROR_OUT_OF_DATE_KHR:          return "VK_ERROR_OUT_OF_DATE_KHR";
        case VK_ERROR_VALIDATION_FAILED_EXT:    return "VK_ERROR_VALIDATION_FAILED_EXT";
        case VK_ERROR_OUT_OF_POOL_MEMORY:       return "VK_ERROR_OUT_OF_POOL_MEMORY";
        default:                                return "(unknown VkResult)";
    }
}

// Helper macro for Vulkan error checking
#define VK_CHECK(result) \
    do { \
        VkResult res = (result); \
        if (res != VK_SUCCESS) { \
            throw std::runtime_error(std::string("Vulkan error at ") + __FILE__ + ":" + \
                                     std::to_string(__LINE__) + " in " + __func__ + \
                                     " -> " + vkResultToString(res) + \
                                     " (" + std::to_string(static_cast<int>(res)) + ")"); \
        } \
    } while(0)

} // namespace vulkan
} // namespace rhi
