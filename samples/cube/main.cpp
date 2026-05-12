#include <GLFW/glfw3.h>
#include "rhi/RHI.h"
#include "rhi/vulkan/VulkanBackend.h"

#include <iostream>
#include <vector>
#include <array>
#include <chrono>
#include <cmath>
#include <fstream>

// Simple math structures
struct Vec3 {
    float x, y, z;
    
    Vec3() : x(0), y(0), z(0) {}
    Vec3(float x, float y, float z) : x(x), y(y), z(z) {}
    
    Vec3 operator+(const Vec3& o) const { return {x + o.x, y + o.y, z + o.z}; }
    Vec3 operator-(const Vec3& o) const { return {x - o.x, y - o.y, z - o.z}; }
    Vec3 operator*(float s) const { return {x * s, y * s, z * s}; }
    
    float dot(const Vec3& o) const { return x * o.x + y * o.y + z * o.z; }
    Vec3 cross(const Vec3& o) const {
        return {y * o.z - z * o.y, z * o.x - x * o.z, x * o.y - y * o.x};
    }
    
    Vec3 normalized() const {
        float len = std::sqrt(x * x + y * y + z * z);
        return len > 0 ? Vec3{x / len, y / len, z / len} : Vec3{};
    }
};

struct Mat4 {
    float m[16] = {1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
    
    static Mat4 identity() {
        return Mat4{};
    }
    
    static Mat4 perspective(float fovY, float aspect, float nearZ, float farZ) {
        Mat4 result{};
        float tanHalfFov = std::tan(fovY / 2.0f);
        
        result.m[0] = 1.0f / (aspect * tanHalfFov);
        result.m[5] = -1.0f / tanHalfFov; // Flip Y for Vulkan
        result.m[10] = farZ / (nearZ - farZ);
        result.m[11] = -1.0f;
        result.m[14] = (farZ * nearZ) / (nearZ - farZ);
        result.m[15] = 0.0f;
        
        return result;
    }
    
    static Mat4 lookAt(const Vec3& eye, const Vec3& center, const Vec3& up) {
        Vec3 f = (center - eye).normalized();
        Vec3 r = f.cross(up).normalized();
        Vec3 u = r.cross(f);
        
        Mat4 result{};
        result.m[0] = r.x;  result.m[4] = r.y;  result.m[8]  = r.z;  result.m[12] = -r.dot(eye);
        result.m[1] = u.x;  result.m[5] = u.y;  result.m[9]  = u.z;  result.m[13] = -u.dot(eye);
        result.m[2] = -f.x; result.m[6] = -f.y; result.m[10] = -f.z; result.m[14] = f.dot(eye);
        result.m[3] = 0;    result.m[7] = 0;    result.m[11] = 0;    result.m[15] = 1;
        
        return result;
    }
    
    static Mat4 rotateY(float angle) {
        Mat4 result{};
        float c = std::cos(angle);
        float s = std::sin(angle);
        result.m[0] = c;  result.m[8] = s;
        result.m[2] = -s; result.m[10] = c;
        return result;
    }
    
    static Mat4 rotateX(float angle) {
        Mat4 result{};
        float c = std::cos(angle);
        float s = std::sin(angle);
        result.m[5] = c;  result.m[9] = -s;
        result.m[6] = s;  result.m[10] = c;
        return result;
    }
    
    Mat4 operator*(const Mat4& o) const {
        Mat4 result;
        for (int i = 0; i < 4; i++) {
            for (int j = 0; j < 4; j++) {
                result.m[i + j * 4] = 0;
                for (int k = 0; k < 4; k++) {
                    result.m[i + j * 4] += m[i + k * 4] * o.m[k + j * 4];
                }
            }
        }
        return result;
    }
};

// Vertex structure
struct Vertex {
    Vec3 position;
    Vec3 color;
};

// Cube vertex data
const std::vector<Vertex> cubeVertices = {
    // Front face (red)
    {{-0.5f, -0.5f,  0.5f}, {1.0f, 0.0f, 0.0f}},
    {{ 0.5f, -0.5f,  0.5f}, {1.0f, 0.0f, 0.0f}},
    {{ 0.5f,  0.5f,  0.5f}, {1.0f, 0.0f, 0.0f}},
    {{-0.5f,  0.5f,  0.5f}, {1.0f, 0.0f, 0.0f}},
    
    // Back face (green)
    {{ 0.5f, -0.5f, -0.5f}, {0.0f, 1.0f, 0.0f}},
    {{-0.5f, -0.5f, -0.5f}, {0.0f, 1.0f, 0.0f}},
    {{-0.5f,  0.5f, -0.5f}, {0.0f, 1.0f, 0.0f}},
    {{ 0.5f,  0.5f, -0.5f}, {0.0f, 1.0f, 0.0f}},
    
    // Top face (blue)
    {{-0.5f,  0.5f,  0.5f}, {0.0f, 0.0f, 1.0f}},
    {{ 0.5f,  0.5f,  0.5f}, {0.0f, 0.0f, 1.0f}},
    {{ 0.5f,  0.5f, -0.5f}, {0.0f, 0.0f, 1.0f}},
    {{-0.5f,  0.5f, -0.5f}, {0.0f, 0.0f, 1.0f}},
    
    // Bottom face (yellow)
    {{-0.5f, -0.5f, -0.5f}, {1.0f, 1.0f, 0.0f}},
    {{ 0.5f, -0.5f, -0.5f}, {1.0f, 1.0f, 0.0f}},
    {{ 0.5f, -0.5f,  0.5f}, {1.0f, 1.0f, 0.0f}},
    {{-0.5f, -0.5f,  0.5f}, {1.0f, 1.0f, 0.0f}},
    
    // Right face (magenta)
    {{ 0.5f, -0.5f,  0.5f}, {1.0f, 0.0f, 1.0f}},
    {{ 0.5f, -0.5f, -0.5f}, {1.0f, 0.0f, 1.0f}},
    {{ 0.5f,  0.5f, -0.5f}, {1.0f, 0.0f, 1.0f}},
    {{ 0.5f,  0.5f,  0.5f}, {1.0f, 0.0f, 1.0f}},
    
    // Left face (cyan)
    {{-0.5f, -0.5f, -0.5f}, {0.0f, 1.0f, 1.0f}},
    {{-0.5f, -0.5f,  0.5f}, {0.0f, 1.0f, 1.0f}},
    {{-0.5f,  0.5f,  0.5f}, {0.0f, 1.0f, 1.0f}},
    {{-0.5f,  0.5f, -0.5f}, {0.0f, 1.0f, 1.0f}},
};

const std::vector<uint16_t> cubeIndices = {
    0,  1,  2,  2,  3,  0,   // Front
    4,  5,  6,  6,  7,  4,   // Back
    8,  9,  10, 10, 11, 8,   // Top
    12, 13, 14, 14, 15, 12,  // Bottom
    16, 17, 18, 18, 19, 16,  // Right
    20, 21, 22, 22, 23, 20,  // Left
};

// Load SPIR-V shader file
std::vector<uint32_t> loadShaderFile(const std::string& filename) {
    std::ifstream file(filename, std::ios::ate | std::ios::binary);
    
    if (!file.is_open()) {
        throw std::runtime_error("Failed to open shader file: " + filename);
    }
    
    size_t fileSize = static_cast<size_t>(file.tellg());
    std::vector<uint32_t> buffer(fileSize / sizeof(uint32_t));
    
    file.seekg(0);
    file.read(reinterpret_cast<char*>(buffer.data()), fileSize);
    file.close();
    
    return buffer;
}

class CubeDemo {
public:
    void run() {
        initWindow();
        initRHI();
        createResources();
        mainLoop();
        cleanup();
    }

private:
    GLFWwindow* m_window = nullptr;
    const uint32_t WIDTH = 800;
    const uint32_t HEIGHT = 600;
    const int MAX_FRAMES_IN_FLIGHT = 2;
    
