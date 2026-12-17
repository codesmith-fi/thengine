#version 450

layout(location = 0) in vec3 inWorldPos;
layout(location = 1) in vec3 inWorldNormal;
layout(location = 2) in vec3 inLocalPos;
layout(location = 3) in vec4 inColor;

layout(location = 0) out vec4 outFragColor;

layout(set = 3, binding = 0) uniform SceneFragmentUBO {
    vec4 lightPosIntensity;     // xyz = camera-relative star pos, w = intensity
    vec4 lightColorTime;        // rgb = star color, w = scene time
    vec4 ambientColorIntensity;
    vec4 cameraPosPad;          // xyz = camera pos (0,0,0 in camera-relative space)
} scene;

layout(set = 3, binding = 1) uniform MaterialFragmentUBO {
    vec4 baseColor;
    vec4 materialParams;        // x = glowIntensity, y/z/w = pad
} mat;

void main() {
    vec3 N = normalize(inWorldNormal);
    vec3 V = normalize(scene.cameraPosPad.xyz - inWorldPos);
    vec3 L = normalize(scene.lightPosIntensity.xyz - inWorldPos);

    float ndotv = max(dot(N, V), 0.0);
    float ndotl = dot(N, L);

    // Atmosphere shell is at 1.13 * R, enveloping the tall 1.095 * R cumulus towers.
    // Peak Rayleigh glow near the horizon (ndotv ≈ 0.46) and fade smoothly to 0.0 at the outer edge.
    float outerFade = smoothstep(0.0, 0.46, ndotv);
    float fresnel = pow(1.0 - ndotv, 2.5);
    float limbProfile = fresnel * outerFade * 2.8;

    // Day/terminator/night scattering masks (night side stays completely dark)
    float dayMask = smoothstep(-0.18, 0.32, ndotl);
    float sunsetBand = smoothstep(-0.20, 0.02, ndotl) * (1.0 - smoothstep(0.02, 0.28, ndotl));

    vec3 rayleighBlue = vec3(0.20, 0.56, 1.00);
    vec3 sunsetOrange = vec3(1.00, 0.38, 0.10);

    vec3 scatterCol = mix(rayleighBlue, sunsetOrange, sunsetBand * 0.72);
    float intensity = limbProfile * (dayMask + sunsetBand * 0.45) * max(mat.materialParams.x, 0.5);

    vec3 finalCol = scatterCol * mat.baseColor.rgb * scene.lightColorTime.rgb * intensity;
    float alpha = clamp(intensity * mat.baseColor.a, 0.0, 1.0);

    outFragColor = vec4(finalCol, alpha);
}
