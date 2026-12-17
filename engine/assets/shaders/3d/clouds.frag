#version 450

layout(location = 0) in vec3 inWorldPos;
layout(location = 1) in vec3 inWorldNormal;
layout(location = 2) in vec3 inLocalPos;
layout(location = 3) in vec4 inColor;

layout(location = 0) out vec4 outFragColor;

struct GpuLight {
    vec4 posDirIntensity;
    vec4 colorRange;
    vec4 dirAtten;
    vec4 coneType;
};

layout(set = 3, binding = 0) uniform SceneFragmentUBO {
    vec4 lightPosIntensity;     // xyz = camera-relative star pos, w = intensity
    vec4 lightColorTime;        // rgb = star linear color, w = scene time
    vec4 ambientColorIntensity; // rgb = ambient linear color, w = ambient intensity
    vec4 cameraPosPad;          // xyz = camera pos (0,0,0), w = primary sourceRadius
    vec4 lightMeta;
    GpuLight lights[8];
    vec4 secondaryPosIntensity; // xyz = camera-relative secondary star pos, w = secondaryIntensity
    vec4 secondaryColorPad;     // rgb = secondary star linear color, w = primary sourceRadius
    vec4 skyBounceDirIntensity;
    vec4 skyBounceColorPad;
} scene;

layout(set = 3, binding = 1) uniform MaterialFragmentUBO {
    vec4 baseColor;
    vec4 materialParams;        // x = unused, y = planetRadius, z = shellOuterRatio (1.095), w = cloudSpinAngle
} mat;

layout(set = 3, binding = 2) uniform CloudQualityUBO {
    vec4 params;                // x = mainSteps [4..32], y = lightSteps [1..6], z = detailLevel [0..3], w = fluffCoverage [0..1]
    vec4 stormCenterRadius;     // xyz = storm center unit dir (cloud frame), w = angularRadiusRad
    vec4 stormState;            // x = intensity [0..1], y = swirlStrength (signed), z = lightningActivity [0..1], w = stormSeed
} quality;

float remap(float v, float inMin, float inMax, float outMin, float outMax) {
    float t = (v - inMin) / max(inMax - inMin, 1.0e-5);
    return clamp(outMin + t * (outMax - outMin), min(outMin, outMax), max(outMin, outMax));
}

// Interleaved Gradient Noise for per-pixel raymarch start jitter (eliminates banding)
float ign(vec2 pixelPos) {
    return fract(52.9829189 * fract(dot(pixelPos, vec2(0.06711056, 0.00583715))));
}

// Reliable integer-hashed 3D vector in [0, 1]^3 (zero sin() precision artifacts)
vec3 hash33u(vec3 p) {
    uvec3 q = uvec3(ivec3(floor(p))) * uvec3(1597334673u, 3812015801u, 2798796415u);
    q = (q.x ^ q.y ^ q.z) * uvec3(1597334673u, 3812015801u, 2798796415u);
    return vec3(q) * (1.0 / 4294967295.0);
}

float hash13u(vec3 p) {
    return hash33u(p).x;
}

vec3 hash33grad(vec3 p) {
    return normalize(hash33u(p) * 2.0 - 1.0 + vec3(1.0e-5));
}

// Seamless C2 3D Gradient Perlin noise (quintic smoothing)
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

// Inverted 3D Worley cellular noise: 1.0 at cell centers -> cumulus billow lobes
float invertedWorley3D(vec3 p) {
    vec3 id = floor(p);
    vec3 f = fract(p);
    float minDistSq = 4.0;

    for (int z = -1; z <= 1; ++z) {
        for (int y = -1; y <= 1; ++y) {
            for (int x = -1; x <= 1; ++x) {
                vec3 neighbor = vec3(float(x), float(y), float(z));
                vec3 featurePt = hash33u(id + neighbor);
                vec3 diff = neighbor + featurePt - f;
                minDistSq = min(minDistSq, dot(diff, diff));
            }
        }
    }
    return clamp(1.0 - sqrt(minDistSq), 0.0, 1.0);
}

vec3 rotateY(vec3 v, float a) {
    float c = cos(a);
    float s = sin(a);
    return vec3(c * v.x + s * v.z, v.y, -s * v.x + c * v.z);
}

// Rodrigues' rotation around an arbitrary unit axis (for cyclonic storm vortex)
vec3 rotateAroundAxis(vec3 v, vec3 axis, float a) {
    float c = cos(a);
    float s = sin(a);
    return v * c + cross(axis, v) * s + axis * dot(axis, v) * (1.0 - c);
}

