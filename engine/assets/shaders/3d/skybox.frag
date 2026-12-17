#version 450

layout(location = 0) in vec3 inRayDir;
layout(location = 0) out vec4 outFragColor;

// Reliable integer-hashed 3D vector in [0, 1]^3 (zero sin() precision artifacts)
vec3 hash33u(vec3 p) {
    uvec3 q = uvec3(ivec3(floor(p))) * uvec3(1597334673u, 3812015801u, 2798796415u);
    q = (q.x ^ q.y ^ q.z) * uvec3(1597334673u, 3812015801u, 2798796415u);
    return vec3(q) * (1.0 / 4294967295.0);
}

vec3 hash33grad(vec3 p) {
    return normalize(hash33u(p) * 2.0 - 1.0 + vec3(1.0e-5));
}

// Seamless C2 3D Gradient Perlin noise (zero UV seams or polar pinching)
float perlin3D(vec3 p) {
    vec3 i = floor(p);
    vec3 f = fract(p);
    vec3 u = f * f * f * (f * (f * 6.0 - 15.0) + 10.0);

    float n000 = dot(hash33grad(i + vec3(0, 0, 0)), f - vec3(0, 0, 0));
    float n100 = dot(hash33grad(i + vec3(1, 0, 0)), f - vec3(1, 0, 0));
    float n010 = dot(hash33grad(i + vec3(0, 1, 0)), f - vec3(0, 1, 0));
    float n110 = dot(hash33grad(i + vec3(1, 1, 0)), f - vec3(1, 1, 0));
    float n001 = dot(hash33grad(i + vec3(0, 0, 1)), f - vec3(0, 0, 1));
    float n101 = dot(hash33grad(i + vec3(1, 0, 1)), f - vec3(1, 0, 1));
    float n011 = dot(hash33grad(i + vec3(0, 1, 1)), f - vec3(0, 1, 1));
    float n111 = dot(hash33grad(i + vec3(1, 1, 1)), f - vec3(1, 1, 1));

    float nx00 = mix(n000, n100, u.x);
    float nx10 = mix(n010, n110, u.x);
    float nx01 = mix(n001, n101, u.x);
    float nx11 = mix(n011, n111, u.x);
    float nxy0 = mix(nx00, nx10, u.y);
    float nxy1 = mix(nx01, nx11, u.y);
    return mix(nxy0, nxy1, u.z) * 0.5 + 0.5;
}

float fbm4(vec3 p) {
    float v = 0.0;
    float a = 0.5;
    for (int i = 0; i < 4; ++i) {
        v += a * perlin3D(p);
        p = p * 2.05 + vec3(11.3, -7.1, 5.9);
        a *= 0.5;
    }
    return v;
}

// Natural blackbody star tint from [0, 1] temperature roll
vec3 starColor(float temp) {
    vec3 blueWhite = vec3(0.68, 0.84, 1.00);
    vec3 pureWhite = vec3(0.96, 0.98, 1.00);
    vec3 paleGold  = vec3(1.00, 0.90, 0.70);
    vec3 warmAmber = vec3(1.00, 0.68, 0.42);

    if (temp < 0.35) return mix(blueWhite, pureWhite, temp / 0.35);
    if (temp < 0.72) return mix(pureWhite, paleGold, (temp - 0.35) / 0.37);
    return mix(paleGold, warmAmber, (temp - 0.72) / 0.28);
}

// Crisp 3D-grid deterministic star layer (zero stretching, zero cell-edge clipping)
vec3 sampleStarLayer(vec3 dir, float gridScale, float spawnThreshold,
                     float coreRadius, float haloStrength, float brightness) {
    vec3 p = dir * gridScale;
    vec3 cell = floor(p);
    vec3 local = fract(p);

    vec3 rnd = hash33u(cell);
    vec3 rnd2 = hash33u(cell + vec3(37.0, 91.0, 17.0));
    if (rnd2.x < spawnThreshold) {
        return vec3(0.0);
    }

    // Keep star center well inside [0.22, 0.78]^3 so its core/halo never clips cell edges
    vec3 starPos = vec3(0.22) + rnd * 0.56;
    float d = length(local - starPos);

    float core = smoothstep(coreRadius, coreRadius * 0.15, d);
    float halo = exp(-d * 18.0) * haloStrength;
    float mag = (0.35 + 0.65 * rnd2.y) * brightness;

    return starColor(rnd2.z) * (core + halo) * mag;
}

