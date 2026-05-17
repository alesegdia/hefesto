/**
 * Advanced Lighting Sample – engine-style refactor
 *
 * Architecture:
 *   - Scene / SceneObject  (scene.h)  – flat list of renderable objects
 *   - Transform            (scene.h)  – TRS transform per object
 *   - Gizmo                (gizmo.h)  – translate / rotate / scale handles
 *
 * Controls:
 *   - Select an object in the "Scene" panel (left panel)
 *   - Choose Translate / Rotate / Scale in the "Gizmo" panel
 *   - Drag axis arrows to move/scale along one axis
 *   - Drag plane squares to move on XZ / XY / YZ
 *   - Drag rings (Rotate mode) to rotate around X / Y / Z
 *   - Click in the viewport to pick objects by bounding-sphere
 */

#define GLFW_INCLUDE_VULKAN
#include <GLFW/glfw3.h>

#include "../../src/rhi/RHI.h"
#include "../../src/rhi/vulkan/VulkanBackend.h"

#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_vulkan.h"

#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>

// Engine headers
#include "math_utils.h"
#include "scene.h"
#include "gizmo.h"

#include <iostream>
#include <fstream>
#include <vector>
#include <array>
#include <chrono>
#include <cmath>
#include <string>

// ============================================================================
// Vertex layout
// ============================================================================

struct Vertex {
    Vec3 position;
    Vec3 normal;
    Vec2 texCoord;
};

// ============================================================================
// Grid vertex layout (position + flat colour, no normal/uv needed)
// ============================================================================

struct GridVertex {
    Vec3 position;
    Vec3 color;
};

// ============================================================================
// Push constants & UBOs
// ============================================================================

struct ShadowPushConstants {
    Mat4 lightSpaceMatrix;
    Mat4 model;
};

// Lighting push constants: 3 mat4 + 1 vec4 = 208 bytes (< Vulkan min 256 B)
struct LightingPushConstants {
    Mat4 model;
    Mat4 viewProj;          // pre-multiplied proj * view
    Mat4 lightSpaceMatrix;
    Vec4 objectColor;       // rgb = material colour, a = unused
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

struct GridPushConstants {
    Mat4 viewProj;
};

struct SceneUBO {
    Vec4 viewPos;         // xyz = position, w = time
    Vec4 ambientColor;    // xyz = color, w = shadowBias
    Vec4 objectColor;     // .w = bloomThreshold  (.rgb unused – overridden by push constant)
};

struct Light {
    Vec4 position;  // w=0 directional, w=1 point
    Vec4 color;     // w=intensity
    Vec4 params;    // x=radius
};

struct LightUBO {
    Light lights[4];
    int numLights;
    int pad1, pad2, pad3;
};

// ============================================================================
// Debug / tweak settings
// ============================================================================

// ============================================================================
// Light scene object – wraps a moveable point light for gizmo / billboard use
// ============================================================================

struct LightObject {
    std::string name;
    Vec3        position;
};

struct DebugSettings {
    bool  shadowsEnabled    = true;
    bool  lightingEnabled   = true;
    bool  bloomEnabled      = true;
    bool  showGrid          = true;
    float bloomThreshold    = 0.8f;
    float bloomIntensity    = 0.5f;
    float blurScale         = 1.0f;
    float exposure          = 1.0f;
    float gamma             = 2.2f;
    float shadowBias        = 0.001f;
    bool  animateObjects     = false;
    bool  animateLights     = true;
    float ambientIntensity  = 0.03f;
    float dirLightIntensity = 2.0f;
    Vec3  dirLightColor     = {1.0f, 0.95f, 0.8f};
    float pl1Intensity      = 3.0f;
    Vec3  pl1Color          = {1.0f, 0.3f, 0.1f};
    float pl2Intensity      = 3.0f;
    Vec3  pl2Color          = {0.1f, 0.3f, 1.0f};
};

// ============================================================================
// Constants
// ============================================================================

constexpr uint32_t WIDTH           = 1280;
constexpr uint32_t HEIGHT          = 720;
constexpr uint32_t SHADOW_MAP_SIZE = 2048;
constexpr uint32_t MAX_FRAMES      = 2;

// ============================================================================
// Geometry helpers
// ============================================================================

static void generateCube(std::vector<Vertex>& verts, std::vector<uint32_t>& idx) {
    const float normals[6][3] = {
        { 0, 0, 1}, { 0, 0,-1}, { 0, 1, 0},
        { 0,-1, 0}, { 1, 0, 0}, {-1, 0, 0}
    };
    const float pos[6][4][3] = {
        {{-0.5f,-0.5f, 0.5f},{ 0.5f,-0.5f, 0.5f},{ 0.5f, 0.5f, 0.5f},{-0.5f, 0.5f, 0.5f}},
        {{ 0.5f,-0.5f,-0.5f},{-0.5f,-0.5f,-0.5f},{-0.5f, 0.5f,-0.5f},{ 0.5f, 0.5f,-0.5f}},
        {{-0.5f, 0.5f, 0.5f},{ 0.5f, 0.5f, 0.5f},{ 0.5f, 0.5f,-0.5f},{-0.5f, 0.5f,-0.5f}},
        {{-0.5f,-0.5f,-0.5f},{ 0.5f,-0.5f,-0.5f},{ 0.5f,-0.5f, 0.5f},{-0.5f,-0.5f, 0.5f}},
        {{ 0.5f,-0.5f, 0.5f},{ 0.5f,-0.5f,-0.5f},{ 0.5f, 0.5f,-0.5f},{ 0.5f, 0.5f, 0.5f}},
        {{-0.5f,-0.5f,-0.5f},{-0.5f,-0.5f, 0.5f},{-0.5f, 0.5f, 0.5f},{-0.5f, 0.5f,-0.5f}},
    };
    const float uv[4][2] = {{0,0},{1,0},{1,1},{0,1}};
    for (int f = 0; f < 6; ++f) {
        uint32_t base = static_cast<uint32_t>(verts.size());
        for (int v = 0; v < 4; ++v) {
            verts.push_back({ {pos[f][v][0], pos[f][v][1], pos[f][v][2]},
                              {normals[f][0], normals[f][1], normals[f][2]},
                              {uv[v][0], uv[v][1]} });
        }
        idx.push_back(base); idx.push_back(base+1); idx.push_back(base+2);
        idx.push_back(base+2); idx.push_back(base+3); idx.push_back(base);
    }
}

static void generatePlane(std::vector<Vertex>& verts, std::vector<uint32_t>& idx, float sz) {
    float h = sz * 0.5f;
    uint32_t base = static_cast<uint32_t>(verts.size());
    verts.push_back({{-h, 0, -h},{0,1,0},{0,0}});
    verts.push_back({{ h, 0, -h},{0,1,0},{1,0}});
    verts.push_back({{ h, 0,  h},{0,1,0},{1,1}});
    verts.push_back({{-h, 0,  h},{0,1,0},{0,1}});
    idx.push_back(base); idx.push_back(base+2); idx.push_back(base+1);
    idx.push_back(base); idx.push_back(base+3); idx.push_back(base+2);
}

static void generateSphere(std::vector<Vertex>& verts, std::vector<uint32_t>& idx,
                            float radius, int segs, int rings) {
    uint32_t base = static_cast<uint32_t>(verts.size());
    for (int y = 0; y <= rings; ++y) {
        for (int x = 0; x <= segs; ++x) {
            float xs = (float)x / segs, ys = (float)y / rings;
            float xp = std::cos(xs*2.f*PI) * std::sin(ys*PI);
            float yp = std::cos(ys*PI);
            float zp = std::sin(xs*2.f*PI) * std::sin(ys*PI);
            verts.push_back({{xp*radius,yp*radius,zp*radius},{xp,yp,zp},{xs,ys}});
        }
    }
    for (int y = 0; y < rings; ++y) {
        for (int x = 0; x < segs; ++x) {
            uint32_t i0 = base + y*(segs+1)+x,  i1 = i0+1;
            uint32_t i2 = base + (y+1)*(segs+1)+x, i3 = i2+1;
            idx.push_back(i0); idx.push_back(i1); idx.push_back(i2);
            idx.push_back(i1); idx.push_back(i3); idx.push_back(i2);
        }
    }
}

static void generateGrid(std::vector<GridVertex>& verts, int halfExt, float y) {
    float lo = -(float)halfExt;
    float hi =  (float)halfExt;
    // Lines parallel to the X axis (sweep along Z)
    for (int i = -halfExt; i <= halfExt; ++i) {
        float z = (float)i;
        Vec3 col;
        if (i == 0)       col = {0.7f, 0.15f, 0.15f};  // X axis – red
        else if (i % 5 == 0) col = {0.5f, 0.5f, 0.5f}; // major line
        else              col = {0.25f, 0.25f, 0.25f};  // minor line
        verts.push_back({{lo, y, z}, col});
        verts.push_back({{hi, y, z}, col});
    }
    // Lines parallel to the Z axis (sweep along X)
    for (int i = -halfExt; i <= halfExt; ++i) {
        float x = (float)i;
        Vec3 col;
        if (i == 0)       col = {0.15f, 0.15f, 0.7f};  // Z axis – blue
        else if (i % 5 == 0) col = {0.5f, 0.5f, 0.5f};
        else              col = {0.25f, 0.25f, 0.25f};
        verts.push_back({{x, y, lo}, col});
        verts.push_back({{x, y, hi}, col});
    }
}

// ============================================================================
// File utility
// ============================================================================

static std::vector<char> readFile(const std::string& path) {
    std::ifstream file(path, std::ios::ate | std::ios::binary);
    if (!file.is_open()) throw std::runtime_error("Cannot open: " + path);
    size_t size = (size_t)file.tellg();
    std::vector<char> buf(size);
    file.seekg(0);
    file.read(buf.data(), size);
    return buf;
}

// ============================================================================
// Application
// ============================================================================

class AdvancedLightingDemo {
public:
    void Run() {
        InitWindow();
        InitRHI();
        CreateResources();
        CreateScene();
        InitImGui();
        MainLoop();
        Cleanup();
    }

private:
    // --- Window / RHI ---
    GLFWwindow*                      m_window   = nullptr;
    std::unique_ptr<rhi::Device>     m_device;
    std::unique_ptr<rhi::Swapchain>  m_swapchain;

