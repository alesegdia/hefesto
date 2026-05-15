/**
 * Advanced Lighting Sample
 * 
 * Demonstrates:
 * - Shadow mapping with PCF soft shadows
 * - Multiple dynamic lights (directional + point lights)
 * - Multiple render passes
 * - Bloom post-processing with Gaussian blur
 * - Tone mapping and gamma correction
 */

#define GLFW_INCLUDE_VULKAN
#include <GLFW/glfw3.h>

#include "../src/rhi/RHI.h"
#include "../src/rhi/vulkan/VulkanBackend.h"

#include <iostream>
#include <fstream>
#include <vector>
#include <array>
#include <chrono>
#include <cmath>

#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_vulkan.h"

// ============================================================================
// Math utilities
// ============================================================================

struct Vec2 { float x, y; };
struct Vec3 { 
    float x, y, z; 
    Vec3 operator+(const Vec3& o) const { return {x + o.x, y + o.y, z + o.z}; }
    Vec3 operator-(const Vec3& o) const { return {x - o.x, y - o.y, z - o.z}; }
    Vec3 operator*(float s) const { return {x * s, y * s, z * s}; }
    Vec3 normalized() const {
        float len = std::sqrt(x*x + y*y + z*z);
        return len > 0 ? Vec3{x/len, y/len, z/len} : Vec3{0,0,0};
    }
};
struct Vec4 { float x, y, z, w; };
struct Mat4 { float m[16]; };

Vec3 cross(const Vec3& a, const Vec3& b) {
    return {a.y*b.z - a.z*b.y, a.z*b.x - a.x*b.z, a.x*b.y - a.y*b.x};
}

float dot(const Vec3& a, const Vec3& b) {
    return a.x*b.x + a.y*b.y + a.z*b.z;
}

Mat4 identity() {
    Mat4 m = {};
    m.m[0] = m.m[5] = m.m[10] = m.m[15] = 1.0f;
    return m;
}

Mat4 translate(const Vec3& v) {
    Mat4 m = identity();
    m.m[12] = v.x; m.m[13] = v.y; m.m[14] = v.z;
    return m;
}

Mat4 scale(const Vec3& s) {
    Mat4 m = identity();
    m.m[0] = s.x; m.m[5] = s.y; m.m[10] = s.z;
    return m;
}

Mat4 rotateY(float angle) {
    Mat4 m = identity();
    float c = std::cos(angle), s = std::sin(angle);
    m.m[0] = c; m.m[2] = s;
    m.m[8] = -s; m.m[10] = c;
    return m;
}

Mat4 rotateX(float angle) {
    Mat4 m = identity();
    float c = std::cos(angle), s = std::sin(angle);
    m.m[5] = c; m.m[6] = -s;
    m.m[9] = s; m.m[10] = c;
    return m;
}

Mat4 multiply(const Mat4& a, const Mat4& b) {
    Mat4 result = {};
    for (int row = 0; row < 4; ++row) {
        for (int col = 0; col < 4; ++col) {
            for (int k = 0; k < 4; ++k) {
                result.m[col * 4 + row] += a.m[k * 4 + row] * b.m[col * 4 + k];
            }
        }
    }
    return result;
}

Mat4 perspective(float fov, float aspect, float near, float far) {
    Mat4 m = {};
    float tanHalfFov = std::tan(fov * 0.5f);
    m.m[0] = 1.0f / (aspect * tanHalfFov);
    m.m[5] = -1.0f / tanHalfFov; // Vulkan Y flip
    m.m[10] = far / (near - far);
    m.m[11] = -1.0f;
    m.m[14] = (far * near) / (near - far);
    return m;
}

Mat4 ortho(float left, float right, float bottom, float top, float near, float far) {
    Mat4 m = {};
    m.m[0] = 2.0f / (right - left);
    m.m[5] = 2.0f / (top - bottom);
    m.m[10] = -1.0f / (far - near);
    m.m[12] = -(right + left) / (right - left);
    m.m[13] = -(top + bottom) / (top - bottom);
    m.m[14] = -near / (far - near);
    m.m[15] = 1.0f;
    return m;
}

Mat4 lookAt(const Vec3& eye, const Vec3& center, const Vec3& up) {
    Vec3 f = (center - eye).normalized();
    Vec3 r = cross(f, up).normalized();
    Vec3 u = cross(r, f);
    
    Mat4 m = identity();
    m.m[0] = r.x; m.m[4] = r.y; m.m[8] = r.z;
    m.m[1] = u.x; m.m[5] = u.y; m.m[9] = u.z;
    m.m[2] = -f.x; m.m[6] = -f.y; m.m[10] = -f.z;
    m.m[12] = -dot(r, eye);
    m.m[13] = -dot(u, eye);
    m.m[14] = dot(f, eye);
    return m;
}

// ============================================================================
// Vertex definitions
// ============================================================================

struct Vertex {
    Vec3 position;
    Vec3 normal;
    Vec2 texCoord;
};

// ============================================================================
// Push constants and UBOs
// ============================================================================

struct ShadowPushConstants {
    Mat4 lightSpaceMatrix;
    Mat4 model;
};

struct LightingPushConstants {
    Mat4 model;
    Mat4 view;
    Mat4 projection;
    Mat4 lightSpaceMatrix;
};

struct BlurPushConstants {
    float directionX;
    float directionY;
    float blurScale;
    float pad;
};

struct CompositePushConstants {
    float bloomIntensity;
    float exposure;
    float gamma;
    float pad;
};

struct DebugSettings {
    // Bloom
    bool bloomEnabled       = true;
    float bloomThreshold    = 0.8f;  // luminance above which pixels are extracted
    float bloomIntensity    = 0.5f;
    float blurScale         = 1.0f;
    // Tone mapping
    float exposure          = 1.0f;
    float gamma             = 2.2f;
    // Shadows
    bool shadowsEnabled     = true;
    float shadowBias        = 0.001f;
    // Lights
    bool animateLights      = true;
    float ambientIntensity  = 0.03f;
    float dirLightIntensity = 2.0f;
    Vec3 dirLightColor      = {1.0f, 0.95f, 0.8f};
    float pl1Intensity      = 3.0f;
    Vec3 pl1Color           = {1.0f, 0.3f, 0.1f};
    float pl2Intensity      = 3.0f;
    Vec3 pl2Color           = {0.1f, 0.3f, 1.0f};
};

struct Light {
    Vec4 position;  // w = 0 for directional, 1 for point
    Vec4 color;     // w = intensity
    Vec4 params;    // x = radius
};

struct SceneUBO {
    Vec4 viewPos;         // xyz = position, w = time
    Vec4 ambientColor;    // xyz = color, w = shadowBias
    Vec4 objectColor;
};

struct LightUBO {
    Light lights[4];
    int numLights;
    int pad1, pad2, pad3;
};

// ============================================================================
// Constants
// ============================================================================

constexpr uint32_t WIDTH = 1280;
constexpr uint32_t HEIGHT = 720;
constexpr uint32_t SHADOW_MAP_SIZE = 2048;
constexpr uint32_t MAX_FRAMES_IN_FLIGHT = 2;

// ============================================================================
// Geometry generation
// ============================================================================

