diagnostic(off, derivative_uniformity);
struct FlareUBO {
    screenAspectIntensity: vec4<f32>,
    colorPad: vec4<f32>,
}

@group(3) @binding(1)
var<uniform> flare: FlareUBO;
var<private> inUV_1: vec2<f32>;
var<private> outFragColor: vec4<f32>;

fn glow_u0028_vf2_u003b_f1_u003b(d: ptr<function, vec2<f32>>, radius: ptr<function, f32>) -> f32 {
    let _e42 = (*d);
    let _e43 = (*d);
    let _e46 = (*radius);
    let _e47 = (*radius);
    return exp((-(dot(_e42, _e43)) / (_e46 * _e47)));
}

fn main_1() {
    var uv: vec2<f32>;
    var aspect: f32;
    var intensity: f32;
    var tint: vec3<f32>;
    var d_1: vec2<f32>;
    var halo: f32;
    var param: vec2<f32>;
    var param_1: f32;
    var param_2: vec2<f32>;
    var param_3: f32;
    var streak: f32;
    var streakGlow: f32;
    var spike: f32;
    var axis: vec2<f32>;
    var g1_: vec2<f32>;
    var g2_: vec2<f32>;
    var ring: f32;
    var echo: f32;
    var param_4: vec2<f32>;
    var param_5: f32;
    var col: vec3<f32>;

    let _e62 = flare.screenAspectIntensity;
    uv = _e62.xy;
    let _e66 = flare.screenAspectIntensity[2u];
    aspect = max(_e66, 0.1f);
    let _e70 = flare.screenAspectIntensity[3u];
    intensity = clamp(_e70, 0f, 1f);
    let _e73 = flare.colorPad;
    tint = _e73.xyz;
    let _e75 = inUV_1;
    let _e76 = uv;
    let _e78 = aspect;
    d_1 = ((_e75 - _e76) * vec2<f32>(_e78, 1f));
    let _e81 = d_1;
    param = _e81;
    param_1 = 0.034f;
    let _e82 = glow_u0028_vf2_u003b_f1_u003b((&param), (&param_1));
    let _e84 = d_1;
    param_2 = _e84;
    param_3 = 0.009f;
    let _e85 = glow_u0028_vf2_u003b_f1_u003b((&param_2), (&param_3));
    halo = ((0.24f * _e82) + (0.48f * _e85));
    let _e89 = d_1[0u];
    let _e94 = d_1[1u];
    streak = (0.42f * exp(((-(abs(_e89)) * 8.5f) - (abs(_e94) * 420f))));
    let _e101 = d_1[0u];
    let _e106 = d_1[1u];
    streakGlow = (0.1f * exp(((-(abs(_e101)) * 10f) - (abs(_e106) * 85f))));
    let _e113 = d_1[1u];
    let _e118 = d_1[0u];
    spike = (0.16f * exp(((-(abs(_e113)) * 55f) - (abs(_e118) * 380f))));
    let _e124 = uv;
    axis = (_e124 - vec2<f32>(0.5f, 0.5f));
    let _e126 = inUV_1;
    let _e127 = axis;
    let _e131 = aspect;
    g1_ = ((_e126 - (vec2<f32>(0.5f, 0.5f) - (_e127 * 0.35f))) * vec2<f32>(_e131, 1f));
    let _e134 = inUV_1;
    let _e135 = axis;
    let _e139 = aspect;
    g2_ = ((_e134 - (vec2<f32>(0.5f, 0.5f) - (_e135 * 0.75f))) * vec2<f32>(_e139, 1f));
    let _e142 = g1_;
    ring = (0.08f * exp(-(pow(((length(_e142) - 0.025f) / 0.005f), 2f))));
    let _e150 = g2_;
    param_4 = _e150;
    param_5 = 0.017f;
    let _e151 = glow_u0028_vf2_u003b_f1_u003b((&param_4), (&param_5));
    echo = (0.08f * _e151);
    let _e153 = intensity;
    let _e154 = tint;
    let _e155 = halo;
    let _e156 = streak;
    let _e158 = streakGlow;
    let _e160 = spike;
    let _e163 = tint;
    let _e166 = ring;
    let _e167 = echo;
    col = (((_e154 * (((_e155 + _e156) + _e158) + _e160)) + (mix(_e163, vec3<f32>(0.28f, 0.75f, 1f), vec3(0.45f)) * (_e166 + _e167))) * _e153);
    let _e172 = col;
    col = clamp(_e172, vec3<f32>(0f, 0f, 0f), vec3<f32>(0.85f, 0.85f, 0.85f));
    let _e175 = col[0u];
    let _e177 = col[1u];
    let _e179 = col[2u];
    if (max(_e175, max(_e177, _e179)) < 0.003f) {
        discard;
    }
    let _e183 = col;
    let _e185 = col[0u];
    let _e187 = col[1u];
    let _e189 = col[2u];
    outFragColor = vec4<f32>(_e183.x, _e183.y, _e183.z, max(_e185, max(_e187, _e189)));
    return;
}

@fragment
fn main(@location(0) inUV: vec2<f32>) -> @location(0) vec4<f32> {
    inUV_1 = inUV;
    main_1();
    let _e3 = outFragColor;
    return _e3;
}
