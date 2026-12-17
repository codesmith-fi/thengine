#version 450

// Procedural stellar corona for the bloom bright buffer (SDL3 GPU / GLSL 450).
// Injected after bright-pass extract (see bloom_bright.frag) so soft plasma
// bypasses the luminance threshold and blurs into a tight orange/gold aura.
// Standalone reference; bloom_bright.frag embeds the same corona math.

layout(location = 0) in vec2 inUV;
layout(location = 0) out vec4 outFragColor;

layout(set = 3, binding = 0) uniform StellarGlowParams {
    vec2 resolution;
    float time;
    float starCount;
    // xy = screen UV, z = unused (mass gate on CPU), w = coreRadius (UV)
    vec4 stars[8];
} params;

void main() {
    float aspect = params.resolution.x / max(params.resolution.y, 1.0e-5);
    int count = int(params.starCount + 0.5);
    vec3 coronaAccum = vec3(0.0);

    for (int i = 0; i < 8; ++i) {
        if (i >= count) {
            break;
        }
        vec2 screenPos = params.stars[i].xy;
        float coreRadius = max(params.stars[i].w, 1.0e-4);
        vec2 delta = inUV - screenPos;
        vec2 aspectDelta = vec2(delta.x * aspect, delta.y);
        float angle = atan(aspectDelta.y, aspectDelta.x);
        float dist = length(aspectDelta);

        float t = params.time;
        float breathe = 0.93 + 0.07 * sin(t * 0.31);
        float flareA = sin(angle * 6.0 + t * 0.52);
        float flareB = cos(angle * 13.0 - t * 0.67);
        float flareC = sin(angle * 22.0 + t * 0.28);
        float protuberance =
            flareA * 0.40 + flareB * 0.35 + flareC * 0.25;
        float radiusMod = 0.92 + 0.16 * (0.5 + 0.5 * protuberance);
        float spanWobble = 1.0 + 0.11 * flareB;
        float dynamicRadius = coreRadius * breathe * radiusMod;
        float innerEdge =
            coreRadius * (0.978 + 0.022 * sin(t * 0.18 + angle * 1.7));
        float outerEdge =
            innerEdge + max(dynamicRadius * 2.28 * spanWobble, 1.0e-4);

        float shimmerSlow = 0.90 + 0.10 * sin(t * 0.48);
        float shimmerMid = 0.96 + 0.04 * sin(t * 1.12 + 1.7);
        vec2 ncoord =
            aspectDelta * 8.5 + vec2(sin(t * 0.11), cos(t * 0.095)) * 0.32;
        float n1 = sin(ncoord.x + sin(ncoord.y * 1.65 + t * 0.21));
        float n2 = cos(ncoord.y * 1.25 - sin(ncoord.x * 0.85 + t * 0.33));
        float grain = n1 * 0.52 + n2 * 0.48;
        float coronaShimmer = shimmerSlow * shimmerMid * (0.88 + 0.12 * grain);

        float shell01 =
            clamp((dist - innerEdge) / max(outerEdge - innerEdge, 1.0e-4), 0.0, 1.0);
        float bandEdge = smoothstep(0.0, 0.08, 1.0 - shell01);
        float band = pow(bandEdge, 2.45);
        float annular = shell01;
        float rimPulse = 0.84 + 0.16 * sin(angle * 5.0 + t * 0.58);
        float rimBoost = 1.0 + 0.20 * (annular * annular) * rimPulse;

        float glow = pow(band, 1.15) * coronaShimmer * rimBoost;
        vec3 colNear = vec3(1.0, 0.95, 0.72);
        vec3 colMid = vec3(1.0, 0.74, 0.22);
        vec3 colFar = vec3(0.90, 0.20, 0.06);
        float chroma = shell01;
        vec3 coronaTint = mix(colNear, colMid, smoothstep(0.0, 0.5, chroma));
        coronaTint = mix(coronaTint, colFar, smoothstep(0.35, 1.0, chroma));
        vec3 corona = coronaTint * glow * 0.72;

        float core = pow(max(0.0, 1.0 - dist / coreRadius), 2.2);
        float coreShimmer = 0.972 + 0.028 * sin(t * 0.62 + grain * 1.3);
        vec3 coreHot = vec3(1.0, 0.99, 0.90);
        vec3 coreWarm = vec3(1.0, 0.93, 0.62);
        float coreMix = clamp(dist / max(coreRadius, 1.0e-4), 0.0, 1.0);
        vec3 coreColor = mix(coreHot, coreWarm, coreMix * coreMix);
        coronaAccum += coreColor * core * 0.96 * coreShimmer + corona;
    }

    outFragColor = vec4(coronaAccum, 1.0);
}
