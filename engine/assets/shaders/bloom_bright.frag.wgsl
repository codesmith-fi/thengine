diagnostic(off, derivative_uniformity);
struct BrightParams {
    threshold: f32,
    time: f32,
    wellCount: f32,
    _pad: f32,
    wells: array<vec4<f32>, 8>,
    resolution: vec2<f32>,
    _pad2_: vec2<f32>,
}

@group(2) @binding(0)
var sceneTex_texture: texture_2d<f32>;
@group(2) @binding(1)
var sceneTex_sampler: sampler;
var<private> inUV_1: vec2<f32>;
@group(3) @binding(0)
var<uniform> params: BrightParams;
var<private> outFragColor: vec4<f32>;

fn main_1() {
    var c: vec4<f32>;
    var brightness: f32;
    var contrib: f32;
    var soft: f32;
    var outRgb: vec3<f32>;
    var aspect: f32;
    var count: i32;
    var i: i32;
    var mass: f32;
    var screenPos: vec2<f32>;
    var coreRadius: f32;
    var delta: vec2<f32>;
    var aspectDelta: vec2<f32>;
    var angle: f32;
    var dist: f32;
    var t: f32;
    var breathe: f32;
    var flareA: f32;
    var flareB: f32;
    var flareC: f32;
    var protuberance: f32;
    var radiusMod: f32;
    var spanWobble: f32;
    var dynamicRadius: f32;
    var innerEdge: f32;
    var outerEdge: f32;
    var shimmerSlow: f32;
    var shimmerMid: f32;
    var ncoord: vec2<f32>;
    var n1_: f32;
    var n2_: f32;
    var grain: f32;
    var coronaShimmer: f32;
    var shell01_: f32;
    var bandEdge: f32;
    var band: f32;
    var annular: f32;
    var rimPulse: f32;
    var rimBoost: f32;
    var glow: f32;
    var colNear: vec3<f32>;
    var colMid: vec3<f32>;
    var colFar: vec3<f32>;
    var chroma: f32;
    var coronaTint: vec3<f32>;
    var corona: vec3<f32>;
    var core: f32;
    var coreShimmer: f32;
    var coreHot: vec3<f32>;
    var coreWarm: vec3<f32>;
    var coreMix: f32;
    var coreColor: vec3<f32>;

    let _e132 = inUV_1;
    let _e133 = textureSample(sceneTex_texture, sceneTex_sampler, _e132);
    c = _e133;
    let _e135 = c[0u];
    let _e137 = c[1u];
    let _e140 = c[2u];
    brightness = max(max(_e135, _e137), _e140);
    let _e142 = brightness;
    let _e144 = params.threshold;
    contrib = max((_e142 - _e144), 0f);
    let _e147 = contrib;
    let _e148 = brightness;
    soft = (_e147 / max(_e148, 0.0001f));
    let _e151 = c;
    let _e153 = soft;
    outRgb = (_e151.xyz * _e153);
    let _e157 = params.resolution[0u];
    let _e160 = params.resolution[1u];
    aspect = (_e157 / max(_e160, 0.00001f));
    let _e164 = params.wellCount;
    count = i32((_e164 + 0.5f));
    i = 0i;
    loop {
        let _e167 = i;
        if (_e167 < 8i) {
            let _e169 = i;
            let _e170 = count;
            if (_e169 >= _e170) {
                break;
            }
            let _e172 = i;
            let _e176 = params.wells[_e172][2u];
            mass = _e176;
            let _e177 = mass;
            if (_e177 <= 0.5f) {
                continue;
            }
            let _e179 = i;
            let _e182 = params.wells[_e179];
            screenPos = _e182.xy;
            let _e184 = i;
            let _e188 = params.wells[_e184][3u];
            coreRadius = max(_e188, 0.0001f);
            let _e190 = inUV_1;
            let _e191 = screenPos;
            delta = (_e190 - _e191);
            let _e194 = delta[0u];
            let _e195 = aspect;
            let _e198 = delta[1u];
            aspectDelta = vec2<f32>((_e194 * _e195), _e198);
            let _e201 = aspectDelta[1u];
            let _e203 = aspectDelta[0u];
            angle = atan2(_e201, _e203);
            let _e205 = aspectDelta;
            dist = length(_e205);
            let _e208 = params.time;
            t = _e208;
            let _e209 = t;
            breathe = (0.93f + (0.07f * sin((_e209 * 0.31f))));
            let _e214 = angle;
            let _e216 = t;
            flareA = sin(((_e214 * 6f) + (_e216 * 0.52f)));
            let _e220 = angle;
            let _e222 = t;
            flareB = cos(((_e220 * 13f) - (_e222 * 0.67f)));
            let _e226 = angle;
            let _e228 = t;
            flareC = sin(((_e226 * 22f) + (_e228 * 0.28f)));
            let _e232 = flareA;
            let _e234 = flareB;
            let _e237 = flareC;
            protuberance = (((_e232 * 0.4f) + (_e234 * 0.35f)) + (_e237 * 0.25f));
            let _e240 = protuberance;
            radiusMod = (0.92f + (0.16f * (0.5f + (0.5f * _e240))));
            let _e245 = flareB;
            spanWobble = (1f + (0.11f * _e245));
            let _e248 = coreRadius;
            let _e249 = breathe;
            let _e251 = radiusMod;
            dynamicRadius = ((_e248 * _e249) * _e251);
            let _e253 = coreRadius;
            let _e254 = t;
            let _e256 = angle;
            innerEdge = (_e253 * (0.978f + (0.022f * sin(((_e254 * 0.18f) + (_e256 * 1.7f))))));
            let _e263 = innerEdge;
            let _e264 = dynamicRadius;
            let _e266 = spanWobble;
            outerEdge = (_e263 + max(((_e264 * 2.28f) * _e266), 0.0001f));
            let _e270 = t;
            shimmerSlow = (0.9f + (0.1f * sin((_e270 * 0.48f))));
            let _e275 = t;
            shimmerMid = (0.96f + (0.04f * sin(((_e275 * 1.12f) + 1.7f))));
            let _e281 = aspectDelta;
            let _e283 = t;
            let _e286 = t;
            ncoord = ((_e281 * 8.5f) + (vec2<f32>(sin((_e283 * 0.11f)), cos((_e286 * 0.095f))) * 0.32f));
            let _e293 = ncoord[0u];
            let _e295 = ncoord[1u];
            let _e297 = t;
            n1_ = sin((_e293 + sin(((_e295 * 1.65f) + (_e297 * 0.21f)))));
            let _e304 = ncoord[1u];
            let _e307 = ncoord[0u];
            let _e309 = t;
            n2_ = cos(((_e304 * 1.25f) - sin(((_e307 * 0.85f) + (_e309 * 0.33f)))));
            let _e315 = n1_;
            let _e317 = n2_;
            grain = ((_e315 * 0.52f) + (_e317 * 0.48f));
            let _e320 = shimmerSlow;
            let _e321 = shimmerMid;
            let _e323 = grain;
            coronaShimmer = ((_e320 * _e321) * (0.88f + (0.12f * _e323)));
            let _e327 = dist;
            let _e328 = innerEdge;
            let _e330 = outerEdge;
            let _e331 = innerEdge;
            shell01_ = clamp(((_e327 - _e328) / max((_e330 - _e331), 0.0001f)), 0f, 1f);
            let _e336 = shell01_;
            bandEdge = smoothstep(0f, 0.08f, (1f - _e336));
            let _e339 = bandEdge;
            band = pow(_e339, 2.45f);
            let _e341 = shell01_;
            annular = _e341;
            let _e342 = angle;
            let _e344 = t;
            rimPulse = (0.84f + (0.16f * sin(((_e342 * 5f) + (_e344 * 0.58f)))));
            let _e350 = annular;
            let _e351 = annular;
            let _e354 = rimPulse;
            rimBoost = (1f + ((0.2f * (_e350 * _e351)) * _e354));
            let _e357 = band;
            let _e359 = coronaShimmer;
            let _e361 = rimBoost;
            glow = ((pow(_e357, 1.15f) * _e359) * _e361);
            colNear = vec3<f32>(1f, 0.95f, 0.72f);
            colMid = vec3<f32>(1f, 0.74f, 0.22f);
            colFar = vec3<f32>(0.9f, 0.2f, 0.06f);
            let _e363 = shell01_;
            chroma = _e363;
            let _e364 = colNear;
            let _e365 = colMid;
            let _e366 = chroma;
            coronaTint = mix(_e364, _e365, vec3(smoothstep(0f, 0.5f, _e366)));
            let _e370 = coronaTint;
            let _e371 = colFar;
            let _e372 = chroma;
            coronaTint = mix(_e370, _e371, vec3(smoothstep(0.35f, 1f, _e372)));
            let _e376 = coronaTint;
            let _e377 = glow;
            corona = ((_e376 * _e377) * 0.72f);
            let _e380 = dist;
            let _e381 = coreRadius;
            core = pow(max(0f, (1f - (_e380 / _e381))), 2.2f);
            let _e386 = t;
            let _e388 = grain;
            coreShimmer = (0.972f + (0.028f * sin(((_e386 * 0.62f) + (_e388 * 1.3f)))));
            coreHot = vec3<f32>(1f, 0.99f, 0.9f);
            coreWarm = vec3<f32>(1f, 0.93f, 0.62f);
            let _e394 = dist;
            let _e395 = coreRadius;
            coreMix = clamp((_e394 / max(_e395, 0.0001f)), 0f, 1f);
            let _e399 = coreHot;
            let _e400 = coreWarm;
            let _e401 = coreMix;
            let _e402 = coreMix;
            coreColor = mix(_e399, _e400, vec3((_e401 * _e402)));
            let _e406 = coreColor;
            let _e407 = core;
            let _e410 = coreShimmer;
            let _e412 = corona;
            let _e414 = outRgb;
            outRgb = (_e414 + ((((_e406 * _e407) * 0.96f) * _e410) + _e412));
            continue;
        } else {
            break;
        }
        continuing {
            let _e416 = i;
            i = (_e416 + 1i);
        }
    }
    let _e418 = outRgb;
    outFragColor = vec4<f32>(_e418.x, _e418.y, _e418.z, 1f);
    return;
}

@fragment
fn main(@location(0) inUV: vec2<f32>) -> @location(0) vec4<f32> {
    inUV_1 = inUV;
    main_1();
    let _e3 = outFragColor;
    return _e3;
}
