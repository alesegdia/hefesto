#pragma once

#include "RHITypes.h"

namespace rhi {

struct SamplerDesc {
    Filter magFilter = Filter::Linear;
    Filter minFilter = Filter::Linear;
    Filter mipmapMode = Filter::Linear;
    SamplerAddressMode addressModeU = SamplerAddressMode::Repeat;
    SamplerAddressMode addressModeV = SamplerAddressMode::Repeat;
    SamplerAddressMode addressModeW = SamplerAddressMode::Repeat;
    float mipLodBias = 0.0f;
    bool anisotropyEnable = false;
    float maxAnisotropy = 1.0f;
    bool compareEnable = false;
    CompareOp compareOp = CompareOp::Always;
    float minLod = 0.0f;
    float maxLod = 1000.0f;
    const char* debugName = nullptr;
};

class Sampler {
public:
    virtual ~Sampler() = default;

    // Non-copyable
    Sampler(const Sampler&) = delete;
    Sampler& operator=(const Sampler&) = delete;

    // Movable
    Sampler(Sampler&&) = default;
    Sampler& operator=(Sampler&&) = default;

    virtual Filter getMagFilter() const = 0;
    virtual Filter getMinFilter() const = 0;
    virtual SamplerAddressMode getAddressModeU() const = 0;
    virtual SamplerAddressMode getAddressModeV() const = 0;
    virtual SamplerAddressMode getAddressModeW() const = 0;

protected:
    Sampler() = default;
};

} // namespace rhi
