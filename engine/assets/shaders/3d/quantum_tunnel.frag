#version 450

layout(location = 0) in vec2 vUV;
layout(location = 0) out vec4 outFragColor;

layout(set = 3, binding = 0) uniform SceneFragmentUBO {
    vec4 lightPosIntensity;
    vec4 lightColorTime;
    vec4 ambientColorIntensity;
    vec4 cameraPosPad;
} scene;

// Slot 1: Quantum Jump tunnel parameters
layout(set = 3, binding = 1) uniform QuantumTunnelUBO {
    // x = warpFactor [0..1], y = simTime, z = aspectRatio,
    // w = sectorVeil [0..1] — opaque hide of underlying sector (1 = tunnel-only)
    vec4 warpTimeAspect;
    vec4 tintColor;      // rgb = tunnel energy tint, a = intensity
} qt;

float hash21(vec2 p) {
    uvec2 q = uvec2(ivec2(floor(p))) * uvec2(1597334673u, 3812015801u);
    uint n = (q.x ^ q.y) * 1597334673u;
    return float(n) * (1.0 / 4294967295.0);
}

void main() {
    float warp = qt.warpTimeAspect.x;
    if (warp <= 0.001) {
        discard;
    }

    float time = qt.warpTimeAspect.y;
    float aspect = max(qt.warpTimeAspect.z, 0.5);

    // Aspect-corrected polar coordinates centered on screen
    vec2 p = vUV - vec2(0.5);
    p.x *= aspect;

    float r = length(p);
    float angle = atan(p.y, p.x); // [-PI, PI]
    float normAngle = (angle + 3.14159265) / 6.28318531; // [0, 1]

    // Tunnel perspective depth: z = 1 / (r + eps)
    float tunnelZ = 0.36 / (r + 0.055);
    float speed = 3.2 + 7.5 * warp;

    // 1. Multi-layer rushing elongated star streaks in polar tunnel space
    vec3 streaks = vec3(0.0);
    for (int layer = 0; layer < 3; ++layer) {
        float fl = float(layer);
        float angCells = 42.0 + fl * 26.0;
        float zScale = 2.6 + fl * 1.4;
        float layerSpeed = speed * (0.75 + fl * 0.35);

        float aCoord = normAngle * angCells;
        float zCoord = tunnelZ * zScale - time * layerSpeed;

        vec2 cell = vec2(floor(aCoord), floor(zCoord));
        vec2 f = vec2(fract(aCoord), fract(zCoord));

        float rnd = hash21(cell + vec2(fl * 73.1, fl * 19.7));
        if (rnd > 0.62) {
            float angJitter = hash21(cell + vec2(11.3, 47.9)) * 0.6 + 0.2;
            float angDist = abs(f.x - angJitter);
            float streakWidth = mix(0.09, 0.045, warp);
            float angMask = exp(-(angDist * angDist) / (streakWidth * streakWidth));

            // Streak stretches longer as warp increases
            float tailLen = mix(0.28, 0.92, warp);
            float zMask = smoothstep(0.0, 0.14, f.y) * smoothstep(tailLen, tailLen * 0.25, f.y);

            float brightness = (rnd - 0.62) / 0.38;
            vec3 starHue = mix(vec3(0.55, 0.82, 1.0), vec3(1.0, 0.96, 0.88),
                               hash21(cell + vec2(91.0, 3.0)));
            streaks += starHue * (angMask * zMask * brightness) * (0.65 + 0.35 * fl);
        }
    }

    // 2. Pulsing quantum energy conduit walls (radial bands + angular filaments)
    float wave1 = sin(tunnelZ * 4.5 - time * speed * 1.6 + sin(angle * 4.0) * 0.5) * 0.5 + 0.5;
    float wave2 = sin(angle * 10.0 + tunnelZ * 2.0 - time * 5.0) * 0.5 + 0.5;
    float energyWall = pow(wave1, 3.0) * (0.35 + 0.65 * wave2);

    // Clear dark eye in the very center + smooth radial ramp out toward screen edges
    float centerHole = smoothstep(0.04, 0.28, r);
    float outerVignette = smoothstep(0.10, 0.82, r);
    vec3 conduitColor = mix(qt.tintColor.rgb, vec3(0.62, 0.44, 1.0), wave2 * 0.45);
    vec3 energy = conduitColor * (energyWall * 0.52 + outerVignette * 0.28) * centerHole;

    // 3. Subtle central pinch ring (quantum aperture)
    float ringDist = abs(r - mix(0.22, 0.11, warp));
    float ring = exp(-(ringDist * ringDist) / 0.0018) * 0.35 * warp;

    vec3 total = (streaks * centerHole * 0.95 + energy + conduitColor * ring) * warp * qt.tintColor.a;
    // Sector veil: alpha-composites tunnel over (and eventually replaces) sector geometry.
    float veil = clamp(qt.warpTimeAspect.w, 0.0, 1.0);
    // Premultiply-ish: dark base * veil + bright streaks so Alpha blend hides the sector.
    vec3 rgb = total + vec3(0.01, 0.02, 0.04) * veil;
    outFragColor = vec4(rgb, max(veil, warp * 0.35));
}
