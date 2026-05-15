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

    bool isCompute() const override { return m_isCompute; }

    // Vulkan-specific
    VkPipeline getHandle() const { return m_pipeline; }
    VkPipelineLayout getLayout() const { return m_pipelineLayout; }
    VkDescriptorSetLayout getDescriptorSetLayout() const { return m_descriptorSetLayout; }

private:
    void createGraphicsPipeline(const PipelineDesc& desc);
    void createComputePipeline(const ComputePipelineDesc& desc);
    void createPipelineLayout(const std::vector<VulkanShader*>& shaders);

    VulkanDevice& m_device;
    VkPipeline m_pipeline = VK_NULL_HANDLE;
    VkPipelineLayout m_pipelineLayout = VK_NULL_HANDLE;
    VkDescriptorSetLayout m_descriptorSetLayout = VK_NULL_HANDLE;
    bool m_isCompute = false;
};

} // namespace vulkan
} // namespace rhi