void generateCube(std::vector<Vertex>& vertices, std::vector<uint32_t>& indices) {
    // Front face
    vertices.push_back({{-0.5f, -0.5f,  0.5f}, { 0.0f,  0.0f,  1.0f}, {0.0f, 0.0f}});
    vertices.push_back({{ 0.5f, -0.5f,  0.5f}, { 0.0f,  0.0f,  1.0f}, {1.0f, 0.0f}});
    vertices.push_back({{ 0.5f,  0.5f,  0.5f}, { 0.0f,  0.0f,  1.0f}, {1.0f, 1.0f}});
    vertices.push_back({{-0.5f,  0.5f,  0.5f}, { 0.0f,  0.0f,  1.0f}, {0.0f, 1.0f}});
    
    // Back face
    vertices.push_back({{ 0.5f, -0.5f, -0.5f}, { 0.0f,  0.0f, -1.0f}, {0.0f, 0.0f}});
    vertices.push_back({{-0.5f, -0.5f, -0.5f}, { 0.0f,  0.0f, -1.0f}, {1.0f, 0.0f}});
    vertices.push_back({{-0.5f,  0.5f, -0.5f}, { 0.0f,  0.0f, -1.0f}, {1.0f, 1.0f}});
    vertices.push_back({{ 0.5f,  0.5f, -0.5f}, { 0.0f,  0.0f, -1.0f}, {0.0f, 1.0f}});
    
    // Top face
    vertices.push_back({{-0.5f,  0.5f,  0.5f}, { 0.0f,  1.0f,  0.0f}, {0.0f, 0.0f}});
    vertices.push_back({{ 0.5f,  0.5f,  0.5f}, { 0.0f,  1.0f,  0.0f}, {1.0f, 0.0f}});
    vertices.push_back({{ 0.5f,  0.5f, -0.5f}, { 0.0f,  1.0f,  0.0f}, {1.0f, 1.0f}});
    vertices.push_back({{-0.5f,  0.5f, -0.5f}, { 0.0f,  1.0f,  0.0f}, {0.0f, 1.0f}});
    
    // Bottom face
    vertices.push_back({{-0.5f, -0.5f, -0.5f}, { 0.0f, -1.0f,  0.0f}, {0.0f, 0.0f}});
    vertices.push_back({{ 0.5f, -0.5f, -0.5f}, { 0.0f, -1.0f,  0.0f}, {1.0f, 0.0f}});
    vertices.push_back({{ 0.5f, -0.5f,  0.5f}, { 0.0f, -1.0f,  0.0f}, {1.0f, 1.0f}});
    vertices.push_back({{-0.5f, -0.5f,  0.5f}, { 0.0f, -1.0f,  0.0f}, {0.0f, 1.0f}});
    
    // Right face
    vertices.push_back({{ 0.5f, -0.5f,  0.5f}, { 1.0f,  0.0f,  0.0f}, {0.0f, 0.0f}});
    vertices.push_back({{ 0.5f, -0.5f, -0.5f}, { 1.0f,  0.0f,  0.0f}, {1.0f, 0.0f}});
    vertices.push_back({{ 0.5f,  0.5f, -0.5f}, { 1.0f,  0.0f,  0.0f}, {1.0f, 1.0f}});
    vertices.push_back({{ 0.5f,  0.5f,  0.5f}, { 1.0f,  0.0f,  0.0f}, {0.0f, 1.0f}});
    
    // Left face
    vertices.push_back({{-0.5f, -0.5f, -0.5f}, {-1.0f,  0.0f,  0.0f}, {0.0f, 0.0f}});
    vertices.push_back({{-0.5f, -0.5f,  0.5f}, {-1.0f,  0.0f,  0.0f}, {1.0f, 0.0f}});
    vertices.push_back({{-0.5f,  0.5f,  0.5f}, {-1.0f,  0.0f,  0.0f}, {1.0f, 1.0f}});
    vertices.push_back({{-0.5f,  0.5f, -0.5f}, {-1.0f,  0.0f,  0.0f}, {0.0f, 1.0f}});
    
    for (uint32_t i = 0; i < 6; ++i) {
        uint32_t base = i * 4;
        indices.push_back(base + 0);
        indices.push_back(base + 1);
        indices.push_back(base + 2);
        indices.push_back(base + 2);
        indices.push_back(base + 3);
        indices.push_back(base + 0);
    }
}

void generatePlane(std::vector<Vertex>& vertices, std::vector<uint32_t>& indices, float size) {
    float half = size * 0.5f;
    uint32_t base = static_cast<uint32_t>(vertices.size());
    
    vertices.push_back({{-half, 0.0f, -half}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f}});
    vertices.push_back({{ half, 0.0f, -half}, {0.0f, 1.0f, 0.0f}, {1.0f, 0.0f}});
    vertices.push_back({{ half, 0.0f,  half}, {0.0f, 1.0f, 0.0f}, {1.0f, 1.0f}});
    vertices.push_back({{-half, 0.0f,  half}, {0.0f, 1.0f, 0.0f}, {0.0f, 1.0f}});
    
    indices.push_back(base + 0);
    indices.push_back(base + 1);
    indices.push_back(base + 2);
    indices.push_back(base + 2);
    indices.push_back(base + 3);
    indices.push_back(base + 0);
}

void generateSphere(std::vector<Vertex>& vertices, std::vector<uint32_t>& indices, 
                    float radius, int segments, int rings) {
    uint32_t base = static_cast<uint32_t>(vertices.size());
    
    for (int y = 0; y <= rings; ++y) {
        for (int x = 0; x <= segments; ++x) {
            float xSegment = static_cast<float>(x) / segments;
            float ySegment = static_cast<float>(y) / rings;
            float xPos = std::cos(xSegment * 2.0f * 3.14159f) * std::sin(ySegment * 3.14159f);
            float yPos = std::cos(ySegment * 3.14159f);
            float zPos = std::sin(xSegment * 2.0f * 3.14159f) * std::sin(ySegment * 3.14159f);
            
            vertices.push_back({
                {xPos * radius, yPos * radius, zPos * radius},
                {xPos, yPos, zPos},
                {xSegment, ySegment}
            });
        }
    }
    
    for (int y = 0; y < rings; ++y) {
        for (int x = 0; x < segments; ++x) {
            uint32_t i0 = base + y * (segments + 1) + x;
            uint32_t i1 = base + y * (segments + 1) + x + 1;
            uint32_t i2 = base + (y + 1) * (segments + 1) + x;
            uint32_t i3 = base + (y + 1) * (segments + 1) + x + 1;
            
            indices.push_back(i0);
            indices.push_back(i1);
            indices.push_back(i2);
            indices.push_back(i1);
            indices.push_back(i3);
            indices.push_back(i2);
        }
    }
}

// ============================================================================
// File utilities
// ============================================================================

std::vector<char> readFile(const std::string& filename) {
    std::ifstream file(filename, std::ios::ate | std::ios::binary);
    if (!file.is_open()) {
        throw std::runtime_error("Failed to open file: " + filename);
    }
    size_t fileSize = static_cast<size_t>(file.tellg());
    std::vector<char> buffer(fileSize);
    file.seekg(0);
    file.read(buffer.data(), fileSize);
    return buffer;
}

// ============================================================================
// Application
// ============================================================================

class AdvancedLightingDemo {
public:
    void run() {
        initWindow();
        initRHI();
        createResources();
        initImGui();
        mainLoop();
        cleanup();
    }

private:
    GLFWwindow* m_window = nullptr;
    std::unique_ptr<rhi::Device> m_device;
    std::unique_ptr<rhi::Swapchain> m_swapchain;
    
    // Geometry
    std::unique_ptr<rhi::Buffer> m_vertexBuffer;
    std::unique_ptr<rhi::Buffer> m_indexBuffer;
    uint32_t m_cubeIndexOffset = 0;
    uint32_t m_cubeIndexCount = 0;
    uint32_t m_planeIndexOffset = 0;
    uint32_t m_planeIndexCount = 0;
    uint32_t m_sphereIndexOffset = 0;
    uint32_t m_sphereIndexCount = 0;
    
