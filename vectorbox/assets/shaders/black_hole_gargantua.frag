#version 450

// Raymarched Gargantua accretion + gravitational lensing (SDL3 GPU / Vulkan).
// Port of the user OpenGL 330 algorithm to the PostProcessBloom fullscreen path:
//  - sampler/UBO set bindings match bloom/gravity_lens
//  - fragCoord from inUV * resolution (no reliance on gl_FragCoord origin)
//  - background is a mid-capture snapshot of the bloom scene RT (nebula/starfield)
// Quality: fixed-cap loops + UBO early break (GraphicsDetail → maxDiskSteps /
// maxGeodesicDisks). HIGH baseline matches the former compile-time _Steps=12 /
// disks=20.

layout(location = 0) in vec2 inUV;
layout(location = 0) out vec4 outFragColor;

layout(set = 2, binding = 0) uniform sampler2D skyboxTex;

// std140: matches PostProcessBloom BlackHoleUniforms
layout(set = 3, binding = 0) uniform BlackHoleParams {
    vec4 hdr0; // resolution.xy, time, cameraPitch
    vec4 hdr1; // blackHoleScreenPos.xy, maxDiskSteps, maxGeodesicDisks
} params;

#define AA 1
#define _Speed 3.0
#define _Size 0.35
// Compile-time loop ceilings (HIGH tier). Runtime caps via hdr1.zw + early break.
#define kMaxDiskSteps 12
#define kMaxGeodesicDisks 20

float hash(float x) { return fract(sin(x) * 152754.742); }
float hash(vec2 x)  { return hash(x.x + hash(x.y)); }

float value(vec2 p, float f)
{
    float bl = hash(floor(p * f + vec2(0.0, 0.0)));
    float br = hash(floor(p * f + vec2(1.0, 0.0)));
    float tl = hash(floor(p * f + vec2(0.0, 1.0)));
    float tr = hash(floor(p * f + vec2(1.0, 1.0)));

    vec2 fr = fract(p * f);
    fr = (3.0 - 2.0 * fr) * fr * fr;
    float b = mix(bl, br, fr.x);
    float t = mix(tl, tr, fr.x);
    return mix(b, t, fr.y);
}

vec4 background(vec3 ray)
{
    vec2 uv = ray.xy;
    if (abs(ray.x) > 0.5)
        uv.x = ray.z;
    else if (abs(ray.y) > 0.5)
        uv.y = ray.z;

    vec2 skyUV = fract(uv * 0.5 + 0.5);
    vec4 bg = texture(skyboxTex, skyUV);

    // Procedural sparkle on top of the starfield snapshot.
    float brightness = pow(value(uv * 3.0, 100.0), 256.0) * 100.0;
    vec3 stars = clamp(brightness, 0.0, 1.0) * vec3(0.9, 0.95, 1.0);
    return bg + vec4(stars, 0.0);
}

vec4 raymarchDisk(vec3 ray, vec3 zeroPos, float u_time, float steps)
{
    steps = max(steps, 1.0);
    float invSteps = 1.0 / steps;

    vec3 position = zeroPos;
    float lengthPos = length(position.xz);
    float dist = min(1.0, lengthPos * (1.0 / _Size) * 0.5) * _Size * 0.4 * invSteps / max(abs(ray.y), 0.001);

    position += dist * steps * ray * 0.5;

    vec2 deltaPos;
    deltaPos.x = -zeroPos.z * 0.01 + zeroPos.x;
    deltaPos.y =  zeroPos.x * 0.01 + zeroPos.z;
    deltaPos = normalize(deltaPos - zeroPos.xz);

    float parallel = dot(ray.xz, deltaPos) / sqrt(max(lengthPos, 0.001)) * 0.5;
    float redShift = clamp(pow(parallel + 0.3, 2.0), 0.0, 1.0);

    float disMix = clamp((lengthPos - _Size * 2.0) * (1.0 / _Size) * 0.24, 0.0, 1.0);
    vec3 insideCol = mix(vec3(1.0, 0.82, 0.3), vec3(0.5, 0.13, 0.02) * 0.2, disMix);
    insideCol *= mix(vec3(0.4, 0.2, 0.1), vec3(1.6, 2.4, 4.0), redShift) * 1.25;

    vec4 o = vec4(0.0);

    for (int i = 0; i < kMaxDiskSteps; ++i)
    {
        if (float(i) >= steps)
            break;

        position -= dist * ray;
        float intensity = clamp(1.0 - abs((float(i) - 0.8) * invSteps * 2.0), 0.0, 1.0);
        float lPos = length(position.xz);

        float distMult = clamp((lPos - _Size * 0.75) * (1.0 / _Size) * 1.5, 0.0, 1.0);
        distMult *= clamp((_Size * 10.0 - lPos) * (1.0 / _Size) * 0.20, 0.0, 1.0);
        distMult *= distMult;

        float u = lPos + u_time * _Size * 0.3 + intensity * _Size * 0.2;
        float rot = mod(u_time * _Speed, 8192.0);

        vec2 xy;
        xy.x = -position.z * sin(rot) + position.x * cos(rot);
        xy.y =  position.x * sin(rot) + position.z * cos(rot);

        float angle = 0.02 * atan(abs(xy.x / max(abs(xy.y), 0.0001)));
        const float f = 70.0;
        float noise = value(vec2(angle, u * (1.0 / _Size) * 0.05), f) * 0.66 +
                      value(vec2(angle, u * (1.0 / _Size) * 0.05), f * 2.0) * 0.33;

        float extraWidth = noise * (1.0 - clamp(float(i) * invSteps * 2.0 - 1.0, 0.0, 1.0));
        float alpha = clamp(noise * (intensity + extraWidth) * ((1.0 / _Size) * 10.0 + 0.01) * dist * distMult, 0.0, 1.0);

        vec3 col = 2.0 * mix(vec3(0.3, 0.2, 0.15) * insideCol, insideCol, min(1.0, intensity * 2.0));
        o = clamp(vec4(col * alpha + o.rgb * (1.0 - alpha), o.a * (1.0 - alpha) + alpha), vec4(0.0), vec4(1.0));

        lPos *= (1.0 / _Size);
        o.rgb += redShift * (intensity + 0.5) * invSteps * 100.0 * distMult / max(lPos * lPos, 0.01);
    }

    return clamp(o - 0.005, 0.0, 1.0);
}

