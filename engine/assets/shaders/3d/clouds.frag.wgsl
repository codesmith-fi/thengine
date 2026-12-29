diagnostic(off, derivative_uniformity);
struct MaterialFragmentUBO {
    baseColor: vec4<f32>,
    materialParams: vec4<f32>,
}

struct GpuLight {
    posDirIntensity: vec4<f32>,
    colorRange: vec4<f32>,
    dirAtten: vec4<f32>,
    coneType: vec4<f32>,
}

struct SceneFragmentUBO {
    lightPosIntensity: vec4<f32>,
    lightColorTime: vec4<f32>,
    ambientColorIntensity: vec4<f32>,
    cameraPosPad: vec4<f32>,
    lightMeta: vec4<f32>,
    lights: array<GpuLight, 8>,
    secondaryPosIntensity: vec4<f32>,
    secondaryColorPad: vec4<f32>,
    skyBounceDirIntensity: vec4<f32>,
    skyBounceColorPad: vec4<f32>,
}

struct CloudQualityUBO {
    params: vec4<f32>,
    stormCenterRadius: vec4<f32>,
    stormState: vec4<f32>,
}

@group(3) @binding(1)
var<uniform> mat: MaterialFragmentUBO;
var<private> inWorldNormal_1: vec3<f32>;
var<private> inWorldPos_1: vec3<f32>;
@group(3) @binding(0)
var<uniform> scene: SceneFragmentUBO;
@group(3) @binding(2)
var<uniform> quality: CloudQualityUBO;
var<private> gl_FragCoord_1: vec4<f32>;
var<private> outFragColor: vec4<f32>;
var<private> inLocalPos_1: vec3<f32>;
var<private> inColor_1: vec4<f32>;

fn hash33u_u0028_vf3_u003b(p: ptr<function, vec3<f32>>) -> vec3<f32> {
    var q: vec3<u32>;

    let _e220 = (*p);
    q = (bitcast<vec3<u32>>(vec3<i32>(floor(_e220))) * vec3<u32>(1597334673u, 3812015801u, 2798796415u));
    let _e226 = q[0u];
    let _e228 = q[1u];
    let _e231 = q[2u];
    q = (vec3(((_e226 ^ _e228) ^ _e231)) * vec3<u32>(1597334673u, 3812015801u, 2798796415u));
    let _e235 = q;
    return (vec3<f32>(_e235) * 0.00000000023283064f);
}

fn hash13u_u0028_vf3_u003b(p_1: ptr<function, vec3<f32>>) -> f32 {
    var param: vec3<f32>;

    let _e220 = (*p_1);
    param = _e220;
    let _e221 = hash33u_u0028_vf3_u003b((&param));
    return _e221.x;
}

fn sampleStormLightning_u0028_vf3_u003b_f1_u003b_f1_u003b_f1_u003b_f1_u003b_f1_u003b(uRot: ptr<function, vec3<f32>>, h01_: ptr<function, f32>, stormCore: ptr<function, f32>, lightningActivity: ptr<function, f32>, stormSeed: ptr<function, f32>, t: ptr<function, f32>) -> f32 {
    var cellCoord: vec3<f32>;
    var cellId: vec3<f32>;
    var cellF: vec3<f32>;
    var cellOffset: f32;
    var param_1: vec3<f32>;
    var sliceRate: f32;
    var timeVal: f32;
    var sliceId: f32;
    var localT: f32;
    var trigger: f32;
    var param_2: vec3<f32>;
    var threshold: f32;
    var pulse1_: f32;
    var pulse2_: f32;
    var pulse: f32;
    var boltPos: vec3<f32>;
    var param_3: vec3<f32>;
    var d: f32;
    var spatial: f32;
    var heightWeight: f32;

    let _e244 = (*lightningActivity);
    let _e246 = (*stormCore);
    if ((_e244 <= 0.02f) || (_e246 <= 0.1f)) {
        return 0f;
    }
    let _e249 = (*uRot);
    let _e251 = (*stormSeed);
    let _e253 = (*stormSeed);
    cellCoord = ((_e249 * 14.5f) + vec3<f32>((_e251 * 0.37f), (-(_e253) * 0.21f), 5.1f));
    let _e258 = cellCoord;
    cellId = floor(_e258);
    let _e260 = cellCoord;
    cellF = fract(_e260);
    let _e262 = cellId;
    param_1 = (_e262 + vec3<f32>(13.7f, -7.3f, 21.1f));
    let _e264 = hash13u_u0028_vf3_u003b((&param_1));
    cellOffset = (_e264 * 17f);
    sliceRate = 2.15f;
    let _e266 = (*t);
    let _e267 = sliceRate;
    let _e269 = cellOffset;
    timeVal = ((_e266 * _e267) + _e269);
    let _e271 = timeVal;
    sliceId = floor(_e271);
    let _e273 = timeVal;
    localT = fract(_e273);
    let _e275 = cellId;
    let _e276 = sliceId;
    let _e278 = sliceId;
    let _e281 = (*stormSeed);
    param_2 = (_e275 + vec3<f32>((_e276 * 1.31f), (-(_e278) * 0.73f), _e281));
    let _e284 = hash13u_u0028_vf3_u003b((&param_2));
    trigger = _e284;
    let _e285 = (*lightningActivity);
    threshold = mix(0.994f, 0.968f, _e285);
    let _e287 = trigger;
    let _e288 = threshold;
    if (_e287 < _e288) {
        return 0f;
    }
    let _e290 = localT;
    pulse1_ = exp((-(_e290) * 20f));
    let _e294 = localT;
    pulse2_ = (0.7f * exp((-(abs((_e294 - 0.13f))) * 30f)));
    let _e301 = pulse1_;
    let _e302 = pulse2_;
    pulse = clamp((_e301 + _e302), 0f, 1.35f);
    let _e305 = cellId;
    let _e306 = sliceId;
    let _e308 = sliceId;
    param_3 = (_e305 + vec3<f32>((_e306 * 2.17f), 4.9f, (-(_e308) * 1.13f)));
    let _e313 = hash33u_u0028_vf3_u003b((&param_3));
    boltPos = _e313;
    let _e314 = cellF;
    let _e315 = boltPos;
    d = length((_e314 - _e315));
    let _e318 = d;
    spatial = smoothstep(0.68f, 0.06f, _e318);
    let _e320 = (*h01_);
    let _e322 = (*h01_);
    heightWeight = (smoothstep(0.1f, 0.45f, _e320) * (1f - smoothstep(0.82f, 1f, _e322)));
    let _e326 = pulse;
    let _e327 = spatial;
    let _e329 = heightWeight;
    let _e331 = (*stormCore);
    let _e333 = (*lightningActivity);
    return ((((_e326 * _e327) * _e329) * _e331) * _e333);
}

fn rotateY_u0028_vf3_u003b_f1_u003b(v: ptr<function, vec3<f32>>, a: ptr<function, f32>) -> vec3<f32> {
    var c: f32;
    var s: f32;

    let _e222 = (*a);
    c = cos(_e222);
    let _e224 = (*a);
    s = sin(_e224);
    let _e226 = c;
    let _e228 = (*v)[0u];
    let _e230 = s;
    let _e232 = (*v)[2u];
    let _e236 = (*v)[1u];
    let _e237 = s;
    let _e240 = (*v)[0u];
    let _e242 = c;
    let _e244 = (*v)[2u];
    return vec3<f32>(((_e226 * _e228) + (_e230 * _e232)), _e236, ((-(_e237) * _e240) + (_e242 * _e244)));
}

fn henyeyGreenstein_u0028_f1_u003b_f1_u003b(cosTheta: ptr<function, f32>, g: ptr<function, f32>) -> f32 {
    var g2_: f32;
    var denom: f32;

    let _e222 = (*g);
    let _e223 = (*g);
    g2_ = (_e222 * _e223);
    let _e225 = g2_;
    let _e227 = (*g);
    let _e229 = (*cosTheta);
    denom = max(((1f + _e225) - ((2f * _e227) * _e229)), 0.0001f);
    let _e233 = g2_;
    let _e235 = denom;
    return ((1f - _e233) / (12.566371f * pow(_e235, 1.5f)));
}