    // Shadow pass
    std::unique_ptr<rhi::Texture> m_shadowMap;
    std::unique_ptr<rhi::Sampler> m_shadowSampler;
    std::unique_ptr<rhi::RenderPass> m_shadowRenderPass;
    std::unique_ptr<rhi::Pipeline> m_shadowPipeline;
    std::unique_ptr<rhi::Shader> m_shadowVertShader;
    std::unique_ptr<rhi::Shader> m_shadowFragShader;
    
    // Lighting pass (renders to HDR buffer)
    std::unique_ptr<rhi::Texture> m_hdrColorBuffer;
    std::unique_ptr<rhi::Texture> m_brightBuffer;  // For bloom extraction
    std::unique_ptr<rhi::Texture> m_depthBuffer;
    std::unique_ptr<rhi::RenderPass> m_lightingRenderPass;
    std::unique_ptr<rhi::Pipeline> m_lightingPipeline;
    std::unique_ptr<rhi::Shader> m_lightingVertShader;
    std::unique_ptr<rhi::Shader> m_lightingFragShader;
    
    // Blur pass (ping-pong)
    std::unique_ptr<rhi::Texture> m_blurBufferA;
    std::unique_ptr<rhi::Texture> m_blurBufferB;
    std::unique_ptr<rhi::RenderPass> m_blurRenderPass;
    std::unique_ptr<rhi::Pipeline> m_blurPipeline;
    std::unique_ptr<rhi::Shader> m_blurVertShader;
    std::unique_ptr<rhi::Shader> m_blurFragShader;
    
    // Composite pass
    std::unique_ptr<rhi::RenderPass> m_compositeRenderPass;
    std::unique_ptr<rhi::Pipeline> m_compositePipeline;
    std::unique_ptr<rhi::Shader> m_compositeVertShader;
    std::unique_ptr<rhi::Shader> m_compositeFragShader;
    
    // Samplers
    std::unique_ptr<rhi::Sampler> m_linearSampler;
    
    // Uniform buffers
    std::unique_ptr<rhi::Buffer> m_sceneUBO;
    std::unique_ptr<rhi::Buffer> m_lightUBO;
    
    // Sync
    std::vector<std::unique_ptr<rhi::Fence>> m_inFlightFences;
    std::vector<std::unique_ptr<rhi::Semaphore>> m_imageAvailableSemaphores;
    std::vector<std::unique_ptr<rhi::Semaphore>> m_renderFinishedSemaphores;
    std::vector<std::unique_ptr<rhi::CommandBuffer>> m_commandBuffers;
    
    uint32_t m_currentFrame = 0;
    bool m_framebufferResized = false;
    float m_time = 0.0f;

    DebugSettings m_settings;
    VkDescriptorPool m_imguiDescriptorPool = VK_NULL_HANDLE;

    void initWindow() {
        glfwInit();
        glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
        glfwWindowHint(GLFW_RESIZABLE, GLFW_TRUE);
        m_window = glfwCreateWindow(WIDTH, HEIGHT, "Advanced Lighting Demo", nullptr, nullptr);
        glfwSetWindowUserPointer(m_window, this);
        glfwSetFramebufferSizeCallback(m_window, [](GLFWwindow* window, int, int) {
            auto* app = static_cast<AdvancedLightingDemo*>(glfwGetWindowUserPointer(window));
            app->m_framebufferResized = true;
        });
    }
    
    void initRHI() {
        rhi::DeviceDesc deviceDesc;
        deviceDesc.applicationName = "Advanced Lighting Demo";
        deviceDesc.enableValidation = true;
        deviceDesc.enableDebugMarkers = true;
        deviceDesc.windowHandle = m_window;
        
        m_device = rhi::createDevice(deviceDesc);
        
        std::cout << "Device: " << m_device->getCapabilities().deviceName << std::endl;
        
        rhi::SwapchainDesc swapDesc;
        swapDesc.windowHandle = m_window;
        swapDesc.extent = {WIDTH, HEIGHT};
        swapDesc.format = rhi::Format::B8G8R8A8_SRGB;
        swapDesc.presentMode = rhi::PresentMode::Mailbox;
        swapDesc.debugName = "MainSwapchain";
        
        m_swapchain = m_device->createSwapchain(swapDesc);
    }
    
    void createResources() {
        std::cout << "[Init] Creating geometry..." << std::endl;
        createGeometry();
        std::cout << "[Init] Creating shadow resources..." << std::endl;
        createShadowResources();
        std::cout << "[Init] Creating lighting resources..." << std::endl;
        createLightingResources();
        std::cout << "[Init] Creating blur resources..." << std::endl;
        createBlurResources();
        std::cout << "[Init] Creating composite resources..." << std::endl;
        createCompositeResources();
        std::cout << "[Init] Creating uniform buffers..." << std::endl;
        createUniformBuffers();
        std::cout << "[Init] Creating sync objects..." << std::endl;
        createSyncObjects();
        std::cout << "[Init] All resources created successfully." << std::endl;
    }
    
    void createGeometry() {
        std::vector<Vertex> vertices;
        std::vector<uint32_t> indices;
        
        // Cube
        m_cubeIndexOffset = 0;
        generateCube(vertices, indices);
        m_cubeIndexCount = static_cast<uint32_t>(indices.size());
        
        // Floor plane
        m_planeIndexOffset = static_cast<uint32_t>(indices.size());
        generatePlane(vertices, indices, 10.0f);
        m_planeIndexCount = static_cast<uint32_t>(indices.size()) - m_planeIndexOffset;
        
        // Sphere
        m_sphereIndexOffset = static_cast<uint32_t>(indices.size());
        generateSphere(vertices, indices, 0.5f, 32, 16);
        m_sphereIndexCount = static_cast<uint32_t>(indices.size()) - m_sphereIndexOffset;
        
        rhi::BufferDesc vbDesc;
        vbDesc.size = vertices.size() * sizeof(Vertex);
        vbDesc.usage = rhi::BufferUsage::VertexBuffer;
        vbDesc.memoryUsage = rhi::MemoryUsage::CpuToGpu;
        vbDesc.debugName = "VertexBuffer";
        m_vertexBuffer = m_device->createBuffer(vbDesc);
        m_vertexBuffer->uploadData(vertices.data(), vbDesc.size);
        
        rhi::BufferDesc ibDesc;
        ibDesc.size = indices.size() * sizeof(uint32_t);
        ibDesc.usage = rhi::BufferUsage::IndexBuffer;
        ibDesc.memoryUsage = rhi::MemoryUsage::CpuToGpu;
        ibDesc.debugName = "IndexBuffer";
        m_indexBuffer = m_device->createBuffer(ibDesc);
        m_indexBuffer->uploadData(indices.data(), ibDesc.size);
    }
    
