#version 450

layout(location = 0) in vec3 inWorldPos;
layout(location = 1) in vec3 inWorldNormal;
layout(location = 2) in vec3 inLocalPos;
layout(location = 3) in vec4 inColor;

layout(location = 0) out vec4 outFragColor;

layout(set = 3, binding = 0) uniform SceneFragmentUBO {
    vec4 lightPosIntensity;
    vec4 lightColorTime;        // rgb = star color, w = scene time
    vec4 ambientColorIntensity;
    vec4 cameraPosPad;          // xyz = camera pos (0,0,0 in camera-relative space)
} scene;

layout(set = 3, binding = 1) uniform MaterialFragmentUBO {
    vec4 baseColor;
    vec4 materialParams;        // x = emissive, y = specular, z = shininess, w = time
} mat;

float hash3(vec3 p) {
    p = fract(p * vec3(443.8975, 397.2973, 491.1871));
    p += dot(p.zxy, p.yxz + 19.19);
    return fract(p.x * p.y * p.z);
}

float noise3(vec3 p) {
    vec3 i = floor(p);
    vec3 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);

    float n000 = hash3(i + vec3(0, 0, 0));
    float n100 = hash3(i + vec3(1, 0, 0));
    float n010 = hash3(i + vec3(0, 1, 0));
    float n110 = hash3(i + vec3(1, 1, 0));
    float n001 = hash3(i + vec3(0, 0, 1));
    float n101 = hash3(i + vec3(1, 0, 1));
    float n011 = hash3(i + vec3(0, 1, 1));
    float n111 = hash3(i + vec3(1, 1, 1));

    float nx00 = mix(n000, n100, f.x);
    float nx10 = mix(n010, n110, f.x);
    float nx01 = mix(n001, n101, f.x);
    float nx11 = mix(n011, n111, f.x);
    float nxy0 = mix(nx00, nx10, f.y);
    float nxy1 = mix(nx01, nx11, f.y);
    return mix(nxy0, nxy1, f.z);
}

// Bounded 4-octave 3D FBM for solar convection granules
float fbm3(vec3 p) {
    float v = 0.0;
    float a = 0.5;
    for (int i = 0; i < 4; ++i) {
        v += a * noise3(p);
        p = p * 2.04 + vec3(13.7, -9.2, 5.4);
        a *= 0.5;
    }
    return v;
}

void main() {
    float t = scene.lightColorTime.w;
    vec3 p = normalize(inLocalPos) * 4.2;

    // Animated domain-warped solar plasma
    vec3 warp = vec3(
        fbm3(p + vec3(t * 0.14, 0.0, -t * 0.11)),
        fbm3(p + vec3(4.1, t * 0.12, 2.7)),
        fbm3(p + vec3(-3.3, 1.9, t * 0.15))
    );
    float plasma = fbm3(p + warp * 1.45 - vec3(0.0, t * 0.18, 0.0));

    vec3 deepSpot = vec3(0.85, 0.22, 0.04);
    vec3 midGold  = vec3(1.00, 0.68, 0.18);
    vec3 hotCore  = vec3(1.00, 0.97, 0.85);

    vec3 col = mix(deepSpot, midGold, smoothstep(0.25, 0.58, plasma));
    col = mix(col, hotCore, smoothstep(0.58, 0.86, plasma));

    // Fresnel limb glow
    vec3 N = normalize(inWorldNormal);
    vec3 V = normalize(scene.cameraPosPad.xyz - inWorldPos);
    float fresnel = pow(1.0 - max(dot(N, V), 0.0), 2.4);
    col += vec3(1.0, 0.55, 0.15) * fresnel * 0.85;

    float boost = max(1.0, 1.0 + mat.materialParams.x * 0.35);
    outFragColor = vec4(col * mat.baseColor.rgb * boost, 1.0);
}