// Henyey-Greenstein phase function (forward silver-lining + soft back-scatter)
float henyeyGreenstein(float cosTheta, float g) {
    float g2 = g * g;
    float denom = max(1.0 + g2 - 2.0 * g * cosTheta, 1.0e-4);
    return (1.0 - g2) / (4.0 * 3.14159265 * pow(denom, 1.5));
}

// Evaluates organic storm front mask & core intensity in the planet's cloud frame.
// Returns vec2(stormMask [0..1], stormCore [0..1]).
vec2 evalStormFootprint(vec3 uRot, vec3 stormCenter, float stormRad,
                        float stormIntensity, float stormSeed) {
    if (stormIntensity <= 0.005 || stormRad <= 0.02) {
        return vec2(0.0);
    }
    float angDist = acos(clamp(dot(uRot, stormCenter), -1.0, 1.0));
    if (angDist > stormRad * 1.48) {
        return vec2(0.0);
    }
    // Organic ragged front edge using 3D Perlin distortion
    float edgeNoise = (perlin3D(uRot * 4.2 + vec3(stormSeed, -stormSeed * 0.5, 3.7)) - 0.5)
                    * (0.44 * stormRad);
    float normDist = (angDist + edgeNoise) / max(stormRad, 0.05);
    float stormMask = (1.0 - smoothstep(0.30, 1.12, normDist)) * stormIntensity;
    float stormCore = (1.0 - smoothstep(0.04, 0.58, normDist)) * stormIntensity;
    return vec2(stormMask, stormCore);
}

// Procedural internal cloud-to-cloud sheet lightning flash inside the storm core.
float sampleStormLightning(vec3 uRot, float h01, float stormCore,
                           float lightningActivity, float stormSeed, float t) {
    if (lightningActivity <= 0.02 || stormCore <= 0.10) {
        return 0.0;
    }
    // Localized storm cells across the supercell core
    vec3 cellCoord = uRot * 14.5 + vec3(stormSeed * 0.37, -stormSeed * 0.21, 5.1);
    vec3 cellId = floor(cellCoord);
    vec3 cellF = fract(cellCoord);

    float cellOffset = hash13u(cellId + vec3(13.7, -7.3, 21.1)) * 17.0;
    float sliceRate = 2.15;
    float timeVal = t * sliceRate + cellOffset;
    float sliceId = floor(timeVal);
    float localT = fract(timeVal);

    float trigger = hash13u(cellId + vec3(sliceId * 1.31, -sliceId * 0.73, stormSeed));
    float threshold = mix(0.994, 0.968, lightningActivity);
    if (trigger < threshold) {
        return 0.0;
    }

    // Crisp double-flicker sheet lightning pulse
    float pulse1 = exp(-localT * 20.0);
    float pulse2 = 0.70 * exp(-abs(localT - 0.13) * 30.0);
    float pulse = clamp(pulse1 + pulse2, 0.0, 1.35);

    // Distance falloff from random discharge point inside the cell
    vec3 boltPos = hash33u(cellId + vec3(sliceId * 2.17, 4.9, -sliceId * 1.13));
    float d = length(cellF - boltPos);
    float spatial = smoothstep(0.68, 0.06, d);

    // Mid-to-upper cumulonimbus deck glows brightest
    float heightWeight = smoothstep(0.10, 0.45, h01) * (1.0 - smoothstep(0.82, 1.0, h01));
    return pulse * spatial * heightWeight * stormCore * lightningActivity;
}

