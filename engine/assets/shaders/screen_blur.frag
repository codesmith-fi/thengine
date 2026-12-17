#version 450

layout(location = 0) in vec2 inUV;
layout(location = 0) out vec4 outFragColor;

layout(set = 2, binding = 0) uniform sampler2D u_texture;

layout(set = 3, binding = 0) uniform ScreenBlurParams {
    float texelSizeX;   // 1.0 / width
    float texelSizeY;   // 1.0 / height
    float blurAmount;   // 0.0 = off, 1.0 = max blur
    float fadeAlpha;    // vignette / darken toward Game Over (0..0.65+)
} params;

void main() {
    vec2 uv = inUV;
    vec2 texelSize = vec2(params.texelSizeX, params.texelSizeY);
    float blurAmount = params.blurAmount;

    vec3 sum;
    if (blurAmount <= 0.001) {
        sum = texture(u_texture, uv).rgb;
    } else {
        float radius = blurAmount * 14.0;
        sum = texture(u_texture, uv).rgb * 0.20;

        const float GOLDEN_ANGLE = 2.39996323;
        const int SAMPLES = 12;

        for (int i = 0; i < SAMPLES; ++i) {
            float t = (float(i) + 0.5) / float(SAMPLES);
            float r = sqrt(t) * radius;
            float theta = float(i) * GOLDEN_ANGLE;

            vec2 offset = vec2(cos(theta), sin(theta)) * r * texelSize;
            vec2 sampleUv = clamp(uv + offset, vec2(0.001), vec2(0.999));

            sum += texture(u_texture, sampleUv).rgb * (0.80 / float(SAMPLES));
        }
    }

    // Soft vignette darken — leaves blurred battlefield readable under GO UI.
    float fade = clamp(params.fadeAlpha, 0.0, 1.0);
    if (fade > 0.001) {
        vec2 d = uv - vec2(0.5);
        float vignette = smoothstep(0.15, 0.95, dot(d, d) * 2.8);
        float darken = fade * (0.55 + 0.45 * vignette);
        sum *= (1.0 - darken);
    }

    outFragColor = vec4(sum, 1.0);
}
