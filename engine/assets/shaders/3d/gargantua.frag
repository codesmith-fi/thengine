#version 450

// 3D Gargantua Black Hole: Curved GR Schwarzschild Null Geodesics, Double Lensed Arch,
// Razor-Sharp Photon Ring, Keplerian-Sheared fBM Accretion Disk & Relativistic Doppler Beaming.
// Compatible with MeshRenderer3D Camera-Relative Reversed-Z pipeline and QualitySettings (Low..Ultra).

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

// Full 656-byte std140 SceneFragmentUBO matching MeshRenderer3D
layout(set = 3, binding = 0) uniform SceneFragmentUBO {
    vec4 lightPosIntensity;
    vec4 lightColorTime;
    vec4 ambientColorIntensity;
    vec4 cameraPosPad;
    vec4 lightMeta;
    GpuLight lights[8];
    vec4 secondaryPosIntensity;
    vec4 secondaryColorPad;
    vec4 skyBounceDirIntensity;
    vec4 skyBounceColorPad;
} scene;

layout(set = 3, binding = 1) uniform MaterialFragmentUBO {
    vec4 baseColor;
    vec4 materialParams;
} mat;

// std140 — matches StellarEnvironmentView::GargantuaUBO (96 bytes)
layout(set = 3, binding = 2) uniform GargantuaParams {
    vec4 holePosTime;     // xyz = camera-relative BH center, w = simTime
    vec4 radii;           // x = eventHorizon (rs), y = photonRing, z = diskInner, w = diskOuter
    vec4 diskNormalSpin;  // xyz = disk normal, w = spinSpeed
    vec4 diskTangentSeed; // xyz = disk tangent, w = seedOffset
    vec4 qualityParams;   // x = maxRaySteps [16..92], y = stepScale, z = fbmOctaves [2..6], w = lensQuality [0..1]
    vec4 opticalParams;   // x = shellRadius, y = lensSmoothness, z = maxCrossings [2..3], w = geomVis
} bh;

const int kMaxGeodesicSteps = 96;
const int kMaxFbmOctaves = 6;
const float kBCritOverRs = 2.5980762; // 3 * sqrt(3) / 2

// Integer-hashed 3D unit gradient (artifact-free across large coordinates & long simTime)
vec3 hash33grad(vec3 p) {
    uvec3 q = uvec3(ivec3(floor(p))) * uvec3(1597334673u, 3812015801u, 2798796415u);
    q = (q.x ^ q.y ^ q.z) * uvec3(1597334673u, 3812015801u, 2798796415u);
    vec3 v = vec3(q) * (1.0 / 4294967295.0) * 2.0 - 1.0;
    return normalize(v + vec3(1.0e-5));
}

// Seamless C2 3D Gradient Perlin noise in [0, 1]
float perlin3D(vec3 p) {
    vec3 i = floor(p);
    vec3 f = fract(p);
    vec3 u = f * f * f * (f * (f * 6.0 - 15.0) + 10.0);

    float n000 = dot(hash33grad(i + vec3(0.0, 0.0, 0.0)), f - vec3(0.0, 0.0, 0.0));
    float n100 = dot(hash33grad(i + vec3(1.0, 0.0, 0.0)), f - vec3(1.0, 0.0, 0.0));
    float n010 = dot(hash33grad(i + vec3(0.0, 1.0, 0.0)), f - vec3(0.0, 1.0, 0.0));
    float n110 = dot(hash33grad(i + vec3(1.0, 1.0, 0.0)), f - vec3(1.0, 1.0, 0.0));
    float n001 = dot(hash33grad(i + vec3(0.0, 0.0, 1.0)), f - vec3(0.0, 0.0, 1.0));
    float n101 = dot(hash33grad(i + vec3(1.0, 0.0, 1.0)), f - vec3(1.0, 0.0, 1.0));
    float n011 = dot(hash33grad(i + vec3(0.0, 1.0, 1.0)), f - vec3(0.0, 1.0, 1.0));
    float n111 = dot(hash33grad(i + vec3(1.0, 1.0, 1.0)), f - vec3(1.0, 1.0, 1.0));

    float nx00 = mix(n000, n100, u.x);
    float nx10 = mix(n010, n110, u.x);
    float nx01 = mix(n001, n101, u.x);
    float nx11 = mix(n011, n111, u.x);
    float nxy0 = mix(nx00, nx10, u.y);
    float nxy1 = mix(nx01, nx11, u.y);
    return mix(nxy0, nxy1, u.z) * 0.5 + 0.5;
}