// Distance-adaptive Perlin-Worley volumetric cloud formations with live storm front support.
// Returns vec3(density, stormMask, stormCore).
vec3 sampleCloudVolume(vec3 pRelCenter, float rInner, float shellThickness,
                       float spinAngle, float t, float detailLevel, float fluffCoverage,
                       vec3 stormCenter, float stormRad, float stormIntensity,
                       float stormSwirl, float stormSeed) {
    float r = length(pRelCenter);
    float h = clamp((r - rInner) / shellThickness, 0.0, 1.0);
    if (h <= 0.001 || h >= 0.999) {
        return vec3(0.0);
    }

    vec3 pRot = rotateY(pRelCenter, -spinAngle);
    vec3 uRot = pRot / max(r, 1.0e-4);

    // Evaluate dynamic storm front footprint
    vec2 storm = evalStormFootprint(uRot, stormCenter, stormRad, stormIntensity, stormSeed);
    float stormMask = storm.x;
    float stormCore = storm.y;

    // Subtle planetary Coriolis / trade-wind shear + cyclonic spiral inside storm front
    float shear = sin(uRot.y * 5.2) * (0.14 + 0.16 * fluffCoverage);
    vec3 uWeather = rotateY(uRot, shear);
    if (stormMask > 0.005) {
        float angDist = acos(clamp(dot(uRot, stormCenter), -1.0, 1.0));
        float radialSpiral = smoothstep(stormRad * 1.25, stormRad * 0.08, angDist);
        float swirlAngle = stormSwirl * radialSpiral * 1.35;
        uWeather = rotateAroundAxis(uWeather, stormCenter, swirlAngle);
    }

    // 1. Macro weather front / cloud formation mask
    vec3 pMacro = uWeather * 2.55;
    float warpFade = smoothstep(0.55, 1.25, detailLevel);
    if (warpFade > 0.01) {
        vec3 macroWarp = vec3(
            perlin3D(uWeather * 1.9 + vec3(3.1, -1.7, 4.4)),
            perlin3D(uWeather * 1.9 + vec3(-2.4, 5.2, -3.1)),
            perlin3D(uWeather * 1.9 + vec3(6.3, 2.8, -5.7))
        ) - 0.5;
        pMacro += macroWarp * (0.55 + 0.25 * fluffCoverage + 0.20 * stormMask) * warpFade;
    }

    float rawCluster = 0.66 * perlin3D(pMacro)
                     + 0.34 * perlin3D(pMacro * 2.15 + vec3(8.1, -4.3, 6.2));

    // Medium-scale swirling weather filaments (HIGH / ULTRA)
    float medBandFade = smoothstep(1.35, 2.10, detailLevel);
    if (medBandFade > 0.01) {
        float fineFront = perlin3D(pMacro * 4.35 + vec3(-5.2, 7.4, -2.9));
        rawCluster = mix(rawCluster, rawCluster * 0.78 + fineFront * 0.22, medBandFade);
    }

    // Coverage & abundance driven by fluffCoverage, boosted into contiguous deck inside stormMask
    float covLo = mix(0.54, 0.39, fluffCoverage);
    float covHi = mix(0.80, 0.68, fluffCoverage);
    float clusterMask = smoothstep(covLo, covHi, rawCluster);
    if (stormMask > 0.005) {
        float stormDeck = clamp(0.84 + 0.26 * rawCluster, 0.0, 1.0);
        clusterMask = mix(clusterMask, max(clusterMask, stormDeck), stormMask * 0.92);
    }
    if (clusterMask <= 0.002) {
        return vec3(0.0, stormMask, stormCore);
    }

    // Vertical cumulus tower profile ("tuuhevuus") — storm supercells tower to cumulonimbus anvils
    float topCap = mix(0.74, 0.98, max(fluffCoverage, stormMask));
    float maxH = mix(0.32, topCap, pow(clusterMask, 0.72));
    maxH = mix(maxH, 0.985, stormCore * 0.75);
    if (h >= maxH) {
        return vec3(0.0, stormMask, stormCore);
    }

    float baseRamp = smoothstep(0.0, mix(0.14, 0.08, stormMask), h);
    float topTaper = 1.0 - smoothstep(maxH * mix(0.50, 0.64, stormMask), maxH, h);
    float heightProfile = baseRamp * topTaper;
    if (heightProfile <= 0.002) {
        return vec3(0.0, stormMask, stormCore);
    }

    // 2. Perlin-Worley hybrid cumulus volume (swirled inside storm core)
    vec3 pIso = (uWeather * r) / max(shellThickness, 0.05);
    float pShape = perlin3D(pIso * 0.88 + vec3(1.7, -2.3, 3.1));
    float wLarge = invertedWorley3D(pIso * 1.10);
    float perlinWorley = remap(pShape, (1.0 - wLarge) * 0.44, 1.0, 0.0, 1.0);

    // Higher fluffCoverage and stormMask yield fuller, contiguous storm billows
    float effectiveFluff = clamp(fluffCoverage + stormMask * 0.45, 0.0, 1.0);
    float threshShift = (1.0 - clusterMask) * 0.12;
    float fillLo = mix(0.32, 0.12, effectiveFluff) + threshShift;
    float fillHi = mix(0.78, 0.60, effectiveFluff) + threshShift * 0.5;
    float puffs = smoothstep(fillLo, fillHi, perlinWorley);

    // Tier 1 (MEDIUM+): secondary satellite cumulus billows
    float t1 = smoothstep(0.65, 1.35, detailLevel);
    if (t1 > 0.01) {
        float wMed = invertedWorley3D(pIso * 2.10 + vec3(7.3, -2.9, 5.1));
        float medPuffs = smoothstep(fillLo + 0.06, fillHi + 0.04, wMed * 0.62 + pShape * 0.38);
        puffs = mix(puffs, max(puffs, medPuffs * (0.72 + 0.20 * effectiveFluff)), t1);
    }

    float baseDensity = puffs * clusterMask * heightProfile;
    if (baseDensity <= 0.012) {
        return vec3(0.0, stormMask, stormCore);
    }

    vec3 drift = vec3(t * 0.032, t * 0.012, -t * 0.024);

    // Tier 1 erosion (MEDIUM+): fine Worley billow carving (less carve in dense storm core)
    float erosionScale = mix(1.0, 0.62, stormCore);
    if (t1 > 0.01) {
        float wFine = invertedWorley3D(pIso * 3.30 + drift);
        float erosion1 = (1.0 - wFine) * (0.24 * t1 * erosionScale);
        baseDensity = remap(baseDensity, erosion1, 1.0, 0.0, 1.0);
    }

    // Tier 2 (HIGH+): crisp Perlin-FBM wispy cloud tufts & billowing rims
    float t2 = smoothstep(1.45, 2.25, detailLevel);
    if (t2 > 0.01 && baseDensity > 0.008) {
        float wisp = perlin3D(pIso * 5.20 - drift * 1.45 + vec3(-4.1, 6.3, 2.2));
        float erosion2 = (1.0 - wisp) * (0.22 * t2 * erosionScale);
        baseDensity = remap(baseDensity, erosion2, 1.0, 0.0, 1.0);
    }

    // Tier 3 (ULTRA): close-up cauliflower micro-turbulence for razor-sharp rims
    float t3 = smoothstep(2.25, 3.00, detailLevel);
    if (t3 > 0.01 && baseDensity > 0.008) {
        float micro = perlin3D(pIso * 9.60 + drift * 2.1 + vec3(9.4, -3.7, -6.8));
        float erosion3 = (1.0 - micro) * (0.18 * t3 * erosionScale);
        baseDensity = remap(baseDensity, erosion3, 1.0, 0.0, 1.0);
    }

    // Sharper silhouettes at higher detailLevel, softer on Low
    float edgeHi = mix(0.48, 0.33, clamp(detailLevel / 3.0, 0.0, 1.0));
    float dens = smoothstep(0.04, edgeHi, baseDensity);
    return vec3(dens, stormMask, stormCore);
}