    void createShadowResources() {
        // Shadow map texture
        rhi::TextureDesc shadowDesc;
        shadowDesc.type = rhi::TextureType::Texture2D;
        shadowDesc.extent = {SHADOW_MAP_SIZE, SHADOW_MAP_SIZE, 1};
        shadowDesc.format = rhi::Format::D32_FLOAT;
        shadowDesc.usage = rhi::TextureUsage::DepthStencilAttachment | rhi::TextureUsage::Sampled;
        shadowDesc.debugName = "ShadowMap";
        m_shadowMap = m_device->createTexture(shadowDesc);
        
        // Shadow sampler with comparison
        rhi::SamplerDesc samplerDesc;
        samplerDesc.minFilter = rhi::Filter::Linear;
        samplerDesc.magFilter = rhi::Filter::Linear;
        samplerDesc.addressModeU = rhi::SamplerAddressMode::ClampToBorder;
        samplerDesc.addressModeV = rhi::SamplerAddressMode::ClampToBorder;
        samplerDesc.debugName = "ShadowSampler";
        m_shadowSampler = m_device->createSampler(samplerDesc);
        
        // Shaders
        auto shadowVertCode = readFile("shaders/shadow_depth.vert.spv");
        auto shadowFragCode = readFile("shaders/shadow_depth.frag.spv");
        
        rhi::ShaderDesc vertDesc;
        vertDesc.stage = rhi::ShaderStage::Vertex;
        vertDesc.code = reinterpret_cast<const uint32_t*>(shadowVertCode.data());
        vertDesc.codeSize = shadowVertCode.size();
        vertDesc.entryPoint = "main";
        m_shadowVertShader = m_device->createShader(vertDesc);
        
        rhi::ShaderDesc fragDesc;
        fragDesc.stage = rhi::ShaderStage::Fragment;
        fragDesc.code = reinterpret_cast<const uint32_t*>(shadowFragCode.data());
        fragDesc.codeSize = shadowFragCode.size();
        fragDesc.entryPoint = "main";
        m_shadowFragShader = m_device->createShader(fragDesc);
        
        // Render pass
        rhi::RenderPassDesc rpDesc;
        rpDesc.debugName = "ShadowRenderPass";
        
        // Depth attachment — stored and sampled later as a shadow map
        rhi::AttachmentDesc depthAttachment;
        depthAttachment.format = rhi::Format::D32_FLOAT;
        depthAttachment.samples = 1;
        depthAttachment.loadOp = rhi::AttachmentLoadOp::Clear;
        depthAttachment.storeOp = rhi::AttachmentStoreOp::Store;
        depthAttachment.stencilLoadOp = rhi::AttachmentLoadOp::DontCare;
        depthAttachment.stencilStoreOp = rhi::AttachmentStoreOp::DontCare;
        depthAttachment.isSampled = true;  // will be sampled as a shadow map
        rpDesc.attachments.push_back(depthAttachment);
        
        // Subpass with only depth attachment
        rhi::SubpassDesc subpass;
        subpass.depthStencilAttachment = new rhi::AttachmentReference{0};
        rpDesc.subpasses.push_back(subpass);
        
        m_shadowRenderPass = m_device->createRenderPass(rpDesc);
        
        // Pipeline
        rhi::PipelineDesc pipeDesc;
        pipeDesc.vertexShader = m_shadowVertShader.get();
        pipeDesc.fragmentShader = m_shadowFragShader.get();
        pipeDesc.renderPass = m_shadowRenderPass.get();
        pipeDesc.vertexBindings = {{0, sizeof(Vertex), false}};
        pipeDesc.vertexAttributes = {
            {0, 0, rhi::Format::R32G32B32_FLOAT, offsetof(Vertex, position)}
        };
        pipeDesc.depthStencil.depthTestEnable = true;
        pipeDesc.depthStencil.depthWriteEnable = true;
        pipeDesc.rasterization.cullMode = rhi::CullMode::Front; // Front-face culling for shadow acne
        pipeDesc.debugName = "ShadowPipeline";
        m_shadowPipeline = m_device->createPipeline(pipeDesc);
    }
    
    void createLightingResources() {
        auto extent = m_swapchain->getExtent();
        
        // HDR color buffer
        rhi::TextureDesc colorDesc;
        colorDesc.type = rhi::TextureType::Texture2D;
        colorDesc.extent = {extent.width, extent.height, 1};
        colorDesc.format = rhi::Format::R16G16B16A16_FLOAT;
        colorDesc.usage = rhi::TextureUsage::ColorAttachment | rhi::TextureUsage::Sampled;
        colorDesc.debugName = "HDRColorBuffer";
        m_hdrColorBuffer = m_device->createTexture(colorDesc);
        
        // Bright color buffer (for bloom)
        colorDesc.debugName = "BrightBuffer";
        m_brightBuffer = m_device->createTexture(colorDesc);
        
        // Depth buffer
        rhi::TextureDesc depthDesc;
        depthDesc.type = rhi::TextureType::Texture2D;
        depthDesc.extent = {extent.width, extent.height, 1};
        depthDesc.format = rhi::Format::D32_FLOAT;
        depthDesc.usage = rhi::TextureUsage::DepthStencilAttachment;
        depthDesc.debugName = "DepthBuffer";
        m_depthBuffer = m_device->createTexture(depthDesc);
        
        // Shaders
        auto lightVertCode = readFile("shaders/lighting.vert.spv");
        auto lightFragCode = readFile("shaders/lighting.frag.spv");
        
        rhi::ShaderDesc vertDesc;
        vertDesc.stage = rhi::ShaderStage::Vertex;
        vertDesc.code = reinterpret_cast<const uint32_t*>(lightVertCode.data());
        vertDesc.codeSize = lightVertCode.size();
        vertDesc.entryPoint = "main";
        m_lightingVertShader = m_device->createShader(vertDesc);
        
        rhi::ShaderDesc fragDesc;
        fragDesc.stage = rhi::ShaderStage::Fragment;
        fragDesc.code = reinterpret_cast<const uint32_t*>(lightFragCode.data());
        fragDesc.codeSize = lightFragCode.size();
        fragDesc.entryPoint = "main";
        m_lightingFragShader = m_device->createShader(fragDesc);
        
        // Render pass with 2 color attachments
        rhi::RenderPassDesc rpDesc;
        rpDesc.debugName = "LightingRenderPass";
        
        // Color attachment 0 (HDR)
        rhi::AttachmentDesc colorAttachment0;
        colorAttachment0.format = rhi::Format::R16G16B16A16_FLOAT;
        colorAttachment0.samples = 1;
        colorAttachment0.loadOp = rhi::AttachmentLoadOp::Clear;
        colorAttachment0.storeOp = rhi::AttachmentStoreOp::Store;
        colorAttachment0.isSampled = true;  // sampled in composite pass
        rpDesc.attachments.push_back(colorAttachment0);
        
        // Color attachment 1 (Bright)
        rhi::AttachmentDesc colorAttachment1;
        colorAttachment1.format = rhi::Format::R16G16B16A16_FLOAT;
        colorAttachment1.samples = 1;
        colorAttachment1.loadOp = rhi::AttachmentLoadOp::Clear;
        colorAttachment1.storeOp = rhi::AttachmentStoreOp::Store;
        colorAttachment1.isSampled = true;  // sampled in blur pass
        rpDesc.attachments.push_back(colorAttachment1);
        
        // Depth attachment
        rhi::AttachmentDesc depthAttachment;
        depthAttachment.format = rhi::Format::D32_FLOAT;
        depthAttachment.samples = 1;
        depthAttachment.loadOp = rhi::AttachmentLoadOp::Clear;
        depthAttachment.storeOp = rhi::AttachmentStoreOp::DontCare;
        rpDesc.attachments.push_back(depthAttachment);
        
        // Subpass
        rhi::SubpassDesc subpass;
        subpass.colorAttachments = {{0}, {1}};
        subpass.depthStencilAttachment = new rhi::AttachmentReference{2};
        rpDesc.subpasses.push_back(subpass);
        
        m_lightingRenderPass = m_device->createRenderPass(rpDesc);
        
        // Pipeline
        rhi::PipelineDesc pipeDesc;
        pipeDesc.vertexShader = m_lightingVertShader.get();
        pipeDesc.fragmentShader = m_lightingFragShader.get();
        pipeDesc.renderPass = m_lightingRenderPass.get();
        pipeDesc.vertexBindings = {{0, sizeof(Vertex), false}};
        pipeDesc.vertexAttributes = {
            {0, 0, rhi::Format::R32G32B32_FLOAT, offsetof(Vertex, position)},
            {1, 0, rhi::Format::R32G32B32_FLOAT, offsetof(Vertex, normal)},
            {2, 0, rhi::Format::R32G32_FLOAT, offsetof(Vertex, texCoord)}
        };
        pipeDesc.depthStencil.depthTestEnable = true;
        pipeDesc.depthStencil.depthWriteEnable = true;
        pipeDesc.rasterization.cullMode = rhi::CullMode::Back;
        // Two color blend attachments to match the render pass (HDR + bright/bloom extraction)
        rhi::ColorBlendAttachment blendNoBlend{};
        pipeDesc.colorBlend.attachments = {blendNoBlend, blendNoBlend};
        pipeDesc.debugName = "LightingPipeline";
        m_lightingPipeline = m_device->createPipeline(pipeDesc);
        
        // Linear sampler for textures
        rhi::SamplerDesc samplerDesc;
        samplerDesc.minFilter = rhi::Filter::Linear;
        samplerDesc.magFilter = rhi::Filter::Linear;
        samplerDesc.addressModeU = rhi::SamplerAddressMode::ClampToEdge;
        samplerDesc.addressModeV = rhi::SamplerAddressMode::ClampToEdge;
        m_linearSampler = m_device->createSampler(samplerDesc);
    }
    