    // RHI objects
    std::unique_ptr<rhi::Device> m_device;
    std::unique_ptr<rhi::Swapchain> m_swapchain;
    std::unique_ptr<rhi::RenderPass> m_renderPass;
    std::unique_ptr<rhi::Pipeline> m_pipeline;
    std::unique_ptr<rhi::Buffer> m_vertexBuffer;
    std::unique_ptr<rhi::Buffer> m_indexBuffer;
    std::unique_ptr<rhi::Shader> m_vertexShader;
    std::unique_ptr<rhi::Shader> m_fragmentShader;
    
    std::vector<std::unique_ptr<rhi::CommandBuffer>> m_commandBuffers;
    std::vector<std::unique_ptr<rhi::Fence>> m_inFlightFences;
    std::vector<std::unique_ptr<rhi::Semaphore>> m_imageAvailableSemaphores;
    std::vector<std::unique_ptr<rhi::Semaphore>> m_renderFinishedSemaphores;
    
    // Depth buffer
    std::unique_ptr<rhi::Texture> m_depthTexture;
    
    uint32_t m_currentFrame = 0;
    
    void initWindow() {
        if (!glfwInit()) {
            throw std::runtime_error("Failed to initialize GLFW");
        }
        
        glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
        glfwWindowHint(GLFW_RESIZABLE, GLFW_TRUE);
        
        m_window = glfwCreateWindow(WIDTH, HEIGHT, "Cube Demo - Hefesto RHI", nullptr, nullptr);
        if (!m_window) {
            throw std::runtime_error("Failed to create GLFW window");
        }
        
        glfwSetWindowUserPointer(m_window, this);
        glfwSetFramebufferSizeCallback(m_window, framebufferResizeCallback);
    }
    