vec2 intersectSphere(vec3 ro, vec3 rd, vec3 center, float radius) {
    vec3 oc = ro - center;
    float b = dot(oc, rd);
    float c = dot(oc, oc) - radius * radius;
    float h = b * b - c;
    if (h < 0.0) {
        return vec2(1.0e9, -1.0e9);
    }
    float s = sqrt(h);
    return vec2(-b - s, -b + s);
}

void main() {
    float R = max(mat.materialParams.y, 1.0);
    float rOuter = R * max(mat.materialParams.z, 1.095);
    float rInner = R * 1.015;
    float shellThickness = max(rOuter - rInner, 0.05);

    // Exact camera-relative planet center (valid for both front and back faces)
    vec3 sphereN = normalize(inWorldNormal);
    vec3 planetCenter = inWorldPos - sphereN * rOuter;

    vec3 ro = scene.cameraPosPad.xyz;
    vec3 rd = normalize(inWorldPos - ro);

    vec2 outerHit = intersectSphere(ro, rd, planetCenter, rOuter);
    if (outerHit.y <= 0.0) {
        discard;
    }

    vec2 innerHit = intersectSphere(ro, rd, planetCenter, rInner);
    vec2 planetHit = intersectSphere(ro, rd, planetCenter, R);

    float camDist = length(ro - planetCenter);
    float tStart = 0.0;
    float tEnd = 0.0;

    if (camDist > rOuter) {
        tStart = max(outerHit.x, 0.0);
        tEnd = (innerHit.x > tStart) ? min(outerHit.y, innerHit.x) : outerHit.y;
    } else if (camDist >= rInner) {
        tStart = 0.0;
        tEnd = (innerHit.x > 0.0) ? min(outerHit.y, innerHit.x) : outerHit.y;
    } else {
        tStart = max(innerHit.y, 0.0);
        tEnd = outerHit.y;
    }

    if (planetHit.x > 0.0) {
        tEnd = min(tEnd, planetHit.x);
    }
    if (tEnd <= tStart + 1.0e-4) {
        discard;
    }

    int baseMainSteps = clamp(int(quality.params.x + 0.5), 4, 32);
    int lightSteps = clamp(int(quality.params.y + 0.5), 1, 6);
    float detailLevel = clamp(quality.params.z, 0.0, 3.0);
    float fluffCoverage = clamp(quality.params.w, 0.15, 1.0);

    // Close-up densification (ALT ≲ 60 km): more steps near the shell kills banding stripes.
    float altAsl = max(camDist - R, 0.0);
    float closeUp = 1.0 - smoothstep(18000.0, 60000.0, altAsl);
    int mainSteps = clamp(int(mix(float(baseMainSteps),
                                  min(float(baseMainSteps) * 2.25, 48.0), closeUp) + 0.5),
                          4, 48);

    vec3 stormCenter = normalize(quality.stormCenterRadius.xyz + vec3(1.0e-5, 0.0, 0.0));
    float stormRad = max(quality.stormCenterRadius.w, 0.0);
    float stormIntensity = clamp(quality.stormState.x, 0.0, 1.0);
    float stormSwirl = quality.stormState.y;
    float lightningActivity = clamp(quality.stormState.z, 0.0, 1.0);
    float stormSeed = quality.stormState.w;

    float marchDist = tEnd - tStart;
    float dt = marchDist / float(mainSteps);
    // Temporal IGN jitter on ray start — breaks stable stair-step dither bands at low altitude.
    float jitter = ign(gl_FragCoord.xy + vec2(scene.lightColorTime.w * 37.0,
                                              scene.lightColorTime.w * 19.0));

    float spinAngle = mat.materialParams.w;
    float t = scene.lightColorTime.w;

    vec3 starPos = scene.lightPosIntensity.xyz;
    vec3 starLight = scene.lightColorTime.rgb * scene.lightPosIntensity.w;
    vec3 cloudAlbedo = clamp(mat.baseColor.rgb, vec3(0.45), vec3(1.0));
    vec3 stormAlbedo = cloudAlbedo * vec3(0.32, 0.37, 0.46);
    // Star-spectrum-adapted sky ambient (unifies cloud decks with blue giants, yellow suns & red giants)
    vec3 sceneAmb = scene.ambientColorIntensity.rgb * scene.ambientColorIntensity.w;
    vec3 skyAmbient = mix(vec3(0.36, 0.48, 0.68), scene.lightColorTime.rgb * 0.72, 0.52) *
                      clamp(0.55 + 0.35 * scene.lightPosIntensity.w, 0.45, 1.25) + sceneAmb * 1.4;
    vec3 stormAmbientTint = skyAmbient * vec3(0.52, 0.56, 0.64);
    vec3 twilightTint = mix(scene.lightColorTime.rgb, vec3(1.00, 0.46, 0.16), 0.55) * scene.lightPosIntensity.w;

    vec3 accumLight = vec3(0.0);
    float transmittance = 1.0;

    // Optical density scales with fluffCoverage for richer, more sculptural cumulus decks
    float baseDensityScale = mix(3.2, 5.8, fluffCoverage);
    float lightStepLen = shellThickness * (0.95 / float(lightSteps));

    for (int i = 0; i < 48; ++i) {
        if (i >= mainSteps) {
            break;
        }
        float tCurr = tStart + (float(i) + jitter) * dt;
        vec3 p = ro + rd * tCurr;
        vec3 relP = p - planetCenter;

        vec3 sampleOut = sampleCloudVolume(relP, rInner, shellThickness, spinAngle, t,
                                           detailLevel, fluffCoverage,
                                           stormCenter, stormRad, stormIntensity,
                                           stormSwirl, stormSeed);
        float dens = sampleOut.x;
        float stormMask = sampleOut.y;
        float stormCore = sampleOut.z;

        if (dens > 0.004) {
            vec3 dir = normalize(relP);
            vec3 L = normalize(starPos - p);
            float ndotl = dot(dir, L);
            float dayMask = smoothstep(-0.14, 0.24, ndotl);
            float sunsetBand = smoothstep(-0.16, 0.02, ndotl) * (1.0 - smoothstep(0.02, 0.26, ndotl));

            float localDensityScale = baseDensityScale * (1.0 + 0.68 * stormMask);

            // Light-march toward the star (fast base detail for speed)
            float lightDepth = 0.0;
            for (int j = 0; j < 6; ++j) {
                if (j >= lightSteps) {
                    break;
                }
                vec3 lp = relP + L * (lightStepLen * (float(j) + 0.5));
                vec3 lSample = sampleCloudVolume(lp, rInner, shellThickness, spinAngle, t,
                                                 0.0, fluffCoverage,
                                                 stormCenter, stormRad, stormIntensity,
                                                 stormSwirl, stormSeed);
                lightDepth += lSample.x * lightStepLen;
            }
            lightDepth = (lightDepth / shellThickness) * localDensityScale;

            // Two-octave multiple scattering (deeper, moodier self-shadow inside storms)
            float scatterFloor = mix(0.65, 0.34, stormMask);
            float energy = max(exp(-lightDepth * mix(0.85, 1.15, stormMask)),
                               scatterFloor * exp(-lightDepth * 0.24));
            float powder = 1.0 - exp(-lightDepth * 2.1);
            float lightEnergy = energy * mix(0.88, 1.0 + powder * 0.28, 0.50);

            // Henyey-Greenstein forward silver-lining (g=0.62) + soft isotropic bounce
            float cosTheta = dot(rd, L);
            float phase = mix(henyeyGreenstein(cosTheta, 0.62),
                              henyeyGreenstein(cosTheta, -0.20), 0.35);
            phase = clamp(phase * 3.4, 0.65, 2.6);

            float h01 = clamp((length(relP) - rInner) / shellThickness, 0.0, 1.0);
            vec3 ambTint = mix(skyAmbient, stormAmbientTint, stormMask * 0.85);
            vec3 ambient = ambTint * mix(0.26, 0.60, h01) * (0.06 + 0.94 * dayMask);

            vec3 sunColor = mix(starLight, twilightTint, sunsetBand * 0.72);
            vec3 direct = sunColor * lightEnergy * phase * dayMask;

            // Binary companion star cloud-top illumination
            if (scene.secondaryPosIntensity.w > 1.0e-4) {
                vec3 L2 = normalize(scene.secondaryPosIntensity.xyz - p);
                float ndotl2 = dot(dir, L2);
                float dayMask2 = smoothstep(-0.14, 0.24, ndotl2);
                if (dayMask2 > 0.01) {
                    float phase2 = clamp(mix(henyeyGreenstein(dot(rd, L2), 0.62),
                                             henyeyGreenstein(dot(rd, L2), -0.20), 0.35) * 3.2,
                                         0.65, 2.4);
                    vec3 secCol = scene.secondaryColorPad.rgb * scene.secondaryPosIntensity.w;
                    direct += secCol * (mix(0.42, 0.92, h01) * phase2 * dayMask2);
                }
            }

            vec3 localAlbedo = mix(cloudAlbedo, stormAlbedo, stormMask * 0.76);
            vec3 sampleColor = localAlbedo * (ambient + direct);

            // Internal cloud-to-cloud sheet lightning inside storm supercell core
            if (lightningActivity > 0.02 && stormCore > 0.10 && detailLevel >= 0.85) {
                vec3 uRot = rotateY(dir, -spinAngle);
                float flash = sampleStormLightning(uRot, h01, stormCore,
                                                   lightningActivity, stormSeed, t);
                if (flash > 0.005) {
                    // Vivid electric blue-white glow, especially dramatic on night side / terminator
                    float nightBoost = mix(1.45, 0.65, dayMask);
                    sampleColor += vec3(0.76, 0.88, 1.00) * (flash * 4.2 * nightBoost);
                }
            }

            float stepExtinction = dens * localDensityScale * (dt / shellThickness);
            float stepTrans = exp(-stepExtinction);
            accumLight += transmittance * sampleColor * (1.0 - stepTrans);
            transmittance *= stepTrans;

            if (transmittance < 0.02) {
                transmittance = 0.0;
                break;
            }
        }
    }

    float alpha = (1.0 - transmittance) * mat.baseColor.a;
    if (alpha < 0.008) {
        discard;
    }

    vec3 outRgb = accumLight / max(1.0 - transmittance, 1.0e-4);
    outFragColor = vec4(outRgb, clamp(alpha, 0.0, 1.0));
}
