#include "VulkanPipeline.h"
#include "VulkanDevice.h"
#include "VulkanShader.h"
#include "VulkanRenderPass.h"
#include <stdexcept>
#include <iostream>

namespace rhi {
namespace vulkan {

VulkanPipeline::VulkanPipeline(VulkanDevice& device, const PipelineDesc& desc)
    : m_device(device)
    , m_isCompute(false) {
    createGraphicsPipeline(desc);

    if (desc.debugName) {
        device.setDebugName(VK_OBJECT_TYPE_PIPELINE, 
                           reinterpret_cast<uint64_t>(m_pipeline), desc.debugName);
    }
}

VulkanPipeline::VulkanPipeline(VulkanDevice& device, const ComputePipelineDesc& desc)
    : m_device(device)
    , m_isCompute(true) {
    createComputePipeline(desc);

    if (desc.debugName) {
        device.setDebugName(VK_OBJECT_TYPE_PIPELINE, 
                           reinterpret_cast<uint64_t>(m_pipeline), desc.debugName);
    }
}

VulkanPipeline::~VulkanPipeline() {
    if (m_pipeline != VK_NULL_HANDLE) {
        vkDestroyPipeline(m_device.getDevice(), m_pipeline, nullptr);
    }
    if (m_pipelineLayout != VK_NULL_HANDLE) {
        vkDestroyPipelineLayout(m_device.getDevice(), m_pipelineLayout, nullptr);
    }
    if (m_descriptorSetLayout != VK_NULL_HANDLE) {
        vkDestroyDescriptorSetLayout(m_device.getDevice(), m_descriptorSetLayout, nullptr);
    }
}

void VulkanPipeline::createPipelineLayout(const std::vector<VulkanShader*>& shaders) {
    // Collect all descriptor bindings from shader reflection
    std::vector<VkDescriptorSetLayoutBinding> layoutBindings;
    for (auto* shader : shaders) {
        if (!shader) continue;
        for (const auto& rb : shader->getBindings()) {
            VkDescriptorSetLayoutBinding lb = {};
            lb.binding         = rb.binding;
            lb.descriptorCount = rb.count;
            lb.stageFlags      = toVkShaderStage(shader->getStage());

            switch (rb.descriptorType) {
                case DescriptorType::UniformBuffer:
                    lb.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER; break;
                case DescriptorType::StorageBuffer:
                    lb.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER; break;
                case DescriptorType::CombinedImageSampler:
                    lb.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER; break;
                case DescriptorType::SampledImage:
                    lb.descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE; break;
                case DescriptorType::StorageImage:
                    lb.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE; break;
                case DescriptorType::Sampler:
                    lb.descriptorType = VK_DESCRIPTOR_TYPE_SAMPLER; break;
                default:
                    lb.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER; break;
            }

            // Merge if same binding already exists (multiple shader stages)
            bool merged = false;
            for (auto& existing : layoutBindings) {
                if (existing.binding == lb.binding && existing.descriptorType == lb.descriptorType) {
                    existing.stageFlags |= lb.stageFlags;
                    merged = true;
                    break;
                }
            }
            if (!merged) layoutBindings.push_back(lb);
        }
    }

    VkDescriptorSetLayoutCreateInfo layoutInfo = {};
    layoutInfo.sType        = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    layoutInfo.bindingCount = static_cast<uint32_t>(layoutBindings.size());
    layoutInfo.pBindings    = layoutBindings.empty() ? nullptr : layoutBindings.data();

    std::cout << "[Pipeline] Creating descriptor set layout with "
              << layoutBindings.size() << " binding(s):" << std::endl;
    for (const auto& lb : layoutBindings) {
        const char* typeName =
            (lb.descriptorType == VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER)          ? "UniformBuffer" :
            (lb.descriptorType == VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER)  ? "CombinedImageSampler" :
            (lb.descriptorType == VK_DESCRIPTOR_TYPE_STORAGE_BUFFER)          ? "StorageBuffer" :
            (lb.descriptorType == VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE)           ? "SampledImage" :
            (lb.descriptorType == VK_DESCRIPTOR_TYPE_SAMPLER)                 ? "Sampler" : "other";
        std::cout << "[Pipeline]   binding=" << lb.binding
                  << " type=" << typeName
                  << " count=" << lb.descriptorCount << std::endl;
    }

    VK_CHECK(vkCreateDescriptorSetLayout(m_device.getDevice(), &layoutInfo, nullptr,
                                         &m_descriptorSetLayout));

    // Collect push constant ranges from shader reflection
    std::vector<VkPushConstantRange> pushConstantRanges;
    for (auto* shader : shaders) {
        if (!shader) continue;
        for (const auto& pc : shader->getPushConstants()) {
            VkPushConstantRange range = {};
            range.stageFlags = toVkShaderStage(pc.stageFlags);
            range.offset     = pc.offset;
            range.size       = pc.size;
            pushConstantRanges.push_back(range);
        }
    }

    // If no push constants found via reflection, use a generous default covering all stages
    if (pushConstantRanges.empty()) {
        VkPushConstantRange defaultRange = {};
        defaultRange.stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
        defaultRange.offset     = 0;
        defaultRange.size       = 256;
        pushConstantRanges.push_back(defaultRange);
    }

    VkPipelineLayoutCreateInfo pipelineLayoutInfo = {};
    pipelineLayoutInfo.sType                  = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    pipelineLayoutInfo.setLayoutCount         = 1;
    pipelineLayoutInfo.pSetLayouts            = &m_descriptorSetLayout;
    pipelineLayoutInfo.pushConstantRangeCount = static_cast<uint32_t>(pushConstantRanges.size());
    pipelineLayoutInfo.pPushConstantRanges    = pushConstantRanges.data();

    VK_CHECK(vkCreatePipelineLayout(m_device.getDevice(), &pipelineLayoutInfo, nullptr,
                                    &m_pipelineLayout));
}

void VulkanPipeline::createGraphicsPipeline(const PipelineDesc& desc) {
    std::vector<VulkanShader*> shaders;
    std::vector<VkPipelineShaderStageCreateInfo> shaderStages;

    auto addShaderStage = [&](Shader* shader, VkShaderStageFlagBits stage) {
        if (shader) {
            auto* vkShader = static_cast<VulkanShader*>(shader);
            shaders.push_back(vkShader);
            
            VkPipelineShaderStageCreateInfo stageInfo = {};
            stageInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
            stageInfo.stage = stage;
            stageInfo.module = vkShader->getHandle();
            stageInfo.pName = vkShader->getEntryPoint();
            shaderStages.push_back(stageInfo);
        }
    };

    addShaderStage(desc.vertexShader, VK_SHADER_STAGE_VERTEX_BIT);
    addShaderStage(desc.fragmentShader, VK_SHADER_STAGE_FRAGMENT_BIT);
    addShaderStage(desc.geometryShader, VK_SHADER_STAGE_GEOMETRY_BIT);
    addShaderStage(desc.tessControlShader, VK_SHADER_STAGE_TESSELLATION_CONTROL_BIT);
    addShaderStage(desc.tessEvalShader, VK_SHADER_STAGE_TESSELLATION_EVALUATION_BIT);

    createPipelineLayout(shaders);

    // Vertex input
    std::vector<VkVertexInputBindingDescription> bindingDescs;
    for (const auto& binding : desc.vertexBindings) {
        VkVertexInputBindingDescription bindingDesc = {};
        bindingDesc.binding = binding.binding;
        bindingDesc.stride = binding.stride;
        bindingDesc.inputRate = binding.perInstance ? 
            VK_VERTEX_INPUT_RATE_INSTANCE : VK_VERTEX_INPUT_RATE_VERTEX;
        bindingDescs.push_back(bindingDesc);
    }

    std::vector<VkVertexInputAttributeDescription> attributeDescs;
    for (const auto& attr : desc.vertexAttributes) {
        VkVertexInputAttributeDescription attrDesc = {};
        attrDesc.location = attr.location;
        attrDesc.binding = attr.binding;
        attrDesc.format = toVkFormat(attr.format);
        attrDesc.offset = attr.offset;
        attributeDescs.push_back(attrDesc);
    }

    VkPipelineVertexInputStateCreateInfo vertexInputInfo = {};
    vertexInputInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
    vertexInputInfo.vertexBindingDescriptionCount = static_cast<uint32_t>(bindingDescs.size());
    vertexInputInfo.pVertexBindingDescriptions = bindingDescs.data();
    vertexInputInfo.vertexAttributeDescriptionCount = static_cast<uint32_t>(attributeDescs.size());
    vertexInputInfo.pVertexAttributeDescriptions = attributeDescs.data();

    // Input assembly
    VkPipelineInputAssemblyStateCreateInfo inputAssembly = {};
    inputAssembly.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
    inputAssembly.topology = toVkPrimitiveTopology(desc.topology);
    inputAssembly.primitiveRestartEnable = desc.primitiveRestartEnable ? VK_TRUE : VK_FALSE;

    // Viewport (dynamic)
    VkPipelineViewportStateCreateInfo viewportState = {};
    viewportState.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
    viewportState.viewportCount = 1;
    viewportState.scissorCount = 1;

    // Rasterization
    VkPipelineRasterizationStateCreateInfo rasterizer = {};
    rasterizer.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
    rasterizer.depthClampEnable = desc.rasterization.depthClampEnable ? VK_TRUE : VK_FALSE;
    rasterizer.rasterizerDiscardEnable = desc.rasterization.rasterizerDiscardEnable ? VK_TRUE : VK_FALSE;
    rasterizer.polygonMode = desc.rasterization.wireframeMode ? VK_POLYGON_MODE_LINE : VK_POLYGON_MODE_FILL;
    rasterizer.cullMode = toVkCullMode(desc.rasterization.cullMode);
    rasterizer.frontFace = toVkFrontFace(desc.rasterization.frontFace);
    rasterizer.depthBiasEnable = desc.rasterization.depthBiasEnable ? VK_TRUE : VK_FALSE;
    rasterizer.depthBiasConstantFactor = desc.rasterization.depthBiasConstantFactor;
    rasterizer.depthBiasClamp = desc.rasterization.depthBiasClamp;
    rasterizer.depthBiasSlopeFactor = desc.rasterization.depthBiasSlopeFactor;
    rasterizer.lineWidth = desc.rasterization.lineWidth;

    // Multisampling
    VkPipelineMultisampleStateCreateInfo multisampling = {};
    multisampling.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
    multisampling.rasterizationSamples = static_cast<VkSampleCountFlagBits>(desc.multisample.sampleCount);
    multisampling.sampleShadingEnable = desc.multisample.sampleShadingEnable ? VK_TRUE : VK_FALSE;
    multisampling.minSampleShading = desc.multisample.minSampleShading;
    multisampling.alphaToCoverageEnable = desc.multisample.alphaToCoverageEnable ? VK_TRUE : VK_FALSE;
    multisampling.alphaToOneEnable = desc.multisample.alphaToOneEnable ? VK_TRUE : VK_FALSE;

    // Depth stencil
    VkPipelineDepthStencilStateCreateInfo depthStencil = {};
    depthStencil.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
    depthStencil.depthTestEnable = desc.depthStencil.depthTestEnable ? VK_TRUE : VK_FALSE;
    depthStencil.depthWriteEnable = desc.depthStencil.depthWriteEnable ? VK_TRUE : VK_FALSE;
    depthStencil.depthCompareOp = toVkCompareOp(desc.depthStencil.depthCompareOp);
    depthStencil.depthBoundsTestEnable = desc.depthStencil.depthBoundsTestEnable ? VK_TRUE : VK_FALSE;
    depthStencil.stencilTestEnable = desc.depthStencil.stencilTestEnable ? VK_TRUE : VK_FALSE;
    depthStencil.minDepthBounds = desc.depthStencil.minDepthBounds;
    depthStencil.maxDepthBounds = desc.depthStencil.maxDepthBounds;

    // Color blending
    std::vector<VkPipelineColorBlendAttachmentState> colorBlendAttachments;
    for (const auto& attachment : desc.colorBlend.attachments) {
        VkPipelineColorBlendAttachmentState blendAttachment = {};
        blendAttachment.blendEnable = attachment.blendEnable ? VK_TRUE : VK_FALSE;
        blendAttachment.srcColorBlendFactor = toVkBlendFactor(attachment.srcColorBlendFactor);
        blendAttachment.dstColorBlendFactor = toVkBlendFactor(attachment.dstColorBlendFactor);
        blendAttachment.colorBlendOp = toVkBlendOp(attachment.colorBlendOp);
        blendAttachment.srcAlphaBlendFactor = toVkBlendFactor(attachment.srcAlphaBlendFactor);
        blendAttachment.dstAlphaBlendFactor = toVkBlendFactor(attachment.dstAlphaBlendFactor);
        blendAttachment.alphaBlendOp = toVkBlendOp(attachment.alphaBlendOp);
        blendAttachment.colorWriteMask = attachment.colorWriteMask;
        colorBlendAttachments.push_back(blendAttachment);
    }

    // Default attachment if none specified
    if (colorBlendAttachments.empty()) {
        VkPipelineColorBlendAttachmentState blendAttachment = {};
        blendAttachment.blendEnable = VK_FALSE;
        blendAttachment.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
                                         VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
        colorBlendAttachments.push_back(blendAttachment);
    }

    VkPipelineColorBlendStateCreateInfo colorBlending = {};
    colorBlending.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
    colorBlending.logicOpEnable = desc.colorBlend.logicOpEnable ? VK_TRUE : VK_FALSE;
    colorBlending.logicOp = VK_LOGIC_OP_COPY;
    colorBlending.attachmentCount = static_cast<uint32_t>(colorBlendAttachments.size());
    colorBlending.pAttachments = colorBlendAttachments.data();
    colorBlending.blendConstants[0] = desc.colorBlend.blendConstants[0];
    colorBlending.blendConstants[1] = desc.colorBlend.blendConstants[1];
    colorBlending.blendConstants[2] = desc.colorBlend.blendConstants[2];
    colorBlending.blendConstants[3] = desc.colorBlend.blendConstants[3];

    // Dynamic state
    std::vector<VkDynamicState> dynamicStates;
    if (desc.dynamicViewport) dynamicStates.push_back(VK_DYNAMIC_STATE_VIEWPORT);
    if (desc.dynamicScissor) dynamicStates.push_back(VK_DYNAMIC_STATE_SCISSOR);
    if (desc.dynamicLineWidth) dynamicStates.push_back(VK_DYNAMIC_STATE_LINE_WIDTH);
    if (desc.dynamicDepthBias) dynamicStates.push_back(VK_DYNAMIC_STATE_DEPTH_BIAS);
    if (desc.dynamicBlendConstants) dynamicStates.push_back(VK_DYNAMIC_STATE_BLEND_CONSTANTS);
    if (desc.dynamicStencilReference) dynamicStates.push_back(VK_DYNAMIC_STATE_STENCIL_REFERENCE);

    VkPipelineDynamicStateCreateInfo dynamicState = {};
    dynamicState.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
    dynamicState.dynamicStateCount = static_cast<uint32_t>(dynamicStates.size());
    dynamicState.pDynamicStates = dynamicStates.data();

    // Create pipeline
    VkGraphicsPipelineCreateInfo pipelineInfo = {};
    pipelineInfo.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    pipelineInfo.stageCount = static_cast<uint32_t>(shaderStages.size());
    pipelineInfo.pStages = shaderStages.data();
    pipelineInfo.pVertexInputState = &vertexInputInfo;
    pipelineInfo.pInputAssemblyState = &inputAssembly;
    pipelineInfo.pViewportState = &viewportState;
    pipelineInfo.pRasterizationState = &rasterizer;
    pipelineInfo.pMultisampleState = &multisampling;
    pipelineInfo.pDepthStencilState = &depthStencil;
    pipelineInfo.pColorBlendState = &colorBlending;
    pipelineInfo.pDynamicState = &dynamicState;
    pipelineInfo.layout = m_pipelineLayout;
    
    if (desc.renderPass) {
        pipelineInfo.renderPass = static_cast<VulkanRenderPass*>(desc.renderPass)->getHandle();
    }
    pipelineInfo.subpass = desc.subpass;

    VK_CHECK(vkCreateGraphicsPipelines(m_device.getDevice(), VK_NULL_HANDLE, 1, 
                                       &pipelineInfo, nullptr, &m_pipeline));
}

void VulkanPipeline::createComputePipeline(const ComputePipelineDesc& desc) {
    if (!desc.computeShader) {
        throw std::runtime_error("Compute pipeline requires a compute shader");
    }

    auto* computeShader = static_cast<VulkanShader*>(desc.computeShader);
    createPipelineLayout({computeShader});

    VkPipelineShaderStageCreateInfo stageInfo = {};
    stageInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stageInfo.stage = VK_SHADER_STAGE_COMPUTE_BIT;
    stageInfo.module = computeShader->getHandle();
    stageInfo.pName = computeShader->getEntryPoint();

    VkComputePipelineCreateInfo pipelineInfo = {};
    pipelineInfo.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO;
    pipelineInfo.stage = stageInfo;
    pipelineInfo.layout = m_pipelineLayout;

    VK_CHECK(vkCreateComputePipelines(m_device.getDevice(), VK_NULL_HANDLE, 1, 
                                      &pipelineInfo, nullptr, &m_pipeline));
}

} // namespace vulkan
} // namespace rhi