fn remap_u0028_f1_u003b_f1_u003b_f1_u003b_f1_u003b_f1_u003b(v_1: ptr<function, f32>, inMin: ptr<function, f32>, inMax: ptr<function, f32>, outMin: ptr<function, f32>, outMax: ptr<function, f32>) -> f32 {
    var t_1: f32;

    let _e224 = (*v_1);
    let _e225 = (*inMin);
    let _e227 = (*inMax);
    let _e228 = (*inMin);
    t_1 = ((_e224 - _e225) / max((_e227 - _e228), 0.00001f));
    let _e232 = (*outMin);
    let _e233 = t_1;
    let _e234 = (*outMax);
    let _e235 = (*outMin);
    let _e239 = (*outMin);
    let _e240 = (*outMax);
    let _e242 = (*outMin);
    let _e243 = (*outMax);
    return clamp((_e232 + (_e233 * (_e234 - _e235))), min(_e239, _e240), max(_e242, _e243));
}

fn invertedWorley3D_u0028_vf3_u003b(p_2: ptr<function, vec3<f32>>) -> f32 {
    var id: vec3<f32>;
    var f: vec3<f32>;
    var minDistSq: f32;
    var z: i32;
    var y: i32;
    var x: i32;
    var neighbor: vec3<f32>;
    var featurePt: vec3<f32>;
    var param_4: vec3<f32>;
    var diff: vec3<f32>;

    let _e229 = (*p_2);
    id = floor(_e229);
    let _e231 = (*p_2);
    f = fract(_e231);
    minDistSq = 4f;
    z = -1i;
    loop {
        let _e233 = z;
        if (_e233 <= 1i) {
            y = -1i;
            loop {
                let _e235 = y;
                if (_e235 <= 1i) {
                    x = -1i;
                    loop {
                        let _e237 = x;
                        if (_e237 <= 1i) {
                            let _e239 = x;
                            let _e241 = y;
                            let _e243 = z;
                            neighbor = vec3<f32>(f32(_e239), f32(_e241), f32(_e243));
                            let _e246 = id;
                            let _e247 = neighbor;
                            param_4 = (_e246 + _e247);
                            let _e249 = hash33u_u0028_vf3_u003b((&param_4));
                            featurePt = _e249;
                            let _e250 = neighbor;
                            let _e251 = featurePt;
                            let _e253 = f;
                            diff = ((_e250 + _e251) - _e253);
                            let _e255 = minDistSq;
                            let _e256 = diff;
                            let _e257 = diff;
                            minDistSq = min(_e255, dot(_e256, _e257));
                            continue;
                        } else {
                            break;
                        }
                        continuing {
                            let _e260 = x;
                            x = (_e260 + 1i);
                        }
                    }
                    continue;
                } else {
                    break;
                }
                continuing {
                    let _e262 = y;
                    y = (_e262 + 1i);
                }
            }
            continue;
        } else {
            break;
        }
        continuing {
            let _e264 = z;
            z = (_e264 + 1i);
        }
    }
    let _e266 = minDistSq;
    return clamp((1f - sqrt(_e266)), 0f, 1f);
}

fn hash33grad_u0028_vf3_u003b(p_3: ptr<function, vec3<f32>>) -> vec3<f32> {
    var param_5: vec3<f32>;

    let _e220 = (*p_3);
    param_5 = _e220;
    let _e221 = hash33u_u0028_vf3_u003b((&param_5));
    return normalize((((_e221 * 2f) - vec3(1f)) + vec3<f32>(0.00001f, 0.00001f, 0.00001f)));
}

fn perlin3D_u0028_vf3_u003b(p_4: ptr<function, vec3<f32>>) -> f32 {
    var i: vec3<f32>;
    var f_1: vec3<f32>;
    var u: vec3<f32>;
    var n000_: f32;
    var param_6: vec3<f32>;
    var n100_: f32;
    var param_7: vec3<f32>;
    var n010_: f32;
    var param_8: vec3<f32>;
    var n110_: f32;
    var param_9: vec3<f32>;
    var n001_: f32;
    var param_10: vec3<f32>;
    var n101_: f32;
    var param_11: vec3<f32>;
    var n011_: f32;
    var param_12: vec3<f32>;
    var n111_: f32;
    var param_13: vec3<f32>;
    var nx00_: f32;
    var nx10_: f32;
    var nx01_: f32;
    var nx11_: f32;
    var nxy0_: f32;
    var nxy1_: f32;

    let _e244 = (*p_4);
    i = floor(_e244);
    let _e246 = (*p_4);
    f_1 = fract(_e246);
    let _e248 = f_1;
    let _e249 = f_1;
    let _e251 = f_1;
    let _e253 = f_1;
    let _e254 = f_1;
    u = (((_e248 * _e249) * _e251) * ((_e253 * ((_e254 * 6f) - vec3(15f))) + vec3(10f)));
    let _e262 = i;
    param_6 = (_e262 + vec3<f32>(0f, 0f, 0f));
    let _e264 = hash33grad_u0028_vf3_u003b((&param_6));
    let _e265 = f_1;
    n000_ = dot(_e264, (_e265 - vec3<f32>(0f, 0f, 0f)));
    let _e268 = i;
    param_7 = (_e268 + vec3<f32>(1f, 0f, 0f));
    let _e270 = hash33grad_u0028_vf3_u003b((&param_7));
    let _e271 = f_1;
    n100_ = dot(_e270, (_e271 - vec3<f32>(1f, 0f, 0f)));
    let _e274 = i;
    param_8 = (_e274 + vec3<f32>(0f, 1f, 0f));
    let _e276 = hash33grad_u0028_vf3_u003b((&param_8));
    let _e277 = f_1;
    n010_ = dot(_e276, (_e277 - vec3<f32>(0f, 1f, 0f)));
    let _e280 = i;
    param_9 = (_e280 + vec3<f32>(1f, 1f, 0f));
    let _e282 = hash33grad_u0028_vf3_u003b((&param_9));
    let _e283 = f_1;
    n110_ = dot(_e282, (_e283 - vec3<f32>(1f, 1f, 0f)));
    let _e286 = i;
    param_10 = (_e286 + vec3<f32>(0f, 0f, 1f));
    let _e288 = hash33grad_u0028_vf3_u003b((&param_10));
    let _e289 = f_1;
    n001_ = dot(_e288, (_e289 - vec3<f32>(0f, 0f, 1f)));
    let _e292 = i;
    param_11 = (_e292 + vec3<f32>(1f, 0f, 1f));
    let _e294 = hash33grad_u0028_vf3_u003b((&param_11));
    let _e295 = f_1;
    n101_ = dot(_e294, (_e295 - vec3<f32>(1f, 0f, 1f)));
    let _e298 = i;
    param_12 = (_e298 + vec3<f32>(0f, 1f, 1f));
    let _e300 = hash33grad_u0028_vf3_u003b((&param_12));
    let _e301 = f_1;
    n011_ = dot(_e300, (_e301 - vec3<f32>(0f, 1f, 1f)));
    let _e304 = i;
    param_13 = (_e304 + vec3<f32>(1f, 1f, 1f));
    let _e306 = hash33grad_u0028_vf3_u003b((&param_13));
    let _e307 = f_1;
    n111_ = dot(_e306, (_e307 - vec3<f32>(1f, 1f, 1f)));
    let _e310 = n000_;
    let _e311 = n100_;
    let _e313 = u[0u];
    nx00_ = mix(_e310, _e311, _e313);
    let _e315 = n010_;
    let _e316 = n110_;
    let _e318 = u[0u];
    nx10_ = mix(_e315, _e316, _e318);
    let _e320 = n001_;
    let _e321 = n101_;
    let _e323 = u[0u];
    nx01_ = mix(_e320, _e321, _e323);
    let _e325 = n011_;
    let _e326 = n111_;
    let _e328 = u[0u];
    nx11_ = mix(_e325, _e326, _e328);
    let _e330 = nx00_;
    let _e331 = nx10_;
    let _e333 = u[1u];
    nxy0_ = mix(_e330, _e331, _e333);
    let _e335 = nx01_;
    let _e336 = nx11_;
    let _e338 = u[1u];
    nxy1_ = mix(_e335, _e336, _e338);
    let _e340 = nxy0_;
    let _e341 = nxy1_;
    let _e343 = u[2u];
    return ((mix(_e340, _e341, _e343) * 0.5f) + 0.5f);
}