// Astrophysical blackbody color ramp for hot accretion plasma + Doppler temperature shift
vec3 accretionBlackbody(float temp) {
    vec3 darkEmber   = vec3(0.24, 0.04, 0.008);
    vec3 copperAmber = vec3(0.88, 0.27, 0.045);
    vec3 warmGold    = vec3(1.00, 0.64, 0.19);
    vec3 hotCream    = vec3(1.00, 0.93, 0.76);
    vec3 blueWhite   = vec3(0.95, 0.98, 1.00);

    if (temp < 0.28) {
        return mix(darkEmber, copperAmber, clamp(temp / 0.28, 0.0, 1.0));
    }
    if (temp < 0.62) {
        return mix(copperAmber, warmGold, (temp - 0.28) / 0.34);
    }
    if (temp < 0.98) {
        return mix(warmGold, hotCream, (temp - 0.62) / 0.36);
    }
    return mix(hotCream, blueWhite, clamp((temp - 0.98) / 0.55, 0.0, 1.0));
}

// Saturation-preserving HDR filmic tonemap (keeps intense plasma cores creamy white-gold)
vec3 filmicAccretionTonemap(vec3 hdr) {
    vec3 x = max(hdr, vec3(0.0));
    float lum = dot(x, vec3(0.2126, 0.7152, 0.0722));
    vec3 mapped = (x * (2.35 * x + 0.06)) / (x * (2.25 * x + 1.55) + 0.14);
    // Desaturate ultra-hot peak highlights naturally toward incandescent white
    float whiteBleach = smoothstep(0.95, 4.2, lum);
    float mappedLum = dot(mapped, vec3(0.2126, 0.7152, 0.0722));
    return clamp(mix(mapped, vec3(min(1.0, mappedLum * 1.08)), whiteBleach * 0.58), 0.0, 1.0);
}