    void createBlurResources() {
        auto extent = m_swapchain->getExtent();
        
        // Ping-pong buffers at half resolution for blur
        rhi::TextureDesc blurDesc;
        blurDesc.type = rhi::TextureType::Texture2D;
        blurDesc.extent = {extent.width / 2, extent.height / 2, 1};
        blurDesc.format = rhi::Format::R16G16B16A16_FLOAT;
        blurDesc.usage = rhi::TextureUsage::ColorAttachment | rhi::TextureUsage::Sampled;
        blurDesc.debugName = "BlurBufferA";
        m_blurBufferA = m_device->createTexture(blurDesc);
        
        blurDesc.debugName = "BlurBufferB";
        m_blurBufferB = m_device->createTexture(blurDesc);
        
        // Shaders
        auto blurVertCode = readFile("shaders/fullscreen.vert.spv");
        auto blurFragCode = readFile("shaders/blur.frag.spv");
        
        rhi::ShaderDesc vertDesc;
        vertDesc.stage = rhi::ShaderStage::Vertex;
        vertDesc.code = reinterpret_cast<const uint32_t*>(blurVertCode.data());
        vertDesc.codeSize = blurVertCode.size();
        vertDesc.entryPoint = "main";
        m_blurVertShader = m_device->createShader(vertDesc);
        
        rhi::ShaderDesc fragDesc;
        fragDesc.stage = rhi::ShaderStage::Fragment;
        fragDesc.code = reinterpret_cast<const uint32_t*>(blurFragCode.data());
        fragDesc.codeSize = blurFragCode.size();
        fragDesc.entryPoint = "main";
        m_blurFragShader = m_device->createShader(fragDesc);
        
        // Render pass
        rhi::RenderPassDesc rpDesc;
        rpDesc.debugName = "BlurRenderPass";
        
        rhi::AttachmentDesc colorAttachment;
        colorAttachment.format = rhi::Format::R16G16B16A16_FLOAT;
        colorAttachment.samples = 1;
        colorAttachment.loadOp = rhi::AttachmentLoadOp::DontCare;
        colorAttachment.storeOp = rhi::AttachmentStoreOp::Store;
        colorAttachment.isSampled = true;  // sampled by next blur pass or composite
        rpDesc.attachments.push_back(colorAttachment);
        
        rhi::SubpassDesc subpass;
        subpass.colorAttachments = {{0}};
        rpDesc.subpasses.push_back(subpass);
        
        m_blurRenderPass = m_device->createRenderPass(rpDesc);
        
        // Pipeline
        rhi::PipelineDesc pipeDesc;
        pipeDesc.vertexShader = m_blurVertShader.get();
        pipeDesc.fragmentShader = m_blurFragShader.get();
        pipeDesc.renderPass = m_blurRenderPass.get();
        pipeDesc.depthStencil.depthTestEnable = false;
        pipeDesc.depthStencil.depthWriteEnable = false;
        pipeDesc.rasterization.cullMode = rhi::CullMode::None;
        pipeDesc.debugName = "BlurPipeline";
        m_blurPipeline = m_device->createPipeline(pipeDesc);
    }
    
    void createCompositeResources() {
        auto compositeVertCode = readFile("shaders/fullscreen.vert.spv");
        auto compositeFragCode = readFile("shaders/composite.frag.spv");
        
        rhi::ShaderDesc vertDesc;
        vertDesc.stage = rhi::ShaderStage::Vertex;
        vertDesc.code = reinterpret_cast<const uint32_t*>(compositeVertCode.data());
        vertDesc.codeSize = compositeVertCode.size();
        vertDesc.entryPoint = "main";
        m_compositeVertShader = m_device->createShader(vertDesc);
        
        rhi::ShaderDesc fragDesc;
        fragDesc.stage = rhi::ShaderStage::Fragment;
        fragDesc.code = reinterpret_cast<const uint32_t*>(compositeFragCode.data());
        fragDesc.codeSize = compositeFragCode.size();
        fragDesc.entryPoint = "main";
        m_compositeFragShader = m_device->createShader(fragDesc);
        
        // Render pass to swapchain
        rhi::RenderPassDesc rpDesc;
        rpDesc.debugName = "CompositeRenderPass";
        
        rhi::AttachmentDesc colorAttachment;
        colorAttachment.format = rhi::Format::B8G8R8A8_SRGB;
        colorAttachment.samples = 1;
        colorAttachment.loadOp = rhi::AttachmentLoadOp::DontCare;
        colorAttachment.storeOp = rhi::AttachmentStoreOp::Store;
        colorAttachment.isPresent = true;   // this IS the swapchain surface
        colorAttachment.isSampled = false;
        rpDesc.attachments.push_back(colorAttachment);
        
        rhi::SubpassDesc subpass;
        subpass.colorAttachments = {{0}};
        rpDesc.subpasses.push_back(subpass);
        
        m_compositeRenderPass = m_device->createRenderPass(rpDesc);
        
        // Pipeline
        rhi::PipelineDesc pipeDesc;
        pipeDesc.vertexShader = m_compositeVertShader.get();
        pipeDesc.fragmentShader = m_compositeFragShader.get();
        pipeDesc.renderPass = m_compositeRenderPass.get();
        pipeDesc.depthStencil.depthTestEnable = false;
        pipeDesc.depthStencil.depthWriteEnable = false;
        pipeDesc.rasterization.cullMode = rhi::CullMode::None;
        pipeDesc.debugName = "CompositePipeline";
        m_compositePipeline = m_device->createPipeline(pipeDesc);
    }
    
    void createUniformBuffers() {
        rhi::BufferDesc uboDesc;
        uboDesc.size = sizeof(SceneUBO);
        uboDesc.usage = rhi::BufferUsage::UniformBuffer;
        uboDesc.memoryUsage = rhi::MemoryUsage::CpuToGpu;
        uboDesc.debugName = "SceneUBO";
        m_sceneUBO = m_device->createBuffer(uboDesc);
        
        uboDesc.size = sizeof(LightUBO);
        uboDesc.debugName = "LightUBO";
        m_lightUBO = m_device->createBuffer(uboDesc);
    }
    
    void createSyncObjects() {
        for (uint32_t i = 0; i < MAX_FRAMES_IN_FLIGHT; ++i) {
            m_inFlightFences.push_back(m_device->createFence(true));
            m_imageAvailableSemaphores.push_back(m_device->createSemaphore());
            m_renderFinishedSemaphores.push_back(m_device->createSemaphore());
            m_commandBuffers.push_back(m_device->createCommandBuffer());
        }
    }
    
