#include "VulkanShader.h"
#include "VulkanDevice.h"
#include <stdexcept>
#include <fstream>

namespace rhi {
namespace vulkan {

VulkanShader::VulkanShader(VulkanDevice& device, const ShaderDesc& desc)
    : m_device(device)
    , m_stage(desc.stage)
    , m_entryPoint(desc.entryPoint ? desc.entryPoint : "main") {
    
    if (!desc.code || desc.codeSize == 0) {
        throw std::runtime_error("Shader code is empty");
    }

    VkShaderModuleCreateInfo createInfo = {};
    createInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    createInfo.codeSize = desc.codeSize;
    createInfo.pCode = static_cast<const uint32_t*>(desc.code);

    VK_CHECK(vkCreateShaderModule(device.getDevice(), &createInfo, nullptr, &m_shaderModule));

    if (desc.debugName) {
        device.setDebugName(VK_OBJECT_TYPE_SHADER_MODULE, 
                           reinterpret_cast<uint64_t>(m_shaderModule), desc.debugName);
    }

    // TODO: Implement SPIR-V reflection to populate m_bindings and m_pushConstants
}

VulkanShader::~VulkanShader() {
    if (m_shaderModule != VK_NULL_HANDLE) {
        vkDestroyShaderModule(m_device.getDevice(), m_shaderModule, nullptr);
    }
}

} // namespace vulkan

// Utility function to load SPIR-V from file
std::vector<uint32_t> loadSPIRV(const std::string& filepath) {
    std::ifstream file(filepath, std::ios::ate | std::ios::binary);

    if (!file.is_open()) {
        throw std::runtime_error("Failed to open shader file: " + filepath);
    }

    size_t fileSize = static_cast<size_t>(file.tellg());
    
    if (fileSize % sizeof(uint32_t) != 0) {
        throw std::runtime_error("Invalid SPIR-V file size");
    }

    std::vector<uint32_t> buffer(fileSize / sizeof(uint32_t));
    file.seekg(0);
    file.read(reinterpret_cast<char*>(buffer.data()), fileSize);
    file.close();

    return buffer;
}

} // namespace rhi
