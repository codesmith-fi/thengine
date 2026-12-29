diagnostic(off, derivative_uniformity);
struct StarCoronaUBO {
    innerColorLimb: vec4<f32>,
    midColorFalloff: vec4<f32>,
    outerColorStreamer: vec4<f32>,
    animSeedIntensity: vec4<f32>,
}

struct SceneFragmentUBO {
    lightPosIntensity: vec4<f32>,
    lightColorTime: vec4<f32>,
    ambientColorIntensity: vec4<f32>,
    cameraPosPad: vec4<f32>,
}

struct MaterialFragmentUBO {
    baseColor: vec4<f32>,
    materialParams: vec4<f32>,
}

var<private> inLocalPos_1: vec3<f32>;
@group(3) @binding(2)
var<uniform> corona: StarCoronaUBO;
@group(3) @binding(0)
var<uniform> scene: SceneFragmentUBO;
@group(3) @binding(1)
var<uniform> mat: MaterialFragmentUBO;
var<private> outFragColor: vec4<f32>;
var<private> inWorldPos_1: vec3<f32>;
var<private> inWorldNormal_1: vec3<f32>;
var<private> inColor_1: vec4<f32>;

fn hash22u_u0028_vf2_u003b(p: ptr<function, vec2<f32>>) -> vec2<f32> {
    var q: vec2<u32>;

    let _e96 = (*p);
    q = (bitcast<vec2<u32>>(vec2<i32>(floor(_e96))) * vec2<u32>(1597334673u, 3812015801u));
    let _e102 = q[0u];
    let _e104 = q[1u];
    q = (vec2((_e102 ^ _e104)) * vec2<u32>(1597334673u, 3812015801u));
    let _e108 = q;
    return (vec2<f32>(_e108) * 0.00000000023283064f);
}

fn noise2_u0028_vf2_u003b(p_1: ptr<function, vec2<f32>>) -> f32 {
    var i: vec2<f32>;
    var f: vec2<f32>;
    var u: vec2<f32>;
    var a: f32;
    var param: vec2<f32>;
    var b: f32;
    var param_1: vec2<f32>;
    var c: f32;
    var param_2: vec2<f32>;
    var d: f32;
    var param_3: vec2<f32>;

    let _e106 = (*p_1);
    i = floor(_e106);
    let _e108 = (*p_1);
    f = fract(_e108);
    let _e110 = f;
    let _e111 = f;
    let _e113 = f;
    u = ((_e110 * _e111) * (vec2(3f) - (_e113 * 2f)));
    let _e118 = i;
    param = _e118;
    let _e119 = hash22u_u0028_vf2_u003b((&param));
    a = _e119.x;
    let _e121 = i;
    param_1 = (_e121 + vec2<f32>(1f, 0f));
    let _e123 = hash22u_u0028_vf2_u003b((&param_1));
    b = _e123.x;
    let _e125 = i;
    param_2 = (_e125 + vec2<f32>(0f, 1f));
    let _e127 = hash22u_u0028_vf2_u003b((&param_2));
    c = _e127.x;
    let _e129 = i;
    param_3 = (_e129 + vec2<f32>(1f, 1f));
    let _e131 = hash22u_u0028_vf2_u003b((&param_3));
    d = _e131.x;
    let _e133 = a;
    let _e134 = b;
    let _e136 = u[0u];
    let _e138 = c;
    let _e139 = d;
    let _e141 = u[0u];
    let _e144 = u[1u];
    return mix(mix(_e133, _e134, _e136), mix(_e138, _e139, _e141), _e144);
}

fn fbm2_u0028_vf2_u003b(p_2: ptr<function, vec2<f32>>) -> f32 {
    var v: f32;
    var a_1: f32;
    var rot: mat2x2<f32>;
    var i_1: i32;
    var param_4: vec2<f32>;

    v = 0f;
    a_1 = 0.52f;
    rot = mat2x2<f32>(vec2<f32>(0.8f, 0.6f), vec2<f32>(-0.6f, 0.8f));
    i_1 = 0i;
    loop {
        let _e100 = i_1;
        if (_e100 < 4i) {
            let _e102 = a_1;
            let _e103 = (*p_2);
            param_4 = _e103;
            let _e104 = noise2_u0028_vf2_u003b((&param_4));
            let _e106 = v;
            v = (_e106 + (_e102 * _e104));
            let _e108 = rot;
            let _e109 = (*p_2);
            (*p_2) = (((_e108 * _e109) * 2.04f) + vec2<f32>(5.2f, -3.7f));
            let _e113 = a_1;
            a_1 = (_e113 * 0.5f);
            continue;
        } else {
            break;
        }
        continuing {
            let _e115 = i_1;
            i_1 = (_e115 + 1i);
        }
    }
    let _e117 = v;
    return _e117;
}

