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

layout(set = 2, binding = 0) uniform sampler2D uHullDetail;

layout(set = 3, binding = 2) uniform ShipSurfaceUBO {
    vec4 panelSeamWearMetal; // x=panelScale y=seam z=wear w=metalness
    vec4 hueOrganicMicro;    // x=hueShift y=organicBlend z=microDetail w=iridescence
} surface;

float hash21(vec2 p) {
    uvec2 q = uvec2(ivec2(floor(p))) * uvec2(1597334673u, 3812015801u);
    uint h = (q.x ^ q.y) * 1597334673u;
    return float(h) * (1.0 / 4294967295.0);
}

float noise2(vec2 p) {
    vec2 i = floor(p);
    vec2 f = fract(p);
    float a = hash21(i);
    float b = hash21(i + vec2(1.0, 0.0));
    float c = hash21(i + vec2(0.0, 1.0));
    float d = hash21(i + vec2(1.0, 1.0));
    vec2 u = f * f * (3.0 - 2.0 * f);
    return mix(a, b, u.x) + (c - a) * u.y * (1.0 - u.x) + (d - b) * u.x * u.y;
}

float fbm2(vec2 p) {
    float v = 0.0;
    float a = 0.5;
    for (int i = 0; i < 4; ++i) {
        v += a * noise2(p);
        p = p * 2.13 + vec2(17.1, 9.7);
        a *= 0.5;
    }
    return v;
}

vec3 triplanarSample(vec3 pos, vec3 n) {
    vec3 an = abs(n);
    an = max(an, vec3(1e-4));
    an /= (an.x + an.y + an.z);
    vec3 px = texture(uHullDetail, pos.yz * 0.18 + 0.5).rgb;
    vec3 py = texture(uHullDetail, pos.xz * 0.18 + 0.5).rgb;
    vec3 pz = texture(uHullDetail, pos.xy * 0.18 + 0.5).rgb;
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

void main() {
    float panelScale = max(surface.panelSeamWearMetal.x, 0.5);
    float seamStrength = clamp(surface.panelSeamWearMetal.y, 0.0, 1.0);
    float wearAmount = clamp(surface.panelSeamWearMetal.z, 0.0, 1.0);
    float metalness = clamp(surface.panelSeamWearMetal.w, 0.0, 1.0);
    float hueShift = clamp(surface.hueOrganicMicro.x, -1.0, 1.0);
    float organic = clamp(surface.hueOrganicMicro.y, 0.0, 1.0);
    float micro = clamp(surface.hueOrganicMicro.z, 0.0, 1.0);
    float iridescence = clamp(surface.hueOrganicMicro.w, 0.0, 1.0);

    vec3 N = normalize(inWorldNormal);
    vec3 detail = triplanarSample(inLocalPos, N);

    vec3 gp = abs(fract(inLocalPos * panelScale) - 0.5);
    float seam = 1.0 - smoothstep(0.42, 0.49, max(gp.x, max(gp.y, gp.z)));
    float rivet = step(0.47, max(gp.x, gp.z)) * step(gp.y, 0.08);

    float wearNoise = fbm2(inLocalPos.xz * (panelScale * 1.35) + inLocalPos.y * 2.1);
    float wear = wearNoise * wearAmount;
    float veins = fbm2(inLocalPos.xy * (2.4 + micro * 3.0) + inLocalPos.z) *
                  fbm2(inLocalPos.yz * 3.1 + 8.0);
    veins = smoothstep(0.55, 0.85, veins) * organic;

    float microScratch = noise2(inLocalPos.xz * (18.0 + micro * 40.0)) * micro;

    vec3 metalAlbedo = inColor.rgb * mat.baseColor.rgb * (0.62 + 0.48 * detail);
    metalAlbedo *= mix(1.0, 0.48, seam * seamStrength);
    metalAlbedo *= (1.0 - wear * 0.62);
    metalAlbedo = mix(metalAlbedo, metalAlbedo * vec3(1.15, 0.92, 0.78), rivet * 0.35);
    metalAlbedo *= (1.0 - microScratch * 0.22);

    vec3 organicAlbedo = mix(metalAlbedo, metalAlbedo * vec3(0.55, 0.85, 1.05), 0.55);
    organicAlbedo = mix(organicAlbedo, vec3(0.35, 0.75, 0.95), veins * 0.45);
    vec3 albedo = mix(metalAlbedo, organicAlbedo, organic);

    albedo.r = clamp(albedo.r + hueShift * 0.05, 0.0, 1.6);
    albedo.b = clamp(albedo.b - hueShift * 0.035, 0.0, 1.6);

    float emissive = mat.materialParams.x;
    if (emissive > 0.0) {
        outFragColor = vec4(albedo * (1.0 + emissive), inColor.a * mat.baseColor.a);
        return;
    }

    vec3 L = normalize(scene.lightPosIntensity.xyz - inWorldPos);
    vec3 V = normalize(scene.cameraPosPad.xyz - inWorldPos);
    vec3 H = normalize(L + V);
    float ndotl = max(dot(N, L), 0.0);
    float ndotv = clamp(dot(N, V), 0.0, 1.0);

    float shiny = mix(mat.materialParams.z, mat.materialParams.z * 1.6, metalness);
    float specStr = mat.materialParams.y * (0.28 + 0.85 * metalness) * (1.0 - organic * 0.35);
    float spec = 0.0;
    float fres = pow(1.0 - ndotv, 3.0);
    if (ndotl > 0.0) {
        spec = pow(max(dot(N, H), 0.0), max(shiny, 8.0)) * specStr;
        vec3 irid = vec3(0.45, 0.75, 1.1) * fres * iridescence * metalness;
        albedo += irid * 0.15;
        spec += fres * iridescence * 0.35;
    }

    vec3 lightColor = scene.lightColorTime.rgb * scene.lightPosIntensity.w;
    vec3 ambient = scene.ambientColorIntensity.rgb * scene.ambientColorIntensity.w;
    float backlit = smoothstep(-0.20, 0.90, dot(-V, L));
    vec3 solarRim = mix(albedo, vec3(1.0), 0.52) * lightColor * fres * (0.16 + 0.38 * backlit) * (0.45 + 0.55 * metalness);

    vec3 lit = albedo * (ambient + lightColor * ndotl) + lightColor * spec + solarRim;

    // Native binary companion star illumination + metallic rim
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
        vec3 secRim = mix(albedo, vec3(1.0), 0.45) * secCol * fres * (0.12 + 0.28 * backlit2) * (0.45 + 0.55 * metalness);
        lit += albedo * (secCol * ndotl2) + secCol * spec2 + secRim;
    }

    // Native hemispheric cosmic sky-bounce for shadow-side hull legibility
    if (scene.skyBounceDirIntensity.w > 1.0e-4) {
        vec3 bounceL = normalize(-scene.skyBounceDirIntensity.xyz);
        float bounceNdotL = 0.30 + 0.70 * max(dot(N, bounceL), 0.0);
        vec3 bounceCol = scene.skyBounceColorPad.rgb * scene.skyBounceDirIntensity.w;
        lit += albedo * bounceCol * bounceNdotL + mix(albedo, bounceCol, 0.55) * bounceCol * fres * 0.45;
    }

    lit += evalDynamicLights(N, V, albedo, specStr, shiny);

    outFragColor = vec4(lit, inColor.a * mat.baseColor.a);
}
