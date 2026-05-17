#include "VulkanShader.h"
#include "VulkanDevice.h"
#include <stdexcept>
#include <fstream>
#include <unordered_map>
#include <unordered_set>

namespace rhi {
namespace vulkan {

// SPIR-V opcodes
static constexpr uint32_t SPIRV_MAGIC          = 0x07230203;
static constexpr uint32_t OP_DECORATE          = 71;
static constexpr uint32_t OP_MEMBER_DECORATE   = 72;
static constexpr uint32_t OP_TYPE_IMAGE        = 25;
static constexpr uint32_t OP_TYPE_SAMPLER      = 26;
static constexpr uint32_t OP_TYPE_SAMPLED_IMAGE= 27;
static constexpr uint32_t OP_TYPE_STRUCT       = 30;
static constexpr uint32_t OP_TYPE_POINTER      = 32;
static constexpr uint32_t OP_VARIABLE          = 59;

// SPIR-V decorations
static constexpr uint32_t DECORATION_BINDING        = 33;
static constexpr uint32_t DECORATION_DESCRIPTOR_SET = 34;
static constexpr uint32_t DECORATION_OFFSET         = 35;

// SPIR-V storage classes
static constexpr uint32_t SC_UNIFORM_CONSTANT = 0;
static constexpr uint32_t SC_UNIFORM          = 2;
static constexpr uint32_t SC_PUSH_CONSTANT    = 9;

static void reflectSPIRV(const uint32_t* code, size_t wordCount,
                          std::vector<ShaderReflectionBinding>& outBindings,
                          std::vector<ShaderReflectionPushConstant>& outPushConstants,
                          ShaderStage stage) {
    if (wordCount < 5 || code[0] != SPIRV_MAGIC) return;

    std::unordered_map<uint32_t, uint32_t> bindingMap;       // id -> binding
    std::unordered_map<uint32_t, uint32_t> setMap;           // id -> descriptor set
    std::unordered_map<uint32_t, uint32_t> variableTypes;    // id -> type_id
    std::unordered_map<uint32_t, uint32_t> storageClasses;   // id -> storage_class
    std::unordered_map<uint32_t, uint32_t> pointerPointedTo; // ptr_type_id -> pointed_type_id
    std::unordered_set<uint32_t> sampledImageTypes;           // type ids
    std::unordered_set<uint32_t> samplerTypes;                // type ids
    std::unordered_set<uint32_t> structTypes;                 // type ids

    // Maps for push constant size: struct_id -> vector of (member_idx -> offset)
    std::unordered_map<uint32_t, std::unordered_map<uint32_t, uint32_t>> memberOffsets;
    // struct_id -> member count (derived from OpTypeStruct)
    std::unordered_map<uint32_t, uint32_t> structMemberCounts;

    size_t i = 5; // skip header
    while (i < wordCount) {
        uint32_t word0    = code[i];
        uint32_t opcode   = word0 & 0xFFFF;
        uint32_t wc       = word0 >> 16;
        if (wc == 0 || i + wc > wordCount) break;

        switch (opcode) {
            case OP_TYPE_SAMPLER:
                if (wc >= 2) samplerTypes.insert(code[i + 1]);
                break;
            case OP_TYPE_SAMPLED_IMAGE:
                if (wc >= 2) sampledImageTypes.insert(code[i + 1]);
                break;
            case OP_TYPE_IMAGE:
                // treated same as sampled image for binding purposes
                if (wc >= 2) sampledImageTypes.insert(code[i + 1]);
                break;
            case OP_TYPE_STRUCT:
                if (wc >= 2) {
                    structTypes.insert(code[i + 1]);
                    structMemberCounts[code[i + 1]] = wc - 2; // members start at word 2
                }
                break;
            case OP_TYPE_POINTER:
                if (wc >= 4) {
                    uint32_t resultId  = code[i + 1];
                    uint32_t pointedTo = code[i + 3];
                    pointerPointedTo[resultId] = pointedTo;
                }
                break;
            case OP_VARIABLE:
                if (wc >= 4) {
                    uint32_t typeId  = code[i + 1];
                    uint32_t resultId= code[i + 2];
                    uint32_t sc      = code[i + 3];
                    variableTypes[resultId]  = typeId;
                    storageClasses[resultId] = sc;
                }
                break;
            case OP_DECORATE:
                if (wc >= 4) {
                    uint32_t id   = code[i + 1];
                    uint32_t deco = code[i + 2];
                    uint32_t val  = code[i + 3];
                    if (deco == DECORATION_BINDING)        bindingMap[id] = val;
                    if (deco == DECORATION_DESCRIPTOR_SET) setMap[id]     = val;
                }
                break;
            case OP_MEMBER_DECORATE:
                if (wc >= 5) {
                    uint32_t structId  = code[i + 1];
                    uint32_t member    = code[i + 2];
                    uint32_t deco      = code[i + 3];
                    uint32_t val       = code[i + 4];
                    if (deco == DECORATION_OFFSET) {
                        memberOffsets[structId][member] = val;
                    }
                }
                break;
            default:
                break;
        }
        i += wc;
    }

    // Build descriptor bindings
    for (const auto& [varId, typeId] : variableTypes) {
        uint32_t sc = storageClasses[varId];
        if (sc != SC_UNIFORM_CONSTANT && sc != SC_UNIFORM) continue;

        auto bIt = bindingMap.find(varId);
        auto sIt = setMap.find(varId);
        if (bIt == bindingMap.end() || sIt == setMap.end()) continue;

        // Follow pointer to determine descriptor type
        auto ptrIt = pointerPointedTo.find(typeId);
        if (ptrIt == pointerPointedTo.end()) continue;
        uint32_t pointedType = ptrIt->second;

        DescriptorType descType;
        if (sc == SC_UNIFORM_CONSTANT) {
            if (sampledImageTypes.count(pointedType)) {
                descType = DescriptorType::CombinedImageSampler;
            } else if (samplerTypes.count(pointedType)) {
                descType = DescriptorType::Sampler;
            } else {
                continue; // unknown
            }
        } else { // SC_UNIFORM
            descType = DescriptorType::UniformBuffer;
        }

        ShaderReflectionBinding rb;
        rb.set            = sIt->second;
        rb.binding        = bIt->second;
        rb.descriptorType = descType;
        rb.count          = 1;
        outBindings.push_back(rb);
    }

    // Build push constant ranges: find push constant variables
    for (const auto& [varId, sc] : storageClasses) {
        if (sc != SC_PUSH_CONSTANT) continue;

        uint32_t typeId = variableTypes[varId];
        auto ptrIt = pointerPointedTo.find(typeId);
        if (ptrIt == pointerPointedTo.end()) continue;
        uint32_t structId = ptrIt->second;
        if (!structTypes.count(structId)) continue;

        // Compute size from member offsets: max offset among all members.
        // We don't know member sizes precisely, so we estimate by sorting offsets
        // and assuming the last member is at least 4 bytes.
        const auto& offsets = memberOffsets[structId];
        if (offsets.empty()) continue;

        uint32_t maxOffset = 0;
        for (const auto& [memberIdx, offset] : offsets) {
            if (offset > maxOffset) maxOffset = offset;
        }
        // Conservative: add 64 bytes (covers a mat4) for the last member
        uint32_t size = maxOffset + 64;

        ShaderReflectionPushConstant pc;
        pc.stageFlags = stage;
        pc.offset     = 0;
        pc.size       = size;
        outPushConstants.push_back(pc);
        break; // only one push constant block per shader
    }
}

VulkanShader::VulkanShader(VulkanDevice& device, const ShaderDesc& desc)
    : m_device(device)
    , m_stage(desc.stage)
    , m_entryPoint(desc.entryPoint ? desc.entryPoint : "main") {
    
    if (!desc.code || desc.codeSize == 0) {
        throw std::runtime_error("Shader code is empty");
    }

    VkShaderModuleCreateInfo createInfo = {};
    createInfo.sType    = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    createInfo.codeSize = desc.codeSize;
    createInfo.pCode    = static_cast<const uint32_t*>(desc.code);

    VK_CHECK(vkCreateShaderModule(device.GetDevice(), &createInfo, nullptr, &m_shaderModule));

    if (desc.debugName) {
        device.SetDebugName(VK_OBJECT_TYPE_SHADER_MODULE, 
                           reinterpret_cast<uint64_t>(m_shaderModule), desc.debugName);
    }

    reflectSPIRV(static_cast<const uint32_t*>(desc.code),
                 desc.codeSize / sizeof(uint32_t),
                 m_bindings, m_pushConstants, m_stage);
}

VulkanShader::~VulkanShader() {
    if (m_shaderModule != VK_NULL_HANDLE) {
        vkDestroyShaderModule(m_device.GetDevice(), m_shaderModule, nullptr);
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