    static void framebufferResizeCallback(GLFWwindow* window, int width, int height) {
        auto* app = static_cast<CubeDemo*>(glfwGetWindowUserPointer(window));
        app->m_framebufferResized = true;
    }
    
    bool m_framebufferResized = false;
    
    void initRHI() {
        // Create device
        rhi::DeviceDesc deviceDesc;
        deviceDesc.applicationName = "Cube Demo";
        deviceDesc.enableValidation = true;
        deviceDesc.enableDebugMarkers = true;
        deviceDesc.windowHandle = m_window;
        
        m_device = rhi::createDevice(deviceDesc);
        
        std::cout << "Device: " << m_device->getCapabilities().deviceName << std::endl;
        std::cout << "Driver: " << m_device->getCapabilities().driverVersion << std::endl;
        
        // Create swapchain
        rhi::SwapchainDesc swapDesc;
        swapDesc.windowHandle = m_window;
        swapDesc.extent = {WIDTH, HEIGHT};
        swapDesc.format = rhi::Format::B8G8R8A8_SRGB;
        swapDesc.presentMode = rhi::PresentMode::Fifo;
        swapDesc.vsync = true;
        
        m_swapchain = m_device->createSwapchain(swapDesc);
    }
    
    void createResources() {
        createDepthBuffer();
        createRenderPass();
        createShaders();
        createPipeline();
        createBuffers();
        createSyncObjects();
        createCommandBuffers();
    }
    
    void createDepthBuffer() {
        rhi::TextureDesc depthDesc;
        depthDesc.type = rhi::TextureType::Texture2D;
        depthDesc.format = rhi::Format::D32_FLOAT;
        depthDesc.extent = {m_swapchain->getExtent().width, m_swapchain->getExtent().height, 1};
        depthDesc.mipLevels = 1;
        depthDesc.arrayLayers = 1;
        depthDesc.usage = rhi::TextureUsage::DepthStencilAttachment;
        depthDesc.debugName = "DepthBuffer";
        
        m_depthTexture = m_device->createTexture(depthDesc);
    }
    
