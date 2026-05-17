#pragma once

#include "../Pipeline.h"
#include "VulkanTypes.h"

namespace rhi {
namespace vulkan {

class VulkanDevice;
class VulkanShader;
class VulkanRenderPass;

class VulkanPipeline : public Pipeline {
public:
    VulkanPipeline(VulkanDevice& device, const PipelineDesc& desc);
    VulkanPipeline(VulkanDevice& device, const ComputePipelineDesc& desc);
    ~VulkanPipeline() override;

    bool IsCompute() const override { return m_isCompute; }

    // Vulkan-specific
    VkPipeline GetHandle() const { return m_pipeline; }
    VkPipelineLayout GetLayout() const { return m_pipelineLayout; }
    VkDescriptorSetLayout GetDescriptorSetLayout() const { return m_descriptorSetLayout; }

private:
    void CreateGraphicsPipeline(const PipelineDesc& desc);
    void CreateComputePipeline(const ComputePipelineDesc& desc);
    void CreatePipelineLayout(const std::vector<VulkanShader*>& shaders);

    VulkanDevice& m_device;
    VkPipeline m_pipeline = VK_NULL_HANDLE;
    VkPipelineLayout m_pipelineLayout = VK_NULL_HANDLE;
    VkDescriptorSetLayout m_descriptorSetLayout = VK_NULL_HANDLE;
    bool m_isCompute = false;
};

} // namespace vulkan
} // namespace rhi
