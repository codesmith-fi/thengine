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
    vec4 baseColor;             // rgb = gas giant palette atmosphereColor, a = opacity scale
    vec4 materialParams;        // x = glowIntensity, y/z/w = pad
} mat;

void main() {
    vec3 N = normalize(inWorldNormal);
    vec3 V = normalize(scene.cameraPosPad.xyz - inWorldPos);
    vec3 L = normalize(scene.lightPosIntensity.xyz - inWorldPos);

    float ndotv = max(dot(N, V), 0.0);
    float ndotl = dot(N, L);

    // Thick gas-giant upper haze shell at 1.085 * R: peaks cleanly near limb, fades to 0 at outer edge
    float outerFade = smoothstep(0.0, 0.39, ndotv);
    float fresnel = pow(1.0 - ndotv, 2.3);
    float limbProfile = fresnel * outerFade * 2.6;

    // Soft Mie forward-scattering highlight when viewing limb toward the star
    float cosTheta = dot(-V, L);
    float mieForward = pow(max(cosTheta, 0.0), 5.0) * 0.45;

    float dayMask = smoothstep(-0.22, 0.34, ndotl);
    float terminatorGlow = smoothstep(-0.24, 0.04, ndotl) * (1.0 - smoothstep(0.04, 0.32, ndotl));

    vec3 atmoBase = mat.baseColor.rgb;
    vec3 warmRim = mix(atmoBase, vec3(1.00, 0.54, 0.22), 0.55);
    vec3 scatterCol = mix(atmoBase, warmRim, terminatorGlow * 0.65);

    float intensity = limbProfile * (dayMask * (1.0 + mieForward) + terminatorGlow * 0.38) *
                      max(mat.materialParams.x, 0.5);

    vec3 finalCol = scatterCol * scene.lightColorTime.rgb * intensity;
    float alpha = clamp(intensity * mat.baseColor.a, 0.0, 1.0);
    outFragColor = vec4(finalCol, alpha);
}
