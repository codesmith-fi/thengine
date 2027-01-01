diagnostic(off, derivative_uniformity);
struct ScreenEffectParams {
    screen: vec4<f32>,
    look: vec4<f32>,
}

@group(2) @binding(0)
var sceneTex_texture: texture_2d<f32>;
@group(2) @binding(1)
var sceneTex_sampler: sampler;
@group(3) @binding(0)
var<uniform> params: ScreenEffectParams;
var<private> inUV_1: vec2<f32>;
var<private> gl_FragCoord_1: vec4<f32>;
var<private> outFragColor: vec4<f32>;

fn energyOf_u0028_vf3_u003b_f1_u003b(c: ptr<function, vec3<f32>>, peakWeight: ptr<function, f32>) -> f32 {
    var luma: f32;

    let _e104 = (*c);
    luma = dot(_e104, vec3<f32>(0.299f, 0.587f, 0.114f));
    let _e106 = luma;
    let _e108 = (*c)[0u];
    let _e110 = (*c)[1u];
    let _e112 = (*c)[2u];
    let _e115 = (*peakWeight);
    return mix(_e106, max(_e108, max(_e110, _e112)), _e115);
}

fn scene_u0028_vf2_u003b(uv: ptr<function, vec2<f32>>) -> vec3<f32> {
    let _e102 = (*uv);
    let _e106 = textureSampleLevel(sceneTex_texture, sceneTex_sampler, clamp(_e102, vec2(0f), vec2(1f)), 0f);
    return _e106.xyz;
}

fn greenTerminal_u0028_f1_u003b(strength: ptr<function, f32>) -> vec3<f32> {
    var texel: vec2<f32>;
    var unit: f32;
    var energy: f32;
    var param: vec2<f32>;
    var param_1: vec3<f32>;
    var param_2: f32;
    var off: vec2<f32>;
    var around: vec3<f32>;
    var param_3: vec2<f32>;
    var param_4: vec2<f32>;
    var param_5: vec2<f32>;
    var param_6: vec2<f32>;
    var halo: f32;
    var param_7: vec3<f32>;
    var param_8: f32;
    var pitch: f32;
    var wave: f32;
    var scanline: f32;
    var fromCenter: vec2<f32>;
    var vignette: f32;
    var shimmer: f32;
    var p: f32;
    var color: vec3<f32>;

    let _e126 = params.screen;
    texel = (vec2(1f) / _e126.xy);
    let _e132 = params.screen[1u];
    unit = (_e132 / 720f);
    let _e134 = inUV_1;
    param = _e134;
    let _e135 = scene_u0028_vf2_u003b((&param));
    param_1 = _e135;
    param_2 = 0.45f;
    let _e136 = energyOf_u0028_vf3_u003b_f1_u003b((&param_1), (&param_2));
    energy = clamp(_e136, 0f, 1f);
    let _e138 = texel;
    let _e140 = unit;
    off = ((_e138 * 1.65f) * _e140);
    let _e142 = inUV_1;
    let _e143 = off;
    param_3 = (_e142 + _e143);
    let _e145 = scene_u0028_vf2_u003b((&param_3));
    let _e146 = inUV_1;
    let _e147 = off;
    param_4 = (_e146 - _e147);
    let _e149 = scene_u0028_vf2_u003b((&param_4));
    let _e151 = inUV_1;
    let _e153 = off[0u];
    let _e155 = off[1u];
    param_5 = (_e151 + vec2<f32>(_e153, -(_e155)));
    let _e159 = scene_u0028_vf2_u003b((&param_5));
    let _e161 = inUV_1;
    let _e163 = off[0u];
    let _e166 = off[1u];
    param_6 = (_e161 + vec2<f32>(-(_e163), _e166));
    let _e169 = scene_u0028_vf2_u003b((&param_6));
    around = ((((_e145 + _e149) + _e159) + _e169) * 0.25f);
    let _e172 = around;
    param_7 = _e172;
    param_8 = 0.45f;
    let _e173 = energyOf_u0028_vf3_u003b_f1_u003b((&param_7), (&param_8));
    halo = smoothstep(0.18f, 0.92f, _e173);
    let _e177 = params.screen[1u];
    pitch = max(3f, floor(((_e177 / 360f) + 0.5f)));
    let _e183 = gl_FragCoord_1[1u];
    let _e185 = pitch;
    wave = (0.5f + (0.5f * cos(((6.2831855f * _e183) / _e185))));
    let _e190 = wave;
    scanline = mix(0.8f, 1.08f, _e190);
    let _e192 = scanline;
    let _e193 = energy;
    scanline = mix(_e192, 1f, clamp((_e193 * 0.3f), 0f, 0.3f));
    let _e197 = scanline;
    let _e198 = (*strength);
    scanline = mix(1f, _e197, _e198);
    let _e200 = inUV_1;
    fromCenter = (_e200 - vec2(0.5f));
    let _e203 = fromCenter;
    let _e204 = fromCenter;
    vignette = clamp((1f - (0.44f * dot(_e203, _e204))), 0.56f, 1f);
    let _e209 = vignette;
    let _e210 = (*strength);
    vignette = mix(1f, _e209, _e210);
    let _e212 = (*strength);
    let _e216 = params.screen[2u];
    let _e219 = inUV_1[1u];
    shimmer = (1f + ((0.008f * _e212) * sin(((_e216 * 22f) + (_e219 * 6f)))));
    let _e225 = energy;
    let _e227 = scanline;
    let _e229 = vignette;
    let _e231 = shimmer;
    p = clamp((((pow(_e225, 0.96f) * _e227) * _e229) * _e231), 0f, 1f);
    let _e234 = p;
    color = mix(vec3<f32>(0.004f, 0.013f, 0.006f), vec3<f32>(0.1f, 0.92f, 0.34f), vec3(smoothstep(0.025f, 0.64f, _e234)));
    let _e238 = color;
    let _e239 = p;
    color = mix(_e238, vec3<f32>(0.86f, 1f, 0.8f), vec3(smoothstep(0.62f, 1f, _e239)));
    let _e243 = halo;
    let _e246 = vignette;
    let _e248 = color;
    color = (_e248 + (((vec3<f32>(0.14f, 0.98f, 0.36f) * _e243) * 0.32f) * _e246));
    let _e250 = color;
    return clamp(_e250, vec3(0f), vec3(1f));
}

