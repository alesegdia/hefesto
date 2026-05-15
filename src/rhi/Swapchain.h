#pragma once

#include "RHITypes.h"
#include <vector>

namespace rhi {

struct SwapchainDesc {
    void* windowHandle = nullptr;     // Platform-specific window handle
    Extent2D extent = {800, 600};
    Format format = Format::B8G8R8A8_SRGB;
    PresentMode presentMode = PresentMode::Fifo;
    uint32_t imageCount = 3;          // Desired number of swapchain images
    bool vsync = true;
    const char* debugName = nullptr;
};

class Swapchain {
public:
    virtual ~Swapchain() = default;

    // Non-copyable
    Swapchain(const Swapchain&) = delete;
    Swapchain& operator=(const Swapchain&) = delete;

    // Movable
    Swapchain(Swapchain&&) = default;
    Swapchain& operator=(Swapchain&&) = default;

    // Getters
    virtual Extent2D getExtent() const = 0;
    virtual Format getFormat() const = 0;
    virtual uint32_t getImageCount() const = 0;
    virtual uint32_t getCurrentImageIndex() const = 0;
    virtual PresentMode getPresentMode() const = 0;

    // Get swapchain texture by index
    virtual Texture* getTexture(uint32_t index) const = 0;

    // Acquire next image for rendering
    // Returns the index of the acquired image, or -1 on failure
    virtual int32_t acquireNextImage(Semaphore* signalSemaphore = nullptr, Fence* signalFence = nullptr, uint64_t timeout = UINT64_MAX) = 0;

    // Present the current image
    virtual bool present(Semaphore* waitSemaphore = nullptr) = 0;

    // Resize swapchain
    virtual void resize(Extent2D newExtent) = 0;

    // Check if swapchain needs recreation (e.g., after window resize)
    virtual bool needsRecreation() const = 0;

protected:
    Swapchain() = default;
};

} // namespace rhi