    void createRenderPass() {
        rhi::RenderPassDesc rpDesc;
        rpDesc.debugName = "MainRenderPass";
        
        // Color attachment
        rhi::AttachmentDesc colorAttachment;
        colorAttachment.format = m_swapchain->getFormat();
        colorAttachment.samples = 1;
        colorAttachment.loadOp = rhi::AttachmentLoadOp::Clear;
        colorAttachment.storeOp = rhi::AttachmentStoreOp::Store;
        rpDesc.attachments.push_back(colorAttachment);
        
        // Depth attachment
        rhi::AttachmentDesc depthAttachment;
        depthAttachment.format = rhi::Format::D32_FLOAT;
        depthAttachment.samples = 1;
        depthAttachment.loadOp = rhi::AttachmentLoadOp::Clear;
        depthAttachment.storeOp = rhi::AttachmentStoreOp::DontCare;
        rpDesc.attachments.push_back(depthAttachment);
        
        // Subpass
        rhi::SubpassDesc subpass;
        subpass.colorAttachments.push_back({0});
        rhi::AttachmentReference depthRef{1};
        subpass.depthStencilAttachment = &depthRef;
        rpDesc.subpasses.push_back(subpass);
        
        m_renderPass = m_device->createRenderPass(rpDesc);
    }
    
    void createShaders() {
        // Load vertex shader
        auto vertCode = loadShaderFile("shaders/cube.vert.spv");
        rhi::ShaderDesc vertDesc;
        vertDesc.stage = rhi::ShaderStage::Vertex;
        vertDesc.code = vertCode.data();
        vertDesc.codeSize = vertCode.size() * sizeof(uint32_t);
        vertDesc.entryPoint = "main";
        vertDesc.debugName = "CubeVertexShader";
        
        m_vertexShader = m_device->createShader(vertDesc);
        
        // Load fragment shader
        auto fragCode = loadShaderFile("shaders/cube.frag.spv");
        rhi::ShaderDesc fragDesc;
        fragDesc.stage = rhi::ShaderStage::Fragment;
        fragDesc.code = fragCode.data();
        fragDesc.codeSize = fragCode.size() * sizeof(uint32_t);
        fragDesc.entryPoint = "main";
        fragDesc.debugName = "CubeFragmentShader";
        
        m_fragmentShader = m_device->createShader(fragDesc);
    }
    
    void createPipeline() {
        rhi::PipelineDesc pipelineDesc;
        pipelineDesc.debugName = "CubePipeline";
        
        // Shaders
        pipelineDesc.vertexShader = m_vertexShader.get();
        pipelineDesc.fragmentShader = m_fragmentShader.get();
        
        // Vertex input
        rhi::VertexInputBinding binding;
        binding.binding = 0;
        binding.stride = sizeof(Vertex);
        binding.perInstance = false;
        pipelineDesc.vertexBindings.push_back(binding);
        
        rhi::VertexInputAttribute posAttr;
        posAttr.location = 0;
        posAttr.binding = 0;
        posAttr.format = rhi::Format::R32G32B32_FLOAT;
        posAttr.offset = offsetof(Vertex, position);
        pipelineDesc.vertexAttributes.push_back(posAttr);
        
        rhi::VertexInputAttribute colorAttr;
        colorAttr.location = 1;
        colorAttr.binding = 0;
        colorAttr.format = rhi::Format::R32G32B32_FLOAT;
        colorAttr.offset = offsetof(Vertex, color);
        pipelineDesc.vertexAttributes.push_back(colorAttr);
        
        // Input assembly
        pipelineDesc.topology = rhi::PrimitiveTopology::TriangleList;
        
        // Rasterization
        pipelineDesc.rasterization.cullMode = rhi::CullMode::Back;
        pipelineDesc.rasterization.frontFace = rhi::FrontFace::CounterClockwise;
        
        // Depth stencil
        pipelineDesc.depthStencil.depthTestEnable = true;
        pipelineDesc.depthStencil.depthWriteEnable = true;
        pipelineDesc.depthStencil.depthCompareOp = rhi::CompareOp::Less;
        
        // Color blend
        rhi::ColorBlendAttachment colorBlend;
        colorBlend.blendEnable = false;
        colorBlend.colorWriteMask = 0xF;
        pipelineDesc.colorBlend.attachments.push_back(colorBlend);
        
        // Dynamic state
        pipelineDesc.dynamicViewport = true;
        pipelineDesc.dynamicScissor = true;
        
        // Render pass
        pipelineDesc.renderPass = m_renderPass.get();
        pipelineDesc.subpass = 0;
        
        m_pipeline = m_device->createPipeline(pipelineDesc);
    }
    