    // --- Shared geometry buffers ---
    std::unique_ptr<rhi::Buffer>     m_vertexBuffer;
    std::unique_ptr<rhi::Buffer>     m_indexBuffer;
    MeshHandle                       m_cubeMesh;
    MeshHandle                       m_planeMesh;
    MeshHandle                       m_sphereMesh;

    // --- Shadow pass ---
    std::unique_ptr<rhi::Texture>    m_shadowMap;
    std::unique_ptr<rhi::Sampler>    m_shadowSampler;
    std::unique_ptr<rhi::RenderPass> m_shadowRenderPass;
    std::unique_ptr<rhi::Pipeline>   m_shadowPipeline;
    std::unique_ptr<rhi::Shader>     m_shadowVertShader;
    std::unique_ptr<rhi::Shader>     m_shadowFragShader;

    // --- Lighting pass (HDR) ---
    std::unique_ptr<rhi::Texture>    m_hdrColorBuffer;
    std::unique_ptr<rhi::Texture>    m_brightBuffer;
    std::unique_ptr<rhi::Texture>    m_depthBuffer;
    std::unique_ptr<rhi::RenderPass> m_lightingRenderPass;
    std::unique_ptr<rhi::Pipeline>   m_lightingPipeline;
    std::unique_ptr<rhi::Shader>     m_lightingVertShader;
    std::unique_ptr<rhi::Shader>     m_lightingFragShader;

    // --- Blur pass ---
    std::unique_ptr<rhi::Texture>    m_blurBufferA;
    std::unique_ptr<rhi::Texture>    m_blurBufferB;
    std::unique_ptr<rhi::RenderPass> m_blurRenderPass;
    std::unique_ptr<rhi::Pipeline>   m_blurPipeline;
    std::unique_ptr<rhi::Shader>     m_blurVertShader;
    std::unique_ptr<rhi::Shader>     m_blurFragShader;

    // --- Composite pass ---
    std::unique_ptr<rhi::RenderPass> m_compositeRenderPass;
    std::unique_ptr<rhi::Pipeline>   m_compositePipeline;
    std::unique_ptr<rhi::Shader>     m_compositeVertShader;
    std::unique_ptr<rhi::Shader>     m_compositeFragShader;

    // --- Grid ---
    std::unique_ptr<rhi::Buffer>     m_gridVertexBuffer;
    std::unique_ptr<rhi::Pipeline>   m_gridPipeline;
    std::unique_ptr<rhi::Shader>     m_gridVertShader;
    std::unique_ptr<rhi::Shader>     m_gridFragShader;
    uint32_t                         m_gridVertexCount = 0;

    // --- Shared sampler ---
    std::unique_ptr<rhi::Sampler>    m_linearSampler;

    // --- Uniform buffers ---
    std::unique_ptr<rhi::Buffer>     m_sceneUBO;
    std::unique_ptr<rhi::Buffer>     m_lightUBO;

    // --- Synchronisation ---
    std::vector<std::unique_ptr<rhi::Fence>>         m_inFlightFences;
    std::vector<std::unique_ptr<rhi::Semaphore>>     m_imageAvailableSems;
    std::vector<std::unique_ptr<rhi::Semaphore>>     m_renderFinishedSems;
    std::vector<std::unique_ptr<rhi::CommandBuffer>> m_commandBuffers;

    uint32_t m_currentFrame       = 0;
    bool     m_framebufferResized = false;
    float    m_time               = 0.f;

    // --- ImGui ---
    VkDescriptorPool m_imguiPool = VK_NULL_HANDLE;

    // --- Scene & gizmo ---
    Scene         m_scene;
    Gizmo         m_gizmo;
    DebugSettings m_settings;

    // --- Lights ---
    std::vector<LightObject>      m_lights;
    int                           m_selectedLight   = -1;
    Gizmo                         m_lightGizmo;

    // --- Billboard texture ---
    std::unique_ptr<rhi::Texture> m_lightBillboardTex;
    VkDescriptorSet               m_lightBillboardTexID = VK_NULL_HANDLE;

    // --- Mouse state for gizmo ---
    bool m_prevLMB     = false;
    bool m_lmbDown     = false;
    bool m_lmbJustDown = false;

    // --- Free-fly camera ---
    Vec3  m_camPos     = {4.f, 3.f, 6.f};
    float m_camYaw     = -100.f * DEG2RAD;  // radians
    float m_camPitch   = -20.f  * DEG2RAD;  // radians
    bool  m_rmb        = false;             // right mouse button (look mode)
    double m_prevMouseX = 0.0;
    double m_prevMouseY = 0.0;
    float m_camSpeed    = 5.f;              // units/sec
    float m_mouseSens   = 0.002f;

    // ========================================================================
    //  Initialisation
    // ========================================================================

    void InitWindow() {
        glfwInit();
        glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
        glfwWindowHint(GLFW_RESIZABLE,  GLFW_TRUE);
        m_window = glfwCreateWindow(WIDTH, HEIGHT,
                                    "Advanced Lighting – Engine View", nullptr, nullptr);
        glfwSetWindowUserPointer(m_window, this);
        glfwSetFramebufferSizeCallback(m_window, [](GLFWwindow* w, int, int) {
            static_cast<AdvancedLightingDemo*>(glfwGetWindowUserPointer(w))
                ->m_framebufferResized = true;
        });
    }

    void InitRHI() {
        rhi::DeviceDesc dd;
        dd.applicationName   = "Advanced Lighting Demo";
        dd.enableValidation  = true;
        dd.enableDebugMarkers= true;
        dd.windowHandle      = m_window;
        m_device = rhi::createDevice(dd);
        std::cout << "GPU: " << m_device->GetCapabilities().deviceName << "\n";

        rhi::SwapchainDesc sd;
        sd.windowHandle = m_window;
        sd.extent       = {WIDTH, HEIGHT};
        sd.format       = rhi::Format::B8G8R8A8_SRGB;
        sd.presentMode  = rhi::PresentMode::Mailbox;
        sd.debugName    = "MainSwapchain";
        m_swapchain = m_device->CreateSwapchain(sd);
    }

    void CreateResources() {
        std::cout << "[Init] Geometry\n";   CreateGeometry();
        std::cout << "[Init] Shadow\n";     CreateShadowResources();
        std::cout << "[Init] Lighting\n";   CreateLightingResources();
        std::cout << "[Init] Blur\n";       CreateBlurResources();
        std::cout << "[Init] Composite\n";  CreateCompositeResources();
        std::cout << "[Init] Grid\n";        CreateGridResources();
        std::cout << "[Init] UBOs\n";       CreateUniformBuffers();
        std::cout << "[Init] Sync\n";       CreateSyncObjects();
        std::cout << "[Init] Done\n";
    }

    // ========================================================================
    //  Scene setup
    // ========================================================================

    void CreateScene() {
        // Floor (not selectable via gizmo)
        Transform floorT;
        floorT.position = {0.f, -1.f, 0.f};
        Material floorMat;
        floorMat.color = {0.6f, 0.6f, 0.65f};
        auto& floor = m_scene.AddObject("Floor", MeshType::Plane, m_planeMesh,
                                        floorT, floorMat);
        floor.selectable = false;

        // 3 cubes placed at their t=0 animation positions
        const Vec3 cubeColors[] = {
            {0.9f, 0.3f, 0.2f},
            {0.2f, 0.8f, 0.4f},
            {0.3f, 0.4f, 0.9f},
        };
        for (int i = 0; i < 3; ++i) {
            float angle = i * (2.f * PI / 3.f);
            Transform t;
            t.position = { std::cos(angle) * 2.f, 0.f, std::sin(angle) * 2.f };
            t.eulerDeg = { 0.f, angle * RAD2DEG, 0.f };
            Material mat;
            mat.color = cubeColors[i];
            m_scene.AddObject("Cube " + std::to_string(i+1),
                              MeshType::Cube, m_cubeMesh, t, mat);
        }

        // Central sphere
        Transform sphT;
        sphT.position = {0.f, 0.5f, 0.f};
        sphT.scale    = {1.5f, 1.5f, 1.5f};
        Material sphMat;
        sphMat.color     = {0.9f, 0.85f, 0.75f};
        sphMat.metallic  = 0.7f;
        sphMat.roughness = 0.2f;
        m_scene.AddObject("Sphere", MeshType::Sphere, m_sphereMesh, sphT, sphMat);

        // Point lights - selectable via billboard in the viewport
        // Positions match the t=0 start of the animation loop
        m_lights.push_back({"Point Light 1", {3.f, 1.f, 0.f}});
        m_lights.push_back({"Point Light 2", {-2.5f, 1.1f, 0.f}});
    }

