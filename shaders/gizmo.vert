#version 450

// ---------------------------------------------------------------------------
// gizmo.vert
//
// Simple passthrough shader for the 3D transform gizmo.
// Each vertex carries a pre-computed world-space position and RGBA color.
// The viewProj matrix is uploaded via push constants (same pattern as grid).
// ---------------------------------------------------------------------------

layout(location = 0) in vec3 inPosition;
layout(location = 1) in vec4 inColor;

layout(location = 0) out vec4 fragColor;

layout(push_constant) uniform PushConstants {
    mat4 viewProj;
} pc;

void main() {
    fragColor   = inColor;
    gl_Position = pc.viewProj * vec4(inPosition, 1.0);
}