// Evaluate seamless 2*pi-periodic Keplerian-sheared plasma filaments & relativistic Doppler emission
void sampleAccretionDisk(vec3 hitPos,
                         vec3 rayVel,
                         float u_eh,
                         float rInner,
                         float rOuter,
                         float spin,
                         float u_time,
                         float seedOffset,
                         int maxOctaves,
                         float lensQuality,
                         out vec3 outEmission,
                         out float outOpacity) {
    float r = length(hitPos.xz);
    float span = max(rOuter - rInner, 1.0);
    float rNorm = (r - rInner) / span;
    if (rNorm <= -0.04 || rNorm >= 1.04) {
        outEmission = vec3(0.0);
        outOpacity = 0.0;
        return;
    }

    float spinSign = (spin >= 0.0) ? 1.0 : -1.0;
    float spinMag = max(abs(spin), 0.08);
    float phi = atan(hitPos.z, hitPos.x);
    float logR = log(max(r, 1.0) / max(rInner, 1.0));

    // Dual-phase differential Keplerian flow prevents spiral over-winding at large simTime
    float rigidRot = u_time * spin * 0.62;
    float baseSpiral = -spinSign * 3.85 * logR;
    float keplerShear = spin * (1.45 / pow(1.0 + max(rNorm, 0.0) * 3.4, 1.15));

    float cycle = u_time * spinMag * 0.22;
    float ph0 = fract(cycle);
    float ph1 = fract(cycle + 0.5);
    float w0 = 0.5 - 0.5 * cos(6.2831853 * ph0);

    float phi0 = phi + rigidRot + baseSpiral + keplerShear * (ph0 - 0.5) * 2.8;
    float phi1 = phi + rigidRot + baseSpiral + keplerShear * (ph1 - 0.5) * 2.8;

    vec3 flowCoord0 = vec3(cos(phi0) * 1.85, sin(phi0) * 1.85, rNorm * 7.5 + seedOffset);
    vec3 flowCoord1 = vec3(cos(phi1) * 1.85, sin(phi1) * 1.85, rNorm * 7.5 + seedOffset + 19.3);
    float coarseFlow = mix(perlin3D(flowCoord1), perlin3D(flowCoord0), w0);

    // Multi-octave cylindrical fBM: smooth azimuthal arcs + crisp radial striations
    float warpedRNorm = rNorm + (coarseFlow - 0.5) * 0.075;
    float phiMain = phi + rigidRot + baseSpiral + (coarseFlow - 0.5) * 0.55;

    float fbmSum = 0.0;
    float fbmWeight = 0.0;
    float amp = 0.55;
    float azimRadius = 2.35;
    float radFreq = 16.5;

    for (int oct = 0; oct < kMaxFbmOctaves; ++oct) {
        if (oct >= maxOctaves) {
            break;
        }
        float octTwist = phiMain - spinSign * float(oct) * 0.65 * logR;
        vec3 nPos = vec3(
            cos(octTwist) * azimRadius,
            sin(octTwist) * azimRadius,
            warpedRNorm * radFreq + seedOffset + float(oct) * 13.7
        );
        float n = perlin3D(nPos);
        // Ridged/filamentary contrast boost on finer octaves for crisp plasma strands
        float ridge = 1.0 - abs(n * 2.0 - 1.0);
        float layer = mix(n, ridge * ridge, 0.42 + 0.08 * float(oct));
        fbmSum += amp * layer;
        fbmWeight += amp;

        amp *= 0.52;
        azimRadius *= 1.62;
        radFreq *= 2.06;
    }

    float filaments = (fbmWeight > 0.0) ? (fbmSum / fbmWeight) : 0.5;
    // Concentric harmonic plasma rings reinforcing the Gargantua grooved-disk aesthetic
    float fineRings = 0.5 + 0.5 * sin(warpedRNorm * 46.0 + coarseFlow * 4.2);
    filaments = clamp(mix(filaments, filaments * (0.68 + 0.58 * fineRings), 0.35 + 0.35 * lensQuality), 0.0, 1.25);

    // Radial density envelope: crisp ISCO inner boundary + wispy outer filamentary falloff
    float innerFade = smoothstep(-0.015, 0.055, rNorm);
    float outerBase = 1.0 - smoothstep(0.28, 1.02, rNorm + (filaments - 0.5) * 0.14);
    float radialEnv = innerFade * pow(clamp(outerBase, 0.0, 1.0), 1.28);

    // Cooler dark dust lanes weaving through mid-to-outer disk
    float dustRift = smoothstep(0.52, 0.16, filaments) * smoothstep(0.14, 0.58, rNorm);
    float density = radialEnv * mix(0.22, 1.28, smoothstep(0.12, 0.86, filaments));

    // Relativistic orbital speed beta(r) and Doppler + gravitational redshift factor D
    vec3 radialDir = (r > 1.0e-4) ? vec3(hitPos.x / r, 0.0, hitPos.z / r) : vec3(1.0, 0.0, 0.0);
    vec3 orbitDir = spinSign * vec3(-radialDir.z, 0.0, radialDir.x);
    vec3 rayDirNorm = normalize(rayVel);

    float beta = clamp(sqrt(0.54 * u_eh / max(r - 0.50 * u_eh, 0.35 * u_eh)), 0.08, 0.56);
    float gamma = inversesqrt(max(1.0 - beta * beta, 0.25));
    // Photons travel from disk to camera along -rayDirNorm
    float muLos = dot(orbitDir, -rayDirNorm);
    float gravRedshift = sqrt(clamp(1.0 - u_eh / max(r, 1.15 * u_eh), 0.24, 1.0));
    float dopplerD = gravRedshift / (gamma * (1.0 - beta * muLos));

    // Relativistic beaming I ~ D^(2.85) + blackbody temperature shift T_obs = D * T_emit
    float beaming = pow(clamp(dopplerD, 0.38, 1.82), 2.75);
    float radialTemp = pow(clamp(1.0 - rNorm * 0.92, 0.0, 1.0), 0.78);
    float emitTemp = radialTemp * 0.86 + filaments * 0.26 - dustRift * 0.28;
    float obsTemp = clamp(emitTemp * pow(clamp(dopplerD, 0.45, 1.75), 0.82), 0.04, 1.55);

    vec3 plasmaCol = accretionBlackbody(obsTemp);
    // Hot incandescent inner rim boost + outer dark dust absorption
    float innerCoreBoost = 1.0 + 1.65 * exp(-max(rNorm, 0.0) * 7.2);
    float emissionStrength = density * beaming * innerCoreBoost * (1.0 - dustRift * 0.60) * 2.05;

    outEmission = plasmaCol * emissionStrength;
    // Dense inner plasma core, semi-translucent outer wings so secondary underside arch shines through
    float coreOpacity = pow(clamp(1.0 - max(rNorm, 0.0), 0.0, 1.0), 1.55);
    outOpacity = clamp(radialEnv * (0.16 + 0.66 * coreOpacity * smoothstep(0.14, 0.78, filaments) +
                                    0.32 * dustRift),
                       0.0, 0.94);
}