    // ========================================================================
    //  Geometry
    // ========================================================================

    void CreateGeometry() {
        std::vector<Vertex>   verts;
        std::vector<uint32_t> idx;

        m_cubeMesh.indexOffset = 0;
        generateCube(verts, idx);
        m_cubeMesh.indexCount  = static_cast<uint32_t>(idx.size());
        m_cubeMesh.boundRadius = 0.87f;

        m_planeMesh.indexOffset = static_cast<uint32_t>(idx.size());
        generatePlane(verts, idx, 10.f);
        m_planeMesh.indexCount  = static_cast<uint32_t>(idx.size()) - m_planeMesh.indexOffset;
        m_planeMesh.boundRadius = 7.1f;

        m_sphereMesh.indexOffset = static_cast<uint32_t>(idx.size());
        generateSphere(verts, idx, 0.5f, 32, 16);
        m_sphereMesh.indexCount  = static_cast<uint32_t>(idx.size()) - m_sphereMesh.indexOffset;
        m_sphereMesh.boundRadius = 0.5f;

        rhi::BufferDesc vbd;
        vbd.size = verts.size() * sizeof(Vertex);
        vbd.usage = rhi::BufferUsage::VertexBuffer;
        vbd.memoryUsage = rhi::MemoryUsage::CpuToGpu;
        vbd.debugName = "VertexBuffer";
        m_vertexBuffer = m_device->CreateBuffer(vbd);
        m_vertexBuffer->UploadData(verts.data(), vbd.size);

        rhi::BufferDesc ibd;
        ibd.size = idx.size() * sizeof(uint32_t);
        ibd.usage = rhi::BufferUsage::IndexBuffer;
        ibd.memoryUsage = rhi::MemoryUsage::CpuToGpu;
        ibd.debugName = "IndexBuffer";
        m_indexBuffer = m_device->CreateBuffer(ibd);
        m_indexBuffer->UploadData(idx.data(), ibd.size);
    }

    // ========================================================================
    //  Shadow resources
    // ========================================================================

    void CreateShadowResources() {
        rhi::TextureDesc td;
        td.type    = rhi::TextureType::Texture2D;
        td.extent  = {SHADOW_MAP_SIZE, SHADOW_MAP_SIZE, 1};
        td.format  = rhi::Format::D32_FLOAT;
        td.usage   = rhi::TextureUsage::DepthStencilAttachment | rhi::TextureUsage::Sampled;
        td.debugName = "ShadowMap";
        m_shadowMap = m_device->CreateTexture(td);

        rhi::SamplerDesc ssd;
        ssd.minFilter    = rhi::Filter::Linear;
        ssd.magFilter    = rhi::Filter::Linear;
        ssd.addressModeU = rhi::SamplerAddressMode::ClampToBorder;
        ssd.addressModeV = rhi::SamplerAddressMode::ClampToBorder;
        ssd.debugName    = "ShadowSampler";
        m_shadowSampler  = m_device->CreateSampler(ssd);

        auto vc = readFile("shaders/shadow_depth.vert.spv");
        auto fc = readFile("shaders/shadow_depth.frag.spv");
        rhi::ShaderDesc svd; svd.stage = rhi::ShaderStage::Vertex;
        svd.code = (const uint32_t*)vc.data(); svd.codeSize = vc.size(); svd.entryPoint = "main";
        m_shadowVertShader = m_device->CreateShader(svd);
        rhi::ShaderDesc sfd; sfd.stage = rhi::ShaderStage::Fragment;
        sfd.code = (const uint32_t*)fc.data(); sfd.codeSize = fc.size(); sfd.entryPoint = "main";
        m_shadowFragShader = m_device->CreateShader(sfd);

        rhi::RenderPassDesc rpd; rpd.debugName = "ShadowRenderPass";
        rhi::AttachmentDesc da;
        da.format = rhi::Format::D32_FLOAT; da.samples = 1;
        da.loadOp = rhi::AttachmentLoadOp::Clear; da.storeOp = rhi::AttachmentStoreOp::Store;
        da.stencilLoadOp = rhi::AttachmentLoadOp::DontCare;
        da.stencilStoreOp = rhi::AttachmentStoreOp::DontCare;
        da.isSampled = true;
        rpd.attachments.push_back(da);
        rhi::SubpassDesc sp;
        sp.depthStencilAttachment = new rhi::AttachmentReference{0};
        rpd.subpasses.push_back(sp);
        m_shadowRenderPass = m_device->CreateRenderPass(rpd);

        rhi::PipelineDesc pd;
        pd.vertexShader   = m_shadowVertShader.get();
        pd.fragmentShader = m_shadowFragShader.get();
        pd.renderPass     = m_shadowRenderPass.get();
        pd.vertexBindings    = {{0, sizeof(Vertex), false}};
        pd.vertexAttributes  = {{0, 0, rhi::Format::R32G32B32_FLOAT, offsetof(Vertex,position)}};
        pd.depthStencil.depthTestEnable  = true;
        pd.depthStencil.depthWriteEnable = true;
        pd.rasterization.cullMode = rhi::CullMode::Front;
        pd.debugName = "ShadowPipeline";
        m_shadowPipeline = m_device->CreatePipeline(pd);
    }

    // ========================================================================
    //  Lighting resources
    // ========================================================================

    void CreateLightingResources() {
        auto ext = m_swapchain->GetExtent();

        rhi::TextureDesc cd;
        cd.type    = rhi::TextureType::Texture2D;
        cd.extent  = {ext.width, ext.height, 1};
        cd.format  = rhi::Format::R16G16B16A16_FLOAT;
        cd.usage   = rhi::TextureUsage::ColorAttachment | rhi::TextureUsage::Sampled;
        cd.debugName = "HDRColorBuffer";
        m_hdrColorBuffer = m_device->CreateTexture(cd);
        cd.debugName = "BrightBuffer";
        m_brightBuffer   = m_device->CreateTexture(cd);

        rhi::TextureDesc dd;
        dd.type    = rhi::TextureType::Texture2D;
        dd.extent  = {ext.width, ext.height, 1};
        dd.format  = rhi::Format::D32_FLOAT;
        dd.usage   = rhi::TextureUsage::DepthStencilAttachment;
        dd.debugName = "DepthBuffer";
        m_depthBuffer = m_device->CreateTexture(dd);

        auto vc = readFile("shaders/lighting.vert.spv");
        auto fc = readFile("shaders/lighting.frag.spv");
        rhi::ShaderDesc lvd; lvd.stage = rhi::ShaderStage::Vertex;
        lvd.code = (const uint32_t*)vc.data(); lvd.codeSize = vc.size(); lvd.entryPoint = "main";
        m_lightingVertShader = m_device->CreateShader(lvd);
        rhi::ShaderDesc lfd; lfd.stage = rhi::ShaderStage::Fragment;
        lfd.code = (const uint32_t*)fc.data(); lfd.codeSize = fc.size(); lfd.entryPoint = "main";
        m_lightingFragShader = m_device->CreateShader(lfd);

        rhi::RenderPassDesc rpd; rpd.debugName = "LightingRenderPass";
        rhi::AttachmentDesc ca0;
        ca0.format = rhi::Format::R16G16B16A16_FLOAT; ca0.samples = 1;
        ca0.loadOp = rhi::AttachmentLoadOp::Clear; ca0.storeOp = rhi::AttachmentStoreOp::Store;
        ca0.isSampled = true;
        rpd.attachments.push_back(ca0);
        rhi::AttachmentDesc ca1 = ca0;
        rpd.attachments.push_back(ca1);
        rhi::AttachmentDesc depA;
        depA.format = rhi::Format::D32_FLOAT; depA.samples = 1;
        depA.loadOp = rhi::AttachmentLoadOp::Clear; depA.storeOp = rhi::AttachmentStoreOp::DontCare;
        rpd.attachments.push_back(depA);
        rhi::SubpassDesc sp;
        sp.colorAttachments = {{0},{1}};
        sp.depthStencilAttachment = new rhi::AttachmentReference{2};
        rpd.subpasses.push_back(sp);
        m_lightingRenderPass = m_device->CreateRenderPass(rpd);

        rhi::PipelineDesc pd;
        pd.vertexShader   = m_lightingVertShader.get();
        pd.fragmentShader = m_lightingFragShader.get();
        pd.renderPass     = m_lightingRenderPass.get();
        pd.vertexBindings = {{0, sizeof(Vertex), false}};
        pd.vertexAttributes = {
            {0, 0, rhi::Format::R32G32B32_FLOAT, offsetof(Vertex,position)},
            {1, 0, rhi::Format::R32G32B32_FLOAT, offsetof(Vertex,normal)},
            {2, 0, rhi::Format::R32G32_FLOAT,    offsetof(Vertex,texCoord)},
        };
        pd.depthStencil.depthTestEnable  = true;
        pd.depthStencil.depthWriteEnable = true;
        pd.rasterization.cullMode = rhi::CullMode::Back;
        rhi::ColorBlendAttachment ba{};
        pd.colorBlend.attachments = {ba, ba};
        pd.debugName = "LightingPipeline";
        m_lightingPipeline = m_device->CreatePipeline(pd);

        rhi::SamplerDesc lsd;
        lsd.minFilter    = rhi::Filter::Linear;
        lsd.magFilter    = rhi::Filter::Linear;
        lsd.addressModeU = rhi::SamplerAddressMode::ClampToEdge;
        lsd.addressModeV = rhi::SamplerAddressMode::ClampToEdge;
        m_linearSampler  = m_device->CreateSampler(lsd);
    }

