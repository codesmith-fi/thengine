diagnostic(off, derivative_uniformity);
struct SceneFragmentUBO {
    lightPosIntensity: vec4<f32>,
    lightColorTime: vec4<f32>,
    ambientColorIntensity: vec4<f32>,
    cameraPosPad: vec4<f32>,
}

struct GasGiantUBO {
    colorPrimarySeed: vec4<f32>,
    colorSecondaryBand: vec4<f32>,
    colorStormTurb: vec4<f32>,
    stormParams: vec4<f32>,
}

struct MaterialFragmentUBO {
    baseColor: vec4<f32>,
    materialParams: vec4<f32>,
}

var<private> inLocalPos_1: vec3<f32>;
@group(3) @binding(0)
var<uniform> scene: SceneFragmentUBO;
@group(3) @binding(2)
var<uniform> giant: GasGiantUBO;
var<private> inWorldNormal_1: vec3<f32>;
var<private> inWorldPos_1: vec3<f32>;
@group(3) @binding(1)
var<uniform> mat: MaterialFragmentUBO;
var<private> outFragColor: vec4<f32>;
var<private> inColor_1: vec4<f32>;

fn hash33grad_u0028_vf3_u003b(p: ptr<function, vec3<f32>>) -> vec3<f32> {
    var q: vec3<u32>;
    var v: vec3<f32>;

    let _e111 = (*p);
    q = (bitcast<vec3<u32>>(vec3<i32>(floor(_e111))) * vec3<u32>(1597334673u, 3812015801u, 2798796415u));
    let _e117 = q[0u];
    let _e119 = q[1u];
    let _e122 = q[2u];
    q = (vec3(((_e117 ^ _e119) ^ _e122)) * vec3<u32>(1597334673u, 3812015801u, 2798796415u));
    let _e126 = q;
    v = (((vec3<f32>(_e126) * 0.00000000023283064f) * 2f) - vec3(1f));
    let _e132 = v;
    return normalize((_e132 + vec3<f32>(0.00001f, 0.00001f, 0.00001f)));
}

