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
    vec4 materialParams; // x = emissive, y = specular, z = shininess, w = time
} mat;

layout(set = 2, binding = 0) uniform sampler2D uStationTex;

layout(set = 3, binding = 2) uniform StationSurfaceUBO {
    vec4 accentAndSeed;  // rgb = faction/type accent, w = layoutSeed
    vec4 panelAndLod;    // x = panelScale, y = lodDetail [0..1], z = emissiveBoost, w = time
} st;

float hash21(vec2 p) {
    uvec2 q = uvec2(ivec2(floor(p))) * uvec2(1597334673u, 3812015801u);
    uint h = (q.x ^ q.y) * 1597334673u;
    return float(h) * (1.0 / 4294967295.0);
}

vec3 triplanarSample(vec3 pos, vec3 n, float scale) {
    vec3 an = abs(n);
    an = max(an, vec3(1e-4));
    an /= (an.x + an.y + an.z);
    vec3 px = texture(uStationTex, pos.yz * scale + 0.5).rgb;
    vec3 py = texture(uStationTex, pos.xz * scale + 0.5).rgb;
    vec3 pz = texture(uStationTex, pos.xy * scale + 0.5).rgb;
    return px * an.x + py * an.y + pz * an.z;
}

float distAtten(float dist, float range, float attenuation) {
    if (range < 1e-4) {
        return 0.0;
    }
    float t = dist / range;
    if (t >= 1.0) {
        return 0.0;
    }
    float fall = 1.0 - t;
    float a = fall * fall;
    if (attenuation > 1.0) {
        a *= fall;
    }
    if (attenuation > 2.0) {
        a *= fall;
    }
    return a;
}

float coneFactor(float cosTheta, float cosInner, float cosOuter) {
    if (cosTheta >= cosInner) {
        return 1.0;
    }
    if (cosTheta <= cosOuter) {
        return 0.0;
    }
    float x = (cosTheta - cosOuter) / max(cosInner - cosOuter, 1e-5);
    return x * x * (3.0 - 2.0 * x);
}

vec3 evalDynamicLights(vec3 N, vec3 V, vec3 albedo, float specular, float shininess) {
    vec3 sum = vec3(0.0);
    int count = clamp(int(scene.lightMeta.x + 0.5), 0, 8);
    for (int i = 0; i < count; ++i) {
        GpuLight L = scene.lights[i];
        if (L.coneType.w < 0.5) {
            continue;
        }
        float typeId = L.coneType.z;
        vec3 lightColor = L.colorRange.rgb * L.posDirIntensity.w;
        vec3 ldir;
        float atten = 1.0;

        if (typeId < 0.5) {
            ldir = normalize(-L.posDirIntensity.xyz);
        } else {
            vec3 toLight = L.posDirIntensity.xyz - inWorldPos;
            float dist = length(toLight);
            if (dist < 1e-5) {
                continue;
            }
            ldir = toLight / dist;
            atten = distAtten(dist, L.colorRange.w, L.dirAtten.w);
            if (typeId > 1.5) {
                float cosTheta = dot(-ldir, normalize(L.dirAtten.xyz));
                atten *= coneFactor(cosTheta, L.coneType.x, L.coneType.y);
            }
        }
        if (atten <= 1e-5) {
            continue;
        }
        float ndotl = max(dot(N, ldir), 0.0);
        float spec = 0.0;
        if (ndotl > 0.0) {
            vec3 H = normalize(ldir + V);
            spec = pow(max(dot(N, H), 0.0), max(shininess, 1.0)) * specular;
        }
        sum += (albedo * ndotl + vec3(spec)) * lightColor * atten;
    }
    return sum;
}

