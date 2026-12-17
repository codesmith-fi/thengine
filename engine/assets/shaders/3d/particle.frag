#version 450

layout(location = 0) in vec3 inWorldPos;
layout(location = 1) in vec3 inWorldNormal;
layout(location = 2) in vec3 inLocalPos;
layout(location = 3) in vec4 inColor;

layout(location = 0) out vec4 outFragColor;

layout(set = 3, binding = 0) uniform SceneFragmentUBO {
    vec4 lightPosIntensity;
    vec4 lightColorTime;
    vec4 ambientColorIntensity;
    vec4 cameraPosPad;
} scene;

layout(set = 3, binding = 1) uniform MaterialFragmentUBO {
    vec4 baseColor;
    vec4 materialParams; // x = emissive, y/z unused, w = time
} mat;

void main() {
    // Soft radial glow from quad localPos.xy in [-1, 1] (no FBM / no texture).
    float radial = clamp(1.0 - length(inLocalPos.xy), 0.0, 1.0);
    float soft = radial * radial * (3.0 - 2.0 * radial); // smoothstep-ish falloff

    // Chase-cam near fade: afterburner / thruster billboards that skim the lens
    // must not fill a frame with additive white (clip.w ≈ 0).
    float viewDist = length(inWorldPos);
    float nearFade = smoothstep(4.0, 18.0, viewDist);
    float angProxy = length(inLocalPos.xy) / max(viewDist, 0.25);
    const float kMaxQuadNdc = 0.045;
    float ndcFade = (angProxy > kMaxQuadNdc)
                        ? ((kMaxQuadNdc / angProxy) * (kMaxQuadNdc / angProxy))
                        : 1.0;
    float gate = nearFade * ndcFade;
    if (gate < 0.01) {
        discard;
    }

    vec3 rgb = inColor.rgb * mat.baseColor.rgb;
    float alpha = inColor.a * mat.baseColor.a * soft * gate;
    float emissive = mat.materialParams.x;
    outFragColor = vec4(rgb * (1.0 + emissive) * gate, alpha);

    if (outFragColor.a < 0.01) {
        discard;
    }
}