fn perlin3D_u0028_vf3_u003b(p_1: ptr<function, vec3<f32>>) -> f32 {
    var i: vec3<f32>;
    var f: vec3<f32>;
    var u: vec3<f32>;
    var n000_: f32;
    var param: vec3<f32>;
    var n100_: f32;
    var param_1: vec3<f32>;
    var n010_: f32;
    var param_2: vec3<f32>;
    var n110_: f32;
    var param_3: vec3<f32>;
    var n001_: f32;
    var param_4: vec3<f32>;
    var n101_: f32;
    var param_5: vec3<f32>;
    var n011_: f32;
    var param_6: vec3<f32>;
    var n111_: f32;
    var param_7: vec3<f32>;
    var nx00_: f32;
    var nx10_: f32;
    var nx01_: f32;
    var nx11_: f32;
    var nxy0_: f32;
    var nxy1_: f32;

    let _e134 = (*p_1);
    i = floor(_e134);
    let _e136 = (*p_1);
    f = fract(_e136);
    let _e138 = f;
    let _e139 = f;
    let _e141 = f;
    let _e143 = f;
    let _e144 = f;
    u = (((_e138 * _e139) * _e141) * ((_e143 * ((_e144 * 6f) - vec3(15f))) + vec3(10f)));
    let _e152 = i;
    param = (_e152 + vec3<f32>(0f, 0f, 0f));
    let _e154 = hash33grad_u0028_vf3_u003b((&param));
    let _e155 = f;
    n000_ = dot(_e154, (_e155 - vec3<f32>(0f, 0f, 0f)));
    let _e158 = i;
    param_1 = (_e158 + vec3<f32>(1f, 0f, 0f));
    let _e160 = hash33grad_u0028_vf3_u003b((&param_1));
    let _e161 = f;
    n100_ = dot(_e160, (_e161 - vec3<f32>(1f, 0f, 0f)));
    let _e164 = i;
    param_2 = (_e164 + vec3<f32>(0f, 1f, 0f));
    let _e166 = hash33grad_u0028_vf3_u003b((&param_2));
    let _e167 = f;
    n010_ = dot(_e166, (_e167 - vec3<f32>(0f, 1f, 0f)));
    let _e170 = i;
    param_3 = (_e170 + vec3<f32>(1f, 1f, 0f));
    let _e172 = hash33grad_u0028_vf3_u003b((&param_3));
    let _e173 = f;
    n110_ = dot(_e172, (_e173 - vec3<f32>(1f, 1f, 0f)));
    let _e176 = i;
    param_4 = (_e176 + vec3<f32>(0f, 0f, 1f));
    let _e178 = hash33grad_u0028_vf3_u003b((&param_4));
    let _e179 = f;
    n001_ = dot(_e178, (_e179 - vec3<f32>(0f, 0f, 1f)));
    let _e182 = i;
    param_5 = (_e182 + vec3<f32>(1f, 0f, 1f));
    let _e184 = hash33grad_u0028_vf3_u003b((&param_5));
    let _e185 = f;
    n101_ = dot(_e184, (_e185 - vec3<f32>(1f, 0f, 1f)));
    let _e188 = i;
    param_6 = (_e188 + vec3<f32>(0f, 1f, 1f));
    let _e190 = hash33grad_u0028_vf3_u003b((&param_6));
    let _e191 = f;
    n011_ = dot(_e190, (_e191 - vec3<f32>(0f, 1f, 1f)));
    let _e194 = i;
    param_7 = (_e194 + vec3<f32>(1f, 1f, 1f));
    let _e196 = hash33grad_u0028_vf3_u003b((&param_7));
    let _e197 = f;
    n111_ = dot(_e196, (_e197 - vec3<f32>(1f, 1f, 1f)));
    let _e200 = n000_;
    let _e201 = n100_;
    let _e203 = u[0u];
    nx00_ = mix(_e200, _e201, _e203);
    let _e205 = n010_;
    let _e206 = n110_;
    let _e208 = u[0u];
    nx10_ = mix(_e205, _e206, _e208);
    let _e210 = n001_;
    let _e211 = n101_;
    let _e213 = u[0u];
    nx01_ = mix(_e210, _e211, _e213);
    let _e215 = n011_;
    let _e216 = n111_;
    let _e218 = u[0u];
    nx11_ = mix(_e215, _e216, _e218);
    let _e220 = nx00_;
    let _e221 = nx10_;
    let _e223 = u[1u];
    nxy0_ = mix(_e220, _e221, _e223);
    let _e225 = nx01_;
    let _e226 = nx11_;
    let _e228 = u[1u];
    nxy1_ = mix(_e225, _e226, _e228);
    let _e230 = nxy0_;
    let _e231 = nxy1_;
    let _e233 = u[2u];
    return ((mix(_e230, _e231, _e233) * 0.5f) + 0.5f);
}

fn fbm4_u0028_vf3_u003b(p_2: ptr<function, vec3<f32>>) -> f32 {
    var v_1: f32;
    var a: f32;
    var i_1: i32;
    var param_8: vec3<f32>;

    v_1 = 0f;
    a = 0.5f;
    i_1 = 0i;
    loop {
        let _e113 = i_1;
        if (_e113 < 4i) {
            let _e115 = a;
            let _e116 = (*p_2);
            param_8 = _e116;
            let _e117 = perlin3D_u0028_vf3_u003b((&param_8));
            let _e119 = v_1;
            v_1 = (_e119 + (_e115 * _e117));
            let _e121 = (*p_2);
            (*p_2) = ((_e121 * 2.06f) + vec3<f32>(9.3f, -6.1f, 4.7f));
            let _e124 = a;
            a = (_e124 * 0.5f);
            continue;
        } else {
            break;
        }
        continuing {
            let _e126 = i_1;
            i_1 = (_e126 + 1i);
        }
    }
    let _e128 = v_1;
    return _e128;
}

