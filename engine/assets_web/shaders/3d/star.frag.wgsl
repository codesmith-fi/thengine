diagnostic(off, derivative_uniformity);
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

@group(3) @binding(0)
var<uniform> scene: SceneFragmentUBO;
var<private> inLocalPos_1: vec3<f32>;
var<private> inWorldNormal_1: vec3<f32>;
var<private> inWorldPos_1: vec3<f32>;
@group(3) @binding(1)
var<uniform> mat: MaterialFragmentUBO;
var<private> outFragColor: vec4<f32>;
var<private> inColor_1: vec4<f32>;

fn hash3_u0028_vf3_u003b(p: ptr<function, vec3<f32>>) -> f32 {
    let _e65 = (*p);
    (*p) = fract((_e65 * vec3<f32>(443.8975f, 397.2973f, 491.1871f)));
    let _e68 = (*p);
    let _e70 = (*p);
    let _e75 = (*p);
    (*p) = (_e75 + vec3(dot(_e68.zxy, (_e70.yxz + vec3(19.19f)))));
    let _e79 = (*p)[0u];
    let _e81 = (*p)[1u];
    let _e84 = (*p)[2u];
    return fract(((_e79 * _e81) * _e84));
}

fn noise3_u0028_vf3_u003b(p_1: ptr<function, vec3<f32>>) -> f32 {
    var i: vec3<f32>;
    var f: vec3<f32>;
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

    let _e89 = (*p_1);
    i = floor(_e89);
    let _e91 = (*p_1);
    f = fract(_e91);
    let _e93 = f;
    let _e94 = f;
    let _e96 = f;
    f = ((_e93 * _e94) * (vec3(3f) - (_e96 * 2f)));
    let _e101 = i;
    param = (_e101 + vec3<f32>(0f, 0f, 0f));
    let _e103 = hash3_u0028_vf3_u003b((&param));
    n000_ = _e103;
    let _e104 = i;
    param_1 = (_e104 + vec3<f32>(1f, 0f, 0f));
    let _e106 = hash3_u0028_vf3_u003b((&param_1));
    n100_ = _e106;
    let _e107 = i;
    param_2 = (_e107 + vec3<f32>(0f, 1f, 0f));
    let _e109 = hash3_u0028_vf3_u003b((&param_2));
    n010_ = _e109;
    let _e110 = i;
    param_3 = (_e110 + vec3<f32>(1f, 1f, 0f));
    let _e112 = hash3_u0028_vf3_u003b((&param_3));
    n110_ = _e112;
    let _e113 = i;
    param_4 = (_e113 + vec3<f32>(0f, 0f, 1f));
    let _e115 = hash3_u0028_vf3_u003b((&param_4));
    n001_ = _e115;
    let _e116 = i;
    param_5 = (_e116 + vec3<f32>(1f, 0f, 1f));
    let _e118 = hash3_u0028_vf3_u003b((&param_5));
    n101_ = _e118;
    let _e119 = i;
    param_6 = (_e119 + vec3<f32>(0f, 1f, 1f));
    let _e121 = hash3_u0028_vf3_u003b((&param_6));
    n011_ = _e121;
    let _e122 = i;
    param_7 = (_e122 + vec3<f32>(1f, 1f, 1f));
    let _e124 = hash3_u0028_vf3_u003b((&param_7));
    n111_ = _e124;
    let _e125 = n000_;
    let _e126 = n100_;
    let _e128 = f[0u];
    nx00_ = mix(_e125, _e126, _e128);
    let _e130 = n010_;
    let _e131 = n110_;
    let _e133 = f[0u];
    nx10_ = mix(_e130, _e131, _e133);
    let _e135 = n001_;
    let _e136 = n101_;
    let _e138 = f[0u];
    nx01_ = mix(_e135, _e136, _e138);
    let _e140 = n011_;
    let _e141 = n111_;
    let _e143 = f[0u];
    nx11_ = mix(_e140, _e141, _e143);
    let _e145 = nx00_;
    let _e146 = nx10_;
    let _e148 = f[1u];
    nxy0_ = mix(_e145, _e146, _e148);
    let _e150 = nx01_;
    let _e151 = nx11_;
    let _e153 = f[1u];
    nxy1_ = mix(_e150, _e151, _e153);
    let _e155 = nxy0_;
    let _e156 = nxy1_;
    let _e158 = f[2u];
    return mix(_e155, _e156, _e158);
}