fn hash12_u0028_vf2_u003b(p_1: ptr<function, vec2<f32>>) -> f32 {
    var p3_: vec3<f32>;

    let _e103 = (*p_1);
    p3_ = fract((_e103.xyx * 0.1031f));
    let _e107 = p3_;
    let _e108 = p3_;
    let _e113 = p3_;
    p3_ = (_e113 + vec3(dot(_e107, (_e108.yzx + vec3(33.33f)))));
    let _e117 = p3_[0u];
    let _e119 = p3_[1u];
    let _e122 = p3_[2u];
    return fract(((_e117 + _e119) * _e122));
}

fn blackAndWhite_u0028_f1_u003b(strength_1: ptr<function, f32>) -> vec3<f32> {
    var texel_1: vec2<f32>;
    var unit_1: f32;
    var tick: f32;
    var shake: vec2<f32>;
    var param_9: vec2<f32>;
    var param_10: vec2<f32>;
    var uv_1: vec2<f32>;
    var strip: f32;
    var param_11: vec2<f32>;
    var param_12: vec2<f32>;
    var energy_1: f32;
    var param_13: vec2<f32>;
    var param_14: vec3<f32>;
    var param_15: f32;
    var contrast: f32;
    var vignette_1: f32;
    var seed: f32;
    var fine: f32;
    var param_16: vec2<f32>;
    var clumps: f32;
    var param_17: vec2<f32>;
    var weight: f32;
    var grain: f32;
    var flicker: f32;
    var param_18: vec2<f32>;
    var mono: f32;

    let _e129 = params.screen;
    texel_1 = (vec2(1f) / _e129.xy);
    let _e135 = params.screen[1u];
    unit_1 = (_e135 / 720f);
    let _e139 = params.screen[2u];
    let _e141 = floor((_e139 * 12f));
    tick = (_e141 - (floor((_e141 / 997f)) * 997f));
    let _e146 = tick;
    param_9 = vec2<f32>(_e146, 1f);
    let _e148 = hash12_u0028_vf2_u003b((&param_9));
    let _e149 = tick;
    param_10 = vec2<f32>(_e149, 2f);
    let _e151 = hash12_u0028_vf2_u003b((&param_10));
    shake = (vec2<f32>(_e148, _e151) - vec2(0.5f));
    let _e155 = inUV_1;
    let _e156 = shake;
    let _e157 = texel_1;
    let _e160 = unit_1;
    let _e162 = (*strength_1);
    uv_1 = (_e155 + ((((_e156 * _e157) * 1.6f) * _e160) * _e162));
    let _e166 = gl_FragCoord_1[1u];
    let _e167 = unit_1;
    strip = floor((_e166 / (5f * _e167)));
    let _e171 = strip;
    let _e172 = tick;
    param_11 = vec2<f32>(_e171, _e172);
    let _e174 = hash12_u0028_vf2_u003b((&param_11));
    if (_e174 > 0.975f) {
        let _e176 = tick;
        let _e177 = strip;
        param_12 = vec2<f32>(_e176, _e177);
        let _e179 = hash12_u0028_vf2_u003b((&param_12));
        let _e182 = unit_1;
        let _e184 = (*strength_1);
        let _e187 = texel_1[0u];
        let _e190 = uv_1[0u];
        uv_1[0u] = (_e190 + (((((_e179 - 0.5f) * 6f) * _e182) * _e184) * _e187));
    }
    let _e193 = uv_1;
    param_13 = _e193;
    let _e194 = scene_u0028_vf2_u003b((&param_13));
    param_14 = _e194;
    param_15 = 0.6f;
    let _e195 = energyOf_u0028_vf3_u003b_f1_u003b((&param_14), (&param_15));
    energy_1 = _e195;
    let _e196 = energy_1;
    contrast = clamp(((_e196 - 0.025f) * 1.28f), 0f, 1f);
    let _e200 = contrast;
    let _e201 = contrast;
    contrast = mix(_e200, smoothstep(0f, 1f, _e201), 0.5f);
    let _e204 = contrast;
    contrast = pow(max(_e204, 0f), 1.25f);
    let _e207 = inUV_1;
    vignette_1 = mix(0.62f, 1f, smoothstep(0.86f, 0.3f, length((_e207 - vec2(0.5f)))));
    let _e213 = vignette_1;
    let _e214 = (*strength_1);
    vignette_1 = mix(1f, _e213, _e214);
    let _e216 = tick;
    seed = (fract((_e216 * 0.1731f)) * 97f);
    let _e220 = inUV_1;
    let _e222 = params.screen;
    let _e226 = unit_1;
    let _e230 = seed;
    param_16 = (floor((((_e220 * _e222.xy) * 0.75f) / vec2(_e226))) + vec2(_e230));
    let _e233 = hash12_u0028_vf2_u003b((&param_16));
    fine = (_e233 - 0.5f);
    let _e235 = inUV_1;
    let _e237 = params.screen;
    let _e241 = unit_1;
    let _e245 = seed;
    param_17 = ((floor((((_e235 * _e237.xy) * 0.35f) / vec2(_e241))) + vec2((_e245 * 1.7f))) + vec2(19.3f));
    let _e251 = hash12_u0028_vf2_u003b((&param_17));
    clumps = (_e251 - 0.5f);
    let _e253 = contrast;
    weight = mix(1f, 0.28f, smoothstep(0.45f, 0.95f, _e253));
    let _e256 = fine;
    let _e258 = clumps;
    let _e262 = weight;
    let _e264 = (*strength_1);
    grain = (((((_e256 * 0.65f) + (_e258 * 0.35f)) * 0.07f) * _e262) * _e264);
    let _e266 = tick;
    param_18 = vec2<f32>(_e266, 3f);
    let _e268 = hash12_u0028_vf2_u003b((&param_18));
    let _e271 = (*strength_1);
    flicker = (1f + (((_e268 - 0.5f) * 0.03f) * _e271));
    let _e274 = contrast;
    let _e275 = (*strength_1);
    let _e278 = vignette_1;
    let _e280 = flicker;
    let _e282 = grain;
    mono = clamp((((max(_e274, (0.012f * _e275)) * _e278) * _e280) + _e282), 0f, 1f);
    let _e285 = mono;
    let _e287 = mono;
    return (vec3(_e285) * mix(vec3<f32>(0.94f, 0.96f, 1f), vec3<f32>(1f, 0.99f, 0.97f), vec3(_e287)));
}

