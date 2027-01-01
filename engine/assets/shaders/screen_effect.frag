#version 450

// Full-screen looks of thengine::ScreenEffect: CRT tube, black and white film and
// green phosphor terminal. Ported from Void Drifter's world_postprocess.frag.
//
// Nothing here changes the brightness of the whole screen by more than a few
// percent from one moment to the next.

layout(location = 0) in vec2 inUV;
layout(location = 0) out vec4 outFragColor;

layout(set = 2, binding = 0) uniform sampler2D sceneTex;

layout(set = 3, binding = 0) uniform ScreenEffectParams {
    // xy: size in pixels, z: seconds, w: strength of the distortions, 0..1.
    vec4 screen;
    // x: 1 CRT tube, 2 black and white, 3 green terminal.
    vec4 look;
} params;

const float kTau = 6.28318530718;

float hash12(vec2 p) {
    vec3 p3 = fract(vec3(p.xyx) * 0.1031);
    p3 += dot(p3, p3.yzx + 33.33);
    return fract((p3.x + p3.y) * p3.z);
}

vec3 scene(vec2 uv) {
    return textureLod(sceneTex, clamp(uv, 0.0, 1.0), 0.0).rgb;
}

// Luminance lifted towards the strongest channel, so that saturated reds and
// blues stay readable in the one-colour looks.
float energyOf(vec3 c, float peakWeight) {
    float luma = dot(c, vec3(0.299, 0.587, 0.114));
    return mix(luma, max(c.r, max(c.g, c.b)), peakWeight);
}

vec3 crtTube(float strength) {
    vec2 texel = 1.0 / params.screen.xy;
    float unit = params.screen.y / 720.0;

    // Nearly flat in the middle, bending towards the edges and corners.
    vec2 centered = inUV * 2.0 - 1.0;
    float rr = dot(centered, centered);
    centered *= 1.0 + strength * 0.009 * (0.15 * rr + 0.85 * rr * rr);
    vec2 warped = centered * 0.5 + 0.5;

    // Bezel outside the curved glass.
    vec2 edge = abs(warped - 0.5);
    float bezel = 1.0 - smoothstep(0.499, 0.501, max(edge.x, edge.y));

    // Chromatic aberration, least in the middle.
    vec2 fromCenter = warped - 0.5;
    float r2 = dot(fromCenter, fromCenter);
    vec2 apart = strength * fromCenter * (0.0018 + 0.0050 * r2);
    vec3 sharp = vec3(scene(warped + apart).r, scene(warped).g, scene(warped - apart).b);

    // Analog softness, mostly sideways.
    vec2 across = vec2(texel.x * 1.15 * unit, 0.0);
    vec2 down = vec2(0.0, texel.y * 0.70 * unit);
    vec3 blurH = 0.5 * (scene(warped + across) + scene(warped - across));
    vec3 blurV = 0.5 * (scene(warped + down) + scene(warped - down));
    vec3 color = mix(sharp, mix(blurH, blurV, 0.30), 0.30 * strength);

    // Separated scanlines, a whole number of pixels apart so that they do not beat.
    float pitch = max(3.0, floor(params.screen.y / 300.0 + 0.5));
    float wave = 0.5 + 0.5 * cos(kTau * gl_FragCoord.y / pitch);
    color *= mix(1.0, mix(0.72, 1.12, wave), strength);

    // Aperture grille.
    float grille = 0.975 + 0.025 * sin(gl_FragCoord.x * 3.14159265);
    color *= mix(1.0, grille, strength);

    // Vignette, and an interference band rolling slowly down the tube.
    float vignette = clamp(1.0 - 0.38 * r2, 0.58, 1.0);
    float band = sin(kTau * (warped.y * 1.3 - params.screen.z * 0.22));
    float roll = 1.0 + 0.03 * band * band * band;
    color *= mix(1.0, vignette * roll, strength);

    return color * bezel;
}

