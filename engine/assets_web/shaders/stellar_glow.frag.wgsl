diagnostic(off, derivative_uniformity);
struct StellarGlowParams {
    resolution: vec2<f32>,
    time: f32,
    starCount: f32,
    stars: array<vec4<f32>, 8>,
}

@group(3) @binding(0)
var<uniform> params: StellarGlowParams;
var<private> inUV_1: vec2<f32>;
var<private> outFragColor: vec4<f32>;

fn main_1() {
    var aspect: f32;
    var count: i32;
    var coronaAccum: vec3<f32>;
    var i: i32;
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

    let _e126 = params.resolution[0u];
    let _e129 = params.resolution[1u];
    aspect = (_e126 / max(_e129, 0.00001f));
    let _e133 = params.starCount;
    count = i32((_e133 + 0.5f));
    coronaAccum = vec3<f32>(0f, 0f, 0f);
    i = 0i;
    loop {
        let _e136 = i;
        if (_e136 < 8i) {
            let _e138 = i;
            let _e139 = count;
            if (_e138 >= _e139) {
                break;
            }
            let _e141 = i;
            let _e144 = params.stars[_e141];
            screenPos = _e144.xy;
            let _e146 = i;
            let _e150 = params.stars[_e146][3u];
            coreRadius = max(_e150, 0.0001f);
            let _e152 = inUV_1;
            let _e153 = screenPos;
            delta = (_e152 - _e153);
            let _e156 = delta[0u];
            let _e157 = aspect;
            let _e160 = delta[1u];
            aspectDelta = vec2<f32>((_e156 * _e157), _e160);
            let _e163 = aspectDelta[1u];
            let _e165 = aspectDelta[0u];
            angle = atan2(_e163, _e165);
            let _e167 = aspectDelta;
            dist = length(_e167);
            let _e170 = params.time;
            t = _e170;
            let _e171 = t;
            breathe = (0.93f + (0.07f * sin((_e171 * 0.31f))));
            let _e176 = angle;
            let _e178 = t;
            flareA = sin(((_e176 * 6f) + (_e178 * 0.52f)));
            let _e182 = angle;
            let _e184 = t;
            flareB = cos(((_e182 * 13f) - (_e184 * 0.67f)));
            let _e188 = angle;
            let _e190 = t;
            flareC = sin(((_e188 * 22f) + (_e190 * 0.28f)));
            let _e194 = flareA;
            let _e196 = flareB;
            let _e199 = flareC;
            protuberance = (((_e194 * 0.4f) + (_e196 * 0.35f)) + (_e199 * 0.25f));
            let _e202 = protuberance;
            radiusMod = (0.92f + (0.16f * (0.5f + (0.5f * _e202))));
            let _e207 = flareB;
            spanWobble = (1f + (0.11f * _e207));
            let _e210 = coreRadius;
            let _e211 = breathe;
            let _e213 = radiusMod;
            dynamicRadius = ((_e210 * _e211) * _e213);
            let _e215 = coreRadius;
            let _e216 = t;
            let _e218 = angle;
            innerEdge = (_e215 * (0.978f + (0.022f * sin(((_e216 * 0.18f) + (_e218 * 1.7f))))));
            let _e225 = innerEdge;
            let _e226 = dynamicRadius;
            let _e228 = spanWobble;
            outerEdge = (_e225 + max(((_e226 * 2.28f) * _e228), 0.0001f));
            let _e232 = t;
            shimmerSlow = (0.9f + (0.1f * sin((_e232 * 0.48f))));
            let _e237 = t;
            shimmerMid = (0.96f + (0.04f * sin(((_e237 * 1.12f) + 1.7f))));
            let _e243 = aspectDelta;
            let _e245 = t;
            let _e248 = t;
            ncoord = ((_e243 * 8.5f) + (vec2<f32>(sin((_e245 * 0.11f)), cos((_e248 * 0.095f))) * 0.32f));
            let _e255 = ncoord[0u];
            let _e257 = ncoord[1u];
            let _e259 = t;
            n1_ = sin((_e255 + sin(((_e257 * 1.65f) + (_e259 * 0.21f)))));
            let _e266 = ncoord[1u];
            let _e269 = ncoord[0u];
            let _e271 = t;
            n2_ = cos(((_e266 * 1.25f) - sin(((_e269 * 0.85f) + (_e271 * 0.33f)))));
            let _e277 = n1_;
            let _e279 = n2_;
            grain = ((_e277 * 0.52f) + (_e279 * 0.48f));
            let _e282 = shimmerSlow;
            let _e283 = shimmerMid;
            let _e285 = grain;
            coronaShimmer = ((_e282 * _e283) * (0.88f + (0.12f * _e285)));
            let _e289 = dist;
            let _e290 = innerEdge;
            let _e292 = outerEdge;
            let _e293 = innerEdge;
            shell01_ = clamp(((_e289 - _e290) / max((_e292 - _e293), 0.0001f)), 0f, 1f);
            let _e298 = shell01_;
            bandEdge = smoothstep(0f, 0.08f, (1f - _e298));
            let _e301 = bandEdge;
            band = pow(_e301, 2.45f);
            let _e303 = shell01_;
            annular = _e303;
            let _e304 = angle;
            let _e306 = t;
            rimPulse = (0.84f + (0.16f * sin(((_e304 * 5f) + (_e306 * 0.58f)))));
            let _e312 = annular;
            let _e313 = annular;
            let _e316 = rimPulse;
            rimBoost = (1f + ((0.2f * (_e312 * _e313)) * _e316));
            let _e319 = band;
            let _e321 = coronaShimmer;
            let _e323 = rimBoost;
            glow = ((pow(_e319, 1.15f) * _e321) * _e323);
            colNear = vec3<f32>(1f, 0.95f, 0.72f);
            colMid = vec3<f32>(1f, 0.74f, 0.22f);
            colFar = vec3<f32>(0.9f, 0.2f, 0.06f);
            let _e325 = shell01_;
            chroma = _e325;
            let _e326 = colNear;
            let _e327 = colMid;
            let _e328 = chroma;
            coronaTint = mix(_e326, _e327, vec3(smoothstep(0f, 0.5f, _e328)));
            let _e332 = coronaTint;
            let _e333 = colFar;
            let _e334 = chroma;
            coronaTint = mix(_e332, _e333, vec3(smoothstep(0.35f, 1f, _e334)));
            let _e338 = coronaTint;
            let _e339 = glow;
            corona = ((_e338 * _e339) * 0.72f);
            let _e342 = dist;
            let _e343 = coreRadius;
            core = pow(max(0f, (1f - (_e342 / _e343))), 2.2f);
            let _e348 = t;
            let _e350 = grain;
            coreShimmer = (0.972f + (0.028f * sin(((_e348 * 0.62f) + (_e350 * 1.3f)))));
            coreHot = vec3<f32>(1f, 0.99f, 0.9f);
            coreWarm = vec3<f32>(1f, 0.93f, 0.62f);
            let _e356 = dist;
            let _e357 = coreRadius;
            coreMix = clamp((_e356 / max(_e357, 0.0001f)), 0f, 1f);
            let _e361 = coreHot;
            let _e362 = coreWarm;
            let _e363 = coreMix;
            let _e364 = coreMix;
            coreColor = mix(_e361, _e362, vec3((_e363 * _e364)));
            let _e368 = coreColor;
            let _e369 = core;
            let _e372 = coreShimmer;
            let _e374 = corona;
            let _e376 = coronaAccum;
            coronaAccum = (_e376 + ((((_e368 * _e369) * 0.96f) * _e372) + _e374));
            continue;
        } else {
            break;
        }
        continuing {
            let _e378 = i;
            i = (_e378 + 1i);
        }
    }
    let _e380 = coronaAccum;
    outFragColor = vec4<f32>(_e380.x, _e380.y, _e380.z, 1f);
    return;
}

@fragment
fn main(@location(0) inUV: vec2<f32>) -> @location(0) vec4<f32> {
    inUV_1 = inUV;
    main_1();
    let _e3 = outFragColor;
    return _e3;
}