    void updateUniforms() {
        // Camera
        Vec3 cameraPos = {4.0f * std::sin(m_time * 0.3f), 3.0f, 4.0f * std::cos(m_time * 0.3f)};
        
        // Scene UBO
        SceneUBO scene;
        scene.viewPos = {cameraPos.x, cameraPos.y, cameraPos.z, m_time};
        float amb = m_settings.ambientIntensity;
        scene.ambientColor = {amb, amb, amb * 1.67f, m_settings.shadowBias};
        scene.objectColor = {1.0f, 1.0f, 1.0f, m_settings.bloomThreshold};
        
        void* sceneData = m_sceneUBO->map();
        memcpy(sceneData, &scene, sizeof(SceneUBO));
        m_sceneUBO->unmap();
        
        // Light UBO
        LightUBO lights;
        lights.numLights = 3;

        float lightTime = m_settings.animateLights ? m_time : 0.0f;

        // Directional light (sun) - casts shadows
        lights.lights[0].position = {-1.0f, -1.0f, -1.0f, 0.0f};
        lights.lights[0].color = {m_settings.dirLightColor.x, m_settings.dirLightColor.y, m_settings.dirLightColor.z, m_settings.dirLightIntensity};
        lights.lights[0].params = {0.0f, 0.0f, 0.0f, 0.0f};
        
        // Orbiting point light 1 (red)
        float angle1 = lightTime * 2.0f;
        lights.lights[1].position = {
            std::cos(angle1) * 3.0f, 
            1.0f + std::sin(lightTime) * 0.5f, 
            std::sin(angle1) * 3.0f, 
            1.0f
        };
        lights.lights[1].color = {m_settings.pl1Color.x, m_settings.pl1Color.y, m_settings.pl1Color.z, m_settings.pl1Intensity};
        lights.lights[1].params = {5.0f, 0.0f, 0.0f, 0.0f};
        
        // Orbiting point light 2 (blue)
        float angle2 = lightTime * 1.5f + 3.14159f;
        lights.lights[2].position = {
            std::cos(angle2) * 2.5f, 
            0.8f + std::cos(lightTime * 1.2f) * 0.3f, 
            std::sin(angle2) * 2.5f, 
            1.0f
        };
        lights.lights[2].color = {m_settings.pl2Color.x, m_settings.pl2Color.y, m_settings.pl2Color.z, m_settings.pl2Intensity};
        lights.lights[2].params = {4.0f, 0.0f, 0.0f, 0.0f};
        
        void* lightData = m_lightUBO->map();
        memcpy(lightData, &lights, sizeof(LightUBO));
        m_lightUBO->unmap();
    }
    
    Mat4 getLightSpaceMatrix() {
        // Directional light looking at origin
        Vec3 lightDir = {-1.0f, -1.0f, -1.0f};
        Vec3 lightPos = lightDir * -10.0f;
        Mat4 lightView = lookAt(lightPos, {0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f});
        Mat4 lightProj = ortho(-10.0f, 10.0f, -10.0f, 10.0f, 0.1f, 50.0f);
        return multiply(lightProj, lightView);
    }
    
    void drawScene(rhi::CommandBuffer* cmd, const Mat4& view, const Mat4& proj, 
                   const Mat4& lightSpace, bool shadowPass) {
        // Draw floor
        if (shadowPass) {
            ShadowPushConstants pc;
            pc.lightSpaceMatrix = lightSpace;
            pc.model = translate({0.0f, -1.0f, 0.0f});
            cmd->pushConstants(rhi::ShaderStage::Vertex, 0, sizeof(pc), &pc);
        } else {
            LightingPushConstants pc;
            pc.model = translate({0.0f, -1.0f, 0.0f});
            pc.view = view;
            pc.projection = proj;
            pc.lightSpaceMatrix = lightSpace;
            cmd->pushConstants(rhi::ShaderStage::Vertex, 0, sizeof(pc), &pc);
        }
        cmd->drawIndexed(m_planeIndexCount, 1, m_planeIndexOffset, 0, 0);
        
        // Draw rotating cubes
        for (int i = 0; i < 3; ++i) {
            float angle = m_time + i * 2.0944f;
            float x = std::cos(angle) * 2.0f;
            float z = std::sin(angle) * 2.0f;
            
            Mat4 model = multiply(
                translate({x, 0.0f, z}),
                multiply(rotateY(m_time * (1.0f + i * 0.3f)), 
                         rotateX(m_time * 0.5f * (i + 1)))
            );
            
            if (shadowPass) {
                ShadowPushConstants pc;
                pc.lightSpaceMatrix = lightSpace;
                pc.model = model;
                cmd->pushConstants(rhi::ShaderStage::Vertex, 0, sizeof(pc), &pc);
            } else {
                LightingPushConstants pc;
                pc.model = model;
                pc.view = view;
                pc.projection = proj;
                pc.lightSpaceMatrix = lightSpace;
                cmd->pushConstants(rhi::ShaderStage::Vertex, 0, sizeof(pc), &pc);
            }
            cmd->drawIndexed(m_cubeIndexCount, 1, m_cubeIndexOffset, 0, 0);
        }
        
        // Draw central sphere
        Mat4 sphereModel = multiply(
            translate({0.0f, 0.5f, 0.0f}),
            scale({1.5f, 1.5f, 1.5f})
        );
        
        if (shadowPass) {
            ShadowPushConstants pc;
            pc.lightSpaceMatrix = lightSpace;
            pc.model = sphereModel;
            cmd->pushConstants(rhi::ShaderStage::Vertex, 0, sizeof(pc), &pc);
        } else {
            LightingPushConstants pc;
            pc.model = sphereModel;
            pc.view = view;
            pc.projection = proj;
            pc.lightSpaceMatrix = lightSpace;
            cmd->pushConstants(rhi::ShaderStage::Vertex, 0, sizeof(pc), &pc);
        }
        cmd->drawIndexed(m_sphereIndexCount, 1, m_sphereIndexOffset, 0, 0);
    }
    
