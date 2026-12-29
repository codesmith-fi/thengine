diagnostic(off, derivative_uniformity);
var<private> inRayDir_1: vec3<f32>;
var<private> outFragColor: vec4<f32>;

fn starColor_u0028_f1_u003b(temp: ptr<function, f32>) -> vec3<f32> {
    var blueWhite: vec3<f32>;
    var pureWhite: vec3<f32>;
    var paleGold: vec3<f32>;
    var warmAmber: vec3<f32>;

    blueWhite = vec3<f32>(0.68f, 0.84f, 1f);
    pureWhite = vec3<f32>(0.96f, 0.98f, 1f);
    paleGold = vec3<f32>(1f, 0.9f, 0.7f);
    warmAmber = vec3<f32>(1f, 0.68f, 0.42f);
    let _e161 = (*temp);
    if (_e161 < 0.35f) {
        let _e163 = blueWhite;
        let _e164 = pureWhite;
        let _e165 = (*temp);
        return mix(_e163, _e164, vec3((_e165 / 0.35f)));
    }
    let _e169 = (*temp);
    if (_e169 < 0.72f) {
        let _e171 = pureWhite;
        let _e172 = paleGold;
        let _e173 = (*temp);
        return mix(_e171, _e172, vec3(((_e173 - 0.35f) / 0.37f)));
    }
    let _e178 = paleGold;
    let _e179 = warmAmber;
    let _e180 = (*temp);
    return mix(_e178, _e179, vec3(((_e180 - 0.72f) / 0.28f)));
}

fn hash33u_u0028_vf3_u003b(p: ptr<function, vec3<f32>>) -> vec3<f32> {
    var q: vec3<u32>;

    let _e158 = (*p);
    q = (bitcast<vec3<u32>>(vec3<i32>(floor(_e158))) * vec3<u32>(1597334673u, 3812015801u, 2798796415u));
    let _e164 = q[0u];
    let _e166 = q[1u];
    let _e169 = q[2u];
    q = (vec3(((_e164 ^ _e166) ^ _e169)) * vec3<u32>(1597334673u, 3812015801u, 2798796415u));
    let _e173 = q;
    return (vec3<f32>(_e173) * 0.00000000023283064f);
}

fn sampleStarLayer_u0028_vf3_u003b_f1_u003b_f1_u003b_f1_u003b_f1_u003b_f1_u003b(dir: ptr<function, vec3<f32>>, gridScale: ptr<function, f32>, spawnThreshold: ptr<function, f32>, coreRadius: ptr<function, f32>, haloStrength: ptr<function, f32>, brightness: ptr<function, f32>) -> vec3<f32> {
    var p_1: vec3<f32>;
    var cell: vec3<f32>;
    var local: vec3<f32>;
    var rnd: vec3<f32>;
    var param: vec3<f32>;
    var rnd2_: vec3<f32>;
    var param_1: vec3<f32>;
    var starPos: vec3<f32>;
    var d: f32;
    var core: f32;
    var halo: f32;
    var mag: f32;
    var param_2: f32;

    let _e175 = (*dir);
    let _e176 = (*gridScale);
    p_1 = (_e175 * _e176);
    let _e178 = p_1;
    cell = floor(_e178);
    let _e180 = p_1;
    local = fract(_e180);
    let _e182 = cell;
    param = _e182;
    let _e183 = hash33u_u0028_vf3_u003b((&param));
    rnd = _e183;
    let _e184 = cell;
    param_1 = (_e184 + vec3<f32>(37f, 91f, 17f));
    let _e186 = hash33u_u0028_vf3_u003b((&param_1));
    rnd2_ = _e186;
    let _e188 = rnd2_[0u];
    let _e189 = (*spawnThreshold);
    if (_e188 < _e189) {
        return vec3<f32>(0f, 0f, 0f);
    }
    let _e191 = rnd;
    starPos = (vec3<f32>(0.22f, 0.22f, 0.22f) + (_e191 * 0.56f));
    let _e194 = local;
    let _e195 = starPos;
    d = length((_e194 - _e195));
    let _e198 = (*coreRadius);
    let _e199 = (*coreRadius);
    let _e201 = d;
    core = smoothstep(_e198, (_e199 * 0.15f), _e201);
    let _e203 = d;
    let _e207 = (*haloStrength);
    halo = (exp((-(_e203) * 18f)) * _e207);
    let _e210 = rnd2_[1u];
    let _e213 = (*brightness);
    mag = ((0.35f + (0.65f * _e210)) * _e213);
    let _e216 = rnd2_[2u];
    param_2 = _e216;
    let _e217 = starColor_u0028_f1_u003b((&param_2));
    let _e218 = core;
    let _e219 = halo;
    let _e222 = mag;
    return ((_e217 * (_e218 + _e219)) * _e222);
}