    void createBuffers() {
        // Vertex buffer
        rhi::BufferDesc vbDesc;
        vbDesc.size = cubeVertices.size() * sizeof(Vertex);
        vbDesc.usage = rhi::BufferUsage::VertexBuffer;
        vbDesc.memoryUsage = rhi::MemoryUsage::CpuToGpu;
        vbDesc.debugName = "CubeVertexBuffer";
        
        m_vertexBuffer = m_device->createBuffer(vbDesc);
        m_vertexBuffer->uploadData(cubeVertices.data(), vbDesc.size);
        
        // Index buffer
        rhi::BufferDesc ibDesc;
        ibDesc.size = cubeIndices.size() * sizeof(uint16_t);
        ibDesc.usage = rhi::BufferUsage::IndexBuffer;
        ibDesc.memoryUsage = rhi::MemoryUsage::CpuToGpu;
        ibDesc.debugName = "CubeIndexBuffer";
        
        m_indexBuffer = m_device->createBuffer(ibDesc);
        m_indexBuffer->uploadData(cubeIndices.data(), ibDesc.size);
    }
    
    void createSyncObjects() {
        m_inFlightFences.resize(MAX_FRAMES_IN_FLIGHT);
        m_imageAvailableSemaphores.resize(MAX_FRAMES_IN_FLIGHT);
        m_renderFinishedSemaphores.resize(MAX_FRAMES_IN_FLIGHT);
        
        for (int i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
            m_inFlightFences[i] = m_device->createFence(true);
            m_imageAvailableSemaphores[i] = m_device->createSemaphore();
            m_renderFinishedSemaphores[i] = m_device->createSemaphore();
        }
    }
    
    void createCommandBuffers() {
        m_commandBuffers.resize(MAX_FRAMES_IN_FLIGHT);
        for (int i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
            m_commandBuffers[i] = m_device->createCommandBuffer();
        }
    }
    
    void updateFramebuffers() {
        // Recreate depth buffer
        rhi::TextureDesc depthDesc;
        depthDesc.type = rhi::TextureType::Texture2D;
        depthDesc.format = rhi::Format::D32_FLOAT;
        depthDesc.extent = {m_swapchain->getExtent().width, m_swapchain->getExtent().height, 1};
        depthDesc.mipLevels = 1;
        depthDesc.arrayLayers = 1;
        depthDesc.usage = rhi::TextureUsage::DepthStencilAttachment;
        depthDesc.debugName = "DepthBuffer";
        
        m_depthTexture = m_device->createTexture(depthDesc);
    }
    
