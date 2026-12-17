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
    vec4 materialParams;        // x = seedOffset, y = specular, z = shininess, w = cloudRelSpin
} mat;

layout(set = 3, binding = 2) uniform SurfaceQualityUBO {
    vec4 params;                // x = octaves [3..5], y = enableNormalBump (0/1), z = enableCloudShadow (0/1), w = pad
} quality;

// Reliable integer-hashed 3D unit gradient (zero sin() precision artifacts)
vec3 hash33(vec3 p) {
    uvec3 q = uvec3(ivec3(floor(p))) * uvec3(1597334673u, 3812015801u, 2798796415u);
    q = (q.x ^ q.y ^ q.z) * uvec3(1597334673u, 3812015801u, 2798796415u);
    vec3 v = vec3(q) * (1.0 / 4294967295.0) * 2.0 - 1.0;
    return normalize(v + vec3(1.0e-5));
}

// Seamless C2 3D Gradient Perlin noise with quintic Hermite smoothing
float perlin3D(vec3 p) {
    vec3 i = floor(p);
    vec3 f = fract(p);
    vec3 u = f * f * f * (f * (f * 6.0 - 15.0) + 10.0);

    float n000 = dot(hash33(i + vec3(0, 0, 0)), f - vec3(0, 0, 0));
    float n100 = dot(hash33(i + vec3(1, 0, 0)), f - vec3(1, 0, 0));
    float n010 = dot(hash33(i + vec3(0, 1, 0)), f - vec3(0, 1, 0));
    float n110 = dot(hash33(i + vec3(1, 1, 0)), f - vec3(1, 1, 0));
    float n001 = dot(hash33(i + vec3(0, 0, 1)), f - vec3(0, 0, 1));
    float n101 = dot(hash33(i + vec3(1, 0, 1)), f - vec3(1, 0, 1));
    float n011 = dot(hash33(i + vec3(0, 1, 1)), f - vec3(0, 1, 1));
    float n111 = dot(hash33(i + vec3(1, 1, 1)), f - vec3(1, 1, 1));

    float nx00 = mix(n000, n100, u.x);
    float nx10 = mix(n010, n110, u.x);
    float nx01 = mix(n001, n101, u.x);
    float nx11 = mix(n011, n111, u.x);
    float nxy0 = mix(nx00, nx10, u.y);
    float nxy1 = mix(nx01, nx11, u.y);
    return mix(nxy0, nxy1, u.z) * 0.5 + 0.5;
}

// Dynamic 3..5-octave 3D Perlin FBM with distance attenuation on fine octaves
float fbmOctaves(vec3 p, float detailFade, int maxOct) {
    float v = 0.0;
    float a = 0.5;
    float norm = 0.0;
    for (int i = 0; i < 5; ++i) {
        if (i >= maxOct) {
            break;
        }
        float w = (i >= 3) ? mix(0.25, 1.0, detailFade) : 1.0;
        v += a * w * perlin3D(p);
        norm += a * w;
        p = p * 2.08 + vec3(17.3, -11.7, 9.1);
        a *= 0.5;
    }
    return v / max(norm, 1.0e-4);
}

// Ridged multifractal mountain chains
float ridgedMountains(vec3 p, float detailFade, int maxOct) {
    float v = 0.0;
    float a = 0.55;
    int mOct = clamp(maxOct - 1, 2, 4);
    for (int i = 0; i < 4; ++i) {
        if (i >= mOct) {
            break;
        }
        float w = (i >= 2) ? mix(0.3, 1.0, detailFade) : 1.0;
        float r = 1.0 - abs(perlin3D(p) * 2.0 - 1.0);
        v += a * w * (r * r);
        p = p * 2.12 + vec3(-8.4, 13.1, 6.5);
        a *= 0.5;
    }
    return v;
}

float evalTerrainHeight(vec3 unitPos, float seedOff, float detailFade, int maxOct) {
    vec3 p = unitPos * 2.35 + vec3(seedOff, -seedOff * 0.6, seedOff * 0.8);
    float continents = fbmOctaves(p, detailFade, maxOct);
    float mountains = ridgedMountains(unitPos * 5.2 + vec3(seedOff * 1.3), detailFade, maxOct);
    float landMask = smoothstep(0.49, 0.58, continents);
    return continents + landMask * mountains * 0.24;
}

// Lightweight matching cloud shadow sample (rotated by relative cloud spin)
vec3 rotateY(vec3 v, float a) {
    float c = cos(a);
    float s = sin(a);
    return vec3(c * v.x + s * v.z, v.y, -s * v.x + c * v.z);
}

float sampleCloudShadow(vec3 unitPos, float relSpin, float t) {
    vec3 u = rotateY(unitPos, -relSpin);
    float bandShift = u.y * u.y * 0.35;
    vec3 p = u * 3.4 + vec3(t * 0.018 + bandShift, 0.0, -t * 0.012);
    float n = 0.55 * perlin3D(p) + 0.30 * perlin3D(p * 2.06 + vec3(7.1, -3.4, 5.2))
            + 0.15 * perlin3D(p * 4.15 + vec3(-4.2, 9.1, -6.3));
    return smoothstep(0.50, 0.72, n);
}