fn rotateAroundAxis_u0028_vf3_u003b_vf3_u003b_f1_u003b(v_2: ptr<function, vec3<f32>>, axis: ptr<function, vec3<f32>>, a_1: ptr<function, f32>) -> vec3<f32> {
    var c_1: f32;
    var s_1: f32;

    let _e223 = (*a_1);
    c_1 = cos(_e223);
    let _e225 = (*a_1);
    s_1 = sin(_e225);
    let _e227 = (*v_2);
    let _e228 = c_1;
    let _e230 = (*axis);
    let _e231 = (*v_2);
    let _e233 = s_1;
    let _e236 = (*axis);
    let _e237 = (*axis);
    let _e238 = (*v_2);
    let _e241 = c_1;
    return (((_e227 * _e228) + (cross(_e230, _e231) * _e233)) + ((_e236 * dot(_e237, _e238)) * (1f - _e241)));
}

fn evalStormFootprint_u0028_vf3_u003b_vf3_u003b_f1_u003b_f1_u003b_f1_u003b(uRot_1: ptr<function, vec3<f32>>, stormCenter: ptr<function, vec3<f32>>, stormRad: ptr<function, f32>, stormIntensity: ptr<function, f32>, stormSeed_1: ptr<function, f32>) -> vec2<f32> {
    var angDist: f32;
    var edgeNoise: f32;
    var param_14: vec3<f32>;
    var normDist: f32;
    var stormMask: f32;
    var stormCore_1: f32;

    let _e229 = (*stormIntensity);
    let _e231 = (*stormRad);
    if ((_e229 <= 0.005f) || (_e231 <= 0.02f)) {
        return vec2<f32>(0f, 0f);
    }
    let _e234 = (*uRot_1);
    let _e235 = (*stormCenter);
    angDist = acos(clamp(dot(_e234, _e235), -1f, 1f));
    let _e239 = angDist;
    let _e240 = (*stormRad);
    if (_e239 > (_e240 * 1.48f)) {
        return vec2<f32>(0f, 0f);
    }
    let _e243 = (*uRot_1);
    let _e245 = (*stormSeed_1);
    let _e246 = (*stormSeed_1);
    param_14 = ((_e243 * 4.2f) + vec3<f32>(_e245, (-(_e246) * 0.5f), 3.7f));
    let _e251 = perlin3D_u0028_vf3_u003b((&param_14));
    let _e253 = (*stormRad);
    edgeNoise = ((_e251 - 0.5f) * (0.44f * _e253));
    let _e256 = angDist;
    let _e257 = edgeNoise;
    let _e259 = (*stormRad);
    normDist = ((_e256 + _e257) / max(_e259, 0.05f));
    let _e262 = normDist;
    let _e265 = (*stormIntensity);
    stormMask = ((1f - smoothstep(0.3f, 1.12f, _e262)) * _e265);
    let _e267 = normDist;
    let _e270 = (*stormIntensity);
    stormCore_1 = ((1f - smoothstep(0.04f, 0.58f, _e267)) * _e270);
    let _e272 = stormMask;
    let _e273 = stormCore_1;
    return vec2<f32>(_e272, _e273);
}

