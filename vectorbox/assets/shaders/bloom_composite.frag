#version 450

layout(location = 0) in vec2 inUV;
layout(location = 0) out vec4 outFragColor;

layout(set = 2, binding = 0) uniform sampler2D sceneTex;
layout(set = 2, binding = 1) uniform sampler2D bloomTex;

layout(set = 3, binding = 0) uniform CompositeParams {
    float intensity;
    float glitchIntensity; // 0 = off (aquarium / dreamblast)
    float glitchTime;
    float glitchSeed;
} params;

float hash21(vec2 p) {
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

void main() {
    vec2 uv = inUV;
    float g = clamp(params.glitchIntensity, 0.0, 1.0);

    if (g > 0.001) {
        float t = params.glitchTime;
        float seed = params.glitchSeed;

        // Horizontal scanline tear bands.
        float band = floor(uv.y * (18.0 + 40.0 * g));
        float tear = hash21(vec2(band, floor(t * 12.0) + seed));
        float tearOn = step(1.0 - (0.08 + 0.55 * g), tear);
        float shift = (hash21(vec2(band * 3.1, seed + floor(t * 7.0))) - 0.5)
                      * (0.012 + 0.055 * g) * tearOn;
        uv.x = fract(uv.x + shift);

        // Sparse matrix block warps (helmet projection spikes).
        float blockY = floor(uv.y * (6.0 + 10.0 * g));
        float blockX = floor(uv.x * (8.0 + 12.0 * g));
        float spike = hash21(vec2(blockX, blockY) + seed * 0.01 + floor(t * 5.0));
        if (spike > 1.0 - (0.04 + 0.22 * g)) {
            uv.y = fract(uv.y + (spike - 0.5) * 0.04 * g);
            uv.x = fract(uv.x + (hash21(vec2(spike, t)) - 0.5) * 0.03 * g);
        }

        // Fine scanline shimmer.
        uv.x += sin(uv.y * 900.0 + t * 40.0) * 0.0015 * g;
    }

    vec3 scene = texture(sceneTex, uv).rgb;
    vec3 bloom = texture(bloomTex, uv).rgb;

    if (g > 0.001) {
        // Chromatic micro-aberration on tears.
        float aberr = 0.0025 * g;
        float r = texture(sceneTex, uv + vec2(aberr, 0.0)).r;
        float b = texture(sceneTex, uv - vec2(aberr, 0.0)).b;
        scene = vec3(r, scene.g, b);

        float scan = 0.92 + 0.08 * sin(uv.y * 1400.0 + params.glitchTime * 25.0);
        scene *= mix(1.0, scan, g * 0.65);
    }

    outFragColor = vec4(scene + bloom * params.intensity, 1.0);
}
