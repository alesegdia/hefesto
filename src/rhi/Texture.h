#pragma once

#include "RHITypes.h"

namespace rhi {

struct TextureDesc {
    TextureType type = TextureType::Texture2D;
    Format format = Format::R8G8B8A8_UNORM;
    Extent3D extent = {1, 1, 1};
    uint32_t mipLevels = 1;
    uint32_t arrayLayers = 1;
    TextureUsage usage = TextureUsage::Sampled;
    const char* debugName = nullptr;
};

struct TextureViewDesc {
    Format format = Format::Undefined; // Undefined means use texture's format
    TextureType viewType = TextureType::Texture2D;
    uint32_t baseMipLevel = 0;
    uint32_t mipLevelCount = 1;
    uint32_t baseArrayLayer = 0;
    uint32_t arrayLayerCount = 1;
};

class Texture {
public:
    virtual ~Texture() = default;

    // Non-copyable
    Texture(const Texture&) = delete;
    Texture& operator=(const Texture&) = delete;

    // Movable
    Texture(Texture&&) = default;
    Texture& operator=(Texture&&) = default;

    // Getters
    virtual TextureType getType() const = 0;
    virtual Format getFormat() const = 0;
    virtual Extent3D getExtent() const = 0;
    virtual uint32_t getMipLevels() const = 0;
    virtual uint32_t getArrayLayers() const = 0;
    virtual TextureUsage getUsage() const = 0;

protected:
    Texture() = default;
};

} // namespace rhi
