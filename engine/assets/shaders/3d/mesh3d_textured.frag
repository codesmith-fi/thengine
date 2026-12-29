#version 450

// mesh3d.frag with a base colour texture. inLocalPos.xy is the texture
// coordinate: from skinned_textured.vert, or from mesh3d.vert when a static
// mesh keeps it in Vertex3D::localPos. Keep the lighting in step.

layout(location = 0) in vec3 inWorldPos;
layout(location = 1) in vec3 inWorldNormal;
layout(location = 2) in vec3 inLocalPos;
layout(location = 3) in vec4 inColor;

layout(location = 0) out vec4 outFragColor;

struct GpuLight {
    vec4 posDirIntensity; // Global: dir.xyz+I; Point/Cone: pos.xyz+I
    vec4 colorRange;      // rgb + range
    vec4 dirAtten;        // Cone dir.xyz + attenuation
    vec4 coneType;        // innerCos, outerCos, type, enabled
};

layout(set = 3, binding = 0) uniform SceneFragmentUBO {
    vec4 lightPosIntensity;     // xyz = camera-relative primary star pos, w = intensity
    vec4 lightColorTime;        // rgb = primary star linear color, w = scene time
    vec4 ambientColorIntensity; // rgb = ambient linear color, w = ambient intensity
    vec4 cameraPosPad;          // xyz = camera pos (0,0,0), w = primary sourceRadius
    vec4 lightMeta;             // x = dynamic light count, y = hasSecondary, z = tempNorm, w = secondarySourceRadius
    GpuLight lights[8];
    vec4 secondaryPosIntensity; // xyz = camera-relative secondary star pos, w = secondaryIntensity
    vec4 secondaryColorPad;     // rgb = secondary star linear color, w = primary sourceRadius
    vec4 skyBounceDirIntensity; // xyz = normalized skyBounceDirection, w = skyBounceIntensity
    vec4 skyBounceColorPad;     // rgb = skyBounceColor, w = pad
} scene;

layout(set = 3, binding = 1) uniform MaterialFragmentUBO {
    vec4 baseColor;
    vec4 materialParams; // x = emissive, y = specular, z = shininess, w = time
} mat;

layout(set = 2, binding = 0) uniform sampler2D baseColorTexture;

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
    vec4 albedo = inColor * mat.baseColor * texture(baseColorTexture, inLocalPos.xy);
    float emissive = mat.materialParams.x;

    if (emissive > 0.0) {
        outFragColor = vec4(albedo.rgb * (1.0 + emissive), albedo.a);
        return;
    }

    vec3 N = normalize(inWorldNormal);
    vec3 L = normalize(scene.lightPosIntensity.xyz - inWorldPos);
    vec3 V = normalize(scene.cameraPosPad.xyz - inWorldPos);
    vec3 H = normalize(L + V);

    float shininess = max(mat.materialParams.z, 1.0);
    float specular = mat.materialParams.y;
    float ndotl = max(dot(N, L), 0.0);
    float spec = (ndotl > 0.0) ? (pow(max(dot(N, H), 0.0), shininess) * specular) : 0.0;

    vec3 lightColor = scene.lightColorTime.rgb * scene.lightPosIntensity.w;
    vec3 ambient = scene.ambientColorIntensity.rgb * scene.ambientColorIntensity.w;
    vec3 lit = albedo.rgb * (ambient + lightColor * ndotl) + lightColor * spec;

    // Native binary companion star illumination
    if (scene.secondaryPosIntensity.w > 1.0e-4) {
        vec3 L2 = normalize(scene.secondaryPosIntensity.xyz - inWorldPos);
        float ndotl2 = max(dot(N, L2), 0.0);
        if (ndotl2 > 0.0) {
            vec3 H2 = normalize(L2 + V);
            float spec2 = pow(max(dot(N, H2), 0.0), shininess) * specular;
            vec3 secCol = scene.secondaryColorPad.rgb * scene.secondaryPosIntensity.w;
            lit += albedo.rgb * (secCol * ndotl2) + secCol * spec2;
        }
    }

    // Native hemispheric cosmic / sky-rim bounce
    if (scene.skyBounceDirIntensity.w > 1.0e-4) {
        vec3 bounceL = normalize(-scene.skyBounceDirIntensity.xyz);
        float hemi = 0.35 + 0.65 * max(dot(N, bounceL), 0.0);
        lit += albedo.rgb * scene.skyBounceColorPad.rgb * (scene.skyBounceDirIntensity.w * hemi);
    }

    lit += evalDynamicLights(N, V, albedo.rgb, specular, shininess);
    outFragColor = vec4(lit, albedo.a);
}