fn sampleCloudVolume_u0028_vf3_u003b_f1_u003b_f1_u003b_f1_u003b_f1_u003b_f1_u003b_f1_u003b_vf3_u003b_f1_u003b_f1_u003b_f1_u003b_f1_u003b(pRelCenter: ptr<function, vec3<f32>>, rInner: ptr<function, f32>, shellThickness: ptr<function, f32>, spinAngle: ptr<function, f32>, t_2: ptr<function, f32>, detailLevel: ptr<function, f32>, fluffCoverage: ptr<function, f32>, stormCenter_1: ptr<function, vec3<f32>>, stormRad_1: ptr<function, f32>, stormIntensity_1: ptr<function, f32>, stormSwirl: ptr<function, f32>, stormSeed_2: ptr<function, f32>) -> vec3<f32> {
    var r: f32;
    var h: f32;
    var pRot: vec3<f32>;
    var param_15: vec3<f32>;
    var param_16: f32;
    var uRot_2: vec3<f32>;
    var storm: vec2<f32>;
    var param_17: vec3<f32>;
    var param_18: vec3<f32>;
    var param_19: f32;
    var param_20: f32;
    var param_21: f32;
    var stormMask_1: f32;
    var stormCore_2: f32;
    var shear: f32;
    var uWeather: vec3<f32>;
    var param_22: vec3<f32>;
    var param_23: f32;
    var angDist_1: f32;
    var radialSpiral: f32;
    var swirlAngle: f32;
    var param_24: vec3<f32>;
    var param_25: vec3<f32>;
    var param_26: f32;
    var pMacro: vec3<f32>;
    var warpFade: f32;
    var macroWarp: vec3<f32>;
    var param_27: vec3<f32>;
    var param_28: vec3<f32>;
    var param_29: vec3<f32>;
    var rawCluster: f32;
    var param_30: vec3<f32>;
    var param_31: vec3<f32>;
    var medBandFade: f32;
    var fineFront: f32;
    var param_32: vec3<f32>;
    var covLo: f32;
    var covHi: f32;
    var clusterMask: f32;
    var stormDeck: f32;
    var topCap: f32;
    var maxH: f32;
    var baseRamp: f32;
    var topTaper: f32;
    var heightProfile: f32;
    var pIso: vec3<f32>;
    var pShape: f32;
    var param_33: vec3<f32>;
    var wLarge: f32;
    var param_34: vec3<f32>;
    var perlinWorley: f32;
    var param_35: f32;
    var param_36: f32;
    var param_37: f32;
    var param_38: f32;
    var param_39: f32;
    var effectiveFluff: f32;
    var threshShift: f32;
    var fillLo: f32;
    var fillHi: f32;
    var puffs: f32;
    var t1_: f32;
    var wMed: f32;
    var param_40: vec3<f32>;
    var medPuffs: f32;
    var baseDensity: f32;
    var drift: vec3<f32>;
    var erosionScale: f32;
    var wFine: f32;
    var param_41: vec3<f32>;
    var erosion1_: f32;
    var param_42: f32;
    var param_43: f32;
    var param_44: f32;
    var param_45: f32;
    var param_46: f32;
    var t2_: f32;
    var wisp: f32;
    var param_47: vec3<f32>;
    var erosion2_: f32;
    var param_48: f32;
    var param_49: f32;
    var param_50: f32;
    var param_51: f32;
    var param_52: f32;
    var t3_: f32;
    var micro: f32;
    var param_53: vec3<f32>;
    var erosion3_: f32;
    var param_54: f32;
    var param_55: f32;
    var param_56: f32;
    var param_57: f32;
    var param_58: f32;
    var edgeHi: f32;
    var dens: f32;

    let _e326 = (*pRelCenter);
    r = length(_e326);
    let _e328 = r;
    let _e329 = (*rInner);
    let _e331 = (*shellThickness);
    h = clamp(((_e328 - _e329) / _e331), 0f, 1f);
    let _e334 = h;
    let _e336 = h;
    if ((_e334 <= 0.001f) || (_e336 >= 0.999f)) {
        return vec3<f32>(0f, 0f, 0f);
    }
    let _e339 = (*spinAngle);
    let _e341 = (*pRelCenter);
    param_15 = _e341;
    param_16 = -(_e339);
    let _e342 = rotateY_u0028_vf3_u003b_f1_u003b((&param_15), (&param_16));
    pRot = _e342;
    let _e343 = pRot;
    let _e344 = r;
    uRot_2 = (_e343 / vec3(max(_e344, 0.0001f)));
    let _e348 = uRot_2;
    param_17 = _e348;
    let _e349 = (*stormCenter_1);
    param_18 = _e349;
    let _e350 = (*stormRad_1);
    param_19 = _e350;
    let _e351 = (*stormIntensity_1);
    param_20 = _e351;
    let _e352 = (*stormSeed_2);
    param_21 = _e352;
    let _e353 = evalStormFootprint_u0028_vf3_u003b_vf3_u003b_f1_u003b_f1_u003b_f1_u003b((&param_17), (&param_18), (&param_19), (&param_20), (&param_21));
    storm = _e353;
    let _e355 = storm[0u];
    stormMask_1 = _e355;
    let _e357 = storm[1u];
    stormCore_2 = _e357;
    let _e359 = uRot_2[1u];
    let _e362 = (*fluffCoverage);
    shear = (sin((_e359 * 5.2f)) * (0.14f + (0.16f * _e362)));
    let _e366 = uRot_2;
    param_22 = _e366;
    let _e367 = shear;
    param_23 = _e367;
    let _e368 = rotateY_u0028_vf3_u003b_f1_u003b((&param_22), (&param_23));
    uWeather = _e368;
    let _e369 = stormMask_1;
    if (_e369 > 0.005f) {
        let _e371 = uRot_2;
        let _e372 = (*stormCenter_1);
        angDist_1 = acos(clamp(dot(_e371, _e372), -1f, 1f));
        let _e376 = (*stormRad_1);
        let _e378 = (*stormRad_1);
        let _e380 = angDist_1;
        radialSpiral = smoothstep((_e376 * 1.25f), (_e378 * 0.08f), _e380);
        let _e382 = (*stormSwirl);
        let _e383 = radialSpiral;
        swirlAngle = ((_e382 * _e383) * 1.35f);
        let _e386 = uWeather;
        param_24 = _e386;
        let _e387 = (*stormCenter_1);
        param_25 = _e387;
        let _e388 = swirlAngle;
        param_26 = _e388;
        let _e389 = rotateAroundAxis_u0028_vf3_u003b_vf3_u003b_f1_u003b((&param_24), (&param_25), (&param_26));
        uWeather = _e389;
    }
    let _e390 = uWeather;
    pMacro = (_e390 * 2.55f);
    let _e392 = (*detailLevel);
    warpFade = smoothstep(0.55f, 1.25f, _e392);
    let _e394 = warpFade;
    if (_e394 > 0.01f) {
        let _e396 = uWeather;
        param_27 = ((_e396 * 1.9f) + vec3<f32>(3.1f, -1.7f, 4.4f));
        let _e399 = perlin3D_u0028_vf3_u003b((&param_27));
        let _e400 = uWeather;
        param_28 = ((_e400 * 1.9f) + vec3<f32>(-2.4f, 5.2f, -3.1f));
        let _e403 = perlin3D_u0028_vf3_u003b((&param_28));
        let _e404 = uWeather;
        param_29 = ((_e404 * 1.9f) + vec3<f32>(6.3f, 2.8f, -5.7f));
        let _e407 = perlin3D_u0028_vf3_u003b((&param_29));
        macroWarp = (vec3<f32>(_e399, _e403, _e407) - vec3(0.5f));
        let _e411 = macroWarp;
        let _e412 = (*fluffCoverage);
        let _e415 = stormMask_1;
        let _e419 = warpFade;
        let _e421 = pMacro;
        pMacro = (_e421 + ((_e411 * ((0.55f + (0.25f * _e412)) + (0.2f * _e415))) * _e419));
    }
    let _e423 = pMacro;
    param_30 = _e423;
    let _e424 = perlin3D_u0028_vf3_u003b((&param_30));
    let _e426 = pMacro;
    param_31 = ((_e426 * 2.15f) + vec3<f32>(8.1f, -4.3f, 6.2f));
    let _e429 = perlin3D_u0028_vf3_u003b((&param_31));
    rawCluster = ((0.66f * _e424) + (0.34f * _e429));
    let _e432 = (*detailLevel);
    medBandFade = smoothstep(1.35f, 2.1f, _e432);
    let _e434 = medBandFade;
    if (_e434 > 0.01f) {
        let _e436 = pMacro;
        param_32 = ((_e436 * 4.35f) + vec3<f32>(-5.2f, 7.4f, -2.9f));
        let _e439 = perlin3D_u0028_vf3_u003b((&param_32));
        fineFront = _e439;
        let _e440 = rawCluster;
        let _e441 = rawCluster;
        let _e443 = fineFront;
        let _e446 = medBandFade;
        rawCluster = mix(_e440, ((_e441 * 0.78f) + (_e443 * 0.22f)), _e446);
    }
    let _e448 = (*fluffCoverage);
    covLo = mix(0.54f, 0.39f, _e448);
    let _e450 = (*fluffCoverage);
    covHi = mix(0.8f, 0.68f, _e450);
    let _e452 = covLo;
    let _e453 = covHi;
    let _e454 = rawCluster;
    clusterMask = smoothstep(_e452, _e453, _e454);
    let _e456 = stormMask_1;
    if (_e456 > 0.005f) {
        let _e458 = rawCluster;
        stormDeck = clamp((0.84f + (0.26f * _e458)), 0f, 1f);
        let _e462 = clusterMask;
        let _e463 = clusterMask;
        let _e464 = stormDeck;
        let _e466 = stormMask_1;
        clusterMask = mix(_e462, max(_e463, _e464), (_e466 * 0.92f));
    }
    let _e469 = clusterMask;
    if (_e469 <= 0.002f) {
        let _e471 = stormMask_1;
        let _e472 = stormCore_2;
        return vec3<f32>(0f, _e471, _e472);
    }
    let _e474 = (*fluffCoverage);
    let _e475 = stormMask_1;
    topCap = mix(0.74f, 0.98f, max(_e474, _e475));
    let _e478 = topCap;
    let _e479 = clusterMask;
    maxH = mix(0.32f, _e478, pow(_e479, 0.72f));
    let _e482 = maxH;
    let _e483 = stormCore_2;
    maxH = mix(_e482, 0.985f, (_e483 * 0.75f));
    let _e486 = h;
    let _e487 = maxH;
    if (_e486 >= _e487) {
        let _e489 = stormMask_1;
        let _e490 = stormCore_2;
        return vec3<f32>(0f, _e489, _e490);
    }
    let _e492 = stormMask_1;
    let _e494 = h;
    baseRamp = smoothstep(0f, mix(0.14f, 0.08f, _e492), _e494);
    let _e496 = maxH;
    let _e497 = stormMask_1;
    let _e500 = maxH;
    let _e501 = h;
    topTaper = (1f - smoothstep((_e496 * mix(0.5f, 0.64f, _e497)), _e500, _e501));
    let _e504 = baseRamp;
    let _e505 = topTaper;
    heightProfile = (_e504 * _e505);
    let _e507 = heightProfile;
    if (_e507 <= 0.002f) {
        let _e509 = stormMask_1;
        let _e510 = stormCore_2;
        return vec3<f32>(0f, _e509, _e510);
    }
    let _e512 = uWeather;
    let _e513 = r;
    let _e515 = (*shellThickness);
    pIso = ((_e512 * _e513) / vec3(max(_e515, 0.05f)));
    let _e519 = pIso;
    param_33 = ((_e519 * 0.88f) + vec3<f32>(1.7f, -2.3f, 3.1f));
    let _e522 = perlin3D_u0028_vf3_u003b((&param_33));
    pShape = _e522;
    let _e523 = pIso;
    param_34 = (_e523 * 1.1f);
    let _e525 = invertedWorley3D_u0028_vf3_u003b((&param_34));
    wLarge = _e525;
    let _e526 = wLarge;
    let _e529 = pShape;
    param_35 = _e529;
    param_36 = ((1f - _e526) * 0.44f);
    param_37 = 1f;
    param_38 = 0f;
    param_39 = 1f;
    let _e530 = remap_u0028_f1_u003b_f1_u003b_f1_u003b_f1_u003b_f1_u003b((&param_35), (&param_36), (&param_37), (&param_38), (&param_39));
    perlinWorley = _e530;
    let _e531 = (*fluffCoverage);
    let _e532 = stormMask_1;
    effectiveFluff = clamp((_e531 + (_e532 * 0.45f)), 0f, 1f);
    let _e536 = clusterMask;
    threshShift = ((1f - _e536) * 0.12f);
    let _e539 = effectiveFluff;
    let _e541 = threshShift;
    fillLo = (mix(0.32f, 0.12f, _e539) + _e541);
    let _e543 = effectiveFluff;
    let _e545 = threshShift;
    fillHi = (mix(0.78f, 0.6f, _e543) + (_e545 * 0.5f));
    let _e548 = fillLo;
    let _e549 = fillHi;
    let _e550 = perlinWorley;
    puffs = smoothstep(_e548, _e549, _e550);
    let _e552 = (*detailLevel);
    t1_ = smoothstep(0.65f, 1.35f, _e552);
    let _e554 = t1_;
    if (_e554 > 0.01f) {
        let _e556 = pIso;
        param_40 = ((_e556 * 2.1f) + vec3<f32>(7.3f, -2.9f, 5.1f));
        let _e559 = invertedWorley3D_u0028_vf3_u003b((&param_40));
        wMed = _e559;
        let _e560 = fillLo;
        let _e562 = fillHi;
        let _e564 = wMed;
        let _e566 = pShape;
        medPuffs = smoothstep((_e560 + 0.06f), (_e562 + 0.04f), ((_e564 * 0.62f) + (_e566 * 0.38f)));
        let _e570 = puffs;
        let _e571 = puffs;
        let _e572 = medPuffs;
        let _e573 = effectiveFluff;
        let _e578 = t1_;
        puffs = mix(_e570, max(_e571, (_e572 * (0.72f + (0.2f * _e573)))), _e578);
    }
    let _e580 = puffs;
    let _e581 = clusterMask;
    let _e583 = heightProfile;
    baseDensity = ((_e580 * _e581) * _e583);
    let _e585 = baseDensity;
    if (_e585 <= 0.012f) {
        let _e587 = stormMask_1;
        let _e588 = stormCore_2;
        return vec3<f32>(0f, _e587, _e588);
    }
    let _e590 = (*t_2);
    let _e592 = (*t_2);
    let _e594 = (*t_2);
    drift = vec3<f32>((_e590 * 0.032f), (_e592 * 0.012f), (-(_e594) * 0.024f));
    let _e598 = stormCore_2;
    erosionScale = mix(1f, 0.62f, _e598);
    let _e600 = t1_;
    if (_e600 > 0.01f) {
        let _e602 = pIso;
        let _e604 = drift;
        param_41 = ((_e602 * 3.3f) + _e604);
        let _e606 = invertedWorley3D_u0028_vf3_u003b((&param_41));
        wFine = _e606;
        let _e607 = wFine;
        let _e609 = t1_;
        let _e611 = erosionScale;
        erosion1_ = ((1f - _e607) * ((0.24f * _e609) * _e611));
        let _e614 = baseDensity;
        param_42 = _e614;
        let _e615 = erosion1_;
        param_43 = _e615;
        param_44 = 1f;
        param_45 = 0f;
        param_46 = 1f;
        let _e616 = remap_u0028_f1_u003b_f1_u003b_f1_u003b_f1_u003b_f1_u003b((&param_42), (&param_43), (&param_44), (&param_45), (&param_46));
        baseDensity = _e616;
    }
    let _e617 = (*detailLevel);
    t2_ = smoothstep(1.45f, 2.25f, _e617);
    let _e619 = t2_;
    let _e621 = baseDensity;
    if ((_e619 > 0.01f) && (_e621 > 0.008f)) {
        let _e624 = pIso;
        let _e626 = drift;
        param_47 = (((_e624 * 5.2f) - (_e626 * 1.45f)) + vec3<f32>(-4.1f, 6.3f, 2.2f));
        let _e630 = perlin3D_u0028_vf3_u003b((&param_47));
        wisp = _e630;
        let _e631 = wisp;
        let _e633 = t2_;
        let _e635 = erosionScale;
        erosion2_ = ((1f - _e631) * ((0.22f * _e633) * _e635));
        let _e638 = baseDensity;
        param_48 = _e638;
        let _e639 = erosion2_;
        param_49 = _e639;
        param_50 = 1f;
        param_51 = 0f;
        param_52 = 1f;
        let _e640 = remap_u0028_f1_u003b_f1_u003b_f1_u003b_f1_u003b_f1_u003b((&param_48), (&param_49), (&param_50), (&param_51), (&param_52));
        baseDensity = _e640;
    }
    let _e641 = (*detailLevel);
    t3_ = smoothstep(2.25f, 3f, _e641);
    let _e643 = t3_;
    let _e645 = baseDensity;
    if ((_e643 > 0.01f) && (_e645 > 0.008f)) {
        let _e648 = pIso;
        let _e650 = drift;
        param_53 = (((_e648 * 9.6f) + (_e650 * 2.1f)) + vec3<f32>(9.4f, -3.7f, -6.8f));
        let _e654 = perlin3D_u0028_vf3_u003b((&param_53));
        micro = _e654;
        let _e655 = micro;
        let _e657 = t3_;
        let _e659 = erosionScale;
        erosion3_ = ((1f - _e655) * ((0.18f * _e657) * _e659));
        let _e662 = baseDensity;
        param_54 = _e662;
        let _e663 = erosion3_;
        param_55 = _e663;
        param_56 = 1f;
        param_57 = 0f;
        param_58 = 1f;
        let _e664 = remap_u0028_f1_u003b_f1_u003b_f1_u003b_f1_u003b_f1_u003b((&param_54), (&param_55), (&param_56), (&param_57), (&param_58));
        baseDensity = _e664;
    }
    let _e665 = (*detailLevel);
    edgeHi = mix(0.48f, 0.33f, clamp((_e665 / 3f), 0f, 1f));
    let _e669 = edgeHi;
    let _e670 = baseDensity;
    dens = smoothstep(0.04f, _e669, _e670);
    let _e672 = dens;
    let _e673 = stormMask_1;
    let _e674 = stormCore_2;
    return vec3<f32>(_e672, _e673, _e674);
}