fn hash33grad_u0028_vf3_u003b(p_2: ptr<function, vec3<f32>>) -> vec3<f32> {
    var param_3: vec3<f32>;

    let _e158 = (*p_2);
    param_3 = _e158;
    let _e159 = hash33u_u0028_vf3_u003b((&param_3));
    return normalize((((_e159 * 2f) - vec3(1f)) + vec3<f32>(0.00001f, 0.00001f, 0.00001f)));
}

fn perlin3D_u0028_vf3_u003b(p_3: ptr<function, vec3<f32>>) -> f32 {
    var i: vec3<f32>;
    var f: vec3<f32>;
    var u: vec3<f32>;
    var n000_: f32;
    var param_4: vec3<f32>;
    var n100_: f32;
    var param_5: vec3<f32>;
    var n010_: f32;
    var param_6: vec3<f32>;
    var n110_: f32;
    var param_7: vec3<f32>;
    var n001_: f32;
    var param_8: vec3<f32>;
    var n101_: f32;
    var param_9: vec3<f32>;
    var n011_: f32;
    var param_10: vec3<f32>;
    var n111_: f32;
    var param_11: vec3<f32>;
    var nx00_: f32;
    var nx10_: f32;
    var nx01_: f32;
    var nx11_: f32;
    var nxy0_: f32;
    var nxy1_: f32;

    let _e182 = (*p_3);
    i = floor(_e182);
    let _e184 = (*p_3);
    f = fract(_e184);
    let _e186 = f;
    let _e187 = f;
    let _e189 = f;
    let _e191 = f;
    let _e192 = f;
    u = (((_e186 * _e187) * _e189) * ((_e191 * ((_e192 * 6f) - vec3(15f))) + vec3(10f)));
    let _e200 = i;
    param_4 = (_e200 + vec3<f32>(0f, 0f, 0f));
    let _e202 = hash33grad_u0028_vf3_u003b((&param_4));
    let _e203 = f;
    n000_ = dot(_e202, (_e203 - vec3<f32>(0f, 0f, 0f)));
    let _e206 = i;
    param_5 = (_e206 + vec3<f32>(1f, 0f, 0f));
    let _e208 = hash33grad_u0028_vf3_u003b((&param_5));
    let _e209 = f;
    n100_ = dot(_e208, (_e209 - vec3<f32>(1f, 0f, 0f)));
    let _e212 = i;
    param_6 = (_e212 + vec3<f32>(0f, 1f, 0f));
    let _e214 = hash33grad_u0028_vf3_u003b((&param_6));
    let _e215 = f;
    n010_ = dot(_e214, (_e215 - vec3<f32>(0f, 1f, 0f)));
    let _e218 = i;
    param_7 = (_e218 + vec3<f32>(1f, 1f, 0f));
    let _e220 = hash33grad_u0028_vf3_u003b((&param_7));
    let _e221 = f;
    n110_ = dot(_e220, (_e221 - vec3<f32>(1f, 1f, 0f)));
    let _e224 = i;
    param_8 = (_e224 + vec3<f32>(0f, 0f, 1f));
    let _e226 = hash33grad_u0028_vf3_u003b((&param_8));
    let _e227 = f;
    n001_ = dot(_e226, (_e227 - vec3<f32>(0f, 0f, 1f)));
    let _e230 = i;
    param_9 = (_e230 + vec3<f32>(1f, 0f, 1f));
    let _e232 = hash33grad_u0028_vf3_u003b((&param_9));
    let _e233 = f;
    n101_ = dot(_e232, (_e233 - vec3<f32>(1f, 0f, 1f)));
    let _e236 = i;
    param_10 = (_e236 + vec3<f32>(0f, 1f, 1f));
    let _e238 = hash33grad_u0028_vf3_u003b((&param_10));
    let _e239 = f;
    n011_ = dot(_e238, (_e239 - vec3<f32>(0f, 1f, 1f)));
    let _e242 = i;
    param_11 = (_e242 + vec3<f32>(1f, 1f, 1f));
    let _e244 = hash33grad_u0028_vf3_u003b((&param_11));
    let _e245 = f;
    n111_ = dot(_e244, (_e245 - vec3<f32>(1f, 1f, 1f)));
    let _e248 = n000_;
    let _e249 = n100_;
    let _e251 = u[0u];
    nx00_ = mix(_e248, _e249, _e251);
    let _e253 = n010_;
    let _e254 = n110_;
    let _e256 = u[0u];
    nx10_ = mix(_e253, _e254, _e256);
    let _e258 = n001_;
    let _e259 = n101_;
    let _e261 = u[0u];
    nx01_ = mix(_e258, _e259, _e261);
    let _e263 = n011_;
    let _e264 = n111_;
    let _e266 = u[0u];
    nx11_ = mix(_e263, _e264, _e266);
    let _e268 = nx00_;
    let _e269 = nx10_;
    let _e271 = u[1u];
    nxy0_ = mix(_e268, _e269, _e271);
    let _e273 = nx01_;
    let _e274 = nx11_;
    let _e276 = u[1u];
    nxy1_ = mix(_e273, _e274, _e276);
    let _e278 = nxy0_;
    let _e279 = nxy1_;
    let _e281 = u[2u];
    return ((mix(_e278, _e279, _e281) * 0.5f) + 0.5f);
}

