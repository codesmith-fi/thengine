diagnostic(off, derivative_uniformity);
struct LensFlareUBO {
    starScreenAspectIntensity: vec4<f32>,
    starColorPad: vec4<f32>,
}

@group(3) @binding(1)
var<uniform> flare: LensFlareUBO;
var<private> inUV_1: vec2<f32>;
var<private> outFragColor: vec4<f32>;

fn discGhost_u0028_vf2_u003b_vf2_u003b_f1_u003b_f1_u003b(uv: ptr<function, vec2<f32>>, center: ptr<function, vec2<f32>>, radius: ptr<function, f32>, aspect: ptr<function, f32>) -> f32 {
    var d: vec2<f32>;
    var r: f32;
    var core: f32;
    var rim: f32;

    let _e75 = (*uv);
    let _e76 = (*center);
    let _e78 = (*aspect);
    d = ((_e75 - _e76) * vec2<f32>(_e78, 1f));
    let _e81 = d;
    let _e83 = (*radius);
    r = (length(_e81) / max(_e83, 0.0001f));
    let _e86 = r;
    core = smoothstep(1f, 0.35f, _e86);
    let _e88 = r;
    rim = (exp((-(abs((_e88 - 0.88f))) * 14f)) * 0.35f);
    let _e95 = core;
    let _e97 = rim;
    let _e99 = r;
    return (((_e95 * 0.55f) + _e97) * smoothstep(1.15f, 0.75f, _e99));
}

fn hexDist_u0028_vf2_u003b(p: ptr<function, vec2<f32>>) -> f32 {
    let _e68 = (*p);
    (*p) = abs(_e68);
    let _e70 = (*p);
    let _e73 = (*p)[0u];
    return max(dot(_e70, vec2<f32>(0.5f, 0.8660254f)), _e73);
}

fn hexGhost_u0028_vf2_u003b_vf2_u003b_f1_u003b_f1_u003b(uv_1: ptr<function, vec2<f32>>, center_1: ptr<function, vec2<f32>>, radius_1: ptr<function, f32>, aspect_1: ptr<function, f32>) -> f32 {
    var d_1: vec2<f32>;
    var r_1: f32;
    var param: vec2<f32>;
    var body: f32;
    var edge: f32;

    let _e76 = (*uv_1);
    let _e77 = (*center_1);
    let _e79 = (*aspect_1);
    d_1 = ((_e76 - _e77) * vec2<f32>(_e79, 1f));
    let _e82 = d_1;
    param = _e82;
    let _e83 = hexDist_u0028_vf2_u003b((&param));
    let _e84 = (*radius_1);
    r_1 = (_e83 / max(_e84, 0.0001f));
    let _e87 = r_1;
    body = smoothstep(1f, 0.72f, _e87);
    let _e89 = r_1;
    let _e91 = body;
    edge = (smoothstep(0.55f, 0.92f, _e89) * _e91);
    let _e93 = body;
    let _e95 = edge;
    return ((_e93 * 0.35f) + (_e95 * 0.45f));
}