    void recordCommandBuffer(rhi::CommandBuffer* cmd, uint32_t imageIndex) {
        auto* vkSwapchain = static_cast<rhi::vulkan::VulkanSwapchain*>(m_swapchain.get());
        auto* vkRenderPass = static_cast<rhi::vulkan::VulkanRenderPass*>(m_renderPass.get());
        auto* vkDepthTexture = static_cast<rhi::vulkan::VulkanTexture*>(m_depthTexture.get());
        
        // Update framebuffer for current swapchain image
        std::vector<rhi::vulkan::VulkanTexture*> attachments = {
            vkSwapchain->getImage(imageIndex),
            vkDepthTexture
        };
        vkRenderPass->createFramebuffer(attachments, m_swapchain->getExtent());
        
        cmd->begin();
        
        // Begin render pass
        std::vector<rhi::ClearColorValue> clearColors = {{0.1f, 0.1f, 0.15f, 1.0f}};
        rhi::ClearDepthStencilValue depthClear{1.0f, 0};
        cmd->beginRenderPass(m_renderPass.get(), clearColors, &depthClear);
        
        // Bind pipeline
        cmd->bindPipeline(m_pipeline.get());
        
        // Set viewport and scissor
        auto extent = m_swapchain->getExtent();
        rhi::Viewport viewport;
        viewport.x = 0;
        viewport.y = 0;
        viewport.width = static_cast<float>(extent.width);
        viewport.height = static_cast<float>(extent.height);
        viewport.minDepth = 0.0f;
        viewport.maxDepth = 1.0f;
        cmd->setViewport(viewport);
        
        rhi::Rect2D scissor;
        scissor.offset = {0, 0};
        scissor.extent = extent;
        cmd->setScissor(scissor);
        
        // Bind vertex and index buffers
        cmd->bindVertexBuffer(m_vertexBuffer.get(), 0, 0);
        cmd->bindIndexBuffer(m_indexBuffer.get(), rhi::IndexType::Uint16, 0);
        
        // Calculate MVP matrix
        static auto startTime = std::chrono::high_resolution_clock::now();
        auto currentTime = std::chrono::high_resolution_clock::now();
        float time = std::chrono::duration<float>(currentTime - startTime).count();
        
        float aspect = static_cast<float>(extent.width) / static_cast<float>(extent.height);
        Mat4 projection = Mat4::perspective(45.0f * 3.14159f / 180.0f, aspect, 0.1f, 100.0f);
        Mat4 view = Mat4::lookAt({0, 0, 3}, {0, 0, 0}, {0, 1, 0});
        Mat4 model = Mat4::rotateY(time) * Mat4::rotateX(time * 0.5f);
        Mat4 mvp = projection * view * model;
        
        // Push constants
        cmd->pushConstants(rhi::ShaderStage::Vertex, 0, sizeof(Mat4), mvp.m);
        
        // Draw indexed
        cmd->drawIndexed(static_cast<uint32_t>(cubeIndices.size()), 1, 0, 0, 0);
        
        cmd->endRenderPass();
        cmd->end();
    }
    
    void drawFrame() {
        // Wait for previous frame
        m_device->waitForFence(m_inFlightFences[m_currentFrame].get());
        
        // Acquire next image
        int32_t imageIndex = m_swapchain->acquireNextImage(
            m_imageAvailableSemaphores[m_currentFrame].get());
        
        if (imageIndex < 0 || m_swapchain->needsRecreation()) {
            recreateSwapchain();
            return;
        }
        
        m_device->resetFence(m_inFlightFences[m_currentFrame].get());
        
        // Record command buffer
        auto* cmd = m_commandBuffers[m_currentFrame].get();
        cmd->reset();
        recordCommandBuffer(cmd, static_cast<uint32_t>(imageIndex));
        
        // Submit
        std::vector<rhi::Semaphore*> waitSemaphores = {m_imageAvailableSemaphores[m_currentFrame].get()};
        std::vector<rhi::Semaphore*> signalSemaphores = {m_renderFinishedSemaphores[m_currentFrame].get()};
        
        m_device->submitCommandBuffer(cmd, 
                                      m_inFlightFences[m_currentFrame].get(),
                                      waitSemaphores,
                                      signalSemaphores);
        
        // Present
        bool presentOk = m_swapchain->present(m_renderFinishedSemaphores[m_currentFrame].get());
        
        if (!presentOk || m_swapchain->needsRecreation() || m_framebufferResized) {
            m_framebufferResized = false;
            recreateSwapchain();
        }
        
        m_currentFrame = (m_currentFrame + 1) % MAX_FRAMES_IN_FLIGHT;
    }
    
    void recreateSwapchain() {
        int width = 0, height = 0;
        glfwGetFramebufferSize(m_window, &width, &height);
        while (width == 0 || height == 0) {
            glfwGetFramebufferSize(m_window, &width, &height);
            glfwWaitEvents();
        }
        
        m_device->waitIdle();
        
        m_swapchain->resize({static_cast<uint32_t>(width), static_cast<uint32_t>(height)});
        updateFramebuffers();
    }
    
    void mainLoop() {
        while (!glfwWindowShouldClose(m_window)) {
            glfwPollEvents();
            drawFrame();
        }
        
        m_device->waitIdle();
    }
    
    void cleanup() {
        // RHI objects will be cleaned up by their destructors
        
        glfwDestroyWindow(m_window);
        glfwTerminate();
    }
};

int main() {
    CubeDemo demo;
    
    try {
        demo.run();
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return EXIT_FAILURE;
    }
    
    return EXIT_SUCCESS;
}