    // ========================================================================
    //  Blur resources
    // ========================================================================

    void CreateBlurResources() {
        auto ext = m_swapchain->GetExtent();
        rhi::TextureDesc bd;
        bd.type    = rhi::TextureType::Texture2D;
        bd.extent  = {ext.width/2, ext.height/2, 1};
        bd.format  = rhi::Format::R16G16B16A16_FLOAT;
        bd.usage   = rhi::TextureUsage::ColorAttachment | rhi::TextureUsage::Sampled;
        bd.debugName = "BlurBufferA";
        m_blurBufferA = m_device->CreateTexture(bd);
        bd.debugName = "BlurBufferB";
        m_blurBufferB = m_device->CreateTexture(bd);

        auto bvc = readFile("shaders/fullscreen.vert.spv");
        auto bfc = readFile("shaders/blur.frag.spv");
        rhi::ShaderDesc bvd; bvd.stage = rhi::ShaderStage::Vertex;
        bvd.code = (const uint32_t*)bvc.data(); bvd.codeSize = bvc.size(); bvd.entryPoint = "main";
        m_blurVertShader = m_device->CreateShader(bvd);
        rhi::ShaderDesc bfd; bfd.stage = rhi::ShaderStage::Fragment;
        bfd.code = (const uint32_t*)bfc.data(); bfd.codeSize = bfc.size(); bfd.entryPoint = "main";
        m_blurFragShader = m_device->CreateShader(bfd);

        rhi::RenderPassDesc rpd; rpd.debugName = "BlurRenderPass";
        rhi::AttachmentDesc ca;
        ca.format = rhi::Format::R16G16B16A16_FLOAT; ca.samples = 1;
        ca.loadOp = rhi::AttachmentLoadOp::DontCare; ca.storeOp = rhi::AttachmentStoreOp::Store;
        ca.isSampled = true;
        rpd.attachments.push_back(ca);
        rhi::SubpassDesc sp; sp.colorAttachments = {{0}};
        rpd.subpasses.push_back(sp);
        m_blurRenderPass = m_device->CreateRenderPass(rpd);

        rhi::PipelineDesc pd;
        pd.vertexShader   = m_blurVertShader.get();
        pd.fragmentShader = m_blurFragShader.get();
        pd.renderPass     = m_blurRenderPass.get();
        pd.depthStencil.depthTestEnable  = false;
        pd.depthStencil.depthWriteEnable = false;
        pd.rasterization.cullMode = rhi::CullMode::None;
        pd.debugName = "BlurPipeline";
        m_blurPipeline = m_device->CreatePipeline(pd);
    }

    // ========================================================================
    //  Composite resources
    // ========================================================================

    void CreateCompositeResources() {
        auto cvc = readFile("shaders/fullscreen.vert.spv");
        auto cfc = readFile("shaders/composite.frag.spv");
        rhi::ShaderDesc cvd; cvd.stage = rhi::ShaderStage::Vertex;
        cvd.code = (const uint32_t*)cvc.data(); cvd.codeSize = cvc.size(); cvd.entryPoint = "main";
        m_compositeVertShader = m_device->CreateShader(cvd);
        rhi::ShaderDesc cfd; cfd.stage = rhi::ShaderStage::Fragment;
        cfd.code = (const uint32_t*)cfc.data(); cfd.codeSize = cfc.size(); cfd.entryPoint = "main";
        m_compositeFragShader = m_device->CreateShader(cfd);

        rhi::RenderPassDesc rpd; rpd.debugName = "CompositeRenderPass";
        rhi::AttachmentDesc ca;
        ca.format = rhi::Format::B8G8R8A8_SRGB; ca.samples = 1;
        ca.loadOp = rhi::AttachmentLoadOp::DontCare; ca.storeOp = rhi::AttachmentStoreOp::Store;
        ca.isPresent = true; ca.isSampled = false;
        rpd.attachments.push_back(ca);
        rhi::SubpassDesc sp; sp.colorAttachments = {{0}};
        rpd.subpasses.push_back(sp);
        m_compositeRenderPass = m_device->CreateRenderPass(rpd);

        rhi::PipelineDesc pd;
        pd.vertexShader   = m_compositeVertShader.get();
        pd.fragmentShader = m_compositeFragShader.get();
        pd.renderPass     = m_compositeRenderPass.get();
        pd.depthStencil.depthTestEnable  = false;
        pd.depthStencil.depthWriteEnable = false;
        pd.rasterization.cullMode = rhi::CullMode::None;
        pd.debugName = "CompositePipeline";
        m_compositePipeline = m_device->CreatePipeline(pd);
    }

    // ========================================================================
    //  Grid resources
    // ========================================================================

    void CreateGridResources() {
        // Build geometry: 20x20 grid centred at origin on the XZ plane (y=0)
        std::vector<GridVertex> verts;
        generateGrid(verts, 10, 0.f);
        m_gridVertexCount = static_cast<uint32_t>(verts.size());

        rhi::BufferDesc vbd;
        vbd.size        = verts.size() * sizeof(GridVertex);
        vbd.usage       = rhi::BufferUsage::VertexBuffer;
        vbd.memoryUsage = rhi::MemoryUsage::CpuToGpu;
        vbd.debugName   = "GridVertexBuffer";
        m_gridVertexBuffer = m_device->CreateBuffer(vbd);
        m_gridVertexBuffer->UploadData(verts.data(), vbd.size);

        auto vc = readFile("shaders/grid.vert.spv");
        auto fc = readFile("shaders/grid.frag.spv");
        rhi::ShaderDesc gvd; gvd.stage = rhi::ShaderStage::Vertex;
        gvd.code = (const uint32_t*)vc.data(); gvd.codeSize = vc.size(); gvd.entryPoint = "main";
        m_gridVertShader = m_device->CreateShader(gvd);
        rhi::ShaderDesc gfd; gfd.stage = rhi::ShaderStage::Fragment;
        gfd.code = (const uint32_t*)fc.data(); gfd.codeSize = fc.size(); gfd.entryPoint = "main";
        m_gridFragShader = m_device->CreateShader(gfd);

        rhi::PipelineDesc pd;
        pd.vertexShader   = m_gridVertShader.get();
        pd.fragmentShader = m_gridFragShader.get();
        pd.renderPass     = m_lightingRenderPass.get();
        pd.topology       = rhi::PrimitiveTopology::LineList;
        pd.vertexBindings    = {{0, sizeof(GridVertex), false}};
        pd.vertexAttributes  = {
            {0, 0, rhi::Format::R32G32B32_FLOAT, offsetof(GridVertex, position)},
            {1, 0, rhi::Format::R32G32B32_FLOAT, offsetof(GridVertex, color)},
        };
        pd.depthStencil.depthTestEnable  = true;
        pd.depthStencil.depthWriteEnable = false;
        pd.rasterization.cullMode = rhi::CullMode::None;
        rhi::ColorBlendAttachment ba{};
        pd.colorBlend.attachments = {ba, ba};
        pd.debugName = "GridPipeline";
        m_gridPipeline = m_device->CreatePipeline(pd);
    }

    void CreateUniformBuffers() {
        rhi::BufferDesc bd;
        bd.usage = rhi::BufferUsage::UniformBuffer;
        bd.memoryUsage = rhi::MemoryUsage::CpuToGpu;
        bd.size = sizeof(SceneUBO);
        bd.debugName = "SceneUBO";
        m_sceneUBO = m_device->CreateBuffer(bd);
        bd.size = sizeof(LightUBO);
        bd.debugName = "LightUBO";
        m_lightUBO = m_device->CreateBuffer(bd);
    }

    void CreateSyncObjects() {
        for (uint32_t i = 0; i < MAX_FRAMES; ++i) {
            m_inFlightFences.push_back(m_device->CreateFence(true));
            m_imageAvailableSems.push_back(m_device->CreateSemaphore());
            m_renderFinishedSems.push_back(m_device->CreateSemaphore());
            m_commandBuffers.push_back(m_device->CreateCommandBuffer());
        }
    }

    // ========================================================================
    //  ImGui
    // ========================================================================