fn chromaticGhost_u0028_vf2_u003b_vf2_u003b_f1_u003b_f1_u003b_f1_u003b_b1_u003b_f1_u003b(uv_2: ptr<function, vec2<f32>>, starUV: ptr<function, vec2<f32>>, axisPos: ptr<function, f32>, radius_2: ptr<function, f32>, aspect_2: ptr<function, f32>, isHex: ptr<function, bool>, disp: ptr<function, f32>) -> vec3<f32> {
    var center_2: vec2<f32>;
    var axis: vec2<f32>;
    var posR: vec2<f32>;
    var posG: vec2<f32>;
    var posB: vec2<f32>;
    var param_1: vec2<f32>;
    var param_2: vec2<f32>;
    var param_3: f32;
    var param_4: f32;
    var param_5: vec2<f32>;
    var param_6: vec2<f32>;
    var param_7: f32;
    var param_8: f32;
    var param_9: vec2<f32>;
    var param_10: vec2<f32>;
    var param_11: f32;
    var param_12: f32;
    var param_13: vec2<f32>;
    var param_14: vec2<f32>;
    var param_15: f32;
    var param_16: f32;
    var param_17: vec2<f32>;
    var param_18: vec2<f32>;
    var param_19: f32;
    var param_20: f32;
    var param_21: vec2<f32>;
    var param_22: vec2<f32>;
    var param_23: f32;
    var param_24: f32;

    center_2 = vec2<f32>(0.5f, 0.5f);
    let _e103 = (*starUV);
    let _e104 = center_2;
    axis = (_e103 - _e104);
    let _e106 = center_2;
    let _e107 = axis;
    let _e108 = (*axisPos);
    let _e109 = (*disp);
    posR = (_e106 + (_e107 * (_e108 + _e109)));
    let _e113 = center_2;
    let _e114 = axis;
    let _e115 = (*axisPos);
    posG = (_e113 + (_e114 * _e115));
    let _e118 = center_2;
    let _e119 = axis;
    let _e120 = (*axisPos);
    let _e121 = (*disp);
    posB = (_e118 + (_e119 * (_e120 - _e121)));
    let _e125 = (*isHex);
    if _e125 {
        let _e126 = (*uv_2);
        param_1 = _e126;
        let _e127 = posR;
        param_2 = _e127;
        let _e128 = (*radius_2);
        param_3 = _e128;
        let _e129 = (*aspect_2);
        param_4 = _e129;
        let _e130 = hexGhost_u0028_vf2_u003b_vf2_u003b_f1_u003b_f1_u003b((&param_1), (&param_2), (&param_3), (&param_4));
        let _e131 = (*uv_2);
        param_5 = _e131;
        let _e132 = posG;
        param_6 = _e132;
        let _e133 = (*radius_2);
        param_7 = _e133;
        let _e134 = (*aspect_2);
        param_8 = _e134;
        let _e135 = hexGhost_u0028_vf2_u003b_vf2_u003b_f1_u003b_f1_u003b((&param_5), (&param_6), (&param_7), (&param_8));
        let _e136 = (*uv_2);
        param_9 = _e136;
        let _e137 = posB;
        param_10 = _e137;
        let _e138 = (*radius_2);
        param_11 = _e138;
        let _e139 = (*aspect_2);
        param_12 = _e139;
        let _e140 = hexGhost_u0028_vf2_u003b_vf2_u003b_f1_u003b_f1_u003b((&param_9), (&param_10), (&param_11), (&param_12));
        return vec3<f32>(_e130, _e135, _e140);
    }
    let _e142 = (*uv_2);
    param_13 = _e142;
    let _e143 = posR;
    param_14 = _e143;
    let _e144 = (*radius_2);
    param_15 = _e144;
    let _e145 = (*aspect_2);
    param_16 = _e145;
    let _e146 = discGhost_u0028_vf2_u003b_vf2_u003b_f1_u003b_f1_u003b((&param_13), (&param_14), (&param_15), (&param_16));
    let _e147 = (*uv_2);
    param_17 = _e147;
    let _e148 = posG;
    param_18 = _e148;
    let _e149 = (*radius_2);
    param_19 = _e149;
    let _e150 = (*aspect_2);
    param_20 = _e150;
    let _e151 = discGhost_u0028_vf2_u003b_vf2_u003b_f1_u003b_f1_u003b((&param_17), (&param_18), (&param_19), (&param_20));
    let _e152 = (*uv_2);
    param_21 = _e152;
    let _e153 = posB;
    param_22 = _e153;
    let _e154 = (*radius_2);
    param_23 = _e154;
    let _e155 = (*aspect_2);
    param_24 = _e155;
    let _e156 = discGhost_u0028_vf2_u003b_vf2_u003b_f1_u003b_f1_u003b((&param_21), (&param_22), (&param_23), (&param_24));
    return vec3<f32>(_e146, _e151, _e156);
}

