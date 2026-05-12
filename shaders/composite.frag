#version 450

layout(location = 0) in vec2 fragTexCoord;
layout(location = 0) out vec4 outColor;

layout(set = 0, binding = 0) uniform sampler2D sceneTexture;
layout(set = 0, binding = 1) uniform sampler2D bloomTexture;

layout(push_constant) uniform PushConstants {
    float bloomIntensity;
    float exposure;
    float gamma;
    float pad;
} pc;

// ACES tone mapping
vec3 ACESFilm(vec3 x) {
    float a = 2.51;
    float b = 0.03;
    float c = 2.43;
    float d = 0.59;
    float e = 0.14;
    return clamp((x * (a * x + b)) / (x * (c * x + d) + e), 0.0, 1.0);
}

void main() {
    vec3 sceneColor = texture(sceneTexture, fragTexCoord).rgb;
    vec3 bloomColor = texture(bloomTexture, fragTexCoord).rgb;
    
    // Add bloom
    vec3 result = sceneColor + bloomColor * pc.bloomIntensity;
    
    // Exposure tone mapping
    result = vec3(1.0) - exp(-result * pc.exposure);
    
    // Alternative: ACES tone mapping
    // result = ACESFilm(result * pc.exposure);
    
    // Gamma correction
    result = pow(result, vec3(1.0 / pc.gamma));
    
    outColor = vec4(result, 1.0);
}