fn ign_u0028_vf2_u003b(pixelPos: ptr<function, vec2<f32>>) -> f32 {
    let _e219 = (*pixelPos);
    return fract((52.982918f * fract(dot(_e219, vec2<f32>(0.06711056f, 0.00583715f)))));
}

fn intersectSphere_u0028_vf3_u003b_vf3_u003b_vf3_u003b_f1_u003b(ro: ptr<function, vec3<f32>>, rd: ptr<function, vec3<f32>>, center: ptr<function, vec3<f32>>, radius: ptr<function, f32>) -> vec2<f32> {
    var oc: vec3<f32>;
    var b: f32;
    var c_2: f32;
    var h_1: f32;
    var s_2: f32;

    let _e227 = (*ro);
    let _e228 = (*center);
    oc = (_e227 - _e228);
    let _e230 = oc;
    let _e231 = (*rd);
    b = dot(_e230, _e231);
    let _e233 = oc;
    let _e234 = oc;
    let _e236 = (*radius);
    let _e237 = (*radius);
    c_2 = (dot(_e233, _e234) - (_e236 * _e237));
    let _e240 = b;
    let _e241 = b;
    let _e243 = c_2;
    h_1 = ((_e240 * _e241) - _e243);
    let _e245 = h_1;
    if (_e245 < 0f) {
        return vec2<f32>(1000000000f, -1000000000f);
    }
    let _e247 = h_1;
    s_2 = sqrt(_e247);
    let _e249 = b;
    let _e251 = s_2;
    let _e253 = b;
    let _e255 = s_2;
    return vec2<f32>((-(_e249) - _e251), (-(_e253) + _e255));
}

