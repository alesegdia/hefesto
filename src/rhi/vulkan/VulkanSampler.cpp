#include "VulkanSampler.h"
#include "VulkanDevice.h"

namespace rhi {
namespace vulkan {

VulkanSampler::VulkanSampler(VulkanDevice& device, const SamplerDesc& desc)
    : m_device(device)
    , m_magFilter(desc.magFilter)
    , m_minFilter(desc.minFilter)
    , m_addressModeU(desc.addressModeU)
    , m_addressModeV(desc.addressModeV)
    , m_addressModeW(desc.addressModeW) {
    
    VkSamplerCreateInfo samplerInfo = {};
    samplerInfo.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    samplerInfo.magFilter = toVkFilter(desc.magFilter);
    samplerInfo.minFilter = toVkFilter(desc.minFilter);
    samplerInfo.mipmapMode = toVkSamplerMipmapMode(desc.mipmapMode);
    samplerInfo.addressModeU = toVkSamplerAddressMode(desc.addressModeU);
    samplerInfo.addressModeV = toVkSamplerAddressMode(desc.addressModeV);
    samplerInfo.addressModeW = toVkSamplerAddressMode(desc.addressModeW);
    samplerInfo.mipLodBias = desc.mipLodBias;
    samplerInfo.anisotropyEnable = desc.anisotropyEnable ? VK_TRUE : VK_FALSE;
    samplerInfo.maxAnisotropy = desc.maxAnisotropy;
    samplerInfo.compareEnable = desc.compareEnable ? VK_TRUE : VK_FALSE;
    samplerInfo.compareOp = toVkCompareOp(desc.compareOp);
    samplerInfo.minLod = desc.minLod;
    samplerInfo.maxLod = desc.maxLod;
    samplerInfo.borderColor = VK_BORDER_COLOR_INT_OPAQUE_BLACK;
    samplerInfo.unnormalizedCoordinates = VK_FALSE;

    VK_CHECK(vkCreateSampler(device.getDevice(), &samplerInfo, nullptr, &m_sampler));

    if (desc.debugName) {
        device.setDebugName(VK_OBJECT_TYPE_SAMPLER, 
                           reinterpret_cast<uint64_t>(m_sampler), desc.debugName);
    }
}

VulkanSampler::~VulkanSampler() {
    if (m_sampler != VK_NULL_HANDLE) {
        vkDestroySampler(m_device.getDevice(), m_sampler, nullptr);
    }
}

} // namespace vulkan
} // namespace rhi
