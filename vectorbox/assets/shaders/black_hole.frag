#version 450

// Gargantua accretion + gravitational lensing (SDL3 GPU / Vulkan GLSL).
// Port of the user OpenGL 330 algorithm to the PostProcessBloom fullscreen path:
//  - sampler/UBO set bindings match bloom/gravity_lens
//  - world position reconstructed from screen UV + camera (no GL fragcoord)
//  - background is a mid-capture snapshot of the bloom scene RT (nebula/starfield)

layout(location = 0) in vec2 inUV;
layout(location = 0) out vec4 outFragColor;

layout(set = 2, binding = 0) uniform sampler2D backgroundTex;

// std140: matches PostProcessBloom BlackHoleUniforms
layout(set = 3, binding = 0) uniform BlackHoleParams {
    vec4 hdr0; // resolution.xy, time, pad
    vec4 cam0; // eye.xy, zoom, pad
    vec4 cam1; // cosR, sinR, pad, pad
    vec4 hole0; // worldPos.xy, eventHorizon, photonRing
    vec4 hole1; // diskInner, diskOuter, pad, pad
} params;

vec2 screenToWorld(vec2 uv) {
    vec2 res = max(params.hdr0.xy, vec2(1.0));
    vec2 screen = uv * res;
    vec2 centered = screen - res * 0.5;
    float zoom = max(params.cam0.z, 1.0e-4);
    float cosR = params.cam1.x;
    float sinR = params.cam1.y;
    // Inverse of camera: un-rotate then un-zoom (matches Camera2D::getTransform).
    vec2 unrot = vec2(centered.x * cosR + centered.y * sinR,
                      -centered.x * sinR + centered.y * cosR);
    return params.cam0.xy + unrot / zoom;
}

void main() {
    vec2 uv = inUV;
    vec2 worldPos = screenToWorld(uv);
    vec2 bhPos = params.hole0.xy;
    float u_eventHorizon = max(params.hole0.z, 1.0);
    float u_photonRing = max(params.hole0.w, u_eventHorizon + 1.0);
    float u_diskInner = max(params.hole1.x, u_photonRing);
    float u_diskOuter = max(params.hole1.y, u_diskInner + 1.0);
    float u_time = params.hdr0.z;

    vec2 pos = worldPos - bhPos;
    float r = length(pos);

    // Far from the effect volume: pass through background untouched.
    // Quad scale ~1200 world units in the original; keep a soft outer cut.
    float effectRadius = max(u_diskOuter * 1.35, 600.0);
    if (r > effectRadius) {
        outFragColor = texture(backgroundTex, uv);
        return;
    }

    // 1. Event horizon — perfect black core
    if (r <= u_eventHorizon) {
        outFragColor = vec4(0.0, 0.0, 0.0, 1.0);
        return;
    }

    // 2. Gravitational lensing (Einstein-ring style deflection)
    float delta = r - u_eventHorizon;
    float deflection = (u_photonRing * u_photonRing * 0.45) / max(delta, 1.0);
    vec2 dir = pos / max(r, 1.0e-4);
    vec2 warpedPos = pos + dir * deflection;

    // Sample background with screen-UV warp (original used 0.0008 * world delta)
    vec2 warpOffsetUV = (warpedPos - pos) * 0.0008;
    // Zoom-aware warp so the bend stays visible at different camera scales.
    warpOffsetUV *= clamp(params.cam0.z, 0.35, 2.5);
    vec2 sampleUV = clamp(uv + warpOffsetUV, vec2(0.001), vec2(0.999));
    vec3 spaceColor = texture(backgroundTex, sampleUV).rgb;

    // 3. Photon ring
    float photonDist = abs(r - u_photonRing);
    float photonGlow = smoothstep(3.5, 0.0, photonDist) * 1.8;
    vec3 photonColor = vec3(1.0, 0.96, 0.82) * photonGlow;

    // 4. Accretion disk + Gargantua warped arc
    vec3 diskEmission = vec3(0.0);
    float alpha = 0.0;

    float orbitSpeed = 2.8 / sqrt(max(r * 0.02, 0.1));
    float angle = atan(pos.y, pos.x) + u_time * orbitSpeed;

    float diskProfile = smoothstep(u_diskInner, u_diskInner + 30.0, r) *
                        smoothstep(u_diskOuter, u_diskOuter - 100.0, r);

    if (diskProfile > 0.0) {
        float bands = sin(angle * 10.0 + r * 0.08) * 0.2 +
                      cos(angle * 3.0 - u_time * 1.5) * 0.3 + 0.5;

        float diskZFade = exp(-abs(pos.y) / (r * 0.22 + 10.0));
        float totalDisk = diskProfile * bands * diskZFade;

        float dopplerFactor = clamp(1.0 - (pos.x / max(r, 1.0e-4)) * 0.75, 0.25, 2.5);

        float t = clamp((r - u_diskInner) / max(u_diskOuter - u_diskInner, 1.0), 0.0, 1.0);
        vec3 hotWhite = vec3(1.0, 0.95, 0.85);
        vec3 deepOrange = vec3(1.0, 0.42, 0.05);
        vec3 diskColor = mix(hotWhite, deepOrange, pow(t, 0.6)) * dopplerFactor;

        diskEmission = diskColor * totalDisk * 2.2;
        alpha = clamp(totalDisk * dopplerFactor, 0.0, 1.0);
    }

    // 5. Composite over warped space
    vec3 finalRGB = spaceColor * (1.0 - alpha * 0.85) + diskEmission + photonColor;
    outFragColor = vec4(finalRGB, 1.0);
}