fn main_1() {
    var R: f32;
    var rOuter: f32;
    var rInner_1: f32;
    var shellThickness_1: f32;
    var sphereN: vec3<f32>;
    var planetCenter: vec3<f32>;
    var ro_1: vec3<f32>;
    var rd_1: vec3<f32>;
    var outerHit: vec2<f32>;
    var param_59: vec3<f32>;
    var param_60: vec3<f32>;
    var param_61: vec3<f32>;
    var param_62: f32;
    var innerHit: vec2<f32>;
    var param_63: vec3<f32>;
    var param_64: vec3<f32>;
    var param_65: vec3<f32>;
    var param_66: f32;
    var planetHit: vec2<f32>;
    var param_67: vec3<f32>;
    var param_68: vec3<f32>;
    var param_69: vec3<f32>;
    var param_70: f32;
    var camDist: f32;
    var tStart: f32;
    var tEnd: f32;
    var local: f32;
    var local_1: f32;
    var baseMainSteps: i32;
    var lightSteps: i32;
    var detailLevel_1: f32;
    var fluffCoverage_1: f32;
    var altAsl: f32;
    var closeUp: f32;
    var mainSteps: i32;
    var stormCenter_2: vec3<f32>;
    var stormRad_2: f32;
    var stormIntensity_2: f32;
    var stormSwirl_1: f32;
    var lightningActivity_1: f32;
    var stormSeed_3: f32;
    var marchDist: f32;
    var dt: f32;
    var jitter: f32;
    var param_71: vec2<f32>;
    var spinAngle_1: f32;
    var t_3: f32;
    var starPos: vec3<f32>;
    var starLight: vec3<f32>;
    var cloudAlbedo: vec3<f32>;
    var stormAlbedo: vec3<f32>;
    var sceneAmb: vec3<f32>;
    var skyAmbient: vec3<f32>;
    var stormAmbientTint: vec3<f32>;
    var twilightTint: vec3<f32>;
    var accumLight: vec3<f32>;
    var transmittance: f32;
    var baseDensityScale: f32;
    var lightStepLen: f32;
    var i_1: i32;
    var tCurr: f32;
    var p_5: vec3<f32>;
    var relP: vec3<f32>;
    var sampleOut: vec3<f32>;
    var param_72: vec3<f32>;
    var param_73: f32;
    var param_74: f32;
    var param_75: f32;
    var param_76: f32;
    var param_77: f32;
    var param_78: f32;
    var param_79: vec3<f32>;
    var param_80: f32;
    var param_81: f32;
    var param_82: f32;
    var param_83: f32;
    var dens_1: f32;
    var stormMask_2: f32;
    var stormCore_3: f32;
    var dir: vec3<f32>;
    var L: vec3<f32>;
    var ndotl: f32;
    var dayMask: f32;
    var sunsetBand: f32;
    var localDensityScale: f32;
    var lightDepth: f32;
    var j: i32;
    var lp: vec3<f32>;
    var lSample: vec3<f32>;
    var param_84: vec3<f32>;
    var param_85: f32;
    var param_86: f32;
    var param_87: f32;
    var param_88: f32;
    var param_89: f32;
    var param_90: f32;
    var param_91: vec3<f32>;
    var param_92: f32;
    var param_93: f32;
    var param_94: f32;
    var param_95: f32;
    var scatterFloor: f32;
    var energy: f32;
    var powder: f32;
    var lightEnergy: f32;
    var cosTheta_1: f32;
    var phase: f32;
    var param_96: f32;
    var param_97: f32;
    var param_98: f32;
    var param_99: f32;
    var h01_1: f32;
    var ambTint: vec3<f32>;
    var ambient: vec3<f32>;
    var sunColor: vec3<f32>;
    var direct: vec3<f32>;
    var L2_: vec3<f32>;
    var ndotl2_: f32;
    var dayMask2_: f32;
    var phase2_: f32;
    var param_100: f32;
    var param_101: f32;
    var param_102: f32;
    var param_103: f32;
    var secCol: vec3<f32>;
    var localAlbedo: vec3<f32>;
    var sampleColor: vec3<f32>;
    var uRot_3: vec3<f32>;
    var param_104: vec3<f32>;
    var param_105: f32;
    var flash: f32;
    var param_106: vec3<f32>;
    var param_107: f32;
    var param_108: f32;
    var param_109: f32;
    var param_110: f32;
    var param_111: f32;
    var nightBoost: f32;
    var stepExtinction: f32;
    var stepTrans: f32;
    var alpha: f32;
    var outRgb: vec3<f32>;

    let _e362 = mat.materialParams[1u];
    R = max(_e362, 1f);
    let _e364 = R;
    let _e367 = mat.materialParams[2u];
    rOuter = (_e364 * max(_e367, 1.095f));
    let _e370 = R;
    rInner_1 = (_e370 * 1.015f);
    let _e372 = rOuter;
    let _e373 = rInner_1;
    shellThickness_1 = max((_e372 - _e373), 0.05f);
    let _e376 = inWorldNormal_1;
    sphereN = normalize(_e376);
    let _e378 = inWorldPos_1;
    let _e379 = sphereN;
    let _e380 = rOuter;
    planetCenter = (_e378 - (_e379 * _e380));
    let _e384 = scene.cameraPosPad;
    ro_1 = _e384.xyz;
    let _e386 = inWorldPos_1;
    let _e387 = ro_1;
    rd_1 = normalize((_e386 - _e387));
    let _e390 = ro_1;
    param_59 = _e390;
    let _e391 = rd_1;
    param_60 = _e391;
    let _e392 = planetCenter;
    param_61 = _e392;
    let _e393 = rOuter;
    param_62 = _e393;
    let _e394 = intersectSphere_u0028_vf3_u003b_vf3_u003b_vf3_u003b_f1_u003b((&param_59), (&param_60), (&param_61), (&param_62));
    outerHit = _e394;
    let _e396 = outerHit[1u];
    if (_e396 <= 0f) {
        discard;
    }
    let _e398 = ro_1;
    param_63 = _e398;
    let _e399 = rd_1;
    param_64 = _e399;
    let _e400 = planetCenter;
    param_65 = _e400;
    let _e401 = rInner_1;
    param_66 = _e401;
    let _e402 = intersectSphere_u0028_vf3_u003b_vf3_u003b_vf3_u003b_f1_u003b((&param_63), (&param_64), (&param_65), (&param_66));
    innerHit = _e402;
    let _e403 = ro_1;
    param_67 = _e403;
    let _e404 = rd_1;
    param_68 = _e404;
    let _e405 = planetCenter;
    param_69 = _e405;
    let _e406 = R;
    param_70 = _e406;
    let _e407 = intersectSphere_u0028_vf3_u003b_vf3_u003b_vf3_u003b_f1_u003b((&param_67), (&param_68), (&param_69), (&param_70));
    planetHit = _e407;
    let _e408 = ro_1;
    let _e409 = planetCenter;
    camDist = length((_e408 - _e409));
    tStart = 0f;
    tEnd = 0f;
    let _e412 = camDist;
    let _e413 = rOuter;
    if (_e412 > _e413) {
        let _e416 = outerHit[0u];
        tStart = max(_e416, 0f);
        let _e419 = innerHit[0u];
        let _e420 = tStart;
        if (_e419 > _e420) {
            let _e423 = outerHit[1u];
            let _e425 = innerHit[0u];
            local = min(_e423, _e425);
        } else {
            let _e428 = outerHit[1u];
            local = _e428;
        }
        let _e429 = local;
        tEnd = _e429;
    } else {
        let _e430 = camDist;
        let _e431 = rInner_1;
        if (_e430 >= _e431) {
            tStart = 0f;
            let _e434 = innerHit[0u];
            if (_e434 > 0f) {
                let _e437 = outerHit[1u];
                let _e439 = innerHit[0u];
                local_1 = min(_e437, _e439);
            } else {
                let _e442 = outerHit[1u];
                local_1 = _e442;
            }
            let _e443 = local_1;
            tEnd = _e443;
        } else {
            let _e445 = innerHit[1u];
            tStart = max(_e445, 0f);
            let _e448 = outerHit[1u];
            tEnd = _e448;
        }
    }
    let _e450 = planetHit[0u];
    if (_e450 > 0f) {
        let _e452 = tEnd;
        let _e454 = planetHit[0u];
        tEnd = min(_e452, _e454);
    }
    let _e456 = tEnd;
    let _e457 = tStart;
    if (_e456 <= (_e457 + 0.0001f)) {
        discard;
    }
    let _e462 = quality.params[0u];
    baseMainSteps = clamp(i32((_e462 + 0.5f)), 4i, 32i);
    let _e468 = quality.params[1u];
    lightSteps = clamp(i32((_e468 + 0.5f)), 1i, 6i);
    let _e474 = quality.params[2u];
    detailLevel_1 = clamp(_e474, 0f, 3f);
    let _e478 = quality.params[3u];
    fluffCoverage_1 = clamp(_e478, 0.15f, 1f);
    let _e480 = camDist;
    let _e481 = R;
    altAsl = max((_e480 - _e481), 0f);
    let _e484 = altAsl;
    closeUp = (1f - smoothstep(18000f, 60000f, _e484));
    let _e487 = baseMainSteps;
    let _e489 = baseMainSteps;
    let _e493 = closeUp;
    mainSteps = clamp(i32((mix(f32(_e487), min((f32(_e489) * 2.25f), 48f), _e493) + 0.5f)), 4i, 48i);
    let _e499 = quality.stormCenterRadius;
    stormCenter_2 = normalize((_e499.xyz + vec3<f32>(0.00001f, 0f, 0f)));
    let _e505 = quality.stormCenterRadius[3u];
    stormRad_2 = max(_e505, 0f);
    let _e509 = quality.stormState[0u];
    stormIntensity_2 = clamp(_e509, 0f, 1f);
    let _e513 = quality.stormState[1u];
    stormSwirl_1 = _e513;
    let _e516 = quality.stormState[2u];
    lightningActivity_1 = clamp(_e516, 0f, 1f);
    let _e520 = quality.stormState[3u];
    stormSeed_3 = _e520;
    let _e521 = tEnd;
    let _e522 = tStart;
    marchDist = (_e521 - _e522);
    let _e524 = marchDist;
    let _e525 = mainSteps;
    dt = (_e524 / f32(_e525));
    let _e528 = gl_FragCoord_1;
    let _e532 = scene.lightColorTime[3u];
    let _e536 = scene.lightColorTime[3u];
    param_71 = (_e528.xy + vec2<f32>((_e532 * 37f), (_e536 * 19f)));
    let _e540 = ign_u0028_vf2_u003b((&param_71));
    jitter = _e540;
    let _e543 = mat.materialParams[3u];
    spinAngle_1 = _e543;
    let _e546 = scene.lightColorTime[3u];
    t_3 = _e546;
    let _e548 = scene.lightPosIntensity;
    starPos = _e548.xyz;
    let _e551 = scene.lightColorTime;
    let _e555 = scene.lightPosIntensity[3u];
    starLight = (_e551.xyz * _e555);
    let _e558 = mat.baseColor;
    cloudAlbedo = clamp(_e558.xyz, vec3<f32>(0.45f, 0.45f, 0.45f), vec3<f32>(1f, 1f, 1f));
    let _e561 = cloudAlbedo;
    stormAlbedo = (_e561 * vec3<f32>(0.32f, 0.37f, 0.46f));
    let _e564 = scene.ambientColorIntensity;
    let _e568 = scene.ambientColorIntensity[3u];
    sceneAmb = (_e564.xyz * _e568);
    let _e571 = scene.lightColorTime;
    let _e578 = scene.lightPosIntensity[3u];
    let _e583 = sceneAmb;
    skyAmbient = ((mix(vec3<f32>(0.36f, 0.48f, 0.68f), (_e571.xyz * 0.72f), vec3(0.52f)) * clamp((0.55f + (0.35f * _e578)), 0.45f, 1.25f)) + (_e583 * 1.4f));
    let _e586 = skyAmbient;
    stormAmbientTint = (_e586 * vec3<f32>(0.52f, 0.56f, 0.64f));
    let _e589 = scene.lightColorTime;
    let _e595 = scene.lightPosIntensity[3u];
    twilightTint = (mix(_e589.xyz, vec3<f32>(1f, 0.46f, 0.16f), vec3(0.55f)) * _e595);
    accumLight = vec3<f32>(0f, 0f, 0f);
    transmittance = 1f;
    let _e597 = fluffCoverage_1;
    baseDensityScale = mix(3.2f, 5.8f, _e597);
    let _e599 = shellThickness_1;
    let _e600 = lightSteps;
    lightStepLen = (_e599 * (0.95f / f32(_e600)));
    i_1 = 0i;
    loop {
        let _e604 = i_1;
        if (_e604 < 48i) {
            let _e606 = i_1;
            let _e607 = mainSteps;
            if (_e606 >= _e607) {
                break;
            }
            let _e609 = tStart;
            let _e610 = i_1;
            let _e612 = jitter;
            let _e614 = dt;
            tCurr = (_e609 + ((f32(_e610) + _e612) * _e614));
            let _e617 = ro_1;
            let _e618 = rd_1;
            let _e619 = tCurr;
            p_5 = (_e617 + (_e618 * _e619));
            let _e622 = p_5;
            let _e623 = planetCenter;
            relP = (_e622 - _e623);
            let _e625 = relP;
            param_72 = _e625;
            let _e626 = rInner_1;
            param_73 = _e626;
            let _e627 = shellThickness_1;
            param_74 = _e627;
            let _e628 = spinAngle_1;
            param_75 = _e628;
            let _e629 = t_3;
            param_76 = _e629;
            let _e630 = detailLevel_1;
            param_77 = _e630;
            let _e631 = fluffCoverage_1;
            param_78 = _e631;
            let _e632 = stormCenter_2;
            param_79 = _e632;
            let _e633 = stormRad_2;
            param_80 = _e633;
            let _e634 = stormIntensity_2;
            param_81 = _e634;
            let _e635 = stormSwirl_1;
            param_82 = _e635;
            let _e636 = stormSeed_3;
            param_83 = _e636;
            let _e637 = sampleCloudVolume_u0028_vf3_u003b_f1_u003b_f1_u003b_f1_u003b_f1_u003b_f1_u003b_f1_u003b_vf3_u003b_f1_u003b_f1_u003b_f1_u003b_f1_u003b((&param_72), (&param_73), (&param_74), (&param_75), (&param_76), (&param_77), (&param_78), (&param_79), (&param_80), (&param_81), (&param_82), (&param_83));
            sampleOut = _e637;
            let _e639 = sampleOut[0u];
            dens_1 = _e639;
            let _e641 = sampleOut[1u];
            stormMask_2 = _e641;
            let _e643 = sampleOut[2u];
            stormCore_3 = _e643;
            let _e644 = dens_1;
            if (_e644 > 0.004f) {
                let _e646 = relP;
                dir = normalize(_e646);
                let _e648 = starPos;
                let _e649 = p_5;
                L = normalize((_e648 - _e649));
                let _e652 = dir;
                let _e653 = L;
                ndotl = dot(_e652, _e653);
                let _e655 = ndotl;
                dayMask = smoothstep(-0.14f, 0.24f, _e655);
                let _e657 = ndotl;
                let _e659 = ndotl;
                sunsetBand = (smoothstep(-0.16f, 0.02f, _e657) * (1f - smoothstep(0.02f, 0.26f, _e659)));
                let _e663 = baseDensityScale;
                let _e664 = stormMask_2;
                localDensityScale = (_e663 * (1f + (0.68f * _e664)));
                lightDepth = 0f;
                j = 0i;
                loop {
                    let _e668 = j;
                    if (_e668 < 6i) {
                        let _e670 = j;
                        let _e671 = lightSteps;
                        if (_e670 >= _e671) {
                            break;
                        }
                        let _e673 = relP;
                        let _e674 = L;
                        let _e675 = lightStepLen;
                        let _e676 = j;
                        lp = (_e673 + (_e674 * (_e675 * (f32(_e676) + 0.5f))));
                        let _e682 = lp;
                        param_84 = _e682;
                        let _e683 = rInner_1;
                        param_85 = _e683;
                        let _e684 = shellThickness_1;
                        param_86 = _e684;
                        let _e685 = spinAngle_1;
                        param_87 = _e685;
                        let _e686 = t_3;
                        param_88 = _e686;
                        param_89 = 0f;
                        let _e687 = fluffCoverage_1;
                        param_90 = _e687;
                        let _e688 = stormCenter_2;
                        param_91 = _e688;
                        let _e689 = stormRad_2;
                        param_92 = _e689;
                        let _e690 = stormIntensity_2;
                        param_93 = _e690;
                        let _e691 = stormSwirl_1;
                        param_94 = _e691;
                        let _e692 = stormSeed_3;
                        param_95 = _e692;
                        let _e693 = sampleCloudVolume_u0028_vf3_u003b_f1_u003b_f1_u003b_f1_u003b_f1_u003b_f1_u003b_f1_u003b_vf3_u003b_f1_u003b_f1_u003b_f1_u003b_f1_u003b((&param_84), (&param_85), (&param_86), (&param_87), (&param_88), (&param_89), (&param_90), (&param_91), (&param_92), (&param_93), (&param_94), (&param_95));
                        lSample = _e693;
                        let _e695 = lSample[0u];
                        let _e696 = lightStepLen;
                        let _e698 = lightDepth;
                        lightDepth = (_e698 + (_e695 * _e696));
                        continue;
                    } else {
                        break;
                    }
                    continuing {
                        let _e700 = j;
                        j = (_e700 + 1i);
                    }
                }
                let _e702 = lightDepth;
                let _e703 = shellThickness_1;
                let _e705 = localDensityScale;
                lightDepth = ((_e702 / _e703) * _e705);
                let _e707 = stormMask_2;
                scatterFloor = mix(0.65f, 0.34f, _e707);
                let _e709 = lightDepth;
                let _e711 = stormMask_2;
                let _e715 = scatterFloor;
                let _e716 = lightDepth;
                energy = max(exp((-(_e709) * mix(0.85f, 1.15f, _e711))), (_e715 * exp((-(_e716) * 0.24f))));
                let _e722 = lightDepth;
                powder = (1f - exp((-(_e722) * 2.1f)));
                let _e727 = energy;
                let _e728 = powder;
                lightEnergy = (_e727 * mix(0.88f, (1f + (_e728 * 0.28f)), 0.5f));
                let _e733 = rd_1;
                let _e734 = L;
                cosTheta_1 = dot(_e733, _e734);
                let _e736 = cosTheta_1;
                param_96 = _e736;
                param_97 = 0.62f;
                let _e737 = henyeyGreenstein_u0028_f1_u003b_f1_u003b((&param_96), (&param_97));
                let _e738 = cosTheta_1;
                param_98 = _e738;
                param_99 = -0.2f;
                let _e739 = henyeyGreenstein_u0028_f1_u003b_f1_u003b((&param_98), (&param_99));
                phase = mix(_e737, _e739, 0.35f);
                let _e741 = phase;
                phase = clamp((_e741 * 3.4f), 0.65f, 2.6f);
                let _e744 = relP;
                let _e746 = rInner_1;
                let _e748 = shellThickness_1;
                h01_1 = clamp(((length(_e744) - _e746) / _e748), 0f, 1f);
                let _e751 = skyAmbient;
                let _e752 = stormAmbientTint;
                let _e753 = stormMask_2;
                ambTint = mix(_e751, _e752, vec3((_e753 * 0.85f)));
                let _e757 = ambTint;
                let _e758 = h01_1;
                let _e761 = dayMask;
                ambient = ((_e757 * mix(0.26f, 0.6f, _e758)) * (0.06f + (0.94f * _e761)));
                let _e765 = starLight;
                let _e766 = twilightTint;
                let _e767 = sunsetBand;
                sunColor = mix(_e765, _e766, vec3((_e767 * 0.72f)));
                let _e771 = sunColor;
                let _e772 = lightEnergy;
                let _e774 = phase;
                let _e776 = dayMask;
                direct = (((_e771 * _e772) * _e774) * _e776);
                let _e780 = scene.secondaryPosIntensity[3u];
                if (_e780 > 0.0001f) {
                    let _e783 = scene.secondaryPosIntensity;
                    let _e785 = p_5;
                    L2_ = normalize((_e783.xyz - _e785));
                    let _e788 = dir;
                    let _e789 = L2_;
                    ndotl2_ = dot(_e788, _e789);
                    let _e791 = ndotl2_;
                    dayMask2_ = smoothstep(-0.14f, 0.24f, _e791);
                    let _e793 = dayMask2_;
                    if (_e793 > 0.01f) {
                        let _e795 = rd_1;
                        let _e796 = L2_;
                        param_100 = dot(_e795, _e796);
                        param_101 = 0.62f;
                        let _e798 = henyeyGreenstein_u0028_f1_u003b_f1_u003b((&param_100), (&param_101));
                        let _e799 = rd_1;
                        let _e800 = L2_;
                        param_102 = dot(_e799, _e800);
                        param_103 = -0.2f;
                        let _e802 = henyeyGreenstein_u0028_f1_u003b_f1_u003b((&param_102), (&param_103));
                        phase2_ = clamp((mix(_e798, _e802, 0.35f) * 3.2f), 0.65f, 2.4f);
                        let _e807 = scene.secondaryColorPad;
                        let _e811 = scene.secondaryPosIntensity[3u];
                        secCol = (_e807.xyz * _e811);
                        let _e813 = secCol;
                        let _e814 = h01_1;
                        let _e816 = phase2_;
                        let _e818 = dayMask2_;
                        let _e821 = direct;
                        direct = (_e821 + (_e813 * ((mix(0.42f, 0.92f, _e814) * _e816) * _e818)));
                    }
                }
                let _e823 = cloudAlbedo;
                let _e824 = stormAlbedo;
                let _e825 = stormMask_2;
                localAlbedo = mix(_e823, _e824, vec3((_e825 * 0.76f)));
                let _e829 = localAlbedo;
                let _e830 = ambient;
                let _e831 = direct;
                sampleColor = (_e829 * (_e830 + _e831));
                let _e834 = lightningActivity_1;
                let _e836 = stormCore_3;
                let _e839 = detailLevel_1;
                if (((_e834 > 0.02f) && (_e836 > 0.1f)) && (_e839 >= 0.85f)) {
                    let _e842 = spinAngle_1;
                    let _e844 = dir;
                    param_104 = _e844;
                    param_105 = -(_e842);
                    let _e845 = rotateY_u0028_vf3_u003b_f1_u003b((&param_104), (&param_105));
                    uRot_3 = _e845;
                    let _e846 = uRot_3;
                    param_106 = _e846;
                    let _e847 = h01_1;
                    param_107 = _e847;
                    let _e848 = stormCore_3;
                    param_108 = _e848;
                    let _e849 = lightningActivity_1;
                    param_109 = _e849;
                    let _e850 = stormSeed_3;
                    param_110 = _e850;
                    let _e851 = t_3;
                    param_111 = _e851;
                    let _e852 = sampleStormLightning_u0028_vf3_u003b_f1_u003b_f1_u003b_f1_u003b_f1_u003b_f1_u003b((&param_106), (&param_107), (&param_108), (&param_109), (&param_110), (&param_111));
                    flash = _e852;
                    let _e853 = flash;
                    if (_e853 > 0.005f) {
                        let _e855 = dayMask;
                        nightBoost = mix(1.45f, 0.65f, _e855);
                        let _e857 = flash;
                        let _e859 = nightBoost;
                        let _e862 = sampleColor;
                        sampleColor = (_e862 + (vec3<f32>(0.76f, 0.88f, 1f) * ((_e857 * 4.2f) * _e859)));
                    }
                }
                let _e864 = dens_1;
                let _e865 = localDensityScale;
                let _e867 = dt;
                let _e868 = shellThickness_1;
                stepExtinction = ((_e864 * _e865) * (_e867 / _e868));
                let _e871 = stepExtinction;
                stepTrans = exp(-(_e871));
                let _e874 = transmittance;
                let _e875 = sampleColor;
                let _e877 = stepTrans;
                let _e880 = accumLight;
                accumLight = (_e880 + ((_e875 * _e874) * (1f - _e877)));
                let _e882 = stepTrans;
                let _e883 = transmittance;
                transmittance = (_e883 * _e882);
                let _e885 = transmittance;
                if (_e885 < 0.02f) {
                    transmittance = 0f;
                    break;
                }
            }
            continue;
        } else {
            break;
        }
        continuing {
            let _e887 = i_1;
            i_1 = (_e887 + 1i);
        }
    }
    let _e889 = transmittance;
    let _e893 = mat.baseColor[3u];
    alpha = ((1f - _e889) * _e893);
    let _e895 = alpha;
    if (_e895 < 0.008f) {
        discard;
    }
    let _e897 = accumLight;
    let _e898 = transmittance;
    outRgb = (_e897 / vec3(max((1f - _e898), 0.0001f)));
    let _e903 = outRgb;
    let _e904 = alpha;
    outFragColor = vec4<f32>(_e903.x, _e903.y, _e903.z, clamp(_e904, 0f, 1f));
    return;
}

@fragment
fn main(@location(1) inWorldNormal: vec3<f32>, @location(0) inWorldPos: vec3<f32>, @builtin(position) gl_FragCoord: vec4<f32>, @location(2) inLocalPos: vec3<f32>, @location(3) inColor: vec4<f32>) -> @location(0) vec4<f32> {
    inWorldNormal_1 = inWorldNormal;
    inWorldPos_1 = inWorldPos;
    gl_FragCoord_1 = gl_FragCoord;
    inLocalPos_1 = inLocalPos;
    inColor_1 = inColor;
    main_1();
    let _e11 = outFragColor;
    return _e11;
}