fn fbm3_u0028_vf3_u003b(p_2: ptr<function, vec3<f32>>) -> f32 {
    var v: f32;
    var a: f32;
    var i_1: i32;
    var param_8: vec3<f32>;

    v = 0f;
    a = 0.5f;
    i_1 = 0i;
    loop {
        let _e69 = i_1;
        if (_e69 < 4i) {
            let _e71 = a;
            let _e72 = (*p_2);
            param_8 = _e72;
            let _e73 = noise3_u0028_vf3_u003b((&param_8));
            let _e75 = v;
            v = (_e75 + (_e71 * _e73));
            let _e77 = (*p_2);
            (*p_2) = ((_e77 * 2.04f) + vec3<f32>(13.7f, -9.2f, 5.4f));
            let _e80 = a;
            a = (_e80 * 0.5f);
            continue;
        } else {
            break;
        }
        continuing {
            let _e82 = i_1;
            i_1 = (_e82 + 1i);
        }
    }
    let _e84 = v;
    return _e84;
}

fn main_1() {
    var t: f32;
    var p_3: vec3<f32>;
    var warp: vec3<f32>;
    var param_9: vec3<f32>;
    var param_10: vec3<f32>;
    var param_11: vec3<f32>;
    var plasma: f32;
    var param_12: vec3<f32>;
    var deepSpot: vec3<f32>;
    var midGold: vec3<f32>;
    var hotCore: vec3<f32>;
    var col: vec3<f32>;
    var N: vec3<f32>;
    var V: vec3<f32>;
    var fresnel: f32;
    var boost: f32;

    let _e82 = scene.lightColorTime[3u];
    t = _e82;
    let _e83 = inLocalPos_1;
    p_3 = (normalize(_e83) * 4.2f);
    let _e86 = p_3;
    let _e87 = t;
    let _e89 = t;
    param_9 = (_e86 + vec3<f32>((_e87 * 0.14f), 0f, (-(_e89) * 0.11f)));
    let _e94 = fbm3_u0028_vf3_u003b((&param_9));
    let _e95 = p_3;
    let _e96 = t;
    param_10 = (_e95 + vec3<f32>(4.1f, (_e96 * 0.12f), 2.7f));
    let _e100 = fbm3_u0028_vf3_u003b((&param_10));
    let _e101 = p_3;
    let _e102 = t;
    param_11 = (_e101 + vec3<f32>(-3.3f, 1.9f, (_e102 * 0.15f)));
    let _e106 = fbm3_u0028_vf3_u003b((&param_11));
    warp = vec3<f32>(_e94, _e100, _e106);
    let _e108 = p_3;
    let _e109 = warp;
    let _e112 = t;
    param_12 = ((_e108 + (_e109 * 1.45f)) - vec3<f32>(0f, (_e112 * 0.18f), 0f));
    let _e116 = fbm3_u0028_vf3_u003b((&param_12));
    plasma = _e116;
    deepSpot = vec3<f32>(0.85f, 0.22f, 0.04f);
    midGold = vec3<f32>(1f, 0.68f, 0.18f);
    hotCore = vec3<f32>(1f, 0.97f, 0.85f);
    let _e117 = deepSpot;
    let _e118 = midGold;
    let _e119 = plasma;
    col = mix(_e117, _e118, vec3(smoothstep(0.25f, 0.58f, _e119)));
    let _e123 = col;
    let _e124 = hotCore;
    let _e125 = plasma;
    col = mix(_e123, _e124, vec3(smoothstep(0.58f, 0.86f, _e125)));
    let _e129 = inWorldNormal_1;
    N = normalize(_e129);
    let _e132 = scene.cameraPosPad;
    let _e134 = inWorldPos_1;
    V = normalize((_e132.xyz - _e134));
    let _e137 = N;
    let _e138 = V;
    fresnel = pow((1f - max(dot(_e137, _e138), 0f)), 2.4f);
    let _e143 = fresnel;
    let _e146 = col;
    col = (_e146 + ((vec3<f32>(1f, 0.55f, 0.15f) * _e143) * 0.85f));
    let _e150 = mat.materialParams[0u];
    boost = max(1f, (1f + (_e150 * 0.35f)));
    let _e154 = col;
    let _e156 = mat.baseColor;
    let _e159 = boost;
    let _e160 = ((_e154 * _e156.xyz) * _e159);
    outFragColor = vec4<f32>(_e160.x, _e160.y, _e160.z, 1f);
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