void main() {
    // Compute screen-space ray angular footprint in uniform control flow (100% DXC SM 6.0 safe)
    vec3 rd = normalize(inWorldPos);
    float pixelAngle = max(length(dFdx(rd)), length(dFdy(rd)));

    float geomVis = bh.opticalParams.w;
    if (geomVis <= 0.002) {
        discard;
    }

    vec3 hole = bh.holePosTime.xyz;
    float u_time = bh.holePosTime.w;
    float u_eh = max(bh.radii.x, 1.0);
    float u_pr = max(bh.radii.y, u_eh * 1.45);
    float u_di = max(bh.radii.z, u_pr * 1.02);
    float u_do = max(bh.radii.w, u_di + 4.0);

    // Kerr-like prograde inner accretion edge sits tightly near photon-ring / ISCO
    float rInnerEff = mix(u_pr * 1.03, u_di, 0.40);
    float shellR = max(bh.opticalParams.x, u_do * 1.75);
    float spin = bh.diskNormalSpin.w;
    float spinSign = (spin >= 0.0) ? 1.0 : -1.0;
    float seedOffset = bh.diskTangentSeed.w;

    int maxSteps = clamp(int(bh.qualityParams.x + 0.5), 16, kMaxGeodesicSteps);
    float stepScale = clamp(bh.qualityParams.y, 0.15, 2.40);
    int maxOctaves = clamp(int(bh.qualityParams.z + 0.5), 2, kMaxFbmOctaves);
    float lensQuality = clamp(bh.qualityParams.w, 0.0, 1.0);
    float lensSmooth = max(bh.opticalParams.y, 0.75);
    int maxCrossings = clamp(int(bh.opticalParams.z + 0.5), 2, 3);

    vec3 N = normalize(bh.diskNormalSpin.xyz);
    vec3 T = normalize(bh.diskTangentSeed.xyz);
    T = normalize(T - N * dot(T, N));
    vec3 B = cross(N, T);

    // Disk-local frame: origin at BH center, Y = disk normal, XZ = equatorial plane
    mat3 toLocal = transpose(mat3(T, N, B));
    vec3 roL = toLocal * (-hole);
    vec3 rdL = toLocal * rd;

    float camDist = length(roL);
    float pixelWorldWidth = max(pixelAngle * max(camDist, u_eh * 2.0), u_eh * 0.012);

    // Intersect active geodesic march volume
    float marchR = min(shellR * 0.98, max(u_do * 1.72, u_eh * 15.0));
    float bMarch = dot(roL, rdL);
    float cMarch = dot(roL, roL) - marchR * marchR;
    float discMarch = bMarch * bMarch - cMarch;
    if (discMarch < 0.0) {
        discard;
    }

    float sqrtMarch = sqrt(discMarch);
    float tExitMarch = -bMarch + sqrtMarch;
    if (tExitMarch <= 0.0) {
        discard;
    }

    float tEntry = max(-bMarch - sqrtMarch, 0.0);
    vec3 p = roL + rdL * tEntry;
    float r0 = length(p);

    // Inside event horizon: pure black void
    if (r0 <= u_eh * 1.005) {
        outFragColor = vec4(0.0, 0.0, 0.0, geomVis);
        return;
    }

    // Exact GR static-observer tetrad null tangent -> conserved E_eff = 1/2 and h = bImpact
    vec3 rHat0 = p / r0;
    float vRad0 = dot(rHat0, rdL);
    float lapseInv = inversesqrt(max(1.0 - u_eh / r0, 0.06));
    vec3 v = rHat0 * vRad0 + (rdL - rHat0 * vRad0) * lapseInv;

    vec3 hVec = cross(p, v);
    float h2 = dot(hVec, hVec);
    float bImpact = sqrt(h2);
    float bCrit = kBCritOverRs * u_eh;

    // Initial Binet acceleration: d²p/dλ² = -1.5 * rs * h² * p / |p|⁵
    float r2 = dot(p, p);
    float invR = inversesqrt(max(r2, 1.0e-4));
    float invR2 = invR * invR;
    vec3 acc = p * (-1.5 * u_eh * h2 * invR2 * invR2 * invR);

    vec3 accumRGB = vec3(0.0);
    float transmittance = 1.0;

    // Lightweight volumetric plasma corona accumulator for edge-on / grazing views
    float slabWeightSum = 0.0;
    float slabOpticalPath = 0.0;
    vec3 slabPosAccum = vec3(0.0);
    vec3 slabVelAccum = vec3(0.0);

    bool hitHorizon = false;
    int diskCrossings = 0;
    float rMin = r0;
    float marchEscapeR2 = (marchR * 1.12) * (marchR * 1.12);
    float diskEscapeMinR2 = (u_do * 1.18) * (u_do * 1.18);

    for (int i = 0; i < kMaxGeodesicSteps; ++i) {
        if (i >= maxSteps || transmittance < 0.015) {
            break;
        }

        float rCur = sqrt(r2);
        rMin = min(rMin, rCur);

        // Curvature-matched quadratic step law (1/r⁴ geodesic curvature):
        // fine steps around photon sphere (1.5 * rs), rapid traversal across outer space
        float dr = max(rCur - u_eh, 0.12 * u_eh);
        float outboundBoost = (dot(p, v) > 0.0 && rCur > 2.35 * u_eh) ? 1.35 : 1.0;
        float ds = stepScale * outboundBoost * min(4.8 * u_eh, 0.24 * u_eh + 0.16 * (dr * dr) / u_eh);
        float dLambda = ds / max(length(v), 1.0);

        // Symplectic Velocity-Verlet step (conserves angular momentum & effective potential)
        vec3 pNext = p + v * dLambda + (0.5 * dLambda * dLambda) * acc;
        float rNext2 = dot(pNext, pNext);
        float invRNext = inversesqrt(max(rNext2, 1.0e-4));
        float invRNext2 = invRNext * invRNext;
        vec3 accNext = pNext * (-1.5 * u_eh * h2 * invRNext2 * invRNext2 * invRNext);
        vec3 vNext = v + 0.5 * dLambda * (acc + accNext);

        // Sub-step closest approach check against the event horizon sphere
        vec3 seg = pNext - p;
        float segLen2 = max(dot(seg, seg), 1.0e-6);
        float tSegClosest = clamp(-dot(p, seg) / segLen2, 0.0, 1.0);
        vec3 pSegClosest = p + seg * tSegClosest;
        float rSegMin2 = dot(pSegClosest, pSegClosest);
        rMin = min(rMin, sqrt(rSegMin2));

        bool capturedThisStep = (rNext2 <= u_eh * u_eh) || (rSegMin2 <= u_eh * u_eh * 1.004);
        vec3 pEnd = capturedThisStep ? pSegClosest : pNext;
        vec3 vEnd = capturedThisStep ? mix(v, vNext, tSegClosest) : vNext;

        // 1. Exact equatorial midplane (y = 0) intersection -> front disk + upper & lower lensed arches
        if (p.y * pEnd.y <= 0.0 && diskCrossings < maxCrossings) {
            float denomY = p.y - pEnd.y;
            float tau = (abs(denomY) > 1.0e-6) ? clamp(p.y / denomY, 0.0, 1.0) : 0.5;
            vec3 hitPos = mix(p, pEnd, tau);
            vec3 hitVel = mix(v, vEnd, tau);
            float rHit = length(hitPos.xz);

            if (rHit > rInnerEff * 0.96 && rHit < u_do * 1.04) {
                vec3 sampleE;
                float sampleA;
                sampleAccretionDisk(hitPos, hitVel, u_eh, rInnerEff, u_do,
                                    spin, u_time, seedOffset, maxOctaves, lensQuality,
                                    sampleE, sampleA);

                vec3 hitDir = normalize(hitVel);
                float sheetWeight = smoothstep(0.004, 0.028, abs(hitDir.y));
                // Far-hemisphere lensed caustic boost for both upper and lower secondary arches
                bool isBackLensed = (dot(hitPos.xz, roL.xz) < 0.0) || (diskCrossings >= 1);
                float lensedBoost = isBackLensed
                                        ? mix(1.16, 1.38, smoothstep(u_do * 0.70, rInnerEff, rHit))
                                        : 1.0;

                accumRGB += transmittance * sampleE * sheetWeight * lensedBoost;
                transmittance *= (1.0 - clamp(sampleA * sheetWeight, 0.0, 0.94));
                ++diskCrossings;
            }
        }

        // 2. Pure-ALU volumetric vertical plasma envelope for edge-on thickness & warm disk corona
        vec3 midP = 0.5 * (p + pEnd);
        float rMid = length(midP.xz);
        if (rMid > rInnerEff * 0.94 && rMid < u_do * 1.05) {
            float rMidNorm = clamp((rMid - rInnerEff) / max(u_do - rInnerEff, 1.0), 0.0, 1.0);
            float halfThick = u_eh * (0.16 + 0.52 * rMidNorm);
            float absY = abs(midP.y);
            if (absY < halfThick * 2.4) {
                float vertProfile = exp(-(absY * absY) / max(halfThick * halfThick, 1.0e-3));
                float radProfile = smoothstep(rInnerEff * 0.94, rInnerEff * 1.08, rMid) *
                                   (1.0 - smoothstep(u_do * 0.55, u_do * 1.05, rMid));
                float segLen = sqrt(segLen2);
                vec3 midDir = normalize(0.5 * (v + vEnd));
                // Stronger contribution when ray skims edge-on through the equatorial slab
                float edgeFactor = mix(1.65, 0.22, smoothstep(0.006, 0.065, abs(midDir.y)));
                float stepW = vertProfile * radProfile * (segLen / max(halfThick * 2.6, 1.0)) *
                              edgeFactor * transmittance;
                slabOpticalPath += stepW;
                slabWeightSum += stepW;
                slabPosAccum += midP * stepW;
                slabVelAccum += midDir * stepW;
            }
        }

        if (capturedThisStep) {
            hitHorizon = true;
            break;
        }

        p = pNext;
        v = vNext;
        r2 = rNext2;
        acc = accNext;

        // Safe escape: only break once outbound AND past outer disk AND no longer converging toward y=0
        if (dot(p, v) > 0.0 && r2 > diskEscapeMinR2 && (p.y * v.y >= 0.0 || r2 > marchEscapeR2)) {
            break;
        }
    }

    // Outbound asymptotic plane continuation: if an extreme photon-sphere-grazing ray finished
    // maxSteps after periapsis while still heading toward y=0, complete the back-arch crossing
    if (!hitHorizon && diskCrossings < maxCrossings && transmittance > 0.02 &&
        r2 > (u_eh * 1.56) * (u_eh * 1.56) && dot(p, v) > 0.0 && p.y * v.y < 0.0 &&
        abs(v.y) > 1.0e-5) {
        float tRem = -p.y / v.y;
        if (tRem > 0.0) {
            vec3 hitPos = p + v * tRem;
            float rHit = length(hitPos.xz);
            if (rHit > rInnerEff * 0.96 && rHit < u_do * 1.04) {
                vec3 sampleE;
                float sampleA;
                sampleAccretionDisk(hitPos, v, u_eh, rInnerEff, u_do,
                                    spin, u_time, seedOffset, maxOctaves, lensQuality,
                                    sampleE, sampleA);
                vec3 hitDir = normalize(v);
                float sheetWeight = smoothstep(0.004, 0.028, abs(hitDir.y));
                float lensedBoost = mix(1.16, 1.38, smoothstep(u_do * 0.70, rInnerEff, rHit));
                accumRGB += transmittance * sampleE * sheetWeight * lensedBoost;
                transmittance *= (1.0 - clamp(sampleA * sheetWeight, 0.0, 0.94));
                ++diskCrossings;
            }
        }
    }

    // Single deferred texture/Doppler evaluation for the accumulated volumetric plasma envelope
    if (slabWeightSum > 1.0e-3 && transmittance > 0.02) {
        vec3 avgSlabPos = slabPosAccum / slabWeightSum;
        vec3 avgSlabVel = slabVelAccum / max(length(slabVelAccum), 1.0e-4);
        vec3 volE;
        float volA;
        int volOctaves = max(2, maxOctaves - 1);
        sampleAccretionDisk(avgSlabPos, avgSlabVel, u_eh, rInnerEff, u_do,
                            spin, u_time, seedOffset + 7.1, volOctaves, lensQuality,
                            volE, volA);
        float slabStrength = clamp(slabOpticalPath, 0.0, 1.35);
        accumRGB += transmittance * volE * slabStrength * 0.82;
        transmittance *= (1.0 - clamp(volA * slabStrength * 0.65, 0.0, 0.88));
    }

    // Analytical sub-pixel anti-aliased shadow silhouette & razor-sharp Photon Ring at bCrit
    bool approachingHemisphere = (dot(roL, rdL) < 0.0);
    float shadowEdgeAA = max(pixelWorldWidth * 0.90, u_eh * 0.020) * lensSmooth;
    float shadowMask = 0.0;
    if (hitHorizon) {
        shadowMask = 1.0;
    } else if (approachingHemisphere && r0 > u_eh * 1.55) {
        // Smooth sub-pixel rim between captured and grazing geodesics
        shadowMask = smoothstep(bCrit + shadowEdgeAA * 0.45, bCrit - shadowEdgeAA * 0.55, bImpact);
    }

    // Photon Ring (n >= 1 critical curve hugging the outer edge of the shadow silhouette)
    vec3 closestUnbent = roL - rdL * dot(roL, rdL);
    vec3 photonRGB = vec3(0.0);
    if (approachingHemisphere) {
        float ringWidth = max(u_eh * 0.038, pixelWorldWidth * 1.15) * lensSmooth;
        float ringCenter = bCrit + ringWidth * 0.55;
        float dRing = (bImpact - ringCenter) / ringWidth;
        // Zero inside deep shadow, razor-sharp C-infinity smooth peak right on the shadow rim
        float outsideShadow = smoothstep(bCrit - ringWidth * 0.45, bCrit + ringWidth * 0.30, bImpact);
        float primaryRing = exp(-dRing * dRing * 1.75) * outsideShadow;

        // Soft relativistic inner photon halo + Doppler spin asymmetry around the shadow rim
        float innerHalo = exp(-max(bImpact - bCrit, 0.0) / (u_eh * 0.44)) * outsideShadow * 0.36;
        float spinAlign = spinSign * (hVec.y / max(bImpact, 1.0e-3));
        float ringDoppler = mix(0.65, 1.48, clamp(0.5 + 0.5 * spinAlign, 0.0, 1.0));

        vec3 ringTint = mix(vec3(1.00, 0.82, 0.48), vec3(1.00, 0.98, 0.92),
                            clamp(0.45 + 0.45 * spinAlign, 0.0, 1.0));
        // Photon ring sits behind the front accretion disk (attenuated smoothly by transmittance)
        photonRGB = ringTint * (primaryRing * 2.25 + innerHalo) * ringDoppler * transmittance;

        // Restrained disk-aligned anamorphic optical streak outside the shadow on Medium..Ultra
        if (lensQuality > 0.40) {
            float eqAlign = exp(-abs(closestUnbent.y) / max(u_eh * 0.62, 1.0));
            float horizSpan = exp(-abs(length(closestUnbent.xz) - bCrit) / max(u_do * 0.62, 1.0));
            vec3 anamorphicTint = vec3(0.60, 0.82, 1.00);
            photonRGB += anamorphicTint * (eqAlign * horizSpan * 0.16 * lensQuality * outsideShadow);
        }
    }

    // Distance-adapted exposure keeps close-up flybys rich in filament detail without whiteout
    float closePull = 1.0 - smoothstep(u_eh * 3.5, u_do * 2.4, camDist);
    float exposure = mix(1.08, 0.78, closePull);

    vec3 totalHDR = (accumRGB + photonRGB) * exposure;
    vec3 tonemapped = filmicAccretionTonemap(totalHDR) * geomVis;

    // Soft outer shell fade guarantees zero visible bounding-sphere seam against lensed skybox
    float rayPerp = length(closestUnbent);
    float outerFade = smoothstep(shellR * 0.98, shellR * 0.72, rayPerp);

    float diskOpacity = clamp(1.0 - transmittance, 0.0, 1.0);
    float occlusionAlpha = max(shadowMask, diskOpacity) * outerFade * geomVis;
    float peakEmission = max(tonemapped.r, max(tonemapped.g, tonemapped.b)) * outerFade;
    float outA = clamp(max(occlusionAlpha, peakEmission), 0.0, 1.0);

    if (outA < 0.003) {
        discard;
    }

    // Exact UNORM-safe premultiplied decomposition for BlendMode::Alpha (SRC_ALPHA, 1 - SRC_ALPHA):
    //   framebuffer = srcRGB * outA + lensedSkybox * (1 - outA) = tonemapped + lensedSkybox * (1 - outA)
    vec3 srcRGB = clamp((tonemapped * outerFade) / max(outA, 1.0e-4), 0.0, 1.0);
    outFragColor = vec4(srcRGB * mat.baseColor.rgb, outA);
}
