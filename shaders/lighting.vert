#version 450

layout(location = 0) in vec3 inPosition;
layout(location = 1) in vec3 inNormal;
layout(location = 2) in vec2 inTexCoord;

layout(location = 0) out vec3 fragWorldPos;
layout(location = 1) out vec3 fragNormal;
layout(location = 2) out vec2 fragTexCoord;
layout(location = 3) out vec4 fragPosLightSpace;

// Push constants – combined view*proj saves 64 bytes, freeing space for objectColor
// Total layout: model(64) + viewProj(64) + lightSpaceMatrix(64) + objectColor(16) = 208 bytes
layout(push_constant) uniform PushConstants {
    mat4 model;
    mat4 viewProj;          // pre-multiplied projection * view
    mat4 lightSpaceMatrix;
    vec4 objectColor;       // rgb = base colour, a = unused
} pc;

void main() {
    vec4 worldPos = pc.model * vec4(inPosition, 1.0);
    fragWorldPos = worldPos.xyz;
    fragNormal = mat3(transpose(inverse(pc.model))) * inNormal;
    fragTexCoord = inTexCoord;
    fragPosLightSpace = pc.lightSpaceMatrix * worldPos;

    gl_Position = pc.viewProj * worldPos;
}
