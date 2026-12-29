diagnostic(off, derivative_uniformity);
struct SurfaceQualityUBO {
    params: vec4<f32>,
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

@group(3) @binding(2)
var<uniform> quality: SurfaceQualityUBO;
var<private> inLocalPos_1: vec3<f32>;
var<private> inWorldPos_1: vec3<f32>;
@group(3) @binding(0)
var<uniform> scene: SceneFragmentUBO;
@group(3) @binding(1)
var<uniform> mat: MaterialFragmentUBO;
var<private> inWorldNormal_1: vec3<f32>;
var<private> outFragColor: vec4<f32>;
var<private> inColor_1: vec4<f32>;

fn hash33_u0028_vf3_u003b(p: ptr<function, vec3<f32>>) -> vec3<f32> {
    var q: vec3<u32>;
    var v: vec3<f32>;

    let _e136 = (*p);
    q = (bitcast<vec3<u32>>(vec3<i32>(floor(_e136))) * vec3<u32>(1597334673u, 3812015801u, 2798796415u));
    let _e142 = q[0u];
    let _e144 = q[1u];
    let _e147 = q[2u];
    q = (vec3(((_e142 ^ _e144) ^ _e147)) * vec3<u32>(1597334673u, 3812015801u, 2798796415u));
    let _e151 = q;
    v = (((vec3<f32>(_e151) * 0.00000000023283064f) * 2f) - vec3(1f));
    let _e157 = v;
    return normalize((_e157 + vec3<f32>(0.00001f, 0.00001f, 0.00001f)));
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

    let _e159 = (*p_1);
    i = floor(_e159);
    let _e161 = (*p_1);
    f = fract(_e161);
    let _e163 = f;
    let _e164 = f;
    let _e166 = f;
    let _e168 = f;
    let _e169 = f;
    u = (((_e163 * _e164) * _e166) * ((_e168 * ((_e169 * 6f) - vec3(15f))) + vec3(10f)));
    let _e177 = i;
    param = (_e177 + vec3<f32>(0f, 0f, 0f));
    let _e179 = hash33_u0028_vf3_u003b((&param));
    let _e180 = f;
    n000_ = dot(_e179, (_e180 - vec3<f32>(0f, 0f, 0f)));
    let _e183 = i;
    param_1 = (_e183 + vec3<f32>(1f, 0f, 0f));
    let _e185 = hash33_u0028_vf3_u003b((&param_1));
    let _e186 = f;
    n100_ = dot(_e185, (_e186 - vec3<f32>(1f, 0f, 0f)));
    let _e189 = i;
    param_2 = (_e189 + vec3<f32>(0f, 1f, 0f));
    let _e191 = hash33_u0028_vf3_u003b((&param_2));
    let _e192 = f;
    n010_ = dot(_e191, (_e192 - vec3<f32>(0f, 1f, 0f)));
    let _e195 = i;
    param_3 = (_e195 + vec3<f32>(1f, 1f, 0f));
    let _e197 = hash33_u0028_vf3_u003b((&param_3));
    let _e198 = f;
    n110_ = dot(_e197, (_e198 - vec3<f32>(1f, 1f, 0f)));
    let _e201 = i;
    param_4 = (_e201 + vec3<f32>(0f, 0f, 1f));
    let _e203 = hash33_u0028_vf3_u003b((&param_4));
    let _e204 = f;
    n001_ = dot(_e203, (_e204 - vec3<f32>(0f, 0f, 1f)));
    let _e207 = i;
    param_5 = (_e207 + vec3<f32>(1f, 0f, 1f));
    let _e209 = hash33_u0028_vf3_u003b((&param_5));
    let _e210 = f;
    n101_ = dot(_e209, (_e210 - vec3<f32>(1f, 0f, 1f)));
    let _e213 = i;
    param_6 = (_e213 + vec3<f32>(0f, 1f, 1f));
    let _e215 = hash33_u0028_vf3_u003b((&param_6));
    let _e216 = f;
    n011_ = dot(_e215, (_e216 - vec3<f32>(0f, 1f, 1f)));
    let _e219 = i;
    param_7 = (_e219 + vec3<f32>(1f, 1f, 1f));
    let _e221 = hash33_u0028_vf3_u003b((&param_7));
    let _e222 = f;
    n111_ = dot(_e221, (_e222 - vec3<f32>(1f, 1f, 1f)));
    let _e225 = n000_;
    let _e226 = n100_;
    let _e228 = u[0u];
    nx00_ = mix(_e225, _e226, _e228);
    let _e230 = n010_;
    let _e231 = n110_;
    let _e233 = u[0u];
    nx10_ = mix(_e230, _e231, _e233);
    let _e235 = n001_;
    let _e236 = n101_;
    let _e238 = u[0u];
    nx01_ = mix(_e235, _e236, _e238);
    let _e240 = n011_;
    let _e241 = n111_;
    let _e243 = u[0u];
    nx11_ = mix(_e240, _e241, _e243);
    let _e245 = nx00_;
    let _e246 = nx10_;
    let _e248 = u[1u];
    nxy0_ = mix(_e245, _e246, _e248);
    let _e250 = nx01_;
    let _e251 = nx11_;
    let _e253 = u[1u];
    nxy1_ = mix(_e250, _e251, _e253);
    let _e255 = nxy0_;
    let _e256 = nxy1_;
    let _e258 = u[2u];
    return ((mix(_e255, _e256, _e258) * 0.5f) + 0.5f);
}

fn rotateY_u0028_vf3_u003b_f1_u003b(v_1: ptr<function, vec3<f32>>, a: ptr<function, f32>) -> vec3<f32> {
    var c: f32;
    var s: f32;

    let _e137 = (*a);
    c = cos(_e137);
    let _e139 = (*a);
    s = sin(_e139);
    let _e141 = c;
    let _e143 = (*v_1)[0u];
    let _e145 = s;
    let _e147 = (*v_1)[2u];
    let _e151 = (*v_1)[1u];
    let _e152 = s;
    let _e155 = (*v_1)[0u];
    let _e157 = c;
    let _e159 = (*v_1)[2u];
    return vec3<f32>(((_e141 * _e143) + (_e145 * _e147)), _e151, ((-(_e152) * _e155) + (_e157 * _e159)));
}

fn sampleCloudShadow_u0028_vf3_u003b_f1_u003b_f1_u003b(unitPos: ptr<function, vec3<f32>>, relSpin: ptr<function, f32>, t: ptr<function, f32>) -> f32 {
    var u_1: vec3<f32>;
    var param_8: vec3<f32>;
    var param_9: f32;
    var bandShift: f32;
    var p_2: vec3<f32>;
    var n: f32;
    var param_10: vec3<f32>;
    var param_11: vec3<f32>;
    var param_12: vec3<f32>;

    let _e145 = (*relSpin);
    let _e147 = (*unitPos);
    param_8 = _e147;
    param_9 = -(_e145);
    let _e148 = rotateY_u0028_vf3_u003b_f1_u003b((&param_8), (&param_9));
    u_1 = _e148;
    let _e150 = u_1[1u];
    let _e152 = u_1[1u];
    bandShift = ((_e150 * _e152) * 0.35f);
    let _e155 = u_1;
    let _e157 = (*t);
    let _e159 = bandShift;
    let _e161 = (*t);
    p_2 = ((_e155 * 3.4f) + vec3<f32>(((_e157 * 0.018f) + _e159), 0f, (-(_e161) * 0.012f)));
    let _e166 = p_2;
    param_10 = _e166;
    let _e167 = perlin3D_u0028_vf3_u003b((&param_10));
    let _e169 = p_2;
    param_11 = ((_e169 * 2.06f) + vec3<f32>(7.1f, -3.4f, 5.2f));
    let _e172 = perlin3D_u0028_vf3_u003b((&param_11));
    let _e175 = p_2;
    param_12 = ((_e175 * 4.15f) + vec3<f32>(-4.2f, 9.1f, -6.3f));
    let _e178 = perlin3D_u0028_vf3_u003b((&param_12));
    n = (((0.55f * _e167) + (0.3f * _e172)) + (0.15f * _e178));
    let _e181 = n;
    return smoothstep(0.5f, 0.72f, _e181);
}

fn fbmOctaves_u0028_vf3_u003b_f1_u003b_i1_u003b(p_3: ptr<function, vec3<f32>>, detailFade: ptr<function, f32>, maxOct: ptr<function, i32>) -> f32 {
    var v_2: f32;
    var a_1: f32;
    var norm: f32;
    var i_1: i32;
    var w: f32;
    var local: f32;
    var param_13: vec3<f32>;

    v_2 = 0f;
    a_1 = 0.5f;
    norm = 0f;
    i_1 = 0i;
    loop {
        let _e143 = i_1;
        if (_e143 < 5i) {
            let _e145 = i_1;
            let _e146 = (*maxOct);
            if (_e145 >= _e146) {
                break;
            }
            let _e148 = i_1;
            if (_e148 >= 3i) {
                let _e150 = (*detailFade);
                local = mix(0.25f, 1f, _e150);
            } else {
                local = 1f;
            }
            let _e152 = local;
            w = _e152;
            let _e153 = a_1;
            let _e154 = w;
            let _e156 = (*p_3);
            param_13 = _e156;
            let _e157 = perlin3D_u0028_vf3_u003b((&param_13));
            let _e159 = v_2;
            v_2 = (_e159 + ((_e153 * _e154) * _e157));
            let _e161 = a_1;
            let _e162 = w;
            let _e164 = norm;
            norm = (_e164 + (_e161 * _e162));
            let _e166 = (*p_3);
            (*p_3) = ((_e166 * 2.08f) + vec3<f32>(17.3f, -11.7f, 9.1f));
            let _e169 = a_1;
            a_1 = (_e169 * 0.5f);
            continue;
        } else {
            break;
        }
        continuing {
            let _e171 = i_1;
            i_1 = (_e171 + 1i);
        }
    }
    let _e173 = v_2;
    let _e174 = norm;
    return (_e173 / max(_e174, 0.0001f));
}

fn ridgedMountains_u0028_vf3_u003b_f1_u003b_i1_u003b(p_4: ptr<function, vec3<f32>>, detailFade_1: ptr<function, f32>, maxOct_1: ptr<function, i32>) -> f32 {
    var v_3: f32;
    var a_2: f32;
    var mOct: i32;
    var i_2: i32;
    var w_1: f32;
    var local_1: f32;
    var r: f32;
    var param_14: vec3<f32>;

    v_3 = 0f;
    a_2 = 0.55f;
    let _e144 = (*maxOct_1);
    mOct = clamp((_e144 - 1i), 2i, 4i);
    i_2 = 0i;
    loop {
        let _e147 = i_2;
        if (_e147 < 4i) {
            let _e149 = i_2;
            let _e150 = mOct;
            if (_e149 >= _e150) {
                break;
            }
            let _e152 = i_2;
            if (_e152 >= 2i) {
                let _e154 = (*detailFade_1);
                local_1 = mix(0.3f, 1f, _e154);
            } else {
                local_1 = 1f;
            }
            let _e156 = local_1;
            w_1 = _e156;
            let _e157 = (*p_4);
            param_14 = _e157;
            let _e158 = perlin3D_u0028_vf3_u003b((&param_14));
            r = (1f - abs(((_e158 * 2f) - 1f)));
            let _e163 = a_2;
            let _e164 = w_1;
            let _e166 = r;
            let _e167 = r;
            let _e170 = v_3;
            v_3 = (_e170 + ((_e163 * _e164) * (_e166 * _e167)));
            let _e172 = (*p_4);
            (*p_4) = ((_e172 * 2.12f) + vec3<f32>(-8.4f, 13.1f, 6.5f));
            let _e175 = a_2;
            a_2 = (_e175 * 0.5f);
            continue;
        } else {
            break;
        }
        continuing {
            let _e177 = i_2;
            i_2 = (_e177 + 1i);
        }
    }
    let _e179 = v_3;
    return _e179;
}

fn evalTerrainHeight_u0028_vf3_u003b_f1_u003b_f1_u003b_i1_u003b(unitPos_1: ptr<function, vec3<f32>>, seedOff: ptr<function, f32>, detailFade_2: ptr<function, f32>, maxOct_2: ptr<function, i32>) -> f32 {
    var p_5: vec3<f32>;
    var continents: f32;
    var param_15: vec3<f32>;
    var param_16: f32;
    var param_17: i32;
    var mountains: f32;
    var param_18: vec3<f32>;
    var param_19: f32;
    var param_20: i32;
    var landMask: f32;

    let _e147 = (*unitPos_1);
    let _e149 = (*seedOff);
    let _e150 = (*seedOff);
    let _e153 = (*seedOff);
    p_5 = ((_e147 * 2.35f) + vec3<f32>(_e149, (-(_e150) * 0.6f), (_e153 * 0.8f)));
    let _e157 = p_5;
    param_15 = _e157;
    let _e158 = (*detailFade_2);
    param_16 = _e158;
    let _e159 = (*maxOct_2);
    param_17 = _e159;
    let _e160 = fbmOctaves_u0028_vf3_u003b_f1_u003b_i1_u003b((&param_15), (&param_16), (&param_17));
    continents = _e160;
    let _e161 = (*unitPos_1);
    let _e163 = (*seedOff);
    param_18 = ((_e161 * 5.2f) + vec3((_e163 * 1.3f)));
    let _e167 = (*detailFade_2);
    param_19 = _e167;
    let _e168 = (*maxOct_2);
    param_20 = _e168;
    let _e169 = ridgedMountains_u0028_vf3_u003b_f1_u003b_i1_u003b((&param_18), (&param_19), (&param_20));
    mountains = _e169;
    let _e170 = continents;
    landMask = smoothstep(0.49f, 0.58f, _e170);
    let _e172 = continents;
    let _e173 = landMask;
    let _e174 = mountains;
    return (_e172 + ((_e173 * _e174) * 0.24f));
}

fn main_1() {
    var maxOct_3: i32;
    var enableBump: bool;
    var enableCloudShadow: bool;
    var unitPos_2: vec3<f32>;
    var dist: f32;
    var detailFade_3: f32;
    var seedOff_1: f32;
    var h: f32;
    var param_21: vec3<f32>;
    var param_22: f32;
    var param_23: f32;
    var param_24: i32;
    var moisture: f32;
    var param_25: vec3<f32>;
    var param_26: f32;
    var param_27: i32;
    var lat: f32;
    var seaLevel: f32;
    var isOcean: bool;
    var deepOcean: vec3<f32>;
    var shallowSea: vec3<f32>;
    var coastSand: vec3<f32>;
    var lushForest: vec3<f32>;
    var savanna: vec3<f32>;
    var rockPeak: vec3<f32>;
    var snowCap: vec3<f32>;
    var specMask: f32;
    var bumpStrength: f32;
    var shelf: f32;
    var surfaceColor: vec3<f32>;
    var landH: f32;
    var biome: vec3<f32>;
    var iceMask: f32;
    var N: vec3<f32>;
    var refUp: vec3<f32>;
    var tLocal: vec3<f32>;
    var bLocal: vec3<f32>;
    var eps: f32;
    var hx: f32;
    var param_28: vec3<f32>;
    var param_29: f32;
    var param_30: f32;
    var param_31: i32;
    var hy: f32;
    var param_32: vec3<f32>;
    var param_33: f32;
    var param_34: f32;
    var param_35: i32;
    var grad: vec2<f32>;
    var tWorld: vec3<f32>;
    var bWorld: vec3<f32>;
    var L: vec3<f32>;
    var V: vec3<f32>;
    var H: vec3<f32>;
    var ndotlGeom: f32;
    var ndotl: f32;
    var diffuse: f32;
    var dayMask: f32;
    var cloudShadow: f32;
    var shadowDir: vec3<f32>;
    var param_36: vec3<f32>;
    var param_37: f32;
    var param_38: f32;
    var spec: f32;
    var starLight: vec3<f32>;
    var ambient: vec3<f32>;
    var finalCol: vec3<f32>;

    let _e202 = quality.params[0u];
    maxOct_3 = clamp(i32((_e202 + 0.5f)), 3i, 5i);
    let _e208 = quality.params[1u];
    enableBump = (_e208 > 0.5f);
    let _e212 = quality.params[2u];
    enableCloudShadow = (_e212 > 0.5f);
    let _e214 = inLocalPos_1;
    unitPos_2 = normalize(_e214);
    let _e216 = inWorldPos_1;
    let _e218 = scene.cameraPosPad;
    dist = length((_e216 - _e218.xyz));
    let _e222 = dist;
    detailFade_3 = clamp((1f - ((_e222 - 70f) / 420f)), 0f, 1f);
    let _e229 = mat.materialParams[0u];
    seedOff_1 = _e229;
    let _e230 = unitPos_2;
    param_21 = _e230;
    let _e231 = seedOff_1;
    param_22 = _e231;
    let _e232 = detailFade_3;
    param_23 = _e232;
    let _e233 = maxOct_3;
    param_24 = _e233;
    let _e234 = evalTerrainHeight_u0028_vf3_u003b_f1_u003b_f1_u003b_i1_u003b((&param_21), (&param_22), (&param_23), (&param_24));
    h = _e234;
    let _e235 = unitPos_2;
    let _e237 = seedOff_1;
    let _e241 = maxOct_3;
    param_25 = ((_e235 * 3.8f) + vec3<f32>((-9.2f + _e237), 4.7f, 6.3f));
    let _e243 = detailFade_3;
    param_26 = _e243;
    param_27 = min(_e241, 4i);
    let _e244 = fbmOctaves_u0028_vf3_u003b_f1_u003b_i1_u003b((&param_25), (&param_26), (&param_27));
    moisture = _e244;
    let _e246 = unitPos_2[1u];
    lat = abs(_e246);
    seaLevel = 0.51f;
    let _e248 = h;
    let _e249 = seaLevel;
    isOcean = (_e248 < _e249);
    deepOcean = vec3<f32>(0.015f, 0.075f, 0.23f);
    shallowSea = vec3<f32>(0.04f, 0.34f, 0.54f);
    coastSand = vec3<f32>(0.74f, 0.66f, 0.46f);
    lushForest = vec3<f32>(0.11f, 0.36f, 0.14f);
    savanna = vec3<f32>(0.56f, 0.45f, 0.24f);
    rockPeak = vec3<f32>(0.36f, 0.34f, 0.33f);
    snowCap = vec3<f32>(0.92f, 0.95f, 0.98f);
    specMask = 0f;
    bumpStrength = 0f;
    let _e251 = isOcean;
    if _e251 {
        let _e252 = seaLevel;
        let _e254 = seaLevel;
        let _e255 = h;
        shelf = smoothstep((_e252 - 0.11f), _e254, _e255);
        let _e257 = deepOcean;
        let _e258 = shallowSea;
        let _e259 = shelf;
        let _e260 = shelf;
        surfaceColor = mix(_e257, _e258, vec3((_e259 * _e260)));
        specMask = 1f;
        bumpStrength = 0f;
    } else {
        let _e264 = h;
        let _e265 = seaLevel;
        landH = clamp(((_e264 - _e265) / 0.42f), 0f, 1f);
        let _e269 = savanna;
        let _e270 = lushForest;
        let _e271 = moisture;
        biome = mix(_e269, _e270, vec3(smoothstep(0.4f, 0.62f, _e271)));
        let _e275 = coastSand;
        let _e276 = biome;
        let _e277 = landH;
        surfaceColor = mix(_e275, _e276, vec3(smoothstep(0f, 0.07f, _e277)));
        let _e281 = surfaceColor;
        let _e282 = rockPeak;
        let _e283 = landH;
        surfaceColor = mix(_e281, _e282, vec3(smoothstep(0.34f, 0.6f, _e283)));
        let _e287 = surfaceColor;
        let _e288 = snowCap;
        let _e289 = landH;
        surfaceColor = mix(_e287, _e288, vec3(smoothstep(0.64f, 0.8f, _e289)));
        specMask = 0.06f;
        let _e293 = landH;
        let _e296 = detailFade_3;
        bumpStrength = (mix(1.4f, 3.8f, smoothstep(0.25f, 0.75f, _e293)) * _e296);
    }
    let _e298 = lat;
    let _e299 = h;
    iceMask = smoothstep(0.77f, 0.88f, (_e298 + ((_e299 - 0.52f) * 0.2f)));
    let _e304 = surfaceColor;
    let _e305 = snowCap;
    let _e306 = iceMask;
    surfaceColor = mix(_e304, _e305, vec3(_e306));
    let _e309 = specMask;
    let _e310 = iceMask;
    specMask = mix(_e309, 0.22f, _e310);
    let _e312 = iceMask;
    let _e315 = bumpStrength;
    bumpStrength = (_e315 * (1f - (_e312 * 0.7f)));
    let _e317 = inWorldNormal_1;
    N = normalize(_e317);
    let _e319 = enableBump;
    let _e320 = bumpStrength;
    if (_e319 && (_e320 > 0.01f)) {
        let _e324 = unitPos_2[1u];
        refUp = select(vec3<f32>(1f, 0f, 0f), vec3<f32>(0f, 1f, 0f), vec3((abs(_e324) < 0.92f)));
        let _e329 = refUp;
        let _e330 = unitPos_2;
        tLocal = normalize(cross(_e329, _e330));
        let _e333 = unitPos_2;
        let _e334 = tLocal;
        bLocal = cross(_e333, _e334);
        eps = 0.008f;
        let _e336 = unitPos_2;
        let _e337 = tLocal;
        let _e338 = eps;
        param_28 = normalize((_e336 + (_e337 * _e338)));
        let _e342 = seedOff_1;
        param_29 = _e342;
        let _e343 = detailFade_3;
        param_30 = _e343;
        let _e344 = maxOct_3;
        param_31 = _e344;
        let _e345 = evalTerrainHeight_u0028_vf3_u003b_f1_u003b_f1_u003b_i1_u003b((&param_28), (&param_29), (&param_30), (&param_31));
        hx = _e345;
        let _e346 = unitPos_2;
        let _e347 = bLocal;
        let _e348 = eps;
        param_32 = normalize((_e346 + (_e347 * _e348)));
        let _e352 = seedOff_1;
        param_33 = _e352;
        let _e353 = detailFade_3;
        param_34 = _e353;
        let _e354 = maxOct_3;
        param_35 = _e354;
        let _e355 = evalTerrainHeight_u0028_vf3_u003b_f1_u003b_f1_u003b_i1_u003b((&param_32), (&param_33), (&param_34), (&param_35));
        hy = _e355;
        let _e356 = hx;
        let _e357 = h;
        let _e359 = eps;
        let _e361 = hy;
        let _e362 = h;
        let _e364 = eps;
        grad = vec2<f32>(((_e356 - _e357) / _e359), ((_e361 - _e362) / _e364));
        let _e367 = refUp;
        let _e368 = N;
        tWorld = normalize(cross(_e367, _e368));
        let _e371 = N;
        let _e372 = tWorld;
        bWorld = cross(_e371, _e372);
        let _e374 = N;
        let _e375 = tWorld;
        let _e377 = grad[0u];
        let _e379 = bWorld;
        let _e381 = grad[1u];
        let _e384 = bumpStrength;
        N = normalize((_e374 - (((_e375 * _e377) + (_e379 * _e381)) * (_e384 * 0.085f))));
    }
    let _e390 = scene.lightPosIntensity;
    let _e392 = inWorldPos_1;
    L = normalize((_e390.xyz - _e392));
    let _e396 = scene.cameraPosPad;
    let _e398 = inWorldPos_1;
    V = normalize((_e396.xyz - _e398));
    let _e401 = L;
    let _e402 = V;
    H = normalize((_e401 + _e402));
    let _e405 = inWorldNormal_1;
    let _e407 = L;
    ndotlGeom = dot(normalize(_e405), _e407);
    let _e409 = N;
    let _e410 = L;
    ndotl = dot(_e409, _e410);
    let _e412 = ndotlGeom;
    let _e414 = ndotl;
    diffuse = (smoothstep(-0.06f, 0.16f, _e412) * max(_e414, 0f));
    let _e417 = ndotlGeom;
    dayMask = smoothstep(-0.12f, 0.22f, _e417);
    cloudShadow = 0f;
    let _e419 = enableCloudShadow;
    let _e420 = dayMask;
    if (_e419 && (_e420 > 0.02f)) {
        let _e423 = unitPos_2;
        let _e424 = L;
        shadowDir = normalize((_e423 + (_e424 * 0.028f)));
        let _e428 = shadowDir;
        param_36 = _e428;
        let _e431 = mat.materialParams[3u];
        param_37 = _e431;
        let _e434 = scene.lightColorTime[3u];
        param_38 = _e434;
        let _e435 = sampleCloudShadow_u0028_vf3_u003b_f1_u003b_f1_u003b((&param_36), (&param_37), (&param_38));
        let _e437 = dayMask;
        cloudShadow = ((_e435 * 0.48f) * _e437);
    }
    spec = 0f;
    let _e439 = ndotl;
    let _e441 = ndotlGeom;
    if ((_e439 > 0f) && (_e441 > 0f)) {
        let _e444 = N;
        let _e445 = H;
        let _e450 = mat.materialParams[2u];
        let _e455 = mat.materialParams[1u];
        let _e457 = specMask;
        let _e459 = dayMask;
        let _e461 = cloudShadow;
        spec = ((((pow(max(dot(_e444, _e445), 0f), max(_e450, 24f)) * _e455) * _e457) * _e459) * (1f - _e461));
    }
    let _e465 = scene.lightColorTime;
    let _e469 = scene.lightPosIntensity[3u];
    starLight = (_e465.xyz * _e469);
    let _e472 = scene.ambientColorIntensity;
    let _e476 = scene.ambientColorIntensity[3u];
    ambient = ((_e472.xyz * _e476) * 0.28f);
    let _e479 = surfaceColor;
    let _e481 = mat.baseColor;
    let _e484 = ambient;
    let _e485 = starLight;
    let _e486 = diffuse;
    let _e488 = cloudShadow;
    let _e493 = starLight;
    let _e494 = spec;
    finalCol = (((_e479 * _e481.xyz) * (_e484 + ((_e485 * _e486) * (1f - _e488)))) + (_e493 * _e494));
    let _e497 = finalCol;
    outFragColor = vec4<f32>(_e497.x, _e497.y, _e497.z, 1f);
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
