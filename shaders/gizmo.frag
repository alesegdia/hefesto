#version 450

// ---------------------------------------------------------------------------
// gizmo.frag
//
// Outputs the interpolated vertex color to the HDR lighting attachment.
// The bright/bloom output is always zero – gizmo lines must not bloom.
// Alpha blending is controlled by the pipeline's ColorBlendAttachment state.
// ---------------------------------------------------------------------------

layout(location = 0) in vec4 fragColor;

// The lighting render pass uses two color attachments:
//   0 = HDR scene color
//   1 = bright/bloom buffer (gizmos never contribute to bloom)
layout(location = 0) out vec4 outColor;
layout(location = 1) out vec4 outBright;

void main() {
    outColor  = fragColor;
    outBright = vec4(0.0, 0.0, 0.0, 0.0);
}
