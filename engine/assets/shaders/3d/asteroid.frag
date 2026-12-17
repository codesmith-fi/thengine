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
    vec4 baseColor;             // rgb = per-instance rock/metal colorTint
    vec4 materialParams;        // x = emissive, y = specular, z = shininess, w = pad
} mat;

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

void main() {
    // 3-octave rocky/metallic surface detail in object space
    vec3 p = inLocalPos * 4.5;
    float rock = 0.55 * perlin3D(p)
               + 0.30 * perlin3D(p * 2.15 + vec3(4.1, -2.7, 6.3))
               + 0.15 * perlin3D(p * 4.40 + vec3(-7.2, 5.1, -3.9));

    vec3 N = normalize(inWorldNormal);
    vec3 L = normalize(scene.lightPosIntensity.xyz - inWorldPos);
    vec3 V = normalize(scene.cameraPosPad.xyz - inWorldPos);
    vec3 H = normalize(L + V);

    // Harsh deep-space terminator (no atmosphere -> crisp shadow transition)
    float ndotl = max(dot(N, L), 0.0);
    float spec = 0.0;
    if (ndotl > 0.0) {
        float metalMask = smoothstep(0.58, 0.82, rock);
        spec = pow(max(dot(N, H), 0.0), max(mat.materialParams.z, 16.0)) *
               mat.materialParams.y * (0.25 + 0.75 * metalMask);
    }

    vec3 albedo = inColor.rgb * mat.baseColor.rgb * (0.62 + 0.76 * rock);
    vec3 starLight = scene.lightColorTime.rgb * scene.lightPosIntensity.w;
    vec3 ambient = scene.ambientColorIntensity.rgb * scene.ambientColorIntensity.w * 0.12;

    vec3 finalCol = albedo * (ambient + starLight * ndotl) + starLight * spec;
    outFragColor = vec4(finalCol, 1.0);
}
