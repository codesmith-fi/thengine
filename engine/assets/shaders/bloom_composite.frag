#version 450

layout(location = 0) in vec2 inUV;
layout(location = 0) out vec4 outFragColor;

layout(set = 2, binding = 0) uniform sampler2D sceneTex;
layout(set = 2, binding = 1) uniform sampler2D bloomTex;

layout(set = 3, binding = 0) uniform CompositeParams {
    float intensity;
    float glitchIntensity; // 0 = off (aquarium / dreamblast)
    float glitchTime;
    float glitchSeed;
    float radialImplosion; // 0 = off, 1 = collapsed to center
    float radialEdgeR;
    float radialEdgeG;
    float radialEdgeB;
} params;

float hash21(vec2 p) {
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

void main() {
    vec2 uv = inUV;
    float g = clamp(params.glitchIntensity, 0.0, 1.0);
    float implosion = clamp(params.radialImplosion, 0.0, 1.0);

    float insideBounds = 1.0;
    float borderGlow = 0.0;

    if (implosion > 0.0005) {
        vec2 center = vec2(0.5, 0.5);
        vec2 dir = uv - center;
        float r = length(dir);
        float invScale = max(pow(1.0 - implosion, 1.25), 0.0008);
        // Subtle radial pin-cushion stretch without spiral rotation.
        float pincushion = 1.0 + 0.45 * implosion * (r * r);
        uv = center + (dir / invScale) * pincushion;

        float boxDist = max(abs(uv.x - 0.5), abs(uv.y - 0.5));
        insideBounds = step(boxDist, 0.5);

        // Thin CAD border line closing inward from outer edges.
        float edgeWidth = 0.012 / invScale;
        float distToEdge = abs(boxDist - 0.5);
        float edgeMask = 1.0 - smoothstep(0.0, max(edgeWidth, 0.002), distToEdge);
        borderGlow = edgeMask * smoothstep(0.0, 0.06, implosion) *
                     (1.0 - smoothstep(0.94, 1.0, implosion));
    }

    if (g > 0.001 && insideBounds > 0.5) {
        float t = params.glitchTime;
        float seed = params.glitchSeed;

        // Horizontal scanline tear bands.
        float band = floor(uv.y * (18.0 + 40.0 * g));
        float tear = hash21(vec2(band, floor(t * 12.0) + seed));
        float tearOn = step(1.0 - (0.08 + 0.55 * g), tear);
        float shift = (hash21(vec2(band * 3.1, seed + floor(t * 7.0))) - 0.5)
                      * (0.012 + 0.055 * g) * tearOn;
        uv.x = fract(uv.x + shift);

        // Sparse matrix block warps (helmet projection spikes).
        float blockY = floor(uv.y * (6.0 + 10.0 * g));
        float blockX = floor(uv.x * (8.0 + 12.0 * g));
        float spike = hash21(vec2(blockX, blockY) + seed * 0.01 + floor(t * 5.0));
        if (spike > 1.0 - (0.04 + 0.22 * g)) {
            uv.y = fract(uv.y + (spike - 0.5) * 0.04 * g);
            uv.x = fract(uv.x + (hash21(vec2(spike, t)) - 0.5) * 0.03 * g);
        }

        // Fine scanline shimmer.
        uv.x += sin(uv.y * 900.0 + t * 40.0) * 0.0015 * g;
    }

    vec3 color = vec3(0.0);
    if (insideBounds > 0.5) {
        vec3 scene = texture(sceneTex, uv).rgb;
        vec3 bloom = texture(bloomTex, uv).rgb;

        if (g > 0.001) {
            float aberr = 0.0025 * g;
            float r = texture(sceneTex, uv + vec2(aberr, 0.0)).r;
            float b = texture(sceneTex, uv - vec2(aberr, 0.0)).b;
            scene = vec3(r, scene.g, b);

            float scan = 0.92 + 0.08 * sin(uv.y * 1400.0 + params.glitchTime * 25.0);
            scene *= mix(1.0, scan, g * 0.65);
        }
        color = scene + bloom * params.intensity;
    }

    if (borderGlow > 0.001) {
        vec3 edgeCol = vec3(params.radialEdgeR, params.radialEdgeG, params.radialEdgeB);
        color += edgeCol * borderGlow * 1.35;
    }

    outFragColor = vec4(color, 1.0);
}
