#version 450

layout(location = 0) in vec2 inUV;
layout(location = 0) out vec4 outFragColor;

layout(set = 3, binding = 1) uniform LensFlareUBO {
    vec4 starScreenAspectIntensity; // xy = starScreenUV, z = aspectRatio, w = intensity
    vec4 starColorPad;              // rgb = starColor, w = pad
} flare;

// Regular hexagon SDF for realistic 6-blade camera aperture bokeh ghosts
float hexDist(vec2 p) {
    p = abs(p);
    return max(dot(p, normalize(vec2(1.0, 1.7320508))), p.x);
}

// Soft circular optical ghost
float discGhost(vec2 uv, vec2 center, float radius, float aspect) {
    vec2 d = (uv - center) * vec2(aspect, 1.0);
    float r = length(d) / max(radius, 1.0e-4);
    float core = smoothstep(1.0, 0.35, r);
    float rim = exp(-abs(r - 0.88) * 14.0) * 0.35;
    return (core * 0.55 + rim) * smoothstep(1.15, 0.75, r);
}

// Crisp hexagonal aperture ghost
float hexGhost(vec2 uv, vec2 center, float radius, float aspect) {
    vec2 d = (uv - center) * vec2(aspect, 1.0);
    float r = hexDist(d) / max(radius, 1.0e-4);
    float body = smoothstep(1.0, 0.72, r);
    float edge = smoothstep(0.55, 0.92, r) * body;
    return body * 0.35 + edge * 0.45;
}

// Evaluate chromatic-aberrated ghost along optical axis (star -> screen center -> opposite)
vec3 chromaticGhost(vec2 uv, vec2 starUV, float axisPos, float radius, float aspect, bool isHex, float disp) {
    vec2 center = vec2(0.5);
    vec2 axis = starUV - center;
    vec2 posR = center + axis * (axisPos + disp);
    vec2 posG = center + axis * axisPos;
    vec2 posB = center + axis * (axisPos - disp);

    if (isHex) {
        return vec3(
            hexGhost(uv, posR, radius, aspect),
            hexGhost(uv, posG, radius, aspect),
            hexGhost(uv, posB, radius, aspect)
        );
    }
    return vec3(
        discGhost(uv, posR, radius, aspect),
        discGhost(uv, posG, radius, aspect),
        discGhost(uv, posB, radius, aspect)
    );
}

void main() {
    float intensity = flare.starScreenAspectIntensity.w;
    if (intensity <= 0.001) {
        discard;
    }

    vec2 starUV = flare.starScreenAspectIntensity.xy;
    float aspect = max(flare.starScreenAspectIntensity.z, 0.1);
    vec3 starCol = flare.starColorPad.rgb;

    vec2 delta = (inUV - starUV) * vec2(aspect, 1.0);
    float dist = length(delta);

    // Hard NDC radius cap + atan(0,0) guard (viewDir ∥ starDir → NaN blade fan).
    const float kMaxFlareNdc = 0.05;
    if (dist > kMaxFlareNdc) {
        discard;
    }
    float radiusGate = 1.0 - smoothstep(kMaxFlareNdc * 0.55, kMaxFlareNdc, dist);

    vec3 accum = vec3(0.0);

    // 1. Subtle 6-blade aperture diffraction starburst
    float angle = 0.0;
    if (dist > 1.0e-5) {
        angle = atan(delta.y, delta.x);
    }
    float blades = pow(abs(cos(angle * 3.0 + 0.25)), 42.0);
    float burstFalloff = exp(-dist * 7.5);
    float innerGlow = exp(-dist * 14.0) * 0.22;
    accum += starCol * (blades * burstFalloff * 0.34 + innerGlow);

    // 2. Anamorphic horizontal streak (warm core fading to cool cyan-blue tips)
    float horiz = exp(-abs(delta.y) * 62.0) * exp(-abs(delta.x) * 2.5);
    float horizWide = exp(-abs(delta.y) * 24.0) * exp(-abs(delta.x) * 1.4) * 0.28;
    vec3 anamorphicCol = mix(starCol, vec3(0.35, 0.72, 1.00), smoothstep(0.05, 0.55, abs(delta.x)));
    accum += anamorphicCol * (horiz * 0.38 + horizWide * 0.32);

    // 3. Ghosts only when star→center axis is well-defined; gated to NDC radius
    vec2 center = vec2(0.5);
    vec2 flareAxis = (starUV - center) * vec2(aspect, 1.0);
    if (length(flareAxis) > 1.0e-5) {
        float ghostGate = radiusGate * 0.35;
        accum += chromaticGhost(inUV, starUV,  0.42, 0.032, aspect, false, 0.012) * vec3(1.00, 0.84, 0.62) * (0.14 * ghostGate);
        accum += chromaticGhost(inUV, starUV, -0.35, 0.052, aspect, true,  0.016) * vec3(0.68, 0.88, 1.00) * (0.13 * ghostGate);
        accum += chromaticGhost(inUV, starUV, -0.78, 0.028, aspect, false, 0.015) * vec3(0.95, 0.76, 0.55) * (0.15 * ghostGate);
    }

    vec3 finalCol = accum * intensity * radiusGate;
    float alpha = clamp(max(finalCol.r, max(finalCol.g, finalCol.b)), 0.0, 1.0);
    outFragColor = vec4(finalCol, alpha);
}
