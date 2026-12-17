#version 450

// Post-process gravitational lensing (SDL3 GPU / Vulkan GLSL).
// Multi-body wells + spectral split + optional shockwave rings.

layout(location = 0) in vec2 inUV;
layout(location = 0) out vec4 outFragColor;

layout(set = 2, binding = 0) uniform sampler2D sceneTex;

// std140: matches engine LensUniforms / PostProcessBloom.cpp
layout(set = 3, binding = 0) uniform LensParams {
    vec4 hdr0; // resolution.xy, time, gravitySourceCount
    vec4 hdr1; // shockwaveCount
    vec4 gravitySources[8];
    vec4 shockA[8]; // xy screen UV, radius, intensity
    vec4 shockB[8]; // maxRadius, speed (UV/s), pad
} params;

void main() {
    vec2 uv = inUV;
    float aspect = params.hdr0.x / max(params.hdr0.y, 1.0e-5);
    int srcCount = int(params.hdr0.w + 0.5);
    int shockCount = int(params.hdr1.x + 0.5);

    vec2 totalDisplacement = vec2(0.0);
    vec2 chromaAxis = vec2(0.0);

    for (int i = 0; i < 8; ++i) {
        if (i >= srcCount) {
            break;
        }
        vec2 screenPos = params.gravitySources[i].xy;
        // Negative mass = BlackHole sentinel: keep |mass| for lens pull, but
        // skip star heat ripple / bloom_bright stellar corona (mass > 0.5).
        float massSigned = params.gravitySources[i].z;
        float mass = abs(massSigned);
        float radius = params.gravitySources[i].w;
        vec2 delta = screenPos - uv;
        vec2 aspectDelta = vec2(delta.x * aspect, delta.y);
        float dist = length(aspectDelta);

        if (dist > 0.001) {
            vec2 radial = normalize(delta);
            // Soft inverse-square lens with Plummer-style softening in `radius`.
            float force = mass / (dist * dist + radius);
            vec2 dWell = radial * force * 0.003;
            totalDisplacement += dWell;

            // Weight chroma blend by how strong this well's bending is here.
            chromaAxis += dWell * (mass / (0.35 + mass));

            // Star heat ripple on the corona (positive mass > 0.5 only).
            if (dist < 0.25 && massSigned > 0.5) {
                float heat = sin(dist * 80.0 - params.hdr0.z * 6.0) * 0.0015 *
                             (1.0 - dist / 0.25);
                totalDisplacement += radial * heat;
            }
        }
    }

    // Shockwave rings: thin lens kick at the expanding front.
    for (int s = 0; s < 8; ++s) {
        if (s >= shockCount) {
            break;
        }
        vec2 c = params.shockA[s].xy;
        float r = max(params.shockA[s].z, 1.0e-5);
        float intens = params.shockA[s].w;
        float rMax = max(params.shockB[s].x, r);
        vec2 d = uv - c;
        float dist = length(d);
        float ring = abs(dist - r);
        float thick = 0.012 * (0.35 + intens);
        float mask =
            smoothstep(thick, 0.0, ring) * intens * (1.0 - smoothstep(rMax * 0.85, rMax, r));
        if (mask > 1.0e-4 && dist > 0.001) {
            vec2 radial = normalize(d);
            float kick = mask * 0.014;
            totalDisplacement += radial * kick;
            chromaAxis += radial * kick * 2.5;
        }
    }

    // Chromatic aberration ("spectral split"): small RGB offsets *along* local bend,
    // strongest near massive wells (chromaAxis), fades when displacement is weak.
    vec2 aspectDisp = vec2(totalDisplacement.x / aspect, totalDisplacement.y);
    float bendStrength = length(aspectDisp);
    vec2 caDir =
        length(chromaAxis) > 1.0e-5 ? normalize(chromaAxis) : normalize(totalDisplacement + vec2(1.0e-4));

    float nearStar = 0.0;
    for (int j = 0; j < 8; ++j) {
        if (j >= srcCount) {
            break;
        }
        float m = params.gravitySources[j].z;
        float rad = max(params.gravitySources[j].w, 1.0e-4);
        vec2 pd = params.gravitySources[j].xy - uv;
        vec2 apPd = vec2(pd.x * aspect, pd.y);
        float pdist = length(apPd);
        float edge = smoothstep(rad * 0.25, rad * 2.8, pdist);
        nearStar += (1.0 - edge) * clamp(m, 0.0, 2.0);
    }
    nearStar = clamp(nearStar, 0.0, 2.5);
    float split = 0.055 * bendStrength * (0.35 + nearStar * 0.85);
    vec2 shift = caDir * split;

    vec2 uvR = uv - totalDisplacement - shift * 1.0;
    vec2 uvG = uv - totalDisplacement;
    vec2 uvB = uv - totalDisplacement + shift * 0.92;

    float r = texture(sceneTex, uvR).r;
    float g = texture(sceneTex, uvG).g;
    float b = texture(sceneTex, uvB).b;
    float a = texture(sceneTex, uv - totalDisplacement).a;

    outFragColor = vec4(r, g, b, a);
}