void Rotate(inout vec3 v, vec2 a)
{
    v.yz = cos(a.y) * v.yz + sin(a.y) * vec2(-1.0, 1.0) * v.zy;
    v.xz = cos(a.x) * v.xz + sin(a.x) * vec2(-1.0, 1.0) * v.zx;
}

void main()
{
    vec2 resolution = max(params.hdr0.xy, vec2(1.0));
    float u_time = params.hdr0.z;
    float u_cameraPitch = params.hdr0.w;
    vec2 u_blackHoleScreenPos = params.hdr1.xy;
    float u_maxDiskSteps = max(params.hdr1.z, 1.0);
    float u_maxGeodesicDisks = max(params.hdr1.w, 1.0);

    // Pixel fragCoord centered so BH screen position sits at frame center.
    vec2 fragCoord = inUV * resolution - u_blackHoleScreenPos + resolution * 0.5;
    vec3 colOut = vec3(0.0);

    vec3 ray = normalize(vec3((fragCoord - resolution * 0.5) / resolution.x, 1.0));
    vec3 pos = vec3(0.0, 0.20, -7.5);
    // Pitch defaults to ~0.22 rad (Interstellar-style warped arc); yaw fixed.
    vec2 angle = vec2(0.0, u_cameraPitch);

    Rotate(pos, angle);
    Rotate(ray, angle);

    vec4 col = vec4(0.0);
    vec4 glow = vec4(0.0);
    vec4 outCol = vec4(100.0);
    bool hitCore = false;

    for (int disks = 0; disks < kMaxGeodesicDisks; disks++)
    {
        if (float(disks) >= u_maxGeodesicDisks)
            break;

        for (int h = 0; h < 6; h++)
        {
            float dotpos = dot(pos, pos);
            float invDist = inversesqrt(max(dotpos, 0.0001));
            float centDist = dotpos * invDist;
            float stepDist = min(0.92 * abs(pos.y / max(abs(ray.y), 0.001)),
                                 min(centDist * 0.5, centDist * 0.1 + 0.05 * centDist * centDist * (1.0 / _Size)));

            float invDistSqr = invDist * invDist;
            float bendForce = stepDist * invDistSqr * _Size * 0.625;
            ray = normalize(ray - (bendForce * invDist) * pos);
            pos += stepDist * ray;

            glow += vec4(1.2, 1.05, 0.9, 1.0) * (0.01 * stepDist * invDistSqr * invDistSqr * clamp(centDist * 2.0 - 1.2, 0.0, 1.0));
        }

        float dist2 = length(pos);

        // Event horizon hit → opaque black core (no glow bleed)
        if (dist2 < _Size * 0.1) {
            outCol = vec4(0.0, 0.0, 0.0, 1.0);
            hitCore = true;
            break;
        }
        // Escaped to deep space → lensed skybox (no volumetric glow mist)
        else if (dist2 > _Size * 1000.0) {
            vec4 bg = background(ray);
            if (col.a <= 0.001) {
                // Missed the disk entirely: pure starfield, no ambient glow wash.
                outCol = vec4(bg.rgb, 1.0);
            } else {
                // Disk contribution only — glow gated by col.a (not 1-col.a mist).
                outCol = vec4(col.rgb * col.a + bg.rgb * (1.0 - col.a) + glow.rgb * col.a, 1.0);
            }
            break;
        }
        // Disk plane intersection
        else if (abs(pos.y) <= _Size * 0.002) {
            vec4 diskCol = raymarchDisk(ray, pos, u_time, u_maxDiskSteps);
            pos.y = 0.0;
            pos += abs(_Size * 0.001 / max(abs(ray.y), 0.0001)) * ray;
            col = vec4(diskCol.rgb * (1.0 - col.a) + col.rgb, col.a + diskCol.a * (1.0 - col.a));
        }
    }

    // Fallback only for unfinished marches — never paint glow onto empty sky / core.
    if (!hitCore && outCol.r == 100.0) {
        if (col.a <= 0.001) {
            outCol = vec4(0.0, 0.0, 0.0, 1.0);
        } else {
            outCol = vec4(col.rgb * col.a + glow.rgb * col.a, 1.0);
        }
    }

    colOut = pow(outCol.rgb, vec3(0.6));
    outFragColor = vec4(colOut, 1.0);
}