vec3 shadePbrLit(vec3 N, vec3 V, vec3 albedo, float specStr, float shiny, float metalness) {
    vec3 L = normalize(scene.lightPosIntensity.xyz - inWorldPos);
    vec3 H = normalize(L + V);
    float ndotl = max(dot(N, L), 0.0);
    float ndotv = clamp(dot(N, V), 0.0, 1.0);
    float fres = pow(1.0 - ndotv, 3.0);

    float spec = 0.0;
    if (ndotl > 0.0) {
        spec = pow(max(dot(N, H), 0.0), max(shiny, 8.0)) * specStr;
    }

    vec3 lightColor = scene.lightColorTime.rgb * scene.lightPosIntensity.w;
    vec3 ambient = scene.ambientColorIntensity.rgb * scene.ambientColorIntensity.w;

    // Grazing solar Fresnel rim keeps huge station silhouettes crisp against deep space
    float backlit = smoothstep(-0.20, 0.90, dot(-V, L));
    vec3 solarRim = mix(albedo, vec3(1.0), 0.48) * lightColor * fres *
                    (0.14 + 0.34 * backlit) * (0.45 + 0.55 * metalness);

    vec3 lit = albedo * (ambient + lightColor * ndotl) + lightColor * spec + solarRim;

    // Secondary companion star in binary systems
    if (scene.secondaryPosIntensity.w > 1.0e-4) {
        vec3 L2 = normalize(scene.secondaryPosIntensity.xyz - inWorldPos);
        float ndotl2 = max(dot(N, L2), 0.0);
        vec3 secCol = scene.secondaryColorPad.rgb * scene.secondaryPosIntensity.w;
        float spec2 = 0.0;
        if (ndotl2 > 0.0) {
            vec3 H2 = normalize(L2 + V);
            spec2 = pow(max(dot(N, H2), 0.0), max(shiny, 8.0)) * specStr;
        }
        float backlit2 = smoothstep(-0.20, 0.90, dot(-V, L2));
        vec3 secRim = mix(albedo, vec3(1.0), 0.45) * secCol * fres *
                      (0.10 + 0.26 * backlit2) * (0.45 + 0.55 * metalness);
        lit += albedo * (secCol * ndotl2) + secCol * spec2 + secRim;
    }

    // Cosmic sky-bounce so the shadow side of mega-stations remains structurally readable
    if (scene.skyBounceDirIntensity.w > 1.0e-4) {
        vec3 bounceL = normalize(-scene.skyBounceDirIntensity.xyz);
        float bounceNdotL = 0.32 + 0.68 * max(dot(N, bounceL), 0.0);
        vec3 bounceCol = scene.skyBounceColorPad.rgb * scene.skyBounceDirIntensity.w;
        lit += albedo * bounceCol * bounceNdotL +
               mix(albedo, bounceCol, 0.55) * bounceCol * fres * 0.42;
    }

    lit += evalDynamicLights(N, V, albedo, specStr, shiny);
    return lit;
}

