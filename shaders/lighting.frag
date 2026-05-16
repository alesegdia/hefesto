#version 450

layout(location = 0) in vec3 fragWorldPos;
layout(location = 1) in vec3 fragNormal;
layout(location = 2) in vec2 fragTexCoord;
layout(location = 3) in vec4 fragPosLightSpace;

layout(location = 0) out vec4 outColor;
layout(location = 1) out vec4 outBrightColor; // For bloom

layout(set = 0, binding = 0) uniform sampler2D shadowMap;

// Scene uniforms (viewPos + ambient; objectColor.w = bloomThreshold)
layout(set = 0, binding = 1) uniform SceneUBO {
    vec4 viewPos;       // xyz = position, w = time
    vec4 ambientColor;  // xyz = color, w = shadowBias
    vec4 objectColor;   // .w = bloomThreshold; .rgb unused (overridden by push constant)
} scene;

// Per-object colour comes from the push constant block (same layout as vertex shader)
layout(push_constant) uniform PushConstants {
    mat4 model;
    mat4 viewProj;
    mat4 lightSpaceMatrix;
    vec4 objectColor;   // rgb = material base colour
} pc;

// Light data - up to 4 dynamic lights
struct Light {
    vec4 position;  // w = 0 for directional, 1 for point
    vec4 color;     // w = intensity
    vec4 params;    // x = radius/range, y = unused, z = unused, w = unused
};

layout(set = 0, binding = 2) uniform LightUBO {
    Light lights[4];
    int numLights;
    int pad1, pad2, pad3;
} lighting;

float calculateShadow(vec4 fragPosLightSpace, vec3 normal, vec3 lightDir) {
    // Perspective divide
    vec3 projCoords = fragPosLightSpace.xyz / fragPosLightSpace.w;
    
    // Transform to [0,1] range
    projCoords.xy = projCoords.xy * 0.5 + 0.5;
    
    // Check if outside shadow map
    if (projCoords.x < 0.0 || projCoords.x > 1.0 ||
        projCoords.y < 0.0 || projCoords.y > 1.0 ||
        projCoords.z > 1.0) {
        return 0.0;
    }
    
    // Get closest depth from shadow map
    float closestDepth = texture(shadowMap, projCoords.xy).r;
    float currentDepth = projCoords.z;
    
    // Bias based on angle
    float bias = max(0.005 * (1.0 - dot(normal, lightDir)), scene.ambientColor.w);
    
    // PCF (Percentage Closer Filtering) for soft shadows
    float shadow = 0.0;
    vec2 texelSize = 1.0 / textureSize(shadowMap, 0);
    for (int x = -1; x <= 1; ++x) {
        for (int y = -1; y <= 1; ++y) {
            float pcfDepth = texture(shadowMap, projCoords.xy + vec2(x, y) * texelSize).r;
            shadow += currentDepth - bias > pcfDepth ? 1.0 : 0.0;
        }
    }
    shadow /= 9.0;
    
    return shadow;
}

vec3 calculateLight(Light light, vec3 normal, vec3 fragPos, vec3 viewDir) {
    vec3 lightDir;
    float attenuation = 1.0;
    
    if (light.position.w == 0.0) {
        // Directional light
        lightDir = normalize(-light.position.xyz);
    } else {
        // Point light
        lightDir = normalize(light.position.xyz - fragPos);
        float distance = length(light.position.xyz - fragPos);
        float range = light.params.x;
        attenuation = clamp(1.0 - (distance / range), 0.0, 1.0);
        attenuation *= attenuation;
    }
    
    // Diffuse
    float diff = max(dot(normal, lightDir), 0.0);
    
    // Specular (Blinn-Phong)
    vec3 halfwayDir = normalize(lightDir + viewDir);
    float spec = pow(max(dot(normal, halfwayDir), 0.0), 32.0);
    
    vec3 diffuse = diff * light.color.rgb * light.color.w;
    vec3 specular = spec * light.color.rgb * light.color.w * 0.5;
    
    return (diffuse + specular) * attenuation;
}

void main() {
    vec3 normal = normalize(fragNormal);
    vec3 viewDir = normalize(scene.viewPos.xyz - fragWorldPos);
    
    // Ambient  (use per-object colour from push constant)
    vec3 ambient = scene.ambientColor.xyz * pc.objectColor.rgb;
    
    // Calculate all lights
    vec3 lighting_result = vec3(0.0);
    
    // First light (index 0) casts shadows
    if (lighting.numLights > 0) {
        vec3 lightDir = lighting.lights[0].position.w == 0.0 
            ? normalize(-lighting.lights[0].position.xyz)
            : normalize(lighting.lights[0].position.xyz - fragWorldPos);
        
        float shadow = calculateShadow(fragPosLightSpace, normal, lightDir);
        vec3 lightContrib = calculateLight(lighting.lights[0], normal, fragWorldPos, viewDir);
        lighting_result += lightContrib * (1.0 - shadow);
    }
    
    // Additional lights (no shadows)
    for (int i = 1; i < lighting.numLights; ++i) {
        lighting_result += calculateLight(lighting.lights[i], normal, fragWorldPos, viewDir);
    }
    
    vec3 result = ambient + lighting_result * pc.objectColor.rgb;
    
    outColor = vec4(result, 1.0);
    
    // Bloom threshold stored in scene.objectColor.w (unchanged)
    float bloomThreshold = scene.objectColor.w;
    float brightness = dot(result, vec3(0.2126, 0.7152, 0.0722));
    float knee = bloomThreshold * 0.1;
    float rq = clamp(brightness - bloomThreshold + knee, 0.0, 2.0 * knee);
    rq = (rq * rq) / (4.0 * knee + 0.00001);
    float weight = max(rq, brightness - bloomThreshold) / max(brightness, 0.00001);
    outBrightColor = vec4(result * weight, 1.0);
}
