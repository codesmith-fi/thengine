diagnostic(off, derivative_uniformity);
struct RedGiantParams {
    hdr0_: vec4<f32>,
    body0_: vec4<f32>,
}

@group(3) @binding(0)
var<uniform> params: RedGiantParams;
var<private> inUV_1: vec2<f32>;
var<private> outFragColor: vec4<f32>;

fn hash_u0028_vf2_u003b(p: ptr<function, vec2<f32>>) -> f32 {
    let _e51 = (*p);
    (*p) = fract((_e51 * vec2<f32>(123.34f, 456.21f)));
    let _e54 = (*p);
    let _e55 = (*p);
    let _e59 = (*p);
    (*p) = (_e59 + vec2(dot(_e54, (_e55 + vec2(45.32f)))));
    let _e63 = (*p)[0u];
    let _e65 = (*p)[1u];
    return fract((_e63 * _e65));
}

fn noise_u0028_vf2_u003b(p_1: ptr<function, vec2<f32>>) -> f32 {
    var i: vec2<f32>;
    var f: vec2<f32>;
    var a: f32;
    var param: vec2<f32>;
    var b: f32;
    var param_1: vec2<f32>;
    var c: f32;
    var param_2: vec2<f32>;
    var d: f32;
    var param_3: vec2<f32>;

    let _e61 = (*p_1);
    i = floor(_e61);
    let _e63 = (*p_1);
    f = fract(_e63);
    let _e65 = f;
    let _e66 = f;
    let _e68 = f;
    f = ((_e65 * _e66) * (vec2(3f) - (_e68 * 2f)));
    let _e73 = i;
    param = _e73;
    let _e74 = hash_u0028_vf2_u003b((&param));
    a = _e74;
    let _e75 = i;
    param_1 = (_e75 + vec2<f32>(1f, 0f));
    let _e77 = hash_u0028_vf2_u003b((&param_1));
    b = _e77;
    let _e78 = i;
    param_2 = (_e78 + vec2<f32>(0f, 1f));
    let _e80 = hash_u0028_vf2_u003b((&param_2));
    c = _e80;
    let _e81 = i;
    param_3 = (_e81 + vec2<f32>(1f, 1f));
    let _e83 = hash_u0028_vf2_u003b((&param_3));
    d = _e83;
    let _e84 = a;
    let _e85 = b;
    let _e87 = f[0u];
    let _e89 = c;
    let _e90 = d;
    let _e92 = f[0u];
    let _e95 = f[1u];
    return mix(mix(_e84, _e85, _e87), mix(_e89, _e90, _e92), _e95);
}

fn fbm_u0028_vf2_u003b(p_2: ptr<function, vec2<f32>>) -> f32 {
    var v: f32;
    var a_1: f32;
    var rot: mat2x2<f32>;
    var i_1: i32;
    var param_4: vec2<f32>;

    v = 0f;
    a_1 = 0.5f;
    rot = mat2x2<f32>(vec2<f32>(0.8f, 0.6f), vec2<f32>(-0.6f, 0.8f));
    i_1 = 0i;
    loop {
        let _e56 = i_1;
        if (_e56 < 4i) {
            let _e58 = a_1;
            let _e59 = (*p_2);
            param_4 = _e59;
            let _e60 = noise_u0028_vf2_u003b((&param_4));
            let _e62 = v;
            v = (_e62 + (_e58 * _e60));
            let _e64 = rot;
            let _e65 = (*p_2);
            (*p_2) = ((_e64 * _e65) * 2.05f);
            let _e68 = a_1;
            a_1 = (_e68 * 0.48f);
            continue;
        } else {
            break;
        }
        continuing {
            let _e70 = i_1;
            i_1 = (_e70 + 1i);
        }
    }
    let _e72 = v;
    return _e72;
}

fn main_1() {
    var res: vec2<f32>;
    var u_time: f32;
    var bodyScreen: vec2<f32>;
    var radiusPx: f32;
    var screen: vec2<f32>;
    var uv: vec2<f32>;
    var r: f32;
    var angle: f32;
    var flowUv: vec2<f32>;
    var n: f32;
    var param_5: vec2<f32>;
    var core: f32;
    var limb: f32;
    var colDark: vec3<f32>;
    var colMid: vec3<f32>;
    var colHot: vec3<f32>;
    var starColor: vec3<f32>;
    var alpha: f32;

    let _e69 = params.hdr0_;
    res = max(_e69.xy, vec2<f32>(1f, 1f));
    let _e74 = params.hdr0_[2u];
    u_time = _e74;
    let _e76 = params.body0_;
    bodyScreen = _e76.xy;
    let _e80 = params.body0_[2u];
    radiusPx = max(_e80, 1f);
    let _e82 = inUV_1;
    let _e83 = res;
    screen = (_e82 * _e83);
    let _e85 = screen;
    let _e86 = bodyScreen;
    let _e88 = radiusPx;
    uv = ((_e85 - _e86) / vec2(_e88));
    let _e91 = uv;
    r = length(_e91);
    let _e93 = r;
    if (_e93 > 1f) {
        outFragColor = vec4<f32>(0f, 0f, 0f, 0f);
        return;
    }
    let _e96 = uv[1u];
    let _e98 = uv[0u];
    angle = atan2(_e96, _e98);
    let _e100 = angle;
    let _e102 = u_time;
    let _e105 = r;
    let _e107 = u_time;
    flowUv = vec2<f32>(((_e100 * 1.5f) + (_e102 * 0.04f)), ((_e105 * 3.5f) - (_e107 * 0.08f)));
    let _e111 = flowUv;
    param_5 = _e111;
    let _e112 = fbm_u0028_vf2_u003b((&param_5));
    n = _e112;
    let _e113 = r;
    core = smoothstep(1f, 0.1f, _e113);
    let _e115 = r;
    limb = pow(max((1f - _e115), 0f), 0.65f);
    colDark = vec3<f32>(0.55f, 0.06f, 0.02f);
    colMid = vec3<f32>(1f, 0.35f, 0.05f);
    colHot = vec3<f32>(1f, 0.78f, 0.25f);
    let _e119 = colDark;
    let _e120 = colMid;
    let _e121 = limb;
    let _e122 = n;
    starColor = mix(_e119, _e120, vec3((_e121 + (_e122 * 0.35f))));
    let _e127 = starColor;
    let _e128 = colHot;
    let _e129 = core;
    let _e131 = n;
    starColor = mix(_e127, _e128, vec3((pow(_e129, 2.5f) * (0.8f + (_e131 * 0.4f)))));
    let _e137 = r;
    alpha = (smoothstep(1f, 0.75f, _e137) * 0.95f);
    let _e140 = starColor;
    let _e141 = alpha;
    outFragColor = vec4<f32>(_e140.x, _e140.y, _e140.z, _e141);
    return;
}

@fragment
fn main(@location(0) inUV: vec2<f32>) -> @location(0) vec4<f32> {
    inUV_1 = inUV;
    main_1();
    let _e3 = outFragColor;
    return _e3;
}
