#version 450

layout(location = 0) in vec3 fragColor;

// The lighting render pass uses two color attachments:
//   0 = HDR scene color
//   1 = bright/bloom buffer (grid lines don't bloom)
layout(location = 0) out vec4 outColor;
layout(location = 1) out vec4 outBright;

void main() {
    outColor  = vec4(fragColor, 1.0);
    outBright = vec4(0.0, 0.0, 0.0, 1.0);
}
