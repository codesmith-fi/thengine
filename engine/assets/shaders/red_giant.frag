#version 450

// Soft orange-red convection giant (SDL3 GPU / Vulkan GLSL).
// Port of the user OpenGL 330 design intent to the PostProcessBloom
// fullscreen mid-pass: screen UV → body-local disk UV (world-space quad
// equivalent). Transparent outside r > 1. No background sampler.

layout(location = 0) in vec2 inUV;
layout(location = 0) out vec4 outFragColor;

// std140: matches PostProcessBloom BinaryCelestialUniforms
layout(set = 3, binding = 0) uniform RedGiantParams {
    vec4 hdr0;  // resolution.xy, time, pad
    vec4 body0; // screenPos.xy (pixels), radiusPixels, pad
} params;

float hash(vec2 p) {
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

float noise(vec2 p) {
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    float a = hash(i);
    float b = hash(i + vec2(1.0, 0.0));
    float c = hash(i + vec2(0.0, 1.0));
    float d = hash(i + vec2(1.0, 1.0));
    return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}

float fbm(vec2 p) {
    float v = 0.0;
    float a = 0.5;
    mat2 rot = mat2(0.8, 0.6, -0.6, 0.8);
    for (int i = 0; i < 4; ++i) {
        v += a * noise(p);
        p = rot * p * 2.05;
        a *= 0.48;
    }
    return v;
}

void main() {
    vec2 res = max(params.hdr0.xy, vec2(1.0));
    float u_time = params.hdr0.z;
    vec2 bodyScreen = params.body0.xy;
    float radiusPx = max(params.body0.z, 1.0);

    // Body-local UV in [-1, 1] across the visual disk (quad of size 2*radius).
    vec2 screen = inUV * res;
    vec2 uv = (screen - bodyScreen) / radiusPx;
    float r = length(uv);

    if (r > 1.0) {
        outFragColor = vec4(0.0);
        return;
    }

    float angle = atan(uv.y, uv.x);
    vec2 flowUv = vec2(angle * 1.5 + u_time * 0.04, r * 3.5 - u_time * 0.08);
    float n = fbm(flowUv);

    float core = smoothstep(1.0, 0.1, r);
    float limb = pow(max(1.0 - r, 0.0), 0.65);

    vec3 colDark = vec3(0.55, 0.06, 0.02);
    vec3 colMid = vec3(1.00, 0.35, 0.05);
    vec3 colHot = vec3(1.00, 0.78, 0.25);

    vec3 starColor = mix(colDark, colMid, limb + n * 0.35);
    starColor = mix(starColor, colHot, pow(core, 2.5) * (0.8 + n * 0.4));

    float alpha = smoothstep(1.0, 0.75, r) * 0.95;
    outFragColor = vec4(starColor, alpha);
}