fn crtTube_u0028_f1_u003b(strength_2: ptr<function, f32>) -> vec3<f32> {
    var texel_2: vec2<f32>;
    var unit_2: f32;
    var centered: vec2<f32>;
    var rr: f32;
    var warped: vec2<f32>;
    var edge: vec2<f32>;
    var bezel: f32;
    var fromCenter_1: vec2<f32>;
    var r2_: f32;
    var apart: vec2<f32>;
    var sharp: vec3<f32>;
    var param_19: vec2<f32>;
    var param_20: vec2<f32>;
    var param_21: vec2<f32>;
    var across: vec2<f32>;
    var down: vec2<f32>;
    var blurH: vec3<f32>;
    var param_22: vec2<f32>;
    var param_23: vec2<f32>;
    var blurV: vec3<f32>;
    var param_24: vec2<f32>;
    var param_25: vec2<f32>;
    var color_1: vec3<f32>;
    var pitch_1: f32;
    var wave_1: f32;
    var grille: f32;
    var vignette_2: f32;
    var band: f32;
    var roll: f32;

    let _e132 = params.screen;
    texel_2 = (vec2(1f) / _e132.xy);
    let _e138 = params.screen[1u];
    unit_2 = (_e138 / 720f);
    let _e140 = inUV_1;
    centered = ((_e140 * 2f) - vec2(1f));
    let _e144 = centered;
    let _e145 = centered;
    rr = dot(_e144, _e145);
    let _e147 = (*strength_2);
    let _e149 = rr;
    let _e151 = rr;
    let _e153 = rr;
    let _e158 = centered;
    centered = (_e158 * (1f + ((_e147 * 0.009f) * ((0.15f * _e149) + ((0.85f * _e151) * _e153)))));
    let _e160 = centered;
    warped = ((_e160 * 0.5f) + vec2(0.5f));
    let _e164 = warped;
    edge = abs((_e164 - vec2(0.5f)));
    let _e169 = edge[0u];
    let _e171 = edge[1u];
    bezel = (1f - smoothstep(0.499f, 0.501f, max(_e169, _e171)));
    let _e175 = warped;
    fromCenter_1 = (_e175 - vec2(0.5f));
    let _e178 = fromCenter_1;
    let _e179 = fromCenter_1;
    r2_ = dot(_e178, _e179);
    let _e181 = (*strength_2);
    let _e182 = fromCenter_1;
    let _e184 = r2_;
    apart = ((_e182 * _e181) * (0.0018f + (0.005f * _e184)));
    let _e188 = warped;
    let _e189 = apart;
    param_19 = (_e188 + _e189);
    let _e191 = scene_u0028_vf2_u003b((&param_19));
    let _e193 = warped;
    param_20 = _e193;
    let _e194 = scene_u0028_vf2_u003b((&param_20));
    let _e196 = warped;
    let _e197 = apart;
    param_21 = (_e196 - _e197);
    let _e199 = scene_u0028_vf2_u003b((&param_21));
    sharp = vec3<f32>(_e191.x, _e194.y, _e199.z);
    let _e203 = texel_2[0u];
    let _e205 = unit_2;
    across = vec2<f32>(((_e203 * 1.15f) * _e205), 0f);
    let _e209 = texel_2[1u];
    let _e211 = unit_2;
    down = vec2<f32>(0f, ((_e209 * 0.7f) * _e211));
    let _e214 = warped;
    let _e215 = across;
    param_22 = (_e214 + _e215);
    let _e217 = scene_u0028_vf2_u003b((&param_22));
    let _e218 = warped;
    let _e219 = across;
    param_23 = (_e218 - _e219);
    let _e221 = scene_u0028_vf2_u003b((&param_23));
    blurH = ((_e217 + _e221) * 0.5f);
    let _e224 = warped;
    let _e225 = down;
    param_24 = (_e224 + _e225);
    let _e227 = scene_u0028_vf2_u003b((&param_24));
    let _e228 = warped;
    let _e229 = down;
    param_25 = (_e228 - _e229);
    let _e231 = scene_u0028_vf2_u003b((&param_25));
    blurV = ((_e227 + _e231) * 0.5f);
    let _e234 = sharp;
    let _e235 = blurH;
    let _e236 = blurV;
    let _e239 = (*strength_2);
    color_1 = mix(_e234, mix(_e235, _e236, vec3(0.3f)), vec3((0.3f * _e239)));
    let _e245 = params.screen[1u];
    pitch_1 = max(3f, floor(((_e245 / 300f) + 0.5f)));
    let _e251 = gl_FragCoord_1[1u];
    let _e253 = pitch_1;
    wave_1 = (0.5f + (0.5f * cos(((6.2831855f * _e251) / _e253))));
    let _e258 = wave_1;
    let _e260 = (*strength_2);
    let _e262 = color_1;
    color_1 = (_e262 * mix(1f, mix(0.72f, 1.12f, _e258), _e260));
    let _e265 = gl_FragCoord_1[0u];
    grille = (0.975f + (0.025f * sin((_e265 * 3.1415927f))));
    let _e270 = grille;
    let _e271 = (*strength_2);
    let _e273 = color_1;
    color_1 = (_e273 * mix(1f, _e270, _e271));
    let _e275 = r2_;
    vignette_2 = clamp((1f - (0.38f * _e275)), 0.58f, 1f);
    let _e280 = warped[1u];
    let _e284 = params.screen[2u];
    band = sin((6.2831855f * ((_e280 * 1.3f) - (_e284 * 0.22f))));
    let _e289 = band;
    let _e291 = band;
    let _e293 = band;
    roll = (1f + (((0.03f * _e289) * _e291) * _e293));
    let _e296 = vignette_2;
    let _e297 = roll;
    let _e299 = (*strength_2);
    let _e301 = color_1;
    color_1 = (_e301 * mix(1f, (_e296 * _e297), _e299));
    let _e303 = color_1;
    let _e304 = bezel;
    return (_e303 * _e304);
}