    void recordCommandBuffer(rhi::CommandBuffer* cmd, uint32_t imageIndex) {
        static uint32_t s_frameCount = 0;
        bool logThisFrame = (s_frameCount == 0); // only log the first frame in detail
        ++s_frameCount;

        if (logThisFrame) std::cout << "[Frame 0] Recording command buffer, imageIndex=" << imageIndex << std::endl;

        cmd->begin();
        
        auto extent = m_swapchain->getExtent();
        float aspect = static_cast<float>(extent.width) / extent.height;
        
        Vec3 cameraPos = {4.0f * std::sin(m_time * 0.3f), 3.0f, 4.0f * std::cos(m_time * 0.3f)};
        Mat4 view = lookAt(cameraPos, {0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f});
        Mat4 proj = perspective(0.785f, aspect, 0.1f, 100.0f);
        Mat4 lightSpace = getLightSpaceMatrix();
        
        // Bind geometry
        cmd->bindVertexBuffer(m_vertexBuffer.get());
        cmd->bindIndexBuffer(m_indexBuffer.get(), rhi::IndexType::Uint32);
        
        // ========================================
        // Pass 1: Shadow Map
        // ========================================
        if (logThisFrame) std::cout << "[Frame 0] Pass 1: Shadow Map" << std::endl;
        rhi::ClearDepthStencilValue depthClear{1.0f, 0};
        cmd->beginRenderPass(m_shadowRenderPass.get(), {m_shadowMap.get()}, nullptr,
                            {}, &depthClear);
        if (m_settings.shadowsEnabled) {
            cmd->setViewport(0, 0, static_cast<float>(SHADOW_MAP_SIZE), static_cast<float>(SHADOW_MAP_SIZE), 0.0f, 1.0f);
            cmd->setScissor(0, 0, SHADOW_MAP_SIZE, SHADOW_MAP_SIZE);
            cmd->bindPipeline(m_shadowPipeline.get());
            drawScene(cmd, view, proj, lightSpace, true);
        }
        cmd->endRenderPass();
        if (logThisFrame) std::cout << "[Frame 0] Pass 1: done" << std::endl;
        
        // ========================================
        // Pass 2: Lighting (HDR)
        // ========================================
        if (logThisFrame) std::cout << "[Frame 0] Pass 2: Lighting (HDR)" << std::endl;
        std::vector<rhi::Texture*> lightingAttachments = {m_hdrColorBuffer.get(), m_brightBuffer.get()};
        std::vector<rhi::ClearColorValue> lightingClearColors = {{0.02f, 0.02f, 0.03f, 1.0f}, {0.0f, 0.0f, 0.0f, 1.0f}};
        cmd->beginRenderPass(m_lightingRenderPass.get(), lightingAttachments, m_depthBuffer.get(),
                            lightingClearColors, &depthClear);
        cmd->setViewport(0, 0, static_cast<float>(extent.width), static_cast<float>(extent.height), 0.0f, 1.0f);
        cmd->setScissor(0, 0, extent.width, extent.height);
        cmd->bindPipeline(m_lightingPipeline.get());
        
        // Bind shadow map and UBOs
        cmd->bindTexture(0, 0, m_shadowMap.get(), m_shadowSampler.get());
        cmd->bindUniformBuffer(0, 1, m_sceneUBO.get());
        cmd->bindUniformBuffer(0, 2, m_lightUBO.get());
        
        drawScene(cmd, view, proj, lightSpace, false);
        
        cmd->endRenderPass();
        if (logThisFrame) std::cout << "[Frame 0] Pass 2: done" << std::endl;
        
        // ========================================
        // Pass 3 & 4: Blur (only when bloom is enabled)
        // ========================================
        if (m_settings.bloomEnabled) {
            if (logThisFrame) std::cout << "[Frame 0] Pass 3: Blur (Horizontal)" << std::endl;
            cmd->beginRenderPass(m_blurRenderPass.get(), {m_blurBufferA.get()}, nullptr,
                                {}, nullptr);
            cmd->setViewport(0, 0, static_cast<float>(extent.width / 2), static_cast<float>(extent.height / 2), 0.0f, 1.0f);
            cmd->setScissor(0, 0, extent.width / 2, extent.height / 2);
            cmd->bindPipeline(m_blurPipeline.get());
            cmd->bindTexture(0, 0, m_brightBuffer.get(), m_linearSampler.get());

            BlurPushConstants blurPC;
            blurPC.directionX = 1.0f;
            blurPC.directionY = 0.0f;
            blurPC.blurScale = m_settings.blurScale;
            cmd->pushConstants(rhi::ShaderStage::Fragment, 0, sizeof(blurPC), &blurPC);

            cmd->draw(3, 1, 0, 0);
            cmd->endRenderPass();
            if (logThisFrame) std::cout << "[Frame 0] Pass 3: done" << std::endl;

            if (logThisFrame) std::cout << "[Frame 0] Pass 4: Blur (Vertical)" << std::endl;
            cmd->beginRenderPass(m_blurRenderPass.get(), {m_blurBufferB.get()}, nullptr,
                                {}, nullptr);
            cmd->setViewport(0, 0, static_cast<float>(extent.width / 2), static_cast<float>(extent.height / 2), 0.0f, 1.0f);
            cmd->setScissor(0, 0, extent.width / 2, extent.height / 2);
            cmd->bindPipeline(m_blurPipeline.get());
            cmd->bindTexture(0, 0, m_blurBufferA.get(), m_linearSampler.get());

            blurPC.directionX = 0.0f;
            blurPC.directionY = 1.0f;
            cmd->pushConstants(rhi::ShaderStage::Fragment, 0, sizeof(blurPC), &blurPC);

            cmd->draw(3, 1, 0, 0);
            cmd->endRenderPass();
            if (logThisFrame) std::cout << "[Frame 0] Pass 4: done" << std::endl;
        }
        
        // ========================================
        // Pass 5: Composite to swapchain
        // ========================================
        if (logThisFrame) std::cout << "[Frame 0] Pass 5: Composite to swapchain" << std::endl;
        cmd->beginRenderPass(m_compositeRenderPass.get(), 
                            {m_swapchain->getTexture(imageIndex)}, nullptr,
                            {}, nullptr);
        cmd->setViewport(0, 0, static_cast<float>(extent.width), static_cast<float>(extent.height), 0.0f, 1.0f);
        cmd->setScissor(0, 0, extent.width, extent.height);
        cmd->bindPipeline(m_compositePipeline.get());
        cmd->bindTexture(0, 0, m_hdrColorBuffer.get(), m_linearSampler.get());
        cmd->bindTexture(0, 1, m_blurBufferB.get(), m_linearSampler.get());
        
        CompositePushConstants compPC;
        compPC.bloomIntensity = m_settings.bloomEnabled ? m_settings.bloomIntensity : 0.0f;
        compPC.exposure = m_settings.exposure;
        compPC.gamma = m_settings.gamma;
        cmd->pushConstants(rhi::ShaderStage::Fragment, 0, sizeof(compPC), &compPC);
        
        cmd->draw(3, 1, 0, 0);

        // Render ImGui on top of the swapchain image (still inside composite render pass)
        ImGui_ImplVulkan_RenderDrawData(
            ImGui::GetDrawData(),
            static_cast<rhi::vulkan::VulkanCommandBuffer*>(cmd)->getHandle()
        );

        cmd->endRenderPass();
        if (logThisFrame) std::cout << "[Frame 0] Pass 5: done" << std::endl;
        
        cmd->end();
        if (logThisFrame) std::cout << "[Frame 0] Command buffer recorded successfully" << std::endl;
    }
    
    void initImGui() {
        auto* vkDev = static_cast<rhi::vulkan::VulkanDevice*>(m_device.get());
        auto* vkRP  = static_cast<rhi::vulkan::VulkanRenderPass*>(m_compositeRenderPass.get());

        VkDescriptorPoolSize poolSize{ VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, IMGUI_IMPL_VULKAN_MINIMUM_IMAGE_SAMPLER_POOL_SIZE };
        VkDescriptorPoolCreateInfo poolInfo{};
        poolInfo.sType         = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
        poolInfo.flags         = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT;
        poolInfo.maxSets       = IMGUI_IMPL_VULKAN_MINIMUM_IMAGE_SAMPLER_POOL_SIZE;
        poolInfo.poolSizeCount = 1;
        poolInfo.pPoolSizes    = &poolSize;
        vkCreateDescriptorPool(vkDev->getDevice(), &poolInfo, nullptr, &m_imguiDescriptorPool);

        IMGUI_CHECKVERSION();
        ImGui::CreateContext();
        ImGui::StyleColorsDark();

        ImGui_ImplGlfw_InitForVulkan(m_window, true);

        ImGui_ImplVulkan_InitInfo initInfo{};
        initInfo.ApiVersion       = VK_API_VERSION_1_2;
        initInfo.Instance         = vkDev->getInstance();
        initInfo.PhysicalDevice   = vkDev->getPhysicalDevice();
        initInfo.Device           = vkDev->getDevice();
        initInfo.QueueFamily      = static_cast<uint32_t>(vkDev->getQueueFamilyIndices().graphics);
        initInfo.Queue            = vkDev->getGraphicsQueue();
        initInfo.DescriptorPool   = m_imguiDescriptorPool;
        initInfo.MinImageCount    = 2;
        initInfo.ImageCount       = m_swapchain->getImageCount();
        initInfo.PipelineInfoMain.RenderPass = vkRP->getHandle();
        ImGui_ImplVulkan_Init(&initInfo);
    }

    void cleanupImGui() {
        auto* vkDev = static_cast<rhi::vulkan::VulkanDevice*>(m_device.get());
        ImGui_ImplVulkan_Shutdown();
        ImGui_ImplGlfw_Shutdown();
        ImGui::DestroyContext();
        vkDestroyDescriptorPool(vkDev->getDevice(), m_imguiDescriptorPool, nullptr);
        m_imguiDescriptorPool = VK_NULL_HANDLE;
    }