fn main_1() {
    var uv: vec2<f32>;
    var r: f32;
    var gauss: f32;
    var limbR: f32;
    var falloff: f32;
    var sharpness: f32;
    var animSpeed: f32;
    var seedOff: f32;
    var corGain: f32;
    var promStr: f32;
    var t: f32;
    var dir: vec2<f32>;
    var local: vec2<f32>;
    var seedVec: vec2<f32>;
    var outerSpan: f32;
    var rOut: f32;
    var streamerFreq: f32;
    var raysCoarse: f32;
    var param_5: vec2<f32>;
    var raysFine: f32;
    var param_6: vec2<f32>;
    var rotDir: vec2<f32>;
    var needleNoise: f32;
    var param_7: vec2<f32>;
    var needles: f32;
    var streamerMod: f32;
    var loopArc: f32;
    var param_8: vec2<f32>;
    var limbShell: f32;
    var prominenceGlow: f32;
    var innerChromosphere: f32;
    var midCorona: f32;
    var outerEnvelope: f32;
    var intensity: f32;
    var innerCol: vec3<f32>;
    var midCol: vec3<f32>;
    var outerCol: vec3<f32>;
    var col: vec3<f32>;
    var outRgb: vec3<f32>;
    var lum: f32;

    let _e134 = inLocalPos_1;
    uv = _e134.xy;
    let _e136 = uv;
    r = length(_e136);
    let _e138 = r;
    let _e140 = r;
    gauss = exp(((-(_e138) * _e140) * 2.85f));
    let _e144 = gauss;
    let _e146 = r;
    if ((_e144 < 0.002f) || (_e146 >= 1.05f)) {
        discard;
    }
    let _e151 = corona.innerColorLimb[3u];
    limbR = clamp(_e151, 0.16f, 0.5f);
    let _e155 = corona.midColorFalloff[3u];
    falloff = max(_e155, 1.5f);
    let _e159 = corona.outerColorStreamer[3u];
    sharpness = clamp(_e159, 0f, 1f);
    let _e163 = corona.animSeedIntensity[0u];
    animSpeed = _e163;
    let _e166 = corona.animSeedIntensity[1u];
    seedOff = _e166;
    let _e169 = corona.animSeedIntensity[2u];
    corGain = max(_e169, 0.4f);
    let _e173 = corona.animSeedIntensity[3u];
    promStr = clamp(_e173, 0f, 1f);
    let _e177 = scene.lightColorTime[3u];
    let _e178 = animSpeed;
    t = (_e177 * _e178);
    let _e180 = r;
    if (_e180 > 0.0001f) {
        let _e182 = uv;
        let _e183 = r;
        local = (_e182 / vec2(_e183));
    } else {
        local = vec2<f32>(1f, 0f);
    }
    let _e186 = local;
    dir = _e186;
    let _e187 = seedOff;
    let _e189 = seedOff;
    seedVec = vec2<f32>((_e187 * 0.37f), (-(_e189) * 0.23f));
    let _e193 = limbR;
    outerSpan = max((1f - _e193), 0.25f);
    let _e196 = r;
    let _e197 = limbR;
    let _e201 = outerSpan;
    rOut = (max((_e196 - (_e197 * 0.86f)), 0f) / _e201);
    let _e203 = sharpness;
    streamerFreq = mix(2.6f, 5.4f, _e203);
    let _e205 = dir;
    let _e206 = streamerFreq;
    let _e208 = rOut;
    let _e210 = t;
    let _e213 = t;
    let _e217 = seedVec;
    param_5 = (((_e205 * _e206) + vec2<f32>(((_e208 * 1.4f) - (_e210 * 0.2f)), (_e213 * 0.09f))) + _e217);
    let _e219 = fbm2_u0028_vf2_u003b((&param_5));
    raysCoarse = _e219;
    let _e220 = dir;
    let _e221 = streamerFreq;
    let _e224 = rOut;
    let _e226 = t;
    let _e229 = t;
    let _e234 = seedVec;
    param_6 = (((_e220 * (_e221 * 2.15f)) + vec2<f32>(((_e224 * 2.3f) - (_e226 * 0.32f)), (-(_e229) * 0.14f))) - _e234);
    let _e236 = fbm2_u0028_vf2_u003b((&param_6));
    raysFine = _e236;
    let _e238 = dir[0u];
    let _e241 = dir[1u];
    let _e245 = dir[0u];
    let _e248 = dir[1u];
    rotDir = vec2<f32>(((_e238 * 0.866f) - (_e241 * 0.5f)), ((_e245 * 0.5f) + (_e248 * 0.866f)));
    let _e252 = rotDir;
    let _e254 = t;
    let _e257 = rOut;
    let _e261 = seedVec;
    param_7 = (((_e252 * 11f) + vec2<f32>((-(_e254) * 0.18f), (_e257 * 0.9f))) + (_e261 * 1.7f));
    let _e264 = fbm2_u0028_vf2_u003b((&param_7));
    needleNoise = _e264;
    let _e265 = needleNoise;
    let _e268 = sharpness;
    needles = pow(clamp((_e265 * 1.25f), 0f, 1f), mix(1.4f, 3.2f, _e268));
    let _e271 = raysCoarse;
    let _e272 = raysFine;
    let _e276 = raysFine;
    let _e277 = needles;
    let _e281 = sharpness;
    streamerMod = mix((0.68f + (0.62f * mix(_e271, _e272, 0.42f))), (0.42f + (1.05f * mix(_e276, _e277, 0.55f))), _e281);
    let _e283 = dir;
    let _e285 = rOut;
    let _e287 = t;
    let _e292 = t;
    let _e297 = seedVec;
    param_8 = (((_e283 * 7.5f) + vec2<f32>((sin(((_e285 * 8f) - (_e287 * 0.55f))) * 0.45f), cos((_e292 * 0.28f)))) + (_e297 * 2.3f));
    let _e300 = fbm2_u0028_vf2_u003b((&param_8));
    loopArc = _e300;
    let _e301 = r;
    let _e302 = limbR;
    let _e307 = limbR;
    limbShell = exp((-(max((_e301 - (_e302 * 0.95f)), 0f)) / (_e307 * 0.34f)));
    let _e311 = loopArc;
    let _e313 = limbShell;
    let _e315 = promStr;
    prominenceGlow = (((smoothstep(0.46f, 0.82f, _e311) * _e313) * _e315) * 0.85f);
    let _e318 = rOut;
    let _e320 = falloff;
    innerChromosphere = exp((-(_e318) * (_e320 * 1.85f)));
    let _e324 = rOut;
    let _e326 = falloff;
    midCorona = (exp((-(_e324) * _e326)) * 0.66f);
    let _e330 = rOut;
    let _e332 = falloff;
    let _e336 = sharpness;
    outerEnvelope = (exp((-(_e330) * (_e332 * 0.48f))) * mix(0.38f, 0.22f, _e336));
    let _e339 = innerChromosphere;
    let _e340 = streamerMod;
    let _e344 = midCorona;
    let _e345 = streamerMod;
    let _e348 = outerEnvelope;
    let _e349 = raysCoarse;
    let _e354 = prominenceGlow;
    let _e356 = gauss;
    intensity = (((((_e339 * (0.85f + (0.4f * _e340))) + (_e344 * _e345)) + (_e348 * (0.55f + (0.65f * _e349)))) + _e354) * _e356);
    let _e359 = corona.innerColorLimb;
    innerCol = _e359.xyz;
    let _e362 = corona.midColorFalloff;
    midCol = _e362.xyz;
    let _e365 = corona.outerColorStreamer;
    outerCol = _e365.xyz;
    let _e367 = innerCol;
    let _e368 = midCol;
    let _e369 = rOut;
    col = mix(_e367, _e368, vec3(smoothstep(0.04f, 0.36f, _e369)));
    let _e373 = col;
    let _e374 = outerCol;
    let _e375 = rOut;
    col = mix(_e373, _e374, vec3(smoothstep(0.32f, 0.82f, _e375)));
    let _e379 = col;
    let _e381 = mat.baseColor;
    let _e384 = corGain;
    let _e387 = mat.baseColor[3u];
    let _e389 = intensity;
    outRgb = ((_e379 * _e381.xyz) * ((_e384 * _e387) * _e389));
    let _e392 = outRgb;
    lum = dot(_e392, vec3<f32>(0.2126f, 0.7152f, 0.0722f));
    let _e394 = outRgb;
    let _e395 = lum;
    let _e397 = lum;
    outRgb = mix(_e394, vec3(_e395), vec3(clamp(((_e397 - 0.85f) * 0.35f), 0f, 0.45f)));
    let _e403 = outRgb;
    let _e404 = outRgb;
    outRgb = (_e403 / (vec3<f32>(1f, 1f, 1f) + (_e404 * 0.28f)));
    let _e408 = outRgb;
    let _e409 = intensity;
    let _e412 = mat.baseColor[3u];
    outFragColor = vec4<f32>(_e408.x, _e408.y, _e408.z, clamp((_e409 * _e412), 0f, 1f));
    return;
}

@fragment
fn main(@location(2) inLocalPos: vec3<f32>, @location(0) inWorldPos: vec3<f32>, @location(1) inWorldNormal: vec3<f32>, @location(3) inColor: vec4<f32>) -> @location(0) vec4<f32> {
    inLocalPos_1 = inLocalPos;
    inWorldPos_1 = inWorldPos;
    inWorldNormal_1 = inWorldNormal;
    inColor_1 = inColor;
    main_1();
    let _e9 = outFragColor;
    return _e9;
}
