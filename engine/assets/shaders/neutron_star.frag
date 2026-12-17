#version 450

// HUKraken07 magnetar (SDL3 GPU / Vulkan GLSL).
// Port of the user OpenGL 330 design: ACES (Narkowicz, 0.59 denom), dipole
// field loops, relativistic beams, corona, neutron surface hotspots.
// Fullscreen mid-pass: inUV + body screen disk (Phase 2 BinaryCelestial UBO).
// beamAngle syncs from BinarySystemProfile::jetAngle.

layout(location = 0) in vec2 inUV;
layout(location = 0) out vec4 outFragColor;

// std140: matches PostProcessBloom BinaryCelestialUniforms
layout(set = 3, binding = 0) uniform NeutronStarParams {
    vec4 hdr0;  // resolution.xy, time, beamAngle
    vec4 body0; // screenPos.xy (pixels), radiusPixels, uvScale (0 => 3.6)
} params;

vec3 aces_tonemap(vec3 color) {
    vec3 c = max(vec3(0.0), color);
    return clamp((c * (2.51 * c + 0.03)) / (c * (2.43 * c + 0.59) + 0.14),
                 0.0, 1.0);
}

float hash21(vec2 p) {
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

float noise(vec2 p) {
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    float a = hash21(i);
    float b = hash21(i + vec2(1.0, 0.0));
    float c = hash21(i + vec2(0.0, 1.0));
    float d = hash21(i + vec2(1.0, 1.0));
    return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}

float fbm(vec2 p) {
    float v = 0.0;
    float a = 0.5;
    mat2 rot = mat2(0.8, 0.6, -0.6, 0.8);
    for (int i = 0; i < 4; ++i) {
        v += a * noise(p);
        p = rot * p * 2.05;
        a *= 0.48;
    }
    return v;
}

void main() {
    vec2 res = max(params.hdr0.xy, vec2(1.0));
    float u_time = params.hdr0.z;
    float u_beamAngle = params.hdr0.w;
    vec2 bodyScreen = params.body0.xy;
    float radiusPx = max(params.body0.z, 1.0);
    // 0 = legacy default; larger uvScale shrinks core/glow inside the same disk.
    float uvMul = params.body0.w > 0.0 ? params.body0.w : 3.6;

    // Quad-local texCoord [0,1] across the visual disk (Phase 2 world quad).
    vec2 screen = inUV * res;
    vec2 localDisk = (screen - bodyScreen) / radiusPx; // [-1,1] at quad edge
    vec2 v_texCoord = localDisk * 0.5 + 0.5;

    // Design: uv = (texCoord - 0.5) * uvMul  →  localDisk * (uvMul * 0.5)
    vec2 uv = (v_texCoord - 0.5) * uvMul;
    vec2 p = uv;
    float time = u_time;

    float cos_c = cos(u_beamAngle);
    float sin_c = sin(u_beamAngle);
    p = mat2(cos_c, -sin_c, sin_c, cos_c) * p;

    float r_screen = length(p);
    float r_safe = max(r_screen, 1e-5);

    float R_star = 0.50;
    float compactness = 0.33;
    float R_apparent = R_star / sqrt(1.0 - compactness);

    float axis_angle = radians(65.0);
    float cos_m = cos(axis_angle);
    float sin_m = sin(axis_angle);
    float xm = -sin_m * p.x + cos_m * p.y;
    float ym = cos_m * p.x + sin_m * p.y;
    float rm = length(vec2(xm, ym));
    float rm_safe = max(rm, 1e-5);
    float theta_m = atan(abs(xm), ym);
    float sin_th = max(abs(sin(theta_m)), 1e-4);

    float field_loops = 0.0;
    for (int i = 0; i < 6; ++i) {
        float R0 = 0.70 + float(i) * 0.45;
        float r_expected = R0 * sin_th * sin_th;
        float dist_loop = abs(rm_safe - r_expected) / (0.035 + 0.015 * R0);
        float line_vis = exp(-dist_loop * dist_loop * 10.0);
        line_vis *= smoothstep(R_apparent * 1.02, R_apparent * 1.25, rm_safe);
        line_vis *= exp(-rm_safe * 0.32);
        float shimmer = 0.85 + 0.15 * sin(theta_m * 6.0 - time * 3.0 + float(i));
        field_loops += line_vis * 0.55 * shimmer;
    }
    vec3 field_col = field_loops * vec3(0.15, 0.45, 1.05);

    // Laser-like polar spikes (tight half-angle), dual north+south beams.
    float beam_half = radians(2.4);
    float beam_ratio = abs(xm) / max(abs(ym), 1e-4);
    float beam_core = exp(-pow(beam_ratio / tan(radians(0.65)), 2.0) * 9.0) * 8.5;
    float beam_body = exp(-pow(beam_ratio / tan(beam_half), 2.0) * 4.0) * 3.5;
    float beam_scatter = exp(-pow(beam_ratio / tan(radians(6.5)), 2.0) * 2.2) * 0.25;
    float north_mask = smoothstep(R_apparent * 0.2, R_apparent * 0.8, ym);
    float south_mask = smoothstep(R_apparent * 0.2, R_apparent * 0.8, -ym);
    float beam_intensity = (beam_core + beam_body + beam_scatter) *
                           (north_mask + south_mask);
    beam_intensity *= exp(-(rm_safe - R_apparent) * 0.22);
    float shock_waves = 0.82 + 0.14 * sin(rm_safe * 16.0 - time * 8.0) +
                        0.04 * sin(rm_safe * 38.0 - time * 18.0);
    beam_intensity *= shock_waves;
    vec3 beam_col = vec3(beam_intensity * 0.70, beam_intensity * 0.85,
                         beam_intensity * 1.65);

    float corona_limb = exp(-pow((r_screen - R_apparent) / 0.04, 2.0)) * 5.0;
    corona_limb *= step(R_apparent * 0.90, r_screen);
    float corona_mid = exp(-max(0.0, r_screen - R_apparent) * 4.5) * 2.2;
    float corona_wide = exp(-max(0.0, r_screen - R_apparent) * 1.4) * 0.85;
    float corona_turb = 0.88 + 0.12 * fbm(p * 2.5 + vec2(0.0, time * 0.05));
    float corona_total = (corona_limb + corona_mid + corona_wide) * corona_turb;
    vec3 corona_col = corona_total * vec3(0.55, 0.72, 1.25);

    // Bright cyan-white base so the disk never reads as a black hole; detail
    // (fbm / polar hotspots) layers on top of that floor.
    vec3 star_surface_col = vec3(0.0);
    if (r_screen <= R_apparent) {
        star_surface_col = vec3(0.9, 0.95, 1.2) * 2.5;
        float cos_view = sqrt(max(0.0, 1.0 - pow(r_screen / R_apparent, 2.0)));
        vec2 surf_uv = (p / R_apparent) * (1.0 / max(0.18, cos_view)) * 2.5;
        surf_uv.x += time * 0.08;
        float clouds = fbm(surf_uv);
        float surface_pattern = 0.65 + 0.35 * smoothstep(0.3, 0.7, clouds);
        vec2 pole_n = R_apparent * 0.22 * vec2(cos_m, sin_m);
        vec2 pole_s = -pole_n;
        float hot_n = exp(-dot(p - pole_n, p - pole_n) / (2.0 * 0.015)) * 5.0;
        float hot_s = exp(-dot(p - pole_s, p - pole_s) / (2.0 * 0.015)) * 3.5;
        float limb = 0.80 + 0.45 * cos_view;
        float total_emission = (limb * surface_pattern + hot_n + hot_s);
        float g_red = sqrt(1.0 - compactness);
        star_surface_col += vec3(
            total_emission * (0.60 + 0.25 * (hot_n + hot_s)) * g_red * 1.2,
            total_emission * (0.75 + 0.20 * (hot_n + hot_s)) * g_red * 1.2,
            total_emission * (1.35 + 0.30 * (hot_n + hot_s)) * g_red * 1.2);
    }

    float on_star = smoothstep(R_apparent + 0.01, R_apparent - 0.01, r_screen);
    vec3 total_color =
        field_col + beam_col + corona_col + (star_surface_col * on_star);
    // Soft radial bloom + inverse-r glow + tight 1/r² point core (pre-ACES).
    float core_bloom = exp(-r_screen * 3.2) * 1.2;
    total_color += core_bloom * vec3(0.8, 0.95, 1.4);
    float core_glow = 0.04 / (r_screen + 0.02);
    total_color += vec3(0.7, 0.85, 1.0) * core_glow;
    float star_core = 0.025 / (r_screen * r_screen + 0.003);
    total_color += vec3(0.9, 0.95, 1.3) * star_core;

    // Forced white core ball: overbright values crush to pure white under ACES.
    float core_radius = R_apparent * 0.45;
    float core_dist = length(p);
    if (core_dist < core_radius) {
        float core_intensity = smoothstep(core_radius, 0.0, core_dist);
        total_color += vec3(25.0, 28.0, 32.0) * core_intensity;
    }

    vec3 final_color = aces_tonemap(total_color * 0.82);
    float alpha = clamp(length(final_color), 0.0, 1.0);
    // Fully opaque at the blinding core so background never shows through.
    alpha = max(alpha, smoothstep(0.4, 0.05, r_screen));
    outFragColor = vec4(final_color, clamp(alpha, 0.0, 1.0));
}