fn main_1() {
    var intensity: f32;
    var starUV_1: vec2<f32>;
    var aspect_3: f32;
    var starCol: vec3<f32>;
    var delta: vec2<f32>;
    var dist: f32;
    var radiusGate: f32;
    var accum: vec3<f32>;
    var angle: f32;
    var blades: f32;
    var burstFalloff: f32;
    var innerGlow: f32;
    var horiz: f32;
    var horizWide: f32;
    var anamorphicCol: vec3<f32>;
    var center_3: vec2<f32>;
    var flareAxis: vec2<f32>;
    var ghostGate: f32;
    var param_25: vec2<f32>;
    var param_26: vec2<f32>;
    var param_27: f32;
    var param_28: f32;
    var param_29: f32;
    var param_30: bool;
    var param_31: f32;
    var param_32: vec2<f32>;
    var param_33: vec2<f32>;
    var param_34: f32;
    var param_35: f32;
    var param_36: f32;
    var param_37: bool;
    var param_38: f32;
    var param_39: vec2<f32>;
    var param_40: vec2<f32>;
    var param_41: f32;
    var param_42: f32;
    var param_43: f32;
    var param_44: bool;
    var param_45: f32;
    var finalCol: vec3<f32>;
    var alpha: f32;

    let _e110 = flare.starScreenAspectIntensity[3u];
    intensity = _e110;
    let _e111 = intensity;
    if (_e111 <= 0.001f) {
        discard;
    }
    let _e114 = flare.starScreenAspectIntensity;
    starUV_1 = _e114.xy;
    let _e118 = flare.starScreenAspectIntensity[2u];
    aspect_3 = max(_e118, 0.1f);
    let _e121 = flare.starColorPad;
    starCol = _e121.xyz;
    let _e123 = inUV_1;
    let _e124 = starUV_1;
    let _e126 = aspect_3;
    delta = ((_e123 - _e124) * vec2<f32>(_e126, 1f));
    let _e129 = delta;
    dist = length(_e129);
    let _e131 = dist;
    if (_e131 > 0.05f) {
        discard;
    }
    let _e133 = dist;
    radiusGate = (1f - smoothstep(0.0275f, 0.05f, _e133));
    accum = vec3<f32>(0f, 0f, 0f);
    angle = 0f;
    let _e136 = dist;
    if (_e136 > 0.00001f) {
        let _e139 = delta[1u];
        let _e141 = delta[0u];
        angle = atan2(_e139, _e141);
    }
    let _e143 = angle;
    blades = pow(abs(cos(((_e143 * 3f) + 0.25f))), 42f);
    let _e149 = dist;
    burstFalloff = exp((-(_e149) * 7.5f));
    let _e153 = dist;
    innerGlow = (exp((-(_e153) * 14f)) * 0.22f);
    let _e158 = starCol;
    let _e159 = blades;
    let _e160 = burstFalloff;
    let _e163 = innerGlow;
    let _e166 = accum;
    accum = (_e166 + (_e158 * (((_e159 * _e160) * 0.34f) + _e163)));
    let _e169 = delta[1u];
    let _e175 = delta[0u];
    horiz = (exp((-(abs(_e169)) * 62f)) * exp((-(abs(_e175)) * 2.5f)));
    let _e182 = delta[1u];
    let _e188 = delta[0u];
    horizWide = ((exp((-(abs(_e182)) * 24f)) * exp((-(abs(_e188)) * 1.4f))) * 0.28f);
    let _e195 = starCol;
    let _e197 = delta[0u];
    anamorphicCol = mix(_e195, vec3<f32>(0.35f, 0.72f, 1f), vec3(smoothstep(0.05f, 0.55f, abs(_e197))));
    let _e202 = anamorphicCol;
    let _e203 = horiz;
    let _e205 = horizWide;
    let _e209 = accum;
    accum = (_e209 + (_e202 * ((_e203 * 0.38f) + (_e205 * 0.32f))));
    center_3 = vec2<f32>(0.5f, 0.5f);
    let _e211 = starUV_1;
    let _e212 = center_3;
    let _e214 = aspect_3;
    flareAxis = ((_e211 - _e212) * vec2<f32>(_e214, 1f));
    let _e217 = flareAxis;
    if (length(_e217) > 0.00001f) {
        let _e220 = radiusGate;
        ghostGate = (_e220 * 0.35f);
        let _e222 = inUV_1;
        param_25 = _e222;
        let _e223 = starUV_1;
        param_26 = _e223;
        param_27 = 0.42f;
        param_28 = 0.032f;
        let _e224 = aspect_3;
        param_29 = _e224;
        param_30 = false;
        param_31 = 0.012f;
        let _e225 = chromaticGhost_u0028_vf2_u003b_vf2_u003b_f1_u003b_f1_u003b_f1_u003b_b1_u003b_f1_u003b((&param_25), (&param_26), (&param_27), (&param_28), (&param_29), (&param_30), (&param_31));
        let _e227 = ghostGate;
        let _e230 = accum;
        accum = (_e230 + ((_e225 * vec3<f32>(1f, 0.84f, 0.62f)) * (0.14f * _e227)));
        let _e232 = inUV_1;
        param_32 = _e232;
        let _e233 = starUV_1;
        param_33 = _e233;
        param_34 = -0.35f;
        param_35 = 0.052f;
        let _e234 = aspect_3;
        param_36 = _e234;
        param_37 = true;
        param_38 = 0.016f;
        let _e235 = chromaticGhost_u0028_vf2_u003b_vf2_u003b_f1_u003b_f1_u003b_f1_u003b_b1_u003b_f1_u003b((&param_32), (&param_33), (&param_34), (&param_35), (&param_36), (&param_37), (&param_38));
        let _e237 = ghostGate;
        let _e240 = accum;
        accum = (_e240 + ((_e235 * vec3<f32>(0.68f, 0.88f, 1f)) * (0.13f * _e237)));
        let _e242 = inUV_1;
        param_39 = _e242;
        let _e243 = starUV_1;
        param_40 = _e243;
        param_41 = -0.78f;
        param_42 = 0.028f;
        let _e244 = aspect_3;
        param_43 = _e244;
        param_44 = false;
        param_45 = 0.015f;
        let _e245 = chromaticGhost_u0028_vf2_u003b_vf2_u003b_f1_u003b_f1_u003b_f1_u003b_b1_u003b_f1_u003b((&param_39), (&param_40), (&param_41), (&param_42), (&param_43), (&param_44), (&param_45));
        let _e247 = ghostGate;
        let _e250 = accum;
        accum = (_e250 + ((_e245 * vec3<f32>(0.95f, 0.76f, 0.55f)) * (0.15f * _e247)));
    }
    let _e252 = accum;
    let _e253 = intensity;
    let _e255 = radiusGate;
    finalCol = ((_e252 * _e253) * _e255);
    let _e258 = finalCol[0u];
    let _e260 = finalCol[1u];
    let _e262 = finalCol[2u];
    alpha = clamp(max(_e258, max(_e260, _e262)), 0f, 1f);
    let _e266 = finalCol;
    let _e267 = alpha;
    outFragColor = vec4<f32>(_e266.x, _e266.y, _e266.z, _e267);
    return;
}

@fragment
fn main(@location(0) inUV: vec2<f32>) -> @location(0) vec4<f32> {
    inUV_1 = inUV;
    main_1();
    let _e3 = outFragColor;
    return _e3;
}