    void InitImGui() {
        auto* vkDev = static_cast<rhi::vulkan::VulkanDevice*>(m_device.get());
        auto* vkRP  = static_cast<rhi::vulkan::VulkanRenderPass*>(m_compositeRenderPass.get());

        VkDescriptorPoolSize ps{VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
                                IMGUI_IMPL_VULKAN_MINIMUM_IMAGE_SAMPLER_POOL_SIZE};
        VkDescriptorPoolCreateInfo pi{};
        pi.sType         = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
        pi.flags         = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT;
        pi.maxSets       = IMGUI_IMPL_VULKAN_MINIMUM_IMAGE_SAMPLER_POOL_SIZE;
        pi.poolSizeCount = 1;
        pi.pPoolSizes    = &ps;
        vkCreateDescriptorPool(vkDev->GetDevice(), &pi, nullptr, &m_imguiPool);

        IMGUI_CHECKVERSION();
        ImGui::CreateContext();
        ImGui::StyleColorsDark();
        ImGui_ImplGlfw_InitForVulkan(m_window, true);

        ImGui_ImplVulkan_InitInfo ii{};
        ii.ApiVersion     = VK_API_VERSION_1_2;
        ii.Instance       = vkDev->GetInstance();
        ii.PhysicalDevice = vkDev->GetPhysicalDevice();
        ii.Device         = vkDev->GetDevice();
        ii.QueueFamily    = static_cast<uint32_t>(vkDev->GetQueueFamilyIndices().graphics);
        ii.Queue          = vkDev->GetGraphicsQueue();
        ii.DescriptorPool = m_imguiPool;
        ii.MinImageCount  = 2;
        ii.ImageCount     = m_swapchain->GetImageCount();
        ii.PipelineInfoMain.RenderPass = vkRP->GetHandle();
        ImGui_ImplVulkan_Init(&ii);

        LoadLightBillboardTexture();
    }

    void CleanupImGui() {
        auto* vkDev = static_cast<rhi::vulkan::VulkanDevice*>(m_device.get());
        if (m_lightBillboardTexID != VK_NULL_HANDLE) {
            ImGui_ImplVulkan_RemoveTexture(m_lightBillboardTexID);
            m_lightBillboardTexID = VK_NULL_HANDLE;
        }
        m_lightBillboardTex.reset();
        ImGui_ImplVulkan_Shutdown();
        ImGui_ImplGlfw_Shutdown();
        ImGui::DestroyContext();
        vkDestroyDescriptorPool(vkDev->GetDevice(), m_imguiPool, nullptr);
        m_imguiPool = VK_NULL_HANDLE;
    }

    // ========================================================================
    //  Per-frame helpers
    // ========================================================================

