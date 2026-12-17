#version 450

layout(location = 0) in vec3 inWorldPos;
layout(location = 1) in vec3 inWorldNormal;
layout(location = 2) in vec3 inLocalPos;
layout(location = 3) in vec4 inColor;

layout(location = 0) out vec4 outFragColor;

layout(set = 3, binding = 0) uniform SceneFragmentUBO {
    vec4 lightPosIntensity;     // xyz = camera-relative star pos, w = intensity
    vec4 lightColorTime;        // rgb = star color, w = scene time
    vec4 ambientColorIntensity; // rgb = ambient color, w = ambient intensity
    vec4 cameraPosPad;          // xyz = camera pos (0,0,0 in camera-relative space)
} scene;

layout(set = 3, binding = 1) uniform MaterialFragmentUBO {
    vec4 baseColor;
    vec4 materialParams; // x = innerRatio, y = planetRadius, z = seedOffset, w = pad
} mat;

// Slot 2: Per-ring palette and camera-relative planet center for analytical shadow
layout(set = 3, binding = 2) uniform PlanetRingUBO {
    vec4 colorA;          // rgb = primary ring color, w = outerRadius
    vec4 colorB;          // rgb = secondary ring color, w = pad
    vec4 planetCenterRad; // xyz = camera-relative planet center, w = planetRadius
} ring;

float hash11(float p) {
    uint q = uint(int(floor(p))) * 1597334673u;
    q = (q ^ (q >> 15)) * 3812015801u;
    return float(q) * (1.0 / 4294967295.0);
}

float noise1D(float x) {
    float i = floor(x);
    float f = fract(x);
    float u = f * f * (3.0 - 2.0 * f);
    return mix(hash11(i), hash11(i + 1.0), u);
}

void main() {
    float r = length(inLocalPos.xz);
    float innerRatio = clamp(mat.materialParams.x, 0.25, 0.92);
    if (r < innerRatio || r > 1.0) {
        discard;
    }

    float pRad = ring.planetCenterRad.w;
    float fragDist = length(inWorldPos);
    vec3 rd = inWorldPos / max(fragDist, 1.0e-4);
    vec3 camToPlanet = ring.planetCenterRad.xyz;
    float tPlanetClosest = dot(camToPlanet, rd);
    if (tPlanetClosest > 0.0 && fragDist > tPlanetClosest) {
        float impactDist = length(camToPlanet - rd * tPlanetClosest);
        if (impactDist <= pRad * 1.002) {
            discard;
        }
    }

    float t = (r - innerRatio) / max(1.0 - innerRatio, 0.001);
    float seed = mat.materialParams.z;

    // 1. Concentric procedural density bands (multi-frequency 1D noise + ringlets)
    float nCoarse = noise1D(t * 14.0 + seed);
    float nMid    = noise1D(t * 42.0 + seed * 1.7);
    float nFine   = noise1D(t * 115.0 + seed * 2.9);
    float ringlets = 0.5 + 0.5 * sin(t * 95.0 + nCoarse * 5.0 + seed);

    float density = 0.42 * nCoarse + 0.34 * nMid + 0.14 * nFine + 0.10 * ringlets;
    density = smoothstep(0.16, 0.86, density);

    // 2. Cassini Division (~57..65%) & subtle Encke Gap (~84..86%)
    float cassiniCenter = 0.61 + (hash11(seed + 13.0) - 0.5) * 0.06;
    float cassiniDist = abs(t - cassiniCenter);
    float cassiniMask = smoothstep(0.022, 0.052, cassiniDist);

    float enckeDist = abs(t - 0.855);
    float enckeMask = smoothstep(0.006, 0.018, enckeDist);

    // Soft inner & outer edge feathering
    float edgeFade = smoothstep(0.0, 0.075, t) * smoothstep(1.0, 0.91, t);
    float alpha = clamp(density * cassiniMask * enckeMask * edgeFade * 0.86, 0.0, 0.90);
    if (alpha < 0.01) {
        discard;
    }

    // 3. Radial color banding between colorA and colorB
    float colorMix = clamp(0.55 * nMid + 0.45 * smoothstep(0.2, 0.8, nCoarse), 0.0, 1.0);
    vec3 albedo = mix(ring.colorB.rgb, ring.colorA.rgb, colorMix);

    // 4. Analytical planet shadow cast onto the ring plane
    vec3 toStar = scene.lightPosIntensity.xyz - inWorldPos;
    float starDist = length(toStar);
    vec3 L = toStar / max(starDist, 0.001);

    float shadow = 1.0;
    vec3 toPlanet = ring.planetCenterRad.xyz - inWorldPos;
    float tProj = dot(toPlanet, L);
    if (tProj > 0.0 && tProj < starDist) {
        float perpDist = length(toPlanet - L * tProj);
        float pRad = ring.planetCenterRad.w;
        // Soft penumbra edge across planet silhouette
        shadow = smoothstep(pRad * 0.94, pRad * 1.06, perpDist);
    }

    // Forward + diffuse scattering on ice/dust ring particles
    vec3 V = normalize(-inWorldPos);
    float forwardScatter = pow(max(dot(-V, L), 0.0), 4.0) * 0.28;
    vec3 lightCol = scene.lightColorTime.rgb * scene.lightPosIntensity.w;
    vec3 ambient = scene.ambientColorIntensity.rgb * scene.ambientColorIntensity.w * 1.35;

    vec3 lit = albedo * (ambient + lightCol * (0.85 + forwardScatter) * shadow);
    outFragColor = vec4(lit, alpha);
}
