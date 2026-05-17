#pragma once

#include "RHITypes.h"
#include <vector>

namespace rhi {

struct VertexInputBinding {
    uint32_t binding = 0;
    uint32_t stride = 0;
    bool perInstance = false;
};

struct VertexInputAttribute {
    uint32_t location = 0;
    uint32_t binding = 0;
    Format format = Format::R32G32B32_FLOAT;
    uint32_t offset = 0;
};

struct RasterizationState {
    bool depthClampEnable = false;
    bool rasterizerDiscardEnable = false;
    bool wireframeMode = false;
    CullMode cullMode = CullMode::Back;
    FrontFace frontFace = FrontFace::CounterClockwise;
    bool depthBiasEnable = false;
    float depthBiasConstantFactor = 0.0f;
    float depthBiasClamp = 0.0f;
    float depthBiasSlopeFactor = 0.0f;
    float lineWidth = 1.0f;
};

struct DepthStencilState {
    bool depthTestEnable = true;
    bool depthWriteEnable = true;
    CompareOp depthCompareOp = CompareOp::Less;
    bool depthBoundsTestEnable = false;
    bool stencilTestEnable = false;
    float minDepthBounds = 0.0f;
    float maxDepthBounds = 1.0f;
};

struct ColorBlendAttachment {
    bool blendEnable = false;
    BlendFactor srcColorBlendFactor = BlendFactor::One;
    BlendFactor dstColorBlendFactor = BlendFactor::Zero;
    BlendOp colorBlendOp = BlendOp::Add;
    BlendFactor srcAlphaBlendFactor = BlendFactor::One;
    BlendFactor dstAlphaBlendFactor = BlendFactor::Zero;
    BlendOp alphaBlendOp = BlendOp::Add;
    uint32_t colorWriteMask = 0xF; // RGBA
};

struct ColorBlendState {
    bool logicOpEnable = false;
    std::vector<ColorBlendAttachment> attachments;
    float blendConstants[4] = {0.0f, 0.0f, 0.0f, 0.0f};
};

struct MultisampleState {
    uint32_t sampleCount = 1;
    bool sampleShadingEnable = false;
    float minSampleShading = 1.0f;
    bool alphaToCoverageEnable = false;
    bool alphaToOneEnable = false;
};

struct PipelineDesc {
    // Shaders
    Shader* vertexShader = nullptr;
    Shader* fragmentShader = nullptr;
    Shader* geometryShader = nullptr;
    Shader* tessControlShader = nullptr;
    Shader* tessEvalShader = nullptr;

    // Vertex input
    std::vector<VertexInputBinding> vertexBindings;
    std::vector<VertexInputAttribute> vertexAttributes;

    // Input assembly
    PrimitiveTopology topology = PrimitiveTopology::TriangleList;
    bool primitiveRestartEnable = false;

    // States
    RasterizationState rasterization;
    DepthStencilState depthStencil;
    ColorBlendState colorBlend;
    MultisampleState multisample;

    // Dynamic states
    bool dynamicViewport = true;
    bool dynamicScissor = true;
    bool dynamicLineWidth = false;
    bool dynamicDepthBias = false;
    bool dynamicBlendConstants = false;
    bool dynamicStencilReference = false;

    // Render pass compatibility
    RenderPass* renderPass = nullptr;
    uint32_t subpass = 0;

    const char* debugName = nullptr;
};

struct ComputePipelineDesc {
    Shader* computeShader = nullptr;
    const char* debugName = nullptr;
};

class Pipeline {
public:
    virtual ~Pipeline() = default;

    // Non-copyable
    Pipeline(const Pipeline&) = delete;
    Pipeline& operator=(const Pipeline&) = delete;

    // Movable
    Pipeline(Pipeline&&) = default;
    Pipeline& operator=(Pipeline&&) = default;

    virtual bool IsCompute() const = 0;

protected:
    Pipeline() = default;
};

} // namespace rhi
