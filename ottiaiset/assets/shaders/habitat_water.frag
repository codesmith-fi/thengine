#version 450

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

// Small waves and periodically expanding circular ripples. Local coordinates
// keep all effects anchored to the tank regardless of camera movement.
void main() {
    vec2 p = inLocalPos.xz;
    float t = mat.materialParams.w;
    float shore = 32.0*sin(p.y*.014)+14.0*cos(p.y*.031);
    float depth = clamp((shore-p.x)/115.0,0.0,1.0);
    float wave = sin(p.x*.055+p.y*.031+t*1.7);
    float wave2 = cos(p.x*.027-p.y*.065-t*1.3);
    vec2 slope = vec2(.065*wave+.035*wave2,.04*wave-.075*wave2);
    float rings = 0.0;
    for(int i=0;i<3;++i) {
        float f=float(i);
        float cycle=fract(t*.26+f*.333);
        vec2 delta=p-vec2(-140.0-f*115.0, -135.0+f*128.0);
        float d=length(delta);
        float q=d-cycle*125.0;
        float envelope=exp(-q*q*.013)*sin(cycle*3.14159);
        float ripple=cos(q*.42)*envelope;
        rings+=ripple;
        slope+=delta/max(d,1.0)*ripple*.17;
    }
    vec3 N=normalize(vec3(slope.x,1.0,slope.y));
    vec3 V=normalize(scene.cameraPosPad.xyz-inWorldPos);
    float fresnel=pow(1.0-clamp(abs(dot(N,V)),0.0,1.0),4.0);
    vec3 base=mix(vec3(.20,.57,.53),vec3(.035,.20,.32),depth);
    // Fine, slow, intersecting caustic-like highlights, strongest in shallows.
    float caustic=pow(abs(sin(p.x*.052+p.y*.043+wave2*.6+t*.43)*
                          sin(p.y*.056-p.x*.035+wave*.6-t*.51)),9.0);
    base+=vec3(.16,.27,.25)*caustic*(1.0-depth*.65);
    float foam=(1.0-smoothstep(1.0,7.0,shore-p.x))*(.4+.3*wave2);
    base=mix(base,vec3(.60,.83,.80),foam);
    vec3 L=normalize(scene.lightPosIntensity.xyz-inWorldPos);
    float highlight=pow(max(dot(N,normalize(L+V)),0.0),80.0)*.55;
    vec3 lit=base*(scene.ambientColorIntensity.rgb*scene.ambientColorIntensity.w+.65)
        + vec3(highlight) + evalDynamicLights(N,V,base,.75,75.0);
    lit+=fresnel*vec3(.27,.40,.48)+rings*.07;
    float alpha=mix(.40,.65,depth)+fresnel*.19+foam*.13;
    outFragColor=vec4(clamp(lit,vec3(0),vec3(1)),clamp(alpha,.35,.92));
}
