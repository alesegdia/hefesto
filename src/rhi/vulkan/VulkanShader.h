#pragma once

#include "../Shader.h"
#include "VulkanTypes.h"

namespace rhi {
namespace vulkan {

class VulkanDevice;

class VulkanShader : public Shader {
public:
    VulkanShader(VulkanDevice& device, const ShaderDesc& desc);
    ~VulkanShader() override;

    ShaderStage getStage() const override { return m_stage; }
    const char* getEntryPoint() const override { return m_entryPoint.c_str(); }
    const std::vector<ShaderReflectionBinding>& getBindings() const override { return m_bindings; }
    const std::vector<ShaderReflectionPushConstant>& getPushConstants() const override { return m_pushConstants; }

    // Vulkan-specific
    VkShaderModule getHandle() const { return m_shaderModule; }

private:
    VulkanDevice& m_device;
    VkShaderModule m_shaderModule = VK_NULL_HANDLE;
    
    ShaderStage m_stage = ShaderStage::Vertex;
    std::string m_entryPoint = "main";
    std::vector<ShaderReflectionBinding> m_bindings;
    std::vector<ShaderReflectionPushConstant> m_pushConstants;
};

} // namespace vulkan
} // namespace rhi