fn main_1() {
    var strength_3: f32;
    var color_2: vec3<f32>;
    var param_26: f32;
    var param_27: f32;
    var param_28: f32;

    let _e108 = params.screen[3u];
    strength_3 = clamp(_e108, 0f, 1f);
    let _e112 = params.look[0u];
    if (_e112 < 1.5f) {
        let _e114 = strength_3;
        param_26 = _e114;
        let _e115 = crtTube_u0028_f1_u003b((&param_26));
        color_2 = _e115;
    } else {
        let _e118 = params.look[0u];
        if (_e118 < 2.5f) {
            let _e120 = strength_3;
            param_27 = _e120;
            let _e121 = blackAndWhite_u0028_f1_u003b((&param_27));
            color_2 = _e121;
        } else {
            let _e122 = strength_3;
            param_28 = _e122;
            let _e123 = greenTerminal_u0028_f1_u003b((&param_28));
            color_2 = _e123;
        }
    }
    let _e124 = color_2;
    outFragColor = vec4<f32>(_e124.x, _e124.y, _e124.z, 1f);
    return;
}

@fragment
fn main(@location(0) inUV: vec2<f32>, @builtin(position) gl_FragCoord: vec4<f32>) -> @location(0) vec4<f32> {
    inUV_1 = inUV;
    gl_FragCoord_1 = gl_FragCoord;
    main_1();
    let _e5 = outFragColor;
    return _e5;
}