void main() {
    vec3 dir = normalize(inRayDir);

    // 1. Deep void base color (dark, rich astronomical contrast)
    vec3 col = vec3(0.004, 0.006, 0.013);

    // 2. Tilted Milky Way / Galactic Arc with dark dust absorption lanes
    vec3 galNormal = normalize(vec3(0.42, 0.78, -0.46));
    float galLat = abs(dot(dir, galNormal));
    float galBand = exp(-galLat * galLat * 20.0);
    float galCoreBand = exp(-galLat * galLat * 68.0);

    float galCloud = fbm4(dir * 3.4 + vec3(4.2, -2.1, 7.5));
    float dustRift = smoothstep(0.44, 0.72, fbm4(dir * 6.2 + vec3(-9.3, 5.4, 2.8)));
    float absorption = 1.0 - dustRift * galCoreBand * 0.78;

    vec3 mwOuter = vec3(0.045, 0.068, 0.120);
    vec3 mwCore  = vec3(0.145, 0.132, 0.155);
    vec3 mwCol = mix(mwOuter, mwCore, smoothstep(0.35, 0.78, galCloud) * galCoreBand);
    col += mwCol * galBand * (0.35 + 0.95 * galCloud) * absorption;

    // 3. Two distant, restrained deep-space nebulae
    // Nebula A: deep teal / indigo
    vec3 nebDirA = normalize(vec3(0.68, 0.18, -0.71));
    float maskA = smoothstep(0.35, 0.92, dot(dir, nebDirA));
    if (maskA > 0.001) {
        vec3 warpA = vec3(
            perlin3D(dir * 2.6 + vec3(1.2, 4.3, -2.1)),
            perlin3D(dir * 2.6 + vec3(-3.4, 1.7, 5.2)),
            perlin3D(dir * 2.6 + vec3(2.8, -5.1, 0.9))
        ) - 0.5;
        float nA = fbm4(dir * 3.2 + warpA * 0.95);
        vec3 tealCol = mix(vec3(0.015, 0.045, 0.085), vec3(0.035, 0.125, 0.145), smoothstep(0.40, 0.78, nA));
        col += tealCol * maskA * smoothstep(0.36, 0.80, nA) * 0.75;
    }

    // Nebula B: muted indigo-violet / warm amber hint
    vec3 nebDirB = normalize(vec3(-0.62, -0.26, 0.74));
    float maskB = smoothstep(0.38, 0.93, dot(dir, nebDirB));
    if (maskB > 0.001) {
        vec3 warpB = vec3(
            perlin3D(dir * 2.4 + vec3(-5.1, 2.2, 3.7)),
            perlin3D(dir * 2.4 + vec3(4.3, -1.9, -4.6)),
            perlin3D(dir * 2.4 + vec3(-1.8, 6.4, 2.1))
        ) - 0.5;
        float nB = fbm4(dir * 3.0 + warpB * 0.90);
        vec3 vioCol = mix(vec3(0.055, 0.025, 0.085), vec3(0.135, 0.072, 0.048), smoothstep(0.55, 0.85, nB));
        col += vioCol * maskB * smoothstep(0.38, 0.82, nB) * 0.65;
    }

    // 4. Three crisp 3D-grid fixed star layers
    // Layer 1: dense faint background star dust (extra dense inside galactic band)
    float dustThresh = mix(0.62, 0.34, galBand * absorption);
    col += sampleStarLayer(dir, 230.0, dustThresh, 0.085, 0.0, 0.42);

    // Layer 2: medium field stars
    col += sampleStarLayer(dir, 118.0, 0.74, 0.072, 0.14, 0.78);

    // Layer 3: rare bright beacon stars with subtle micro-halo
    col += sampleStarLayer(dir, 54.0, 0.88, 0.058, 0.42, 1.25);

    outFragColor = vec4(col, 1.0);
}
