#pragma once

#include "RHITypes.h"
#include <vector>
#include <string>

namespace rhi {

struct ShaderDesc {
    ShaderStage stage = ShaderStage::Vertex;
    const void* code = nullptr;           // SPIR-V bytecode
    size_t codeSize = 0;
    const char* entryPoint = "main";
    const char* debugName = nullptr;
};

struct ShaderReflectionBinding {
    uint32_t set = 0;
    uint32_t binding = 0;
    DescriptorType descriptorType = DescriptorType::UniformBuffer;
    uint32_t count = 1;
    std::string name;
};

struct ShaderReflectionPushConstant {
    ShaderStage stageFlags = ShaderStage::None;
    uint32_t offset = 0;
    uint32_t size = 0;
};

class Shader {
public:
    virtual ~Shader() = default;

    // Non-copyable
    Shader(const Shader&) = delete;
    Shader& operator=(const Shader&) = delete;

    // Movable
    Shader(Shader&&) = default;
    Shader& operator=(Shader&&) = default;

    virtual ShaderStage GetStage() const = 0;
    virtual const char* GetEntryPoint() const = 0;

    // Reflection (optional, may not be available for all backends)
    virtual const std::vector<ShaderReflectionBinding>& GetBindings() const = 0;
    virtual const std::vector<ShaderReflectionPushConstant>& GetPushConstants() const = 0;

protected:
    Shader() = default;
};

// Utility function to load SPIR-V from file
std::vector<uint32_t> loadSPIRV(const std::string& filepath);

} // namespace rhi
