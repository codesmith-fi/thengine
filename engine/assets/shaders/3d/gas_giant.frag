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
    vec4 materialParams;
} mat;

// Slot 2: Per-gas-giant procedural palette & turbulence parameters
layout(set = 3, binding = 2) uniform GasGiantUBO {
    vec4 colorPrimarySeed;     // rgb = colorPrimary,   w = seedOffset
    vec4 colorSecondaryBand;   // rgb = colorSecondary, w = bandFrequency
    vec4 colorStormTurb;       // rgb = colorStorm,     w = turbulence
    vec4 stormParams;          // x = stormIntensity,   y/z/w = pad
} giant;

// Reliable integer-hashed 3D unit gradient (zero sin() precision artifacts)
vec3 hash33grad(vec3 p) {
    uvec3 q = uvec3(ivec3(floor(p))) * uvec3(1597334673u, 3812015801u, 2798796415u);
    q = (q.x ^ q.y ^ q.z) * uvec3(1597334673u, 3812015801u, 2798796415u);
    vec3 v = vec3(q) * (1.0 / 4294967295.0) * 2.0 - 1.0;
    return normalize(v + vec3(1.0e-5));
}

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
        p = p * 2.06 + vec3(9.3, -6.1, 4.7);
        a *= 0.5;
    }
    return v;
}

vec3 rotateY(vec3 v, float a) {
    float c = cos(a);
    float s = sin(a);
    return vec3(c * v.x + s * v.z, v.y, -s * v.x + c * v.z);
}

void main() {
    vec3 u = normalize(inLocalPos);
    float t = scene.lightColorTime.w;
    float seed = giant.colorPrimarySeed.w;
    float bandFreq = max(giant.colorSecondaryBand.w, 1.0);
    float turb = giant.colorStormTurb.w;
    float stormInt = giant.stormParams.x;

    // Differential zonal wind flow: alternating latitude jet streams drift at different speeds
    float jetWind = sin(u.y * bandFreq * 1.45) * 0.032 * t;
    vec3 uFlow = rotateY(u, jetWind);

    // 3D FBM domain-warp creating swirling eddies & Kelvin-Helmholtz waves along band edges
    vec3 seedVec = vec3(seed, -seed * 0.7, seed * 1.3);
    vec3 q = vec3(
        fbm4(uFlow * vec3(2.8, 5.2, 2.8) + seedVec),
        fbm4(uFlow * vec3(3.4, 6.0, 3.4) + seedVec + vec3(5.2, -3.1, 8.4)),
        fbm4(uFlow * vec3(2.8, 5.2, 2.8) + seedVec + vec3(-4.7, 6.9, -2.2))
    ) - 0.5;

    float fineSwirl = fbm4(uFlow * vec3(6.5, 11.0, 6.5) + q * (2.6 * turb) + seedVec) - 0.5;

    // Warped latitude coordinate for zonal atmospheric bands
    float yWarped = u.y + q.y * (0.20 * turb) + fineSwirl * (0.075 * turb);
    float bandWave1 = 0.5 + 0.5 * sin(yWarped * bandFreq * 3.14159265 + q.x * 2.4 * turb);
    float bandWave2 = 0.5 + 0.5 * cos(yWarped * bandFreq * 6.2831853 + fineSwirl * 3.8 * turb);
    float bandMix = clamp(bandWave1 * 0.68 + bandWave2 * 0.32, 0.0, 1.0);

    vec3 colPrimary = giant.colorPrimarySeed.rgb;
    vec3 colSecondary = giant.colorSecondaryBand.rgb;
    vec3 colStorm = giant.colorStormTurb.rgb;
    vec3 colHighlight = mix(colPrimary, vec3(0.98, 0.96, 0.92), 0.42);

    vec3 surf = mix(colSecondary, colPrimary, smoothstep(0.18, 0.82, bandMix));
    surf = mix(surf, colHighlight, smoothstep(0.74, 0.96, bandMix) * 0.55);

    // Darker polar haze bands near +-Y poles
    float polarMask = smoothstep(0.70, 0.96, abs(u.y));
    surf = mix(surf, colSecondary * 0.72, polarMask * 0.65);

    // Procedural oval Great Storm vortex (positioned in southern mid-latitude band)
    if (stormInt > 0.01) {
        vec3 stormCenter = normalize(vec3(0.45, -0.34, 0.82));
        vec3 refUp = vec3(0.0, 1.0, 0.0);
        vec3 sTan = normalize(cross(refUp, stormCenter));
        vec3 sBit = cross(stormCenter, sTan);

        vec3 dSpot = u - stormCenter;
        float sx = dot(dSpot, sTan) / 0.24; // elongated east-west oval
        float sy = dot(dSpot, sBit) / 0.13;
        float spotR = sqrt(sx * sx + sy * sy);

        if (spotR < 1.25) {
            float spotAngle = atan(sy, sx) + (1.25 - spotR) * 4.5 + t * 0.15;
            float spiral = 0.5 + 0.5 * sin(spotAngle * 3.0 + spotR * 9.0 + fineSwirl * 4.0);
            float spotMask = smoothstep(1.12, 0.18, spotR) * stormInt;
            vec3 vortexCol = mix(colStorm * 0.75, colStorm * 1.25, spiral);
            surf = mix(surf, vortexCol, spotMask * 0.88);
        }

        // Secondary smaller turbulent storm eddies along belt boundaries
        float eddyNoise = fbm4(uFlow * 9.5 + q * 3.2 + seedVec);
        float eddyMask = smoothstep(0.68, 0.86, eddyNoise) * (1.0 - polarMask) * stormInt * 0.55;
        surf = mix(surf, colStorm, eddyMask);
    }

    // Star lighting + soft gas-giant terminator + atmospheric limb darkening
    vec3 N = normalize(inWorldNormal);
    vec3 L = normalize(scene.lightPosIntensity.xyz - inWorldPos);
    vec3 V = normalize(scene.cameraPosPad.xyz - inWorldPos);

    float ndotl = dot(N, L);
    float ndotv = max(dot(N, V), 0.0);
    float diffuse = smoothstep(-0.16, 0.28, ndotl) * (0.12 + 0.88 * max(ndotl, 0.0));
    float limbDarkening = mix(0.62, 1.0, pow(ndotv, 0.38));

    vec3 starLight = scene.lightColorTime.rgb * scene.lightPosIntensity.w;
    vec3 ambient = scene.ambientColorIntensity.rgb * scene.ambientColorIntensity.w * 0.22;

    vec3 finalCol = surf * mat.baseColor.rgb * (ambient + starLight * diffuse) * limbDarkening;
    outFragColor = vec4(finalCol, 1.0);
}
