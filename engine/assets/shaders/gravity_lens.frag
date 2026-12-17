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
    float lensShade = 1.0;
    vec3 transitFlash = vec3(0.0);

    for (int i = 0; i < 8; ++i) {
        if (i >= srcCount) {
            break;
        }
        vec2 screenPos = params.gravitySources[i].xy;
        // Negative mass = BlackHole sentinel: keep |mass| for lens pull, but
        // skip star heat ripple / bloom_bright stellar corona (mass > 0.5).
        float massSigned = params.gravitySources[i].z;
        float mass = abs(massSigned);
        float radiusRaw = params.gravitySources[i].w;
        bool isConvexWormhole = (radiusRaw < 0.0);
        float radius = abs(radiusRaw);
        vec2 delta = screenPos - uv;
        vec2 aspectDelta = vec2(delta.x * aspect, delta.y);
        float dist = length(aspectDelta);

        if (dist > 0.001) {
            vec2 radial = normalize(delta);
            if (isConvexWormhole && massSigned <= -2.0) {
                // 3-phase Wormhole Transit Sequence tunnel distortion:
                // t in [0, 1] encodes transitProgress (peak at 1.55s / 2.8s ≈ 0.5536).
                float t = clamp(-massSigned - 2.0, 0.0, 1.0);
                float peak = 0.5536;
                float tunnelEnv = (t < peak)
                    ? pow(clamp(t / peak, 0.0, 1.0), 1.8)
                    : pow(clamp(1.0 - (t - peak) / (1.0 - peak), 0.0, 1.0), 1.6);
                float sphereR = max(radius, 0.012);
                float expandR = mix(sphereR, 1.45, tunnelEnv);
                float d = dist / expandR;
                if (d < 2.6) {
                    // Radial tunnel stretch + spiral vortex twist along tunnel walls
                    float twist = tunnelEnv * (3.6 / (0.28 + d)) * (t < peak ? 1.0 : -0.85);
                    float cs = cos(twist);
                    float sn = sin(twist);
                    vec2 twistedAspect = vec2(aspectDelta.x * cs - aspectDelta.y * sn,
                                              aspectDelta.x * sn + aspectDelta.y * cs);
                    vec2 twistDeltaUv = vec2(twistedAspect.x / aspect, twistedAspect.y) - delta;

                    vec2 dir = vec2(-aspectDelta.x / dist / aspect, -aspectDelta.y / dist);
                    float radialPull = expandR * (0.55 + 0.35 * tunnelEnv) *
                                       ((d < 1.0) ? d : (1.0 / (d * d)) * smoothstep(2.6, 1.0, d));
                    vec2 dWell = dir * radialPull + twistDeltaUv * (0.45 * tunnelEnv);
                    totalDisplacement += dWell;
                    chromaAxis += (dir * radialPull + twistDeltaUv * 0.5) * (1.0 + 2.8 * tunnelEnv);

                    // Brief bulk-space flash around sector swap (t ≈ 0.5536)
                    float swapFlash = smoothstep(0.42, peak, t) * (1.0 - smoothstep(peak, 0.72, t));
                    transitFlash += vec3(0.55, 0.82, 1.0) * swapFlash * 0.65;
                }
            } else if (isConvexWormhole) {
                // True 3D spherical gravitational lens (borderless Interstellar sphere):
                // - Outside (d >= 1.0): smooth radial deflection bends stars & grid around the sphere.
                // - Inside  (d <  1.0): 3D sphere depth z = sqrt(1 - d^2) wraps & compresses distant
                //   space across the sphere like meridians/parallels, with C0 continuity at d == 1.0.
                float sphereR = max(radius, 0.012);
                float d = dist / sphereR;
                if (d < 2.6) {
                    vec2 dir = vec2(-aspectDelta.x / dist / aspect, -aspectDelta.y / dist);
                    float strength = sphereR * 0.85 * clamp(mass, 0.0, 2.0);
                    float bend = 0.0;
                    float z = 0.0;

                    if (d >= 1.0) {
                        bend = (strength / (d * d)) * smoothstep(2.6, 1.0, d);
                    } else {
                        z = sqrt(max(0.0, 1.0 - d * d));
                        // Continuous at d == 1.0 (bend == strength); curves inward via z
                        // so grid lines wrap across the convex 3D sphere.
                        bend = strength * d * (1.0 + 1.45 * z);
                    }

                    vec2 dWell = dir * bend;
                    totalDisplacement += dWell;

                    // Soft chromatic dispersion near the curved outer rim (no hard line)
                    float rimChroma = (d < 1.0)
                        ? smoothstep(0.75, 1.0, d)
                        : smoothstep(1.85, 1.0, d);
                    chromaAxis += dir * bend * (0.45 + 1.45 * rimChroma);

                    // Purely transparent optical lens: no light-blue fill or rim glow;
                    // only a subtle 0.92 edge darkening as z -> 0 for 3D spherical depth.
                    if (d < 1.0) {
                        float wStrength = clamp(mass, 0.0, 1.0);
                        lensShade = min(lensShade, mix(1.0, mix(0.92, 1.0, z), wStrength));
                    }
                }
            } else {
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
        float rad = max(abs(params.gravitySources[j].w), 1.0e-4);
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

    outFragColor = vec4(vec3(r, g, b) * lensShade + transitFlash, a);
}