    void buildImGuiWindow() {
        ImGui_ImplVulkan_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        ImGui::SetNextWindowPos({10.0f, 10.0f}, ImGuiCond_Once);
        ImGui::SetNextWindowSize({310.0f, 0.0f}, ImGuiCond_Once);
        ImGui::Begin("Advanced Lighting");

        if (ImGui::CollapsingHeader("Bloom", ImGuiTreeNodeFlags_DefaultOpen)) {
            ImGui::Checkbox("Enable##bloom", &m_settings.bloomEnabled);
            ImGui::BeginDisabled(!m_settings.bloomEnabled);
            ImGui::SliderFloat("Threshold",        &m_settings.bloomThreshold,  0.0f, 2.0f);
            ImGui::SliderFloat("Intensity##bloom", &m_settings.bloomIntensity,  0.0f, 2.0f);
            ImGui::SliderFloat("Blur Scale",       &m_settings.blurScale,       0.1f, 4.0f);
            ImGui::EndDisabled();
        }

        if (ImGui::CollapsingHeader("Tone Mapping", ImGuiTreeNodeFlags_DefaultOpen)) {
            ImGui::SliderFloat("Exposure", &m_settings.exposure, 0.1f, 5.0f);
            ImGui::SliderFloat("Gamma",    &m_settings.gamma,    1.0f, 3.0f);
        }

        if (ImGui::CollapsingHeader("Shadows", ImGuiTreeNodeFlags_DefaultOpen)) {
            ImGui::Checkbox("Enable##shadows", &m_settings.shadowsEnabled);
            ImGui::BeginDisabled(!m_settings.shadowsEnabled);
            ImGui::SliderFloat("Bias", &m_settings.shadowBias, 0.0001f, 0.01f, "%.4f");
            ImGui::EndDisabled();
        }

        if (ImGui::CollapsingHeader("Lights")) {
            ImGui::Checkbox("Animate",  &m_settings.animateLights);
            ImGui::SliderFloat("Ambient", &m_settings.ambientIntensity, 0.0f, 0.2f);
            ImGui::Separator();
            ImGui::Text("Directional Light");
            ImGui::ColorEdit3("Color##dir",     &m_settings.dirLightColor.x);
            ImGui::SliderFloat("Intensity##dir", &m_settings.dirLightIntensity, 0.0f, 10.0f);
            ImGui::Separator();
            ImGui::Text("Point Light 1");
            ImGui::ColorEdit3("Color##pl1",     &m_settings.pl1Color.x);
            ImGui::SliderFloat("Intensity##pl1", &m_settings.pl1Intensity, 0.0f, 10.0f);
            ImGui::Separator();
            ImGui::Text("Point Light 2");
            ImGui::ColorEdit3("Color##pl2",     &m_settings.pl2Color.x);
            ImGui::SliderFloat("Intensity##pl2", &m_settings.pl2Intensity, 0.0f, 10.0f);
        }

        ImGui::End();
        ImGui::Render();
    }

    void mainLoop() {
        auto lastTime = std::chrono::high_resolution_clock::now();
        
        while (!glfwWindowShouldClose(m_window)) {
            glfwPollEvents();
            
            auto currentTime = std::chrono::high_resolution_clock::now();
            float deltaTime = std::chrono::duration<float>(currentTime - lastTime).count();
            lastTime = currentTime;
            m_time += deltaTime;
            
            buildImGuiWindow();
            drawFrame();
        }
        
        m_device->waitIdle();
    }
    
    void drawFrame() {
        static uint32_t s_drawFrameCount = 0;
        bool logThisFrame = (s_drawFrameCount == 0);
        ++s_drawFrameCount;

        if (logThisFrame) std::cout << "[drawFrame] Waiting for fence, frame=" << m_currentFrame << std::endl;
        m_device->waitForFence(m_inFlightFences[m_currentFrame].get());
        
        int32_t imageIndex = m_swapchain->acquireNextImage(
            m_imageAvailableSemaphores[m_currentFrame].get());
        if (logThisFrame) std::cout << "[drawFrame] acquireNextImage -> imageIndex=" << imageIndex << std::endl;
        
        if (imageIndex < 0 || m_swapchain->needsRecreation() || m_framebufferResized) {
            m_framebufferResized = false;
            recreateSwapchain();
            return;
        }
        
        m_device->resetFence(m_inFlightFences[m_currentFrame].get());
        
        updateUniforms();
        
        auto* cmd = m_commandBuffers[m_currentFrame].get();
        cmd->reset();
        recordCommandBuffer(cmd, static_cast<uint32_t>(imageIndex));
        
        std::vector<rhi::Semaphore*> waitSems = {m_imageAvailableSemaphores[m_currentFrame].get()};
        std::vector<rhi::Semaphore*> signalSems = {m_renderFinishedSemaphores[m_currentFrame].get()};
        if (logThisFrame) std::cout << "[drawFrame] Submitting command buffer..." << std::endl;
        m_device->submitCommandBuffer(cmd, m_inFlightFences[m_currentFrame].get(),
                                      waitSems, signalSems);
        if (logThisFrame) std::cout << "[drawFrame] Submit OK, presenting..." << std::endl;
        
        bool presentResult = m_swapchain->present(m_renderFinishedSemaphores[m_currentFrame].get());
        if (logThisFrame) std::cout << "[drawFrame] Present result=" << presentResult << std::endl;
        
        if (!presentResult || m_swapchain->needsRecreation()) {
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
        
        // Recreate resolution-dependent resources
        auto extent = m_swapchain->getExtent();
        
        // HDR buffers
        rhi::TextureDesc colorDesc;
        colorDesc.type = rhi::TextureType::Texture2D;
        colorDesc.extent = {extent.width, extent.height, 1};
        colorDesc.format = rhi::Format::R16G16B16A16_FLOAT;
        colorDesc.usage = rhi::TextureUsage::ColorAttachment | rhi::TextureUsage::Sampled;
        colorDesc.debugName = "HDRColorBuffer";
        m_hdrColorBuffer = m_device->createTexture(colorDesc);
        
        colorDesc.debugName = "BrightBuffer";
        m_brightBuffer = m_device->createTexture(colorDesc);
        
        rhi::TextureDesc depthDesc;
        depthDesc.type = rhi::TextureType::Texture2D;
        depthDesc.extent = {extent.width, extent.height, 1};
        depthDesc.format = rhi::Format::D32_FLOAT;
        depthDesc.usage = rhi::TextureUsage::DepthStencilAttachment;
        depthDesc.debugName = "DepthBuffer";
        m_depthBuffer = m_device->createTexture(depthDesc);
        
        // Blur buffers
        rhi::TextureDesc blurDesc;
        blurDesc.type = rhi::TextureType::Texture2D;
        blurDesc.extent = {extent.width / 2, extent.height / 2, 1};
        blurDesc.format = rhi::Format::R16G16B16A16_FLOAT;
        blurDesc.usage = rhi::TextureUsage::ColorAttachment | rhi::TextureUsage::Sampled;
        blurDesc.debugName = "BlurBufferA";
        m_blurBufferA = m_device->createTexture(blurDesc);
        
        blurDesc.debugName = "BlurBufferB";
        m_blurBufferB = m_device->createTexture(blurDesc);
    }
    
    void cleanup() {
        m_device->waitIdle();

        cleanupImGui();

        // Resources are cleaned up by unique_ptr destructors
        
        glfwDestroyWindow(m_window);
        glfwTerminate();
    }
};

int main() {
    try {
        AdvancedLightingDemo app;
        app.run();
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    }
    return 0;
}