    // Load media/light.png and register it with ImGui as a billboard texture.
    // Must be called AFTER ImGui_ImplVulkan_Init() and AFTER m_linearSampler is created.
    void LoadLightBillboardTexture() {
        int w, h, comp;
        unsigned char* pixels = stbi_load("media/light.png", &w, &h, &comp, STBI_rgb_alpha);
        if (!pixels) {
            std::cerr << "[Billboard] Failed to load media/light.png: "
                      << stbi_failure_reason() << "\n";
            return;
        }

        // Staging buffer
        rhi::BufferDesc sbd;
        sbd.size        = static_cast<uint64_t>(w) * h * 4;
        sbd.usage       = rhi::BufferUsage::TransferSrc;
        sbd.memoryUsage = rhi::MemoryUsage::CpuToGpu;
        sbd.debugName   = "LightBillboardStaging";
        auto stagingBuf = m_device->CreateBuffer(sbd);
        stagingBuf->UploadData(pixels, sbd.size);
        stbi_image_free(pixels);

        // Create GPU texture
        rhi::TextureDesc td;
        td.type      = rhi::TextureType::Texture2D;
        td.extent    = {static_cast<uint32_t>(w), static_cast<uint32_t>(h), 1};
        td.format    = rhi::Format::R8G8B8A8_UNORM;
        td.usage     = rhi::TextureUsage::Sampled | rhi::TextureUsage::TransferDst;
        td.debugName = "LightBillboardTex";
        m_lightBillboardTex = m_device->CreateTexture(td);

        // Upload via one-shot command buffer
        auto  cmdBuf = m_device->CreateCommandBuffer();
        auto* vkCmd  = static_cast<rhi::vulkan::VulkanCommandBuffer*>(cmdBuf.get());
        auto* vkTex  = static_cast<rhi::vulkan::VulkanTexture*>(m_lightBillboardTex.get());

        cmdBuf->Begin();
        vkCmd->TransitionImageLayout(vkTex->GetHandle(), VK_FORMAT_R8G8B8A8_UNORM,
                                     VK_IMAGE_LAYOUT_UNDEFINED,
                                     VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
        cmdBuf->CopyBufferToTexture(stagingBuf.get(), m_lightBillboardTex.get(),
                                    0, {0,0,0},
                                    {static_cast<uint32_t>(w), static_cast<uint32_t>(h), 1});
        vkCmd->TransitionImageLayout(vkTex->GetHandle(), VK_FORMAT_R8G8B8A8_UNORM,
                                     VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                                     VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        cmdBuf->End();
        m_device->SubmitCommandBuffer(cmdBuf.get());
        m_device->WaitIdle();

        // Register with ImGui so it can be used as an image texture
        auto* vkSampler = static_cast<rhi::vulkan::VulkanSampler*>(m_linearSampler.get());
        m_lightBillboardTexID = ImGui_ImplVulkan_AddTexture(
            vkSampler->GetHandle(),
            vkTex->GetImageView(),
            VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    }

    // Free-fly camera: returns current position
    Vec3 CameraPosition() const { return m_camPos; }

    // Camera forward/right/up from yaw+pitch
    Vec3 CamForward() const {
        return Vec3{
            std::cos(m_camPitch) * std::sin(m_camYaw),
            std::sin(m_camPitch),
            std::cos(m_camPitch) * std::cos(m_camYaw)
        }.normalized();
    }
    Vec3 CamRight() const {
        return cross(CamForward(), {0,1,0}).normalized();
    }

    Mat4 BuildView() const {
        Vec3 fwd = CamForward();
        return lookAt(m_camPos, m_camPos + fwd, {0,1,0});
    }

    // Update free-fly camera each frame
    void UpdateCamera(float dt) {
        if (ImGui::GetIO().WantCaptureKeyboard) return;

        Vec3 fwd   = CamForward();
        Vec3 right = CamRight();
        float speed = m_camSpeed * dt;
        // Holding Shift doubles speed
        if (glfwGetKey(m_window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS) speed *= 3.f;

        if (glfwGetKey(m_window, GLFW_KEY_W) == GLFW_PRESS) m_camPos += fwd   * speed;
        if (glfwGetKey(m_window, GLFW_KEY_S) == GLFW_PRESS) m_camPos -= fwd   * speed;
        if (glfwGetKey(m_window, GLFW_KEY_D) == GLFW_PRESS) m_camPos += right * speed;
        if (glfwGetKey(m_window, GLFW_KEY_A) == GLFW_PRESS) m_camPos -= right * speed;
        if (glfwGetKey(m_window, GLFW_KEY_SPACE) == GLFW_PRESS) m_camPos.y += speed;
        if (glfwGetKey(m_window, GLFW_KEY_C)     == GLFW_PRESS) m_camPos.y -= speed;

        // Mouse look – only while right mouse button is held
        bool rmbNow = glfwGetMouseButton(m_window, GLFW_MOUSE_BUTTON_RIGHT) == GLFW_PRESS;
        double mx, my;
        glfwGetCursorPos(m_window, &mx, &my);
        if (rmbNow) {
            if (!m_rmb) {
                // Button just pressed – capture cursor and record position
                glfwSetInputMode(m_window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
                m_prevMouseX = mx;
                m_prevMouseY = my;
            } else {
                double dx = mx - m_prevMouseX;
                double dy = my - m_prevMouseY;
                m_camYaw   -= static_cast<float>(dx) * m_mouseSens;
                m_camPitch -= static_cast<float>(dy) * m_mouseSens;
                // Clamp pitch to avoid gimbal lock
                const float maxPitch = 89.f * DEG2RAD;
                if (m_camPitch >  maxPitch) m_camPitch =  maxPitch;
                if (m_camPitch < -maxPitch) m_camPitch = -maxPitch;
            }
            m_prevMouseX = mx;
            m_prevMouseY = my;
        } else if (m_rmb) {
            glfwSetInputMode(m_window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
        }
        m_rmb = rmbNow;
    }

    Mat4 GetLightSpaceMatrix() const {
        Vec3 lp = Vec3{-1,-1,-1} * -10.f;
        return multiply(ortho(-10.f,10.f,-10.f,10.f,0.1f,50.f),
                        lookAt(lp, {0,0,0}, {0,1,0}));
    }

    void UpdateUniforms() {
        Vec3 cam = m_camPos;

        SceneUBO su;
        su.viewPos      = {cam.x, cam.y, cam.z, m_time};
        float amb       = m_settings.ambientIntensity;
        su.ambientColor = {amb, amb, amb*1.67f, m_settings.shadowBias};
        su.objectColor  = {1.f, 1.f, 1.f, m_settings.bloomThreshold};
        void* p = m_sceneUBO->Map();
        memcpy(p, &su, sizeof(su));
        m_sceneUBO->Unmap();

        LightUBO lu; lu.numLights = 3;
        float lt = m_settings.animateLights ? m_time : 0.f;
        lu.lights[0].position = {-1,-1,-1, 0};
        lu.lights[0].color    = {m_settings.dirLightColor.x,m_settings.dirLightColor.y,
                                  m_settings.dirLightColor.z,m_settings.dirLightIntensity};
        lu.lights[0].params   = {0,0,0,0};

        // Point Light 1: animate or use m_lights position (gizmo-controlled)
        Vec3 pl1AnimPos = {std::cos(lt*2.f)*3.f,
                           1.f+std::sin(lt)*0.5f,
                           std::sin(lt*2.f)*3.f};
        if (m_settings.animateLights) m_lights[0].position = pl1AnimPos;
        lu.lights[1].position = {m_lights[0].position.x, m_lights[0].position.y,
                                  m_lights[0].position.z, 1};
        lu.lights[1].color    = {m_settings.pl1Color.x,m_settings.pl1Color.y,
                                  m_settings.pl1Color.z,m_settings.pl1Intensity};
        lu.lights[1].params   = {5,0,0,0};

        // Point Light 2: animate or use m_lights position (gizmo-controlled)
        Vec3 pl2AnimPos = {std::cos(lt*1.5f+PI)*2.5f,
                           0.8f+std::cos(lt*1.2f)*0.3f,
                           std::sin(lt*1.5f+PI)*2.5f};
        if (m_settings.animateLights) m_lights[1].position = pl2AnimPos;
        lu.lights[2].position = {m_lights[1].position.x, m_lights[1].position.y,
                                  m_lights[1].position.z, 1};
        lu.lights[2].color    = {m_settings.pl2Color.x,m_settings.pl2Color.y,
                                  m_settings.pl2Color.z,m_settings.pl2Intensity};
        lu.lights[2].params   = {4,0,0,0};
        void* lp = m_lightUBO->Map();
        memcpy(lp, &lu, sizeof(lu));
        m_lightUBO->Unmap();
    }

    // ========================================================================
    //  Scene rendering (iterates scene objects)
    // ========================================================================

    void DrawSceneObjects(rhi::CommandBuffer* cmd,
                          const Mat4& view, const Mat4& proj,
                          const Mat4& lightSpace, bool shadowPass) {
        Mat4 viewProj = multiply(proj, view);
        for (const auto& obj : m_scene.objects) {
            if (!obj.visible) continue;
            Mat4 model = obj.transform.ToMatrix();
            if (shadowPass) {
                ShadowPushConstants spc;
                spc.lightSpaceMatrix = lightSpace;
                spc.model            = model;
                cmd->PushConstants(rhi::ShaderStage::Vertex, 0, sizeof(spc), &spc);
            } else {
                LightingPushConstants lpc;
                lpc.model            = model;
                lpc.viewProj         = viewProj;
                lpc.lightSpaceMatrix = lightSpace;
                lpc.objectColor      = {obj.material.color.x,
                                        obj.material.color.y,
                                        obj.material.color.z, 1.f};
                // Both stages: vertex reads model/viewProj/lightSpace, fragment reads objectColor
                cmd->PushConstants(rhi::ShaderStage::Vertex | rhi::ShaderStage::Fragment,
                                   0, sizeof(lpc), &lpc);
            }
            cmd->DrawIndexed(obj.mesh.indexCount, 1, obj.mesh.indexOffset, 0, 0);
        }
    }

    // ========================================================================
    //  Command buffer recording
    // ========================================================================

    void RecordCommandBuffer(rhi::CommandBuffer* cmd, uint32_t imageIndex) {
        cmd->Begin();
        auto ext  = m_swapchain->GetExtent();
        float asp = (float)ext.width / (float)ext.height;
        Vec3  cam = m_camPos;
        Mat4  view= BuildView();
        Mat4  proj= perspective(0.785f, asp, 0.1f, 100.f);
        Mat4  ls  = GetLightSpaceMatrix();

        cmd->BindVertexBuffer(m_vertexBuffer.get());
        cmd->BindIndexBuffer(m_indexBuffer.get(), rhi::IndexType::Uint32);

        // Pass 1: Shadow
        rhi::ClearDepthStencilValue dc{1.f, 0};
        cmd->BeginRenderPass(m_shadowRenderPass.get(), {m_shadowMap.get()}, nullptr, {}, &dc);
        if (m_settings.shadowsEnabled) {
            cmd->SetViewport(0,0,(float)SHADOW_MAP_SIZE,(float)SHADOW_MAP_SIZE,0.f,1.f);
            cmd->SetScissor(0,0,SHADOW_MAP_SIZE,SHADOW_MAP_SIZE);
            cmd->BindPipeline(m_shadowPipeline.get());
            DrawSceneObjects(cmd, view, proj, ls, true);
        }
        cmd->EndRenderPass();

        // Pass 2: Lighting (HDR)
        std::vector<rhi::Texture*>        lca = {m_hdrColorBuffer.get(), m_brightBuffer.get()};
        std::vector<rhi::ClearColorValue> lcc = {{0.02f,0.02f,0.03f,1.f},{0,0,0,1.f}};
        cmd->BeginRenderPass(m_lightingRenderPass.get(), lca, m_depthBuffer.get(), lcc, &dc);
        if (m_settings.lightingEnabled) {
            cmd->SetViewport(0,0,(float)ext.width,(float)ext.height,0.f,1.f);
            cmd->SetScissor(0,0,ext.width,ext.height);
            cmd->BindPipeline(m_lightingPipeline.get());
            cmd->BindTexture(0,0,m_shadowMap.get(),  m_shadowSampler.get());
            cmd->BindUniformBuffer(0,1,m_sceneUBO.get());
            cmd->BindUniformBuffer(0,2,m_lightUBO.get());
            DrawSceneObjects(cmd, view, proj, ls, false);
        }

        // Grid overlay (drawn inside the same HDR lighting pass)
        if (m_settings.showGrid) {
            cmd->BindPipeline(m_gridPipeline.get());
            cmd->BindVertexBuffer(m_gridVertexBuffer.get());
            GridPushConstants gpc;
            gpc.viewProj = multiply(proj, view);
            cmd->PushConstants(rhi::ShaderStage::Vertex, 0, sizeof(gpc), &gpc);
            cmd->Draw(m_gridVertexCount, 1, 0, 0);
            // Restore scene vertex/index buffers for anything drawn after
            cmd->BindVertexBuffer(m_vertexBuffer.get());
            cmd->BindIndexBuffer(m_indexBuffer.get(), rhi::IndexType::Uint32);
        }
        cmd->EndRenderPass();

        // Passes 3 & 4: Blur (ping-pong)
        if (m_settings.bloomEnabled) {
            BlurPushConstants bpc;
            bpc.blurScale = m_settings.blurScale;

            cmd->BeginRenderPass(m_blurRenderPass.get(), {m_blurBufferA.get()}, nullptr, {}, nullptr);
            cmd->SetViewport(0,0,(float)ext.width/2,(float)ext.height/2,0.f,1.f);
            cmd->SetScissor(0,0,ext.width/2,ext.height/2);
            cmd->BindPipeline(m_blurPipeline.get());
            cmd->BindTexture(0,0,m_brightBuffer.get(), m_linearSampler.get());
            bpc.directionX=1.f; bpc.directionY=0.f;
            cmd->PushConstants(rhi::ShaderStage::Fragment,0,sizeof(bpc),&bpc);
            cmd->Draw(3,1,0,0);
            cmd->EndRenderPass();

            cmd->BeginRenderPass(m_blurRenderPass.get(), {m_blurBufferB.get()}, nullptr, {}, nullptr);
            cmd->SetViewport(0,0,(float)ext.width/2,(float)ext.height/2,0.f,1.f);
            cmd->SetScissor(0,0,ext.width/2,ext.height/2);
            cmd->BindPipeline(m_blurPipeline.get());
            cmd->BindTexture(0,0,m_blurBufferA.get(), m_linearSampler.get());
            bpc.directionX=0.f; bpc.directionY=1.f;
            cmd->PushConstants(rhi::ShaderStage::Fragment,0,sizeof(bpc),&bpc);
            cmd->Draw(3,1,0,0);
            cmd->EndRenderPass();
        }

        // Pass 5: Composite → swapchain (+ ImGui on top)
        cmd->BeginRenderPass(m_compositeRenderPass.get(),
                             {m_swapchain->GetTexture(imageIndex)}, nullptr, {}, nullptr);
        cmd->SetViewport(0,0,(float)ext.width,(float)ext.height,0.f,1.f);
        cmd->SetScissor(0,0,ext.width,ext.height);
        cmd->BindPipeline(m_compositePipeline.get());
        cmd->BindTexture(0,0,m_hdrColorBuffer.get(), m_linearSampler.get());
        cmd->BindTexture(0,1,m_blurBufferB.get(),    m_linearSampler.get());
        CompositePushConstants cpc;
        cpc.bloomIntensity = m_settings.bloomEnabled ? m_settings.bloomIntensity : 0.f;
        cpc.exposure       = m_settings.exposure;
        cpc.gamma          = m_settings.gamma;
        cmd->PushConstants(rhi::ShaderStage::Fragment,0,sizeof(cpc),&cpc);
        cmd->Draw(3,1,0,0);

        ImGui_ImplVulkan_RenderDrawData(
            ImGui::GetDrawData(),
            static_cast<rhi::vulkan::VulkanCommandBuffer*>(cmd)->GetHandle());

        cmd->EndRenderPass();
        cmd->End();
    }

    // ========================================================================
    //  ImGui panels
    // ========================================================================

    void BuildImGui(float screenW, float screenH, const Mat4& view, const Mat4& proj) {
        ImGui_ImplVulkan_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        // Scene hierarchy
        ImGui::SetNextWindowPos ({10.f, 10.f},  ImGuiCond_Once);
        ImGui::SetNextWindowSize({230.f, 0.f},   ImGuiCond_Once);
        ImGui::Begin("Scene");
        ImGui::Text("Objects (%d)", (int)m_scene.objects.size());
        ImGui::Separator();
        for (int i = 0; i < (int)m_scene.objects.size(); ++i) {
            bool sel = (m_scene.selected == i);
            ImGui::PushID(i);
            if (ImGui::Selectable(m_scene.objects[i].name.c_str(), sel)) {
                m_scene.selected = sel ? -1 : i;
                if (m_scene.selected >= 0) m_selectedLight = -1;
                m_gizmo.isDragging = false;
            }
            ImGui::PopID();
        }
        ImGui::Separator();
        ImGui::Text("Lights (%d)", (int)m_lights.size());
        ImGui::Separator();
        for (int i = 0; i < (int)m_lights.size(); ++i) {
            bool sel = (m_selectedLight == i);
            ImGui::PushID(1000 + i);
            if (ImGui::Selectable(m_lights[i].name.c_str(), sel)) {
                m_selectedLight = sel ? -1 : i;
                if (m_selectedLight >= 0) m_scene.selected = -1;
                m_lightGizmo.isDragging = false;
            }
            ImGui::PopID();
        }
        ImGui::End();

        // Inspector
        ImGui::SetNextWindowPos ({10.f, 200.f}, ImGuiCond_Once);
        ImGui::SetNextWindowSize({230.f, 0.f},   ImGuiCond_Once);
        ImGui::Begin("Inspector");
        if (m_scene.selected >= 0 && m_scene.selected < (int)m_scene.objects.size()) {
            auto& obj = m_scene.objects[m_scene.selected];
            ImGui::Text("%s", obj.name.c_str());
            ImGui::Separator();

            // Gizmo mode selector  (keyboard: 1=Translate, 2=Rotate, 3=Scale)
            if (!ImGui::GetIO().WantCaptureKeyboard) {
                if (ImGui::IsKeyPressed(ImGuiKey_1)) m_gizmo.mode = GizmoMode::Translate;
                if (ImGui::IsKeyPressed(ImGuiKey_2)) m_gizmo.mode = GizmoMode::Rotate;
                if (ImGui::IsKeyPressed(ImGuiKey_3)) m_gizmo.mode = GizmoMode::Scale;
            }
            const char* modes[] = {"Translate [1]", "Rotate [2]", "Scale [3]"};
            int modeIdx = (int)m_gizmo.mode;
            if (ImGui::Combo("Gizmo##mode", &modeIdx, modes, 3))
                m_gizmo.mode = (GizmoMode)modeIdx;
            ImGui::Separator();

            if (ImGui::CollapsingHeader("Transform", ImGuiTreeNodeFlags_DefaultOpen)) {
                ImGui::DragFloat3("Position", &obj.transform.position.x, 0.01f);
                ImGui::DragFloat3("Rotation", &obj.transform.eulerDeg.x, 0.5f);
                ImGui::DragFloat3("Scale",    &obj.transform.scale.x,    0.01f, 0.001f, 100.f);
            }
            if (ImGui::CollapsingHeader("Material")) {
                ImGui::ColorEdit3("Color",     &obj.material.color.x);
                ImGui::SliderFloat("Metallic",  &obj.material.metallic,  0.f, 1.f);
                ImGui::SliderFloat("Roughness", &obj.material.roughness, 0.f, 1.f);
            }
        } else if (m_selectedLight >= 0 && m_selectedLight < (int)m_lights.size()) {
            auto& light = m_lights[m_selectedLight];
            ImGui::Text("%s", light.name.c_str());
            ImGui::Separator();
            ImGui::TextDisabled("Gizmo: Translate");
            ImGui::Separator();
            if (ImGui::CollapsingHeader("Position", ImGuiTreeNodeFlags_DefaultOpen)) {
                ImGui::DragFloat3("Position##L", &light.position.x, 0.01f);
            }
            if (ImGui::CollapsingHeader("Light Properties", ImGuiTreeNodeFlags_DefaultOpen)) {
                if (m_selectedLight == 0) {
                    ImGui::ColorEdit3("Color##L",      &m_settings.pl1Color.x);
                    ImGui::SliderFloat("Intensity##L", &m_settings.pl1Intensity, 0.f, 10.f);
                } else {
                    ImGui::ColorEdit3("Color##L",      &m_settings.pl2Color.x);
                    ImGui::SliderFloat("Intensity##L", &m_settings.pl2Intensity, 0.f, 10.f);
                }
            }
        } else {
            ImGui::TextDisabled("(nothing selected – click an object or light)");
        }
        ImGui::End();

        // Rendering settings
        ImGui::SetNextWindowPos ({screenW - 320.f, 10.f}, ImGuiCond_Once);
        ImGui::SetNextWindowSize({310.f, 0.f},             ImGuiCond_Once);
        ImGui::Begin("Rendering");
        if (ImGui::CollapsingHeader("Render Passes", ImGuiTreeNodeFlags_DefaultOpen)) {
            ImGui::Checkbox("Pass 1: Shadow",       &m_settings.shadowsEnabled);
            ImGui::Checkbox("Pass 2: Lighting",     &m_settings.lightingEnabled);
            ImGui::Checkbox("  Grid Overlay",       &m_settings.showGrid);
            ImGui::Checkbox("Pass 3/4: Bloom/Blur", &m_settings.bloomEnabled);
            bool compositeAlwaysOn = true;
            ImGui::BeginDisabled(true);
            ImGui::Checkbox("Pass 5: Composite",    &compositeAlwaysOn);
            ImGui::EndDisabled();
        }
        if (ImGui::CollapsingHeader("Camera", ImGuiTreeNodeFlags_DefaultOpen)) {
            ImGui::TextDisabled("RMB + drag: look");
            ImGui::TextDisabled("WASD: move   Space/C: up/down");
            ImGui::TextDisabled("Shift: fast");
            ImGui::SliderFloat("Speed", &m_camSpeed, 0.5f, 50.f);
            ImGui::SliderFloat("Sensitivity", &m_mouseSens, 0.0005f, 0.005f, "%.4f");
        }
        if (ImGui::CollapsingHeader("Bloom", ImGuiTreeNodeFlags_DefaultOpen)) {
            ImGui::Checkbox("Enable##b",        &m_settings.bloomEnabled);
            ImGui::BeginDisabled(!m_settings.bloomEnabled);
            ImGui::SliderFloat("Threshold",     &m_settings.bloomThreshold,  0.f,  2.f);
            ImGui::SliderFloat("Intensity##b",  &m_settings.bloomIntensity,  0.f,  2.f);
            ImGui::SliderFloat("Blur Scale",    &m_settings.blurScale,       0.1f, 4.f);
            ImGui::EndDisabled();
        }
        if (ImGui::CollapsingHeader("Tone Mapping", ImGuiTreeNodeFlags_DefaultOpen)) {
            ImGui::SliderFloat("Exposure",      &m_settings.exposure, 0.1f, 5.f);
            ImGui::SliderFloat("Gamma",         &m_settings.gamma,    1.f,  3.f);
        }
        if (ImGui::CollapsingHeader("Shadows", ImGuiTreeNodeFlags_DefaultOpen)) {
            ImGui::BeginDisabled(!m_settings.shadowsEnabled);
            ImGui::SliderFloat("Bias",          &m_settings.shadowBias, 0.0001f, 0.01f, "%.4f");
            ImGui::EndDisabled();
        }
        if (ImGui::CollapsingHeader("Lights")) {
            ImGui::Checkbox("Animate Objects",  &m_settings.animateObjects);
            ImGui::Checkbox("Animate",          &m_settings.animateLights);
            ImGui::SliderFloat("Ambient",       &m_settings.ambientIntensity, 0.f, 0.2f);
            ImGui::Separator();
            ImGui::Text("Directional");
            ImGui::ColorEdit3("Color##d",       &m_settings.dirLightColor.x);
            ImGui::SliderFloat("Intensity##d",  &m_settings.dirLightIntensity, 0.f, 10.f);
            ImGui::Separator();
            ImGui::Text("Point Light 1");
            ImGui::ColorEdit3("Color##1",       &m_settings.pl1Color.x);
            ImGui::SliderFloat("Intensity##1",  &m_settings.pl1Intensity, 0.f, 10.f);
            ImGui::Separator();
            ImGui::Text("Point Light 2");
            ImGui::ColorEdit3("Color##2",       &m_settings.pl2Color.x);
            ImGui::SliderFloat("Intensity##2",  &m_settings.pl2Intensity, 0.f, 10.f);
        }
        ImGui::End();

        // Gizmo overlay (drawn into ImGui foreground Draw list)
        if (m_scene.selected >= 0 && m_scene.selected < (int)m_scene.objects.size()) {
            m_gizmo.render(m_scene.objects[m_scene.selected],
                           m_camPos, view, proj, screenW, screenH);
        }

        // Light gizmo overlay (translate-only)
        if (m_selectedLight >= 0 && m_selectedLight < (int)m_lights.size()) {
            SceneObject lightAdapter;
            lightAdapter.transform.position = m_lights[m_selectedLight].position;
            m_lightGizmo.render(lightAdapter, m_camPos, view, proj, screenW, screenH);
        }

        // Light billboards – drawn via ImGui foreground Draw list
        if (m_lightBillboardTexID != VK_NULL_HANDLE) {
            ImDrawList* dl = ImGui::GetForegroundDrawList();
            for (int i = 0; i < (int)m_lights.size(); ++i) {
                Vec2 ss = worldToScreen(m_lights[i].position, view, proj, screenW, screenH);
                if (ss.x < -screenW) continue;  // behind camera

                const float half = 16.f;
                ImVec2 tl = {ss.x - half, ss.y - half};
                ImVec2 br = {ss.x + half, ss.y + half};

                // Tint the billboard by the light's colour
                Vec3 col = (i == 0) ? m_settings.pl1Color : m_settings.pl2Color;
                ImU32 tint = IM_COL32(
                    (int)(std::min(col.x, 1.f) * 255),
                    (int)(std::min(col.y, 1.f) * 255),
                    (int)(std::min(col.z, 1.f) * 255), 255);
                dl->AddImage(reinterpret_cast<ImTextureID>(m_lightBillboardTexID),
                             tl, br, {0,0}, {1,1}, tint);

                // Selection ring
                if (m_selectedLight == i)
                    dl->AddCircle({ss.x, ss.y}, half + 4.f,
                                  IM_COL32(255, 220, 50, 220), 16, 2.f);
            }
        }

        ImGui::Render();
    }

    // ========================================================================
    //  Main loop
    // ========================================================================

    void MainLoop() {
        auto lastTime = std::chrono::high_resolution_clock::now();
        while (!glfwWindowShouldClose(m_window)) {
            glfwPollEvents();
            auto now = std::chrono::high_resolution_clock::now();
            float dt = std::chrono::duration<float>(now - lastTime).count();
            lastTime = now;
            m_time  += dt;

            UpdateCamera(dt);

            // Update mouse button state
            bool lmbNow   = glfwGetMouseButton(m_window, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS;
            m_lmbJustDown = lmbNow && !m_prevLMB;
            m_lmbDown     = lmbNow;
            m_prevLMB     = lmbNow;

            auto  ext = m_swapchain->GetExtent();
            float sw  = (float)ext.width;
            float sh  = (float)ext.height;
            Vec3  cam = m_camPos;
            Mat4  view= BuildView();
            Mat4  proj= perspective(0.785f, sw/sh, 0.1f, 100.f);

            // Gizmo interaction for selected object
            if (m_scene.selected >= 0 && m_scene.selected < (int)m_scene.objects.size()) {
                double mx, my;
                glfwGetCursorPos(m_window, &mx, &my);
                m_gizmo.update(mx, my, m_lmbDown, m_lmbJustDown,
                               ImGui::GetIO().WantCaptureMouse,
                               m_scene.objects[m_scene.selected],
                               cam, view, proj, sw, sh);
            }

            // Light gizmo interaction (translate only)
            m_lightGizmo.mode = GizmoMode::Translate;
            if (m_selectedLight >= 0 && m_selectedLight < (int)m_lights.size()) {
                double mx, my;
                glfwGetCursorPos(m_window, &mx, &my);
                SceneObject lightAdapter;
                lightAdapter.transform.position = m_lights[m_selectedLight].position;
                m_lightGizmo.update(mx, my, m_lmbDown, m_lmbJustDown,
                                    ImGui::GetIO().WantCaptureMouse,
                                    lightAdapter, cam, view, proj, sw, sh);
                m_lights[m_selectedLight].position = lightAdapter.transform.position;
            }

            // Click-to-select: try billboard picking first, then scene objects
            if (m_lmbJustDown && !m_gizmo.isDragging && !m_lightGizmo.isDragging
                && !ImGui::GetIO().WantCaptureMouse) {
                double mx, my;
                glfwGetCursorPos(m_window, &mx, &my);

                // Billboard hit test (2-D screen-space circle)
                bool lightPicked = false;
                for (int i = 0; i < (int)m_lights.size(); ++i) {
                    Vec2 ss = worldToScreen(m_lights[i].position, view, proj, sw, sh);
                    if (ss.x < -sw) continue;
                    float dx = (float)mx - ss.x, dy = (float)my - ss.y;
                    if (dx*dx + dy*dy < 16.f*16.f) {
                        m_selectedLight  = i;
                        m_scene.selected = -1;
                        lightPicked      = true;
                        break;
                    }
                }

                if (!lightPicked) {
                    Vec3 ray = screenToWorldRay((float)mx, (float)my, sw, sh, view, proj);
                    int  hit = m_scene.PickObject(cam, ray);
                    if (hit >= 0) m_selectedLight = -1;
                    m_scene.selected = hit;
                }
            }

            // Animate cube objects (indices 1,2,3 in the scene)
            if (m_settings.animateObjects) {
                for (int i = 0; i < 3; ++i) {
                    // objects: 0=Floor, 1,2,3=Cubes, 4=Sphere
                    auto& obj = m_scene.objects[1 + i];
                    float baseAngle = i * (2.f * PI / 3.f);
                    float angle = baseAngle + m_time * 0.8f;
                    obj.transform.position = { std::cos(angle) * 2.f, 0.f, std::sin(angle) * 2.f };
                    obj.transform.eulerDeg = { 0.f, angle * RAD2DEG, 0.f };
                }
            }

            BuildImGui(sw, sh, view, proj);
            DrawFrame();
        }
        m_device->WaitIdle();
    }

    // ========================================================================
    //  Draw frame
    // ========================================================================

    void DrawFrame() {
        m_device->WaitForFence(m_inFlightFences[m_currentFrame].get());
        int32_t imgIdx = m_swapchain->AcquireNextImage(m_imageAvailableSems[m_currentFrame].get());
        if (imgIdx < 0 || m_swapchain->NeedsRecreation() || m_framebufferResized) {
            m_framebufferResized = false;
            RecreateSwapchain();
            return;
        }
        m_device->ResetFence(m_inFlightFences[m_currentFrame].get());
        UpdateUniforms();
        auto* cmd = m_commandBuffers[m_currentFrame].get();
        cmd->Reset();
        RecordCommandBuffer(cmd, static_cast<uint32_t>(imgIdx));
        std::vector<rhi::Semaphore*> ws = {m_imageAvailableSems[m_currentFrame].get()};
        std::vector<rhi::Semaphore*> ss = {m_renderFinishedSems[m_currentFrame].get()};
        m_device->SubmitCommandBuffer(cmd, m_inFlightFences[m_currentFrame].get(), ws, ss);
        bool ok = m_swapchain->Present(m_renderFinishedSems[m_currentFrame].get());
        if (!ok || m_swapchain->NeedsRecreation()) RecreateSwapchain();
        m_currentFrame = (m_currentFrame + 1) % MAX_FRAMES;
    }

    // ========================================================================
    //  Swapchain recreation
    // ========================================================================

    void RecreateSwapchain() {
        int w=0, h=0;
        glfwGetFramebufferSize(m_window, &w, &h);
        while (w==0 || h==0) { glfwGetFramebufferSize(m_window,&w,&h); glfwWaitEvents(); }
        m_device->WaitIdle();
        m_swapchain->Resize({(uint32_t)w, (uint32_t)h});
        auto ext = m_swapchain->GetExtent();

        rhi::TextureDesc cd;
        cd.type = rhi::TextureType::Texture2D; cd.format = rhi::Format::R16G16B16A16_FLOAT;
        cd.usage = rhi::TextureUsage::ColorAttachment | rhi::TextureUsage::Sampled;
        cd.extent = {ext.width, ext.height, 1};
        cd.debugName = "HDRColorBuffer"; m_hdrColorBuffer = m_device->CreateTexture(cd);
        cd.debugName = "BrightBuffer";   m_brightBuffer   = m_device->CreateTexture(cd);

        rhi::TextureDesc dd;
        dd.type = rhi::TextureType::Texture2D; dd.format = rhi::Format::D32_FLOAT;
        dd.usage = rhi::TextureUsage::DepthStencilAttachment;
        dd.extent = {ext.width, ext.height, 1}; dd.debugName = "DepthBuffer";
        m_depthBuffer = m_device->CreateTexture(dd);

        rhi::TextureDesc bd;
        bd.type = rhi::TextureType::Texture2D; bd.format = rhi::Format::R16G16B16A16_FLOAT;
        bd.usage = rhi::TextureUsage::ColorAttachment | rhi::TextureUsage::Sampled;
        bd.extent = {ext.width/2, ext.height/2, 1};
        bd.debugName = "BlurBufferA"; m_blurBufferA = m_device->CreateTexture(bd);
        bd.debugName = "BlurBufferB"; m_blurBufferB = m_device->CreateTexture(bd);
    }

    // ========================================================================
    //  Cleanup
    // ========================================================================

    void Cleanup() {
        m_device->WaitIdle();
        CleanupImGui();
        glfwDestroyWindow(m_window);
        glfwTerminate();
    }
};

// ============================================================================
// Entry point
// ============================================================================

int main() {
    try {
        AdvancedLightingDemo app;
        app.Run();
    } catch (const std::exception& e) {
        std::cerr << "Fatal error: " << e.what() << "\n";
        return 1;
    }
    return 0;
}
