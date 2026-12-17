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
    vec4 cameraPosPad;
} scene;

layout(set = 3, binding = 1) uniform MaterialFragmentUBO {
    vec4 baseColor;
    vec4 materialParams;        // x = emissive/intensity, y/z/w = pad
} mat;

layout(set = 3, binding = 2) uniform StarCoronaUBO {
    vec4 innerColorLimb;        // rgb = inner chromosphere glare, w = limbUvRadius
    vec4 midColorFalloff;       // rgb = mid streamer color, w = radialFalloff
    vec4 outerColorStreamer;    // rgb = outer envelope color, w = streamerSharpness [0..1]
    vec4 animSeedIntensity;     // x = animSpeed, y = seedOffset, z = coronaIntensity, w = prominenceStrength
} corona;

vec2 hash22u(vec2 p) {
    uvec2 q = uvec2(ivec2(floor(p))) * uvec2(1597334673u, 3812015801u);
    q = (q.x ^ q.y) * uvec2(1597334673u, 3812015801u);
    return vec2(q) * (1.0 / 4294967295.0);
}

float noise2(vec2 p) {
    vec2 i = floor(p);
    vec2 f = fract(p);
    vec2 u = f * f * (3.0 - 2.0 * f);
    float a = hash22u(i).x;
    float b = hash22u(i + vec2(1.0, 0.0)).x;
    float c = hash22u(i + vec2(0.0, 1.0)).x;
    float d = hash22u(i + vec2(1.0, 1.0)).x;
    return mix(mix(a, b, u.x), mix(c, d, u.x), u.y);
}

// Bounded 4-octave 2D FBM for coronal streamers and mass-loss plumes
float fbm2(vec2 p) {
    float v = 0.0;
    float a = 0.52;
    mat2 rot = mat2(0.80, 0.60, -0.60, 0.80);
    for (int i = 0; i < 4; ++i) {
        v += a * noise2(p);
        p = rot * p * 2.04 + vec2(5.2, -3.7);
        a *= 0.5;
    }
    return v;
}

void main() {
    vec2 uv = inLocalPos.xy;
    float r = length(uv);
    // Soft gaussian envelope — no hard disc edge (avoids flat white star cookie / half-plane).
    float gauss = exp(-r * r * 2.85);
    if (gauss < 0.002 || r >= 1.05) {
        discard;
    }

    float limbR      = clamp(corona.innerColorLimb.w, 0.16, 0.50);
    float falloff    = max(corona.midColorFalloff.w, 1.5);
    float sharpness  = clamp(corona.outerColorStreamer.w, 0.0, 1.0);
    float animSpeed  = corona.animSeedIntensity.x;
    float seedOff    = corona.animSeedIntensity.y;
    float corGain    = max(corona.animSeedIntensity.z, 0.4);
    float promStr    = clamp(corona.animSeedIntensity.w, 0.0, 1.0);

    float t = scene.lightColorTime.w * animSpeed;
    vec2 dir = (r > 1.0e-4) ? (uv / r) : vec2(1.0, 0.0);
    vec2 seedVec = vec2(seedOff * 0.37, -seedOff * 0.23);

    // Normalized radial distance beyond the 3D star sphere silhouette [0 at limb .. 1 at quad edge]
    float outerSpan = max(1.0 - limbR, 0.25);
    float rOut = max(r - limbR * 0.86, 0.0) / outerSpan;

    // 1. Seamless polar magnetic streamers vs billowing supergiant mass-loss clouds
    float streamerFreq = mix(2.6, 5.4, sharpness);
    float raysCoarse = fbm2(dir * streamerFreq + vec2(rOut * 1.4 - t * 0.20, t * 0.09) + seedVec);
    float raysFine   = fbm2(dir * (streamerFreq * 2.15) + vec2(rOut * 2.3 - t * 0.32, -t * 0.14) - seedVec);

    // Helmet streamer filaments (crisp needles on O/B/A/G stars, soft billowing plumes on Red/Orange Giants)
    vec2 rotDir = vec2(dir.x * 0.866 - dir.y * 0.5, dir.x * 0.5 + dir.y * 0.866);
    float needleNoise = fbm2(rotDir * 11.0 + vec2(-t * 0.18, rOut * 0.9) + seedVec * 1.7);
    float needles = pow(clamp(needleNoise * 1.25, 0.0, 1.0), mix(1.4, 3.2, sharpness));

    float streamerMod = mix(0.68 + 0.62 * mix(raysCoarse, raysFine, 0.42),
                            0.42 + 1.05 * mix(raysFine, needles, 0.55),
                            sharpness);

    // 2. Leaping chromospheric prominences / coronal loops concentrated just outside the stellar limb
    float loopArc = fbm2(dir * 7.5 + vec2(sin(rOut * 8.0 - t * 0.55) * 0.45, cos(t * 0.28)) + seedVec * 2.3);
    float limbShell = exp(-max(r - limbR * 0.95, 0.0) / (limbR * 0.34));
    float prominenceGlow = smoothstep(0.46, 0.82, loopArc) * limbShell * promStr * 0.85;

    // 3. Soft multi-zone radial falloff gated by exp(-r*r) so the billboard never shows a hard rim
    float innerChromosphere = exp(-rOut * (falloff * 1.85));
    float midCorona         = exp(-rOut * falloff) * 0.66;
    float outerEnvelope     = exp(-rOut * (falloff * 0.48)) * mix(0.38, 0.22, sharpness);

    float intensity = (innerChromosphere * (0.85 + 0.40 * streamerMod) +
                       midCorona * streamerMod +
                       outerEnvelope * (0.55 + 0.65 * raysCoarse) +
                       prominenceGlow) * gauss;

    vec3 innerCol = corona.innerColorLimb.rgb;
    vec3 midCol   = corona.midColorFalloff.rgb;
    vec3 outerCol = corona.outerColorStreamer.rgb;

    vec3 col = mix(innerCol, midCol, smoothstep(0.04, 0.36, rOut));
    col = mix(col, outerCol, smoothstep(0.32, 0.82, rOut));

    // Premultiplied HDR emission (BlendMode::AdditivePremultiplied = ONE, ONE):
    // preserves linear streamer & mass-loss plume falloff without SRC_ALPHA squaring
    vec3 outRgb = col * mat.baseColor.rgb * (corGain * mat.baseColor.a * intensity);
    float lum = dot(outRgb, vec3(0.2126, 0.7152, 0.0722));
    outRgb = mix(outRgb, vec3(lum), clamp((lum - 0.85) * 0.35, 0.0, 0.45));
    outRgb = outRgb / (vec3(1.0) + outRgb * 0.28);

    outFragColor = vec4(outRgb, clamp(intensity * mat.baseColor.a, 0.0, 1.0));
}