vec3 blackAndWhite(float strength) {
    vec2 texel = 1.0 / params.screen.xy;
    float unit = params.screen.y / 720.0;
    // Twelve new positions a second, like a worn film.
    float tick = mod(floor(params.screen.z * 12.0), 997.0);

    // The frame shakes, and now and then a thin strip slips sideways.
    vec2 shake = vec2(hash12(vec2(tick, 1.0)), hash12(vec2(tick, 2.0))) - 0.5;
    vec2 uv = inUV + shake * texel * 1.6 * unit * strength;
    float strip = floor(gl_FragCoord.y / (5.0 * unit));
    if (hash12(vec2(strip, tick)) > 0.975) {
        uv.x += (hash12(vec2(tick, strip)) - 0.5) * 6.0 * unit * strength * texel.x;
    }

    // High contrast: deep blacks, crisp highlights.
    float energy = energyOf(scene(uv), 0.6);
    float contrast = clamp((energy - 0.025) * 1.28, 0.0, 1.0);
    contrast = mix(contrast, smoothstep(0.0, 1.0, contrast), 0.5);
    contrast = pow(max(contrast, 0.0), 1.25);

    float vignette = mix(0.62, 1.0, smoothstep(0.86, 0.30, length(inUV - 0.5)));
    vignette = mix(1.0, vignette, strength);

    // Film grain, fine and clumped, strongest in the shadows.
    float seed = fract(tick * 0.1731) * 97.0;
    float fine = hash12(floor(inUV * params.screen.xy * 0.75 / unit) + seed) - 0.5;
    float clumps = hash12(floor(inUV * params.screen.xy * 0.35 / unit) + seed * 1.7 + 19.3) - 0.5;
    float weight = mix(1.0, 0.28, smoothstep(0.45, 0.95, contrast));
    float grain = (fine * 0.65 + clumps * 0.35) * 0.07 * weight * strength;
    float flicker = 1.0 + (hash12(vec2(tick, 3.0)) - 0.5) * 0.03 * strength;

    float mono = clamp(max(contrast, 0.012 * strength) * vignette * flicker + grain, 0.0, 1.0);
    // Slightly cool silver tint.
    return vec3(mono) * mix(vec3(0.94, 0.96, 1.00), vec3(1.00, 0.99, 0.97), mono);
}

vec3 greenTerminal(float strength) {
    vec2 texel = 1.0 / params.screen.xy;
    float unit = params.screen.y / 720.0;
    float energy = clamp(energyOf(scene(inUV), 0.45), 0.0, 1.0);

    // Halation of the phosphor around bright lines.
    vec2 off = texel * 1.65 * unit;
    vec3 around = 0.25 * (scene(inUV + off) + scene(inUV - off)
                          + scene(inUV + vec2(off.x, -off.y))
                          + scene(inUV + vec2(-off.x, off.y)));
    float halo = smoothstep(0.18, 0.92, energyOf(around, 0.45));

    float pitch = max(3.0, floor(params.screen.y / 360.0 + 0.5));
    float wave = 0.5 + 0.5 * cos(kTau * gl_FragCoord.y / pitch);
    float scanline = mix(0.80, 1.08, wave);
    // A bright spot swells over the dark gaps.
    scanline = mix(scanline, 1.0, clamp(energy * 0.30, 0.0, 0.30));
    scanline = mix(1.0, scanline, strength);

    vec2 fromCenter = inUV - 0.5;
    float vignette = clamp(1.0 - 0.44 * dot(fromCenter, fromCenter), 0.56, 1.0);
    vignette = mix(1.0, vignette, strength);
    float shimmer = 1.0 + 0.008 * strength * sin(params.screen.z * 22.0 + inUV.y * 6.0);

    float p = clamp(pow(energy, 0.96) * scanline * vignette * shimmer, 0.0, 1.0);

    vec3 color = mix(vec3(0.004, 0.013, 0.006), vec3(0.10, 0.92, 0.34),
                     smoothstep(0.025, 0.64, p));
    color = mix(color, vec3(0.86, 1.00, 0.80), smoothstep(0.62, 1.0, p));
    color += vec3(0.14, 0.98, 0.36) * halo * 0.32 * vignette;
    return clamp(color, 0.0, 1.0);
}

void main() {
    float strength = clamp(params.screen.w, 0.0, 1.0);
    vec3 color;
    if (params.look.x < 1.5) {
        color = crtTube(strength);
    } else if (params.look.x < 2.5) {
        color = blackAndWhite(strength);
    } else {
        color = greenTerminal(strength);
    }
    outFragColor = vec4(color, 1.0);
}
