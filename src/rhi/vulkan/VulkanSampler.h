#pragma once

#include "../Sampler.h"
#include "VulkanTypes.h"

namespace rhi {
namespace vulkan {

class VulkanDevice;

class VulkanSampler : public Sampler {
public:
    VulkanSampler(VulkanDevice& device, const SamplerDesc& desc);
    ~VulkanSampler() override;

    Filter getMagFilter() const override { return m_magFilter; }
    Filter getMinFilter() const override { return m_minFilter; }
    SamplerAddressMode getAddressModeU() const override { return m_addressModeU; }
    SamplerAddressMode getAddressModeV() const override { return m_addressModeV; }
    SamplerAddressMode getAddressModeW() const override { return m_addressModeW; }

    // Vulkan-specific
    VkSampler getHandle() const { return m_sampler; }

private:
    VulkanDevice& m_device;
    VkSampler m_sampler = VK_NULL_HANDLE;
    
    Filter m_magFilter = Filter::Linear;
    Filter m_minFilter = Filter::Linear;
    SamplerAddressMode m_addressModeU = SamplerAddressMode::Repeat;
    SamplerAddressMode m_addressModeV = SamplerAddressMode::Repeat;
    SamplerAddressMode m_addressModeW = SamplerAddressMode::Repeat;
};

} // namespace vulkan
} // namespace rhi