fn rotateY_u0028_vf3_u003b_f1_u003b(v_2: ptr<function, vec3<f32>>, a_1: ptr<function, f32>) -> vec3<f32> {
    var c: f32;
    var s: f32;

    let _e112 = (*a_1);
    c = cos(_e112);
    let _e114 = (*a_1);
    s = sin(_e114);
    let _e116 = c;
    let _e118 = (*v_2)[0u];
    let _e120 = s;
    let _e122 = (*v_2)[2u];
    let _e126 = (*v_2)[1u];
    let _e127 = s;
    let _e130 = (*v_2)[0u];
    let _e132 = c;
    let _e134 = (*v_2)[2u];
    return vec3<f32>(((_e116 * _e118) + (_e120 * _e122)), _e126, ((-(_e127) * _e130) + (_e132 * _e134)));
}

fn main_1() {
    var u_1: vec3<f32>;
    var t: f32;
    var seed: f32;
    var bandFreq: f32;
    var turb: f32;
    var stormInt: f32;
    var jetWind: f32;
    var uFlow: vec3<f32>;
    var param_9: vec3<f32>;
    var param_10: f32;
    var seedVec: vec3<f32>;
    var q_1: vec3<f32>;
    var param_11: vec3<f32>;
    var param_12: vec3<f32>;
    var param_13: vec3<f32>;
    var fineSwirl: f32;
    var param_14: vec3<f32>;
    var yWarped: f32;
    var bandWave1_: f32;
    var bandWave2_: f32;
    var bandMix: f32;
    var colPrimary: vec3<f32>;
    var colSecondary: vec3<f32>;
    var colStorm: vec3<f32>;
    var colHighlight: vec3<f32>;
    var surf: vec3<f32>;
    var polarMask: f32;
    var stormCenter: vec3<f32>;
    var refUp: vec3<f32>;
    var sTan: vec3<f32>;
    var sBit: vec3<f32>;
    var dSpot: vec3<f32>;
    var sx: f32;
    var sy: f32;
    var spotR: f32;
    var spotAngle: f32;
    var spiral: f32;
    var spotMask: f32;
    var vortexCol: vec3<f32>;
    var eddyNoise: f32;
    var param_15: vec3<f32>;
    var eddyMask: f32;
    var N: vec3<f32>;
    var L: vec3<f32>;
    var V: vec3<f32>;
    var ndotl: f32;
    var ndotv: f32;
    var diffuse: f32;
    var limbDarkening: f32;
    var starLight: vec3<f32>;
    var ambient: vec3<f32>;
    var finalCol: vec3<f32>;

    let _e160 = inLocalPos_1;
    u_1 = normalize(_e160);
    let _e164 = scene.lightColorTime[3u];
    t = _e164;
    let _e167 = giant.colorPrimarySeed[3u];
    seed = _e167;
    let _e170 = giant.colorSecondaryBand[3u];
    bandFreq = max(_e170, 1f);
    let _e174 = giant.colorStormTurb[3u];
    turb = _e174;
    let _e177 = giant.stormParams[0u];
    stormInt = _e177;
    let _e179 = u_1[1u];
    let _e180 = bandFreq;
    let _e185 = t;
    jetWind = ((sin(((_e179 * _e180) * 1.45f)) * 0.032f) * _e185);
    let _e187 = u_1;
    param_9 = _e187;
    let _e188 = jetWind;
    param_10 = _e188;
    let _e189 = rotateY_u0028_vf3_u003b_f1_u003b((&param_9), (&param_10));
    uFlow = _e189;
    let _e190 = seed;
    let _e191 = seed;
    let _e194 = seed;
    seedVec = vec3<f32>(_e190, (-(_e191) * 0.7f), (_e194 * 1.3f));
    let _e197 = uFlow;
    let _e199 = seedVec;
    param_11 = ((_e197 * vec3<f32>(2.8f, 5.2f, 2.8f)) + _e199);
    let _e201 = fbm4_u0028_vf3_u003b((&param_11));
    let _e202 = uFlow;
    let _e204 = seedVec;
    param_12 = (((_e202 * vec3<f32>(3.4f, 6f, 3.4f)) + _e204) + vec3<f32>(5.2f, -3.1f, 8.4f));
    let _e207 = fbm4_u0028_vf3_u003b((&param_12));
    let _e208 = uFlow;
    let _e210 = seedVec;
    param_13 = (((_e208 * vec3<f32>(2.8f, 5.2f, 2.8f)) + _e210) + vec3<f32>(-4.7f, 6.9f, -2.2f));
    let _e213 = fbm4_u0028_vf3_u003b((&param_13));
    q_1 = (vec3<f32>(_e201, _e207, _e213) - vec3(0.5f));
    let _e217 = uFlow;
    let _e219 = q_1;
    let _e220 = turb;
    let _e224 = seedVec;
    param_14 = (((_e217 * vec3<f32>(6.5f, 11f, 6.5f)) + (_e219 * (2.6f * _e220))) + _e224);
    let _e226 = fbm4_u0028_vf3_u003b((&param_14));
    fineSwirl = (_e226 - 0.5f);
    let _e229 = u_1[1u];
    let _e231 = q_1[1u];
    let _e232 = turb;
    let _e236 = fineSwirl;
    let _e237 = turb;
    yWarped = ((_e229 + (_e231 * (0.2f * _e232))) + (_e236 * (0.075f * _e237)));
    let _e241 = yWarped;
    let _e242 = bandFreq;
    let _e246 = q_1[0u];
    let _e248 = turb;
    bandWave1_ = (0.5f + (0.5f * sin((((_e241 * _e242) * 3.1415927f) + ((_e246 * 2.4f) * _e248)))));
    let _e254 = yWarped;
    let _e255 = bandFreq;
    let _e258 = fineSwirl;
    let _e260 = turb;
    bandWave2_ = (0.5f + (0.5f * cos((((_e254 * _e255) * 6.2831855f) + ((_e258 * 3.8f) * _e260)))));
    let _e266 = bandWave1_;
    let _e268 = bandWave2_;
    bandMix = clamp(((_e266 * 0.68f) + (_e268 * 0.32f)), 0f, 1f);
    let _e273 = giant.colorPrimarySeed;
    colPrimary = _e273.xyz;
    let _e276 = giant.colorSecondaryBand;
    colSecondary = _e276.xyz;
    let _e279 = giant.colorStormTurb;
    colStorm = _e279.xyz;
    let _e281 = colPrimary;
    colHighlight = mix(_e281, vec3<f32>(0.98f, 0.96f, 0.92f), vec3(0.42f));
    let _e284 = colSecondary;
    let _e285 = colPrimary;
    let _e286 = bandMix;
    surf = mix(_e284, _e285, vec3(smoothstep(0.18f, 0.82f, _e286)));
    let _e290 = surf;
    let _e291 = colHighlight;
    let _e292 = bandMix;
    surf = mix(_e290, _e291, vec3((smoothstep(0.74f, 0.96f, _e292) * 0.55f)));
    let _e298 = u_1[1u];
    polarMask = smoothstep(0.7f, 0.96f, abs(_e298));
    let _e301 = surf;
    let _e302 = colSecondary;
    let _e304 = polarMask;
    surf = mix(_e301, (_e302 * 0.72f), vec3((_e304 * 0.65f)));
    let _e308 = stormInt;
    if (_e308 > 0.01f) {
        stormCenter = vec3<f32>(0.45215285f, -0.34162658f, 0.823923f);
        refUp = vec3<f32>(0f, 1f, 0f);
        let _e310 = refUp;
        let _e311 = stormCenter;
        sTan = normalize(cross(_e310, _e311));
        let _e314 = stormCenter;
        let _e315 = sTan;
        sBit = cross(_e314, _e315);
        let _e317 = u_1;
        let _e318 = stormCenter;
        dSpot = (_e317 - _e318);
        let _e320 = dSpot;
        let _e321 = sTan;
        sx = (dot(_e320, _e321) / 0.24f);
        let _e324 = dSpot;
        let _e325 = sBit;
        sy = (dot(_e324, _e325) / 0.13f);
        let _e328 = sx;
        let _e329 = sx;
        let _e331 = sy;
        let _e332 = sy;
        spotR = sqrt(((_e328 * _e329) + (_e331 * _e332)));
        let _e336 = spotR;
        if (_e336 < 1.25f) {
            let _e338 = sy;
            let _e339 = sx;
            let _e341 = spotR;
            let _e345 = t;
            spotAngle = ((atan2(_e338, _e339) + ((1.25f - _e341) * 4.5f)) + (_e345 * 0.15f));
            let _e348 = spotAngle;
            let _e350 = spotR;
            let _e353 = fineSwirl;
            spiral = (0.5f + (0.5f * sin((((_e348 * 3f) + (_e350 * 9f)) + (_e353 * 4f)))));
            let _e359 = spotR;
            let _e361 = stormInt;
            spotMask = (smoothstep(1.12f, 0.18f, _e359) * _e361);
            let _e363 = colStorm;
            let _e365 = colStorm;
            let _e367 = spiral;
            vortexCol = mix((_e363 * 0.75f), (_e365 * 1.25f), vec3(_e367));
            let _e370 = surf;
            let _e371 = vortexCol;
            let _e372 = spotMask;
            surf = mix(_e370, _e371, vec3((_e372 * 0.88f)));
        }
        let _e376 = uFlow;
        let _e378 = q_1;
        let _e381 = seedVec;
        param_15 = (((_e376 * 9.5f) + (_e378 * 3.2f)) + _e381);
        let _e383 = fbm4_u0028_vf3_u003b((&param_15));
        eddyNoise = _e383;
        let _e384 = eddyNoise;
        let _e386 = polarMask;
        let _e389 = stormInt;
        eddyMask = (((smoothstep(0.68f, 0.86f, _e384) * (1f - _e386)) * _e389) * 0.55f);
        let _e392 = surf;
        let _e393 = colStorm;
        let _e394 = eddyMask;
        surf = mix(_e392, _e393, vec3(_e394));
    }
    let _e397 = inWorldNormal_1;
    N = normalize(_e397);
    let _e400 = scene.lightPosIntensity;
    let _e402 = inWorldPos_1;
    L = normalize((_e400.xyz - _e402));
    let _e406 = scene.cameraPosPad;
    let _e408 = inWorldPos_1;
    V = normalize((_e406.xyz - _e408));
    let _e411 = N;
    let _e412 = L;
    ndotl = dot(_e411, _e412);
    let _e414 = N;
    let _e415 = V;
    ndotv = max(dot(_e414, _e415), 0f);
    let _e418 = ndotl;
    let _e420 = ndotl;
    diffuse = (smoothstep(-0.16f, 0.28f, _e418) * (0.12f + (0.88f * max(_e420, 0f))));
    let _e425 = ndotv;
    limbDarkening = mix(0.62f, 1f, pow(_e425, 0.38f));
    let _e429 = scene.lightColorTime;
    let _e433 = scene.lightPosIntensity[3u];
    starLight = (_e429.xyz * _e433);
    let _e436 = scene.ambientColorIntensity;
    let _e440 = scene.ambientColorIntensity[3u];
    ambient = ((_e436.xyz * _e440) * 0.22f);
    let _e443 = surf;
    let _e445 = mat.baseColor;
    let _e448 = ambient;
    let _e449 = starLight;
    let _e450 = diffuse;
    let _e454 = limbDarkening;
    finalCol = (((_e443 * _e445.xyz) * (_e448 + (_e449 * _e450))) * _e454);
    let _e456 = finalCol;
    outFragColor = vec4<f32>(_e456.x, _e456.y, _e456.z, 1f);
    return;
}

@fragment
fn main(@location(2) inLocalPos: vec3<f32>, @location(1) inWorldNormal: vec3<f32>, @location(0) inWorldPos: vec3<f32>, @location(3) inColor: vec4<f32>) -> @location(0) vec4<f32> {
    inLocalPos_1 = inLocalPos;
    inWorldNormal_1 = inWorldNormal;
    inWorldPos_1 = inWorldPos;
    inColor_1 = inColor;
    main_1();
    let _e9 = outFragColor;
    return _e9;
}
