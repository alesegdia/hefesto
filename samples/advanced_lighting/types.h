#pragma once
// ===========================================================================
// types.h  –  GPU-facing types, UBOs, and runtime settings for this sample
// ===========================================================================
#include "math_utils.h"
#include <string>
#include <cstdint>

// ============================================================================
// Constants
// ============================================================================

constexpr uint32_t WIDTH           = 1280;
constexpr uint32_t HEIGHT          = 720;
constexpr uint32_t SHADOW_MAP_SIZE = 2048;
constexpr uint32_t MAX_FRAMES      = 2;

// ============================================================================
// Vertex layouts
// ============================================================================

struct Vertex {
    Vec3 position;
    Vec3 normal;
    Vec2 texCoord;
};

struct GridVertex {
    Vec3 position;
    Vec3 color;
};

// Gizmo vertices carry an RGBA color so plane handles can be semi-transparent.
struct GizmoVertex {
    Vec3 position;
    Vec4 color;
};

// ============================================================================
// Push constants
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

// Gizmo push constants (same layout as GridPushConstants – kept separate for clarity)
struct GizmoPushConstants {
    Mat4 viewProj;
};

// ============================================================================
// Uniform buffer objects
// ============================================================================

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
// Runtime types
// ============================================================================

// Light scene object – wraps a moveable point light for gizmo / billboard use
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
