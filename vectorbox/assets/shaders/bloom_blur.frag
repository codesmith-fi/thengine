#version 450

layout(location = 0) in vec2 inUV;
layout(location = 0) out vec4 outFragColor;

layout(set = 2, binding = 0) uniform sampler2D srcTex;

layout(set = 3, binding = 0) uniform BlurParams {
    vec2 texelSize;
    vec2 direction;
    float spread;
    float _pad0;
    float _pad1;
    float _pad2;
} params;

void main() {
    // Separable 9-tap Gaussian (sigma ~ 2)
    const float weights[5] = float[](0.227027, 0.1945946, 0.1216216, 0.054054, 0.016216);
    vec2 step = params.texelSize * params.direction * params.spread;
    vec3 color = texture(srcTex, inUV).rgb * weights[0];
    for (int i = 1; i < 5; ++i) {
        vec2 offset = step * float(i);
        color += texture(srcTex, inUV + offset).rgb * weights[i];
        color += texture(srcTex, inUV - offset).rgb * weights[i];
    }
    outFragColor = vec4(color, 1.0);
}