fn fbm4_u0028_vf3_u003b(p_4: ptr<function, vec3<f32>>) -> f32 {
    var v: f32;
    var a: f32;
    var i_1: i32;
    var param_12: vec3<f32>;

    v = 0f;
    a = 0.5f;
    i_1 = 0i;
    loop {
        let _e161 = i_1;
        if (_e161 < 4i) {
            let _e163 = a;
            let _e164 = (*p_4);
            param_12 = _e164;
            let _e165 = perlin3D_u0028_vf3_u003b((&param_12));
            let _e167 = v;
            v = (_e167 + (_e163 * _e165));
            let _e169 = (*p_4);
            (*p_4) = ((_e169 * 2.05f) + vec3<f32>(11.3f, -7.1f, 5.9f));
            let _e172 = a;
            a = (_e172 * 0.5f);
            continue;
        } else {
            break;
        }
        continuing {
            let _e174 = i_1;
            i_1 = (_e174 + 1i);
        }
    }
    let _e176 = v;
    return _e176;
}

fn main_1() {
    var dir_1: vec3<f32>;
    var col: vec3<f32>;
    var galNormal: vec3<f32>;
    var galLat: f32;
    var galBand: f32;
    var galCoreBand: f32;
    var galCloud: f32;
    var param_13: vec3<f32>;
    var dustRift: f32;
    var param_14: vec3<f32>;
    var absorption: f32;
    var mwOuter: vec3<f32>;
    var mwCore: vec3<f32>;
    var mwCol: vec3<f32>;
    var nebDirA: vec3<f32>;
    var maskA: f32;
    var warpA: vec3<f32>;
    var param_15: vec3<f32>;
    var param_16: vec3<f32>;
    var param_17: vec3<f32>;
    var nA: f32;
    var param_18: vec3<f32>;
    var tealCol: vec3<f32>;
    var nebDirB: vec3<f32>;
    var maskB: f32;
    var warpB: vec3<f32>;
    var param_19: vec3<f32>;
    var param_20: vec3<f32>;
    var param_21: vec3<f32>;
    var nB: f32;
    var param_22: vec3<f32>;
    var vioCol: vec3<f32>;
    var dustThresh: f32;
    var param_23: vec3<f32>;
    var param_24: f32;
    var param_25: f32;
    var param_26: f32;
    var param_27: f32;
    var param_28: f32;
    var param_29: vec3<f32>;
    var param_30: f32;
    var param_31: f32;
    var param_32: f32;
    var param_33: f32;
    var param_34: f32;
    var param_35: vec3<f32>;
    var param_36: f32;
    var param_37: f32;
    var param_38: f32;
    var param_39: f32;
    var param_40: f32;

    let _e207 = inRayDir_1;
    dir_1 = normalize(_e207);
    col = vec3<f32>(0.004f, 0.006f, 0.013f);
    galNormal = vec3<f32>(0.42075804f, 0.7814078f, -0.46083024f);
    let _e209 = dir_1;
    let _e210 = galNormal;
    galLat = abs(dot(_e209, _e210));
    let _e213 = galLat;
    let _e215 = galLat;
    galBand = exp(((-(_e213) * _e215) * 20f));
    let _e219 = galLat;
    let _e221 = galLat;
    galCoreBand = exp(((-(_e219) * _e221) * 68f));
    let _e225 = dir_1;
    param_13 = ((_e225 * 3.4f) + vec3<f32>(4.2f, -2.1f, 7.5f));
    let _e228 = fbm4_u0028_vf3_u003b((&param_13));
    galCloud = _e228;
    let _e229 = dir_1;
    param_14 = ((_e229 * 6.2f) + vec3<f32>(-9.3f, 5.4f, 2.8f));
    let _e232 = fbm4_u0028_vf3_u003b((&param_14));
    dustRift = smoothstep(0.44f, 0.72f, _e232);
    let _e234 = dustRift;
    let _e235 = galCoreBand;
    absorption = (1f - ((_e234 * _e235) * 0.78f));
    mwOuter = vec3<f32>(0.045f, 0.068f, 0.12f);
    mwCore = vec3<f32>(0.145f, 0.132f, 0.155f);
    let _e239 = mwOuter;
    let _e240 = mwCore;
    let _e241 = galCloud;
    let _e243 = galCoreBand;
    mwCol = mix(_e239, _e240, vec3((smoothstep(0.35f, 0.78f, _e241) * _e243)));
    let _e247 = mwCol;
    let _e248 = galBand;
    let _e250 = galCloud;
    let _e254 = absorption;
    let _e256 = col;
    col = (_e256 + (((_e247 * _e248) * (0.35f + (0.95f * _e250))) * _e254));
    nebDirA = vec3<f32>(0.6803743f, 0.18009908f, -0.7103908f);
    let _e258 = dir_1;
    let _e259 = nebDirA;
    maskA = smoothstep(0.35f, 0.92f, dot(_e258, _e259));
    let _e262 = maskA;
    if (_e262 > 0.001f) {
        let _e264 = dir_1;
        param_15 = ((_e264 * 2.6f) + vec3<f32>(1.2f, 4.3f, -2.1f));
        let _e267 = perlin3D_u0028_vf3_u003b((&param_15));
        let _e268 = dir_1;
        param_16 = ((_e268 * 2.6f) + vec3<f32>(-3.4f, 1.7f, 5.2f));
        let _e271 = perlin3D_u0028_vf3_u003b((&param_16));
        let _e272 = dir_1;
        param_17 = ((_e272 * 2.6f) + vec3<f32>(2.8f, -5.1f, 0.9f));
        let _e275 = perlin3D_u0028_vf3_u003b((&param_17));
        warpA = (vec3<f32>(_e267, _e271, _e275) - vec3(0.5f));
        let _e279 = dir_1;
        let _e281 = warpA;
        param_18 = ((_e279 * 3.2f) + (_e281 * 0.95f));
        let _e284 = fbm4_u0028_vf3_u003b((&param_18));
        nA = _e284;
        let _e285 = nA;
        tealCol = mix(vec3<f32>(0.015f, 0.045f, 0.085f), vec3<f32>(0.035f, 0.125f, 0.145f), vec3(smoothstep(0.4f, 0.78f, _e285)));
        let _e289 = tealCol;
        let _e290 = maskA;
        let _e292 = nA;
        let _e296 = col;
        col = (_e296 + (((_e289 * _e290) * smoothstep(0.36f, 0.8f, _e292)) * 0.75f));
    }
    nebDirB = vec3<f32>(-0.62012404f, -0.26005203f, 0.74014807f);
    let _e298 = dir_1;
    let _e299 = nebDirB;
    maskB = smoothstep(0.38f, 0.93f, dot(_e298, _e299));
    let _e302 = maskB;
    if (_e302 > 0.001f) {
        let _e304 = dir_1;
        param_19 = ((_e304 * 2.4f) + vec3<f32>(-5.1f, 2.2f, 3.7f));
        let _e307 = perlin3D_u0028_vf3_u003b((&param_19));
        let _e308 = dir_1;
        param_20 = ((_e308 * 2.4f) + vec3<f32>(4.3f, -1.9f, -4.6f));
        let _e311 = perlin3D_u0028_vf3_u003b((&param_20));
        let _e312 = dir_1;
        param_21 = ((_e312 * 2.4f) + vec3<f32>(-1.8f, 6.4f, 2.1f));
        let _e315 = perlin3D_u0028_vf3_u003b((&param_21));
        warpB = (vec3<f32>(_e307, _e311, _e315) - vec3(0.5f));
        let _e319 = dir_1;
        let _e321 = warpB;
        param_22 = ((_e319 * 3f) + (_e321 * 0.9f));
        let _e324 = fbm4_u0028_vf3_u003b((&param_22));
        nB = _e324;
        let _e325 = nB;
        vioCol = mix(vec3<f32>(0.055f, 0.025f, 0.085f), vec3<f32>(0.135f, 0.072f, 0.048f), vec3(smoothstep(0.55f, 0.85f, _e325)));
        let _e329 = vioCol;
        let _e330 = maskB;
        let _e332 = nB;
        let _e336 = col;
        col = (_e336 + (((_e329 * _e330) * smoothstep(0.38f, 0.82f, _e332)) * 0.65f));
    }
    let _e338 = galBand;
    let _e339 = absorption;
    dustThresh = mix(0.62f, 0.34f, (_e338 * _e339));
    let _e342 = dir_1;
    param_23 = _e342;
    param_24 = 230f;
    let _e343 = dustThresh;
    param_25 = _e343;
    param_26 = 0.085f;
    param_27 = 0f;
    param_28 = 0.42f;
    let _e344 = sampleStarLayer_u0028_vf3_u003b_f1_u003b_f1_u003b_f1_u003b_f1_u003b_f1_u003b((&param_23), (&param_24), (&param_25), (&param_26), (&param_27), (&param_28));
    let _e345 = col;
    col = (_e345 + _e344);
    let _e347 = dir_1;
    param_29 = _e347;
    param_30 = 118f;
    param_31 = 0.74f;
    param_32 = 0.072f;
    param_33 = 0.14f;
    param_34 = 0.78f;
    let _e348 = sampleStarLayer_u0028_vf3_u003b_f1_u003b_f1_u003b_f1_u003b_f1_u003b_f1_u003b((&param_29), (&param_30), (&param_31), (&param_32), (&param_33), (&param_34));
    let _e349 = col;
    col = (_e349 + _e348);
    let _e351 = dir_1;
    param_35 = _e351;
    param_36 = 54f;
    param_37 = 0.88f;
    param_38 = 0.058f;
    param_39 = 0.42f;
    param_40 = 1.25f;
    let _e352 = sampleStarLayer_u0028_vf3_u003b_f1_u003b_f1_u003b_f1_u003b_f1_u003b_f1_u003b((&param_35), (&param_36), (&param_37), (&param_38), (&param_39), (&param_40));
    let _e353 = col;
    col = (_e353 + _e352);
    let _e355 = col;
    outFragColor = vec4<f32>(_e355.x, _e355.y, _e355.z, 1f);
    return;
}

@fragment
fn main(@location(0) inRayDir: vec3<f32>) -> @location(0) vec4<f32> {
    inRayDir_1 = inRayDir;
    main_1();
    let _e3 = outFragColor;
    return _e3;
}