void main() {
    float panelScale = max(st.panelAndLod.x, 0.25);
    float lodDetail = clamp(st.panelAndLod.y, 0.0, 1.0);
    float emissiveBoost = max(st.panelAndLod.z, 0.2);
    float time = st.panelAndLod.w;
    float seed = st.accentAndSeed.w;
    vec3 accent = st.accentAndSeed.rgb;

    vec3 N = normalize(inWorldNormal);
    vec3 V = normalize(scene.cameraPosPad.xyz - inWorldPos);

    // Vertex alpha encodes per-subpart material role (opaque Reversed-Z render pass):
    // > 0.90 : Armored hull plates & structural ribs
    // 0.72..0.90 : Habitat observation window belts (procedural lit cabins)
    // 0.52..0.72 : Docking guidance beacons & reactor energy conduits (pulsing emissive)
    // <= 0.52 : Photovoltaic solar array cells
    float matTag = inColor.a;

    if (matTag > 0.52 && matTag <= 0.72) {
        // Docking bay approach beacons & reactor slits (readable even on shadow side)
        float wave = 0.62 + 0.38 * sin(time * 3.8 + dot(inLocalPos, vec3(3.1, 5.2, 3.1)) + seed);
        vec3 beaconCol = mix(inColor.rgb, accent, 0.35) * (1.55 + 0.85 * wave) * emissiveBoost;
        outFragColor = vec4(beaconCol, 1.0);
        return;
    }

    if (matTag > 0.72 && matTag <= 0.90) {
        // Procedural multi-story habitat window belt
        float angle = atan(inLocalPos.z, inLocalPos.x);
        vec2 winUv = vec2(angle * 7.639437, inLocalPos.y * 18.0); // ~48 cols around circumference
        vec2 cellId = floor(winUv);
        vec2 cellF = fract(winUv);

        // Recessed window frame borders
        float paneX = step(0.16, cellF.x) * step(cellF.x, 0.84);
        float paneY = step(0.24, cellF.y) * step(cellF.y, 0.76);
        float paneMask = paneX * paneY;

        float rnd = hash21(cellId + vec2(seed * 0.13, seed * 0.29));
        float isLit = step(0.26, rnd); // ~74% of cabins lit for living-city feel
        float warmOrCool = hash21(cellId * 1.7 + vec2(11.3, 4.7));
        vec3 warmWin = vec3(1.00, 0.84, 0.56);
        vec3 coolWin = mix(vec3(0.76, 0.94, 1.00), accent, 0.30);
        vec3 winColor = mix(warmWin, coolWin, smoothstep(0.35, 0.75, warmOrCool));
        float brightness = (0.75 + 0.55 * hash21(cellId + vec2(3.1, 9.2))) * emissiveBoost;

        vec3 bulkhead = inColor.rgb * 0.22;
        vec3 litBulkhead = shadePbrLit(N, V, bulkhead, 0.35, 32.0, 0.65);
        vec3 emissiveWin = winColor * (1.45 * brightness) * paneMask * isLit;
        outFragColor = vec4(litBulkhead + emissiveWin, 1.0);
        return;
    }

    if (matTag <= 0.52) {
        // Photovoltaic solar array cells
        vec2 cellUv = inLocalPos.xz * (panelScale * 6.5);
        vec2 cf = abs(fract(cellUv) - 0.5);
        float gridLine = smoothstep(0.43, 0.48, max(cf.x, cf.y));
        float busBar = smoothstep(0.45, 0.49, abs(fract(inLocalPos.x * panelScale * 1.6) - 0.5));

        vec3 silicon = mix(vec3(0.06, 0.13, 0.28), inColor.rgb * 0.55, 0.45);
        silicon = mix(silicon, vec3(0.62, 0.72, 0.84), gridLine * 0.45);
        silicon = mix(silicon, vec3(0.88, 0.74, 0.42), busBar * 0.65);

        vec3 litSolar = shadePbrLit(N, V, silicon, 0.95, 72.0, 0.85);
        outFragColor = vec4(litSolar, 1.0);
        return;
    }

    // Standard armored metallic hull plates + procedural seams, per-plate contrast & micro-detail
    vec3 texDetail = triplanarSample(inLocalPos, N, panelScale * 0.45);

    vec3 pCoord = inLocalPos * (panelScale * 1.45);
    vec3 pCell = floor(pCoord);
    vec3 pFrac = abs(fract(pCoord) - 0.5);
    float seam = smoothstep(0.44, 0.49, max(pFrac.x, max(pFrac.y, pFrac.z)));

    // Per-plate tonal variation (titanium / brushed gunmetal plate contrast)
    float plateTone = 0.84 + 0.30 * hash21(pCell.xz + vec2(pCell.y * 7.3 + seed * 0.07, 3.1));

    // Subtle micro-greeble pass on High/Ultra LOD
    float micro = 1.0;
    if (lodDetail > 0.35) {
        vec3 texFine = triplanarSample(inLocalPos, N, panelScale * 1.65);
        micro = mix(1.0, 0.82 + 0.36 * texFine.r, lodDetail * 0.65);
    }

    vec3 baseHull = inColor.rgb * mat.baseColor.rgb;
    vec3 albedo = baseHull * (0.64 + 0.48 * texDetail) * plateTone * micro;
    albedo *= mix(1.0, 0.46, seam);

    // Subtle roughness/specular variation per plate & seam
    float metalness = clamp(0.48 + 0.35 * texDetail.b - 0.25 * seam, 0.15, 0.92);
    float specStr = mat.materialParams.y * (0.45 + 0.75 * metalness) * (1.0 - seam * 0.65);
    float shiny = mix(24.0, 68.0, metalness);

    vec3 lit = shadePbrLit(N, V, albedo, specStr, shiny, metalness);
    outFragColor = vec4(lit, 1.0);
}