void main() {
    int maxOct = clamp(int(quality.params.x + 0.5), 3, 5);
    bool enableBump = (quality.params.y > 0.5);
    bool enableCloudShadow = (quality.params.z > 0.5);

    vec3 unitPos = normalize(inLocalPos);
    float dist = length(inWorldPos - scene.cameraPosPad.xyz);
    float detailFade = clamp(1.0 - (dist - 70.0) / 420.0, 0.0, 1.0);
    float seedOff = mat.materialParams.x;

    float h = evalTerrainHeight(unitPos, seedOff, detailFade, maxOct);
    float moisture = fbmOctaves(unitPos * 3.8 + vec3(-9.2 + seedOff, 4.7, 6.3), detailFade, min(maxOct, 4));
    float lat = abs(unitPos.y);

    float seaLevel = 0.51;
    bool isOcean = h < seaLevel;

    vec3 deepOcean   = vec3(0.015, 0.075, 0.23);
    vec3 shallowSea  = vec3(0.04,  0.34,  0.54);
    vec3 coastSand   = vec3(0.74,  0.66,  0.46);
    vec3 lushForest  = vec3(0.11,  0.36,  0.14);
    vec3 savanna     = vec3(0.56,  0.45,  0.24);
    vec3 rockPeak    = vec3(0.36,  0.34,  0.33);
    vec3 snowCap     = vec3(0.92,  0.95,  0.98);

    vec3 surfaceColor;
    float specMask = 0.0;
    float bumpStrength = 0.0;

    if (isOcean) {
        float shelf = smoothstep(seaLevel - 0.11, seaLevel, h);
        surfaceColor = mix(deepOcean, shallowSea, shelf * shelf);
        specMask = 1.0;
        bumpStrength = 0.0; // Mirror-smooth oceans
    } else {
        float landH = clamp((h - seaLevel) / 0.42, 0.0, 1.0);
        vec3 biome = mix(savanna, lushForest, smoothstep(0.40, 0.62, moisture));
        surfaceColor = mix(coastSand, biome, smoothstep(0.0, 0.07, landH));
        surfaceColor = mix(surfaceColor, rockPeak, smoothstep(0.34, 0.60, landH));
        surfaceColor = mix(surfaceColor, snowCap, smoothstep(0.64, 0.80, landH));
        specMask = 0.06;
        bumpStrength = mix(1.4, 3.8, smoothstep(0.25, 0.75, landH)) * detailFade;
    }

    // Sharp polar ice caps
    float iceMask = smoothstep(0.77, 0.88, lat + (h - 0.52) * 0.20);
    surfaceColor = mix(surfaceColor, snowCap, iceMask);
    specMask = mix(specMask, 0.22, iceMask);
    bumpStrength *= (1.0 - iceMask * 0.7);

    // Procedural normal perturbation from localPos height gradient on land/mountains
    vec3 N = normalize(inWorldNormal);
    if (enableBump && bumpStrength > 0.01) {
        vec3 refUp = (abs(unitPos.y) < 0.92) ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0);
        vec3 tLocal = normalize(cross(refUp, unitPos));
        vec3 bLocal = cross(unitPos, tLocal);

        float eps = 0.008;
        float hx = evalTerrainHeight(normalize(unitPos + tLocal * eps), seedOff, detailFade, maxOct);
        float hy = evalTerrainHeight(normalize(unitPos + bLocal * eps), seedOff, detailFade, maxOct);
        vec2 grad = vec2((hx - h) / eps, (hy - h) / eps);

        vec3 tWorld = normalize(cross(refUp, N));
        vec3 bWorld = cross(N, tWorld);
        N = normalize(N - (tWorld * grad.x + bWorld * grad.y) * (bumpStrength * 0.085));
    }

    vec3 L = normalize(scene.lightPosIntensity.xyz - inWorldPos);
    vec3 V = normalize(scene.cameraPosPad.xyz - inWorldPos);
    vec3 H = normalize(L + V);

    float ndotlGeom = dot(normalize(inWorldNormal), L);
    float ndotl = dot(N, L);
    float diffuse = smoothstep(-0.06, 0.16, ndotlGeom) * max(ndotl, 0.0);
    float dayMask = smoothstep(-0.12, 0.22, ndotlGeom);

    // Subtle moving cloud shadow projected onto the sunlit surface
    float cloudShadow = 0.0;
    if (enableCloudShadow && dayMask > 0.02) {
        // Shift sample slightly toward the sun direction for cast-shadow offset
        vec3 shadowDir = normalize(unitPos + L * 0.028);
        cloudShadow = sampleCloudShadow(shadowDir, mat.materialParams.w, scene.lightColorTime.w) * 0.48 * dayMask;
    }

    float spec = 0.0;
    if (ndotl > 0.0 && ndotlGeom > 0.0) {
        spec = pow(max(dot(N, H), 0.0), max(mat.materialParams.z, 24.0)) *
               mat.materialParams.y * specMask * dayMask * (1.0 - cloudShadow);
    }

    vec3 starLight = scene.lightColorTime.rgb * scene.lightPosIntensity.w;
    vec3 ambient = scene.ambientColorIntensity.rgb * scene.ambientColorIntensity.w * 0.28;

    vec3 finalCol = surfaceColor * mat.baseColor.rgb * (ambient + starLight * diffuse * (1.0 - cloudShadow)) +
                    starLight * spec;

    outFragColor = vec4(finalCol, 1.0);
}
