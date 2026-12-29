diagnostic(off, derivative_uniformity);
struct BlackHoleParams {
    hdr0_: vec4<f32>,
    hdr1_: vec4<f32>,
}

@group(2) @binding(0)
var skyboxTex_texture: texture_2d<f32>;
@group(2) @binding(1)
var skyboxTex_sampler: sampler;
@group(3) @binding(0)
var<uniform> params: BlackHoleParams;
var<private> inUV_1: vec2<f32>;
var<private> outFragColor: vec4<f32>;

fn hash_u0028_f1_u003b(x: ptr<function, f32>) -> f32 {
    let _e89 = (*x);
    return fract((sin(_e89) * 152754.73f));
}

fn hash_u0028_vf2_u003b(x_1: ptr<function, vec2<f32>>) -> f32 {
    var param: f32;
    var param_1: f32;

    let _e92 = (*x_1)[0u];
    let _e94 = (*x_1)[1u];
    param = _e94;
    let _e95 = hash_u0028_f1_u003b((&param));
    param_1 = (_e92 + _e95);
    let _e97 = hash_u0028_f1_u003b((&param_1));
    return _e97;
}

fn value_u0028_vf2_u003b_f1_u003b(p: ptr<function, vec2<f32>>, f: ptr<function, f32>) -> f32 {
    var bl: f32;
    var param_2: vec2<f32>;
    var br: f32;
    var param_3: vec2<f32>;
    var tl: f32;
    var param_4: vec2<f32>;
    var tr: f32;
    var param_5: vec2<f32>;
    var fr: vec2<f32>;
    var b: f32;
    var t: f32;

    let _e101 = (*p);
    let _e102 = (*f);
    param_2 = floor(((_e101 * _e102) + vec2<f32>(0f, 0f)));
    let _e106 = hash_u0028_vf2_u003b((&param_2));
    bl = _e106;
    let _e107 = (*p);
    let _e108 = (*f);
    param_3 = floor(((_e107 * _e108) + vec2<f32>(1f, 0f)));
    let _e112 = hash_u0028_vf2_u003b((&param_3));
    br = _e112;
    let _e113 = (*p);
    let _e114 = (*f);
    param_4 = floor(((_e113 * _e114) + vec2<f32>(0f, 1f)));
    let _e118 = hash_u0028_vf2_u003b((&param_4));
    tl = _e118;
    let _e119 = (*p);
    let _e120 = (*f);
    param_5 = floor(((_e119 * _e120) + vec2<f32>(1f, 1f)));
    let _e124 = hash_u0028_vf2_u003b((&param_5));
    tr = _e124;
    let _e125 = (*p);
    let _e126 = (*f);
    fr = fract((_e125 * _e126));
    let _e129 = fr;
    let _e133 = fr;
    let _e135 = fr;
    fr = (((vec2(3f) - (_e129 * 2f)) * _e133) * _e135);
    let _e137 = bl;
    let _e138 = br;
    let _e140 = fr[0u];
    b = mix(_e137, _e138, _e140);
    let _e142 = tl;
    let _e143 = tr;
    let _e145 = fr[0u];
    t = mix(_e142, _e143, _e145);
    let _e147 = b;
    let _e148 = t;
    let _e150 = fr[1u];
    return mix(_e147, _e148, _e150);
}

fn raymarchDisk_u0028_vf3_u003b_vf3_u003b_f1_u003b_f1_u003b(ray: ptr<function, vec3<f32>>, zeroPos: ptr<function, vec3<f32>>, u_time: ptr<function, f32>, steps: ptr<function, f32>) -> vec4<f32> {
    var invSteps: f32;
    var position: vec3<f32>;
    var lengthPos: f32;
    var dist: f32;
    var deltaPos: vec2<f32>;
    var parallel: f32;
    var redShift: f32;
    var disMix: f32;
    var insideCol: vec3<f32>;
    var o: vec4<f32>;
    var i: i32;
    var intensity: f32;
    var lPos: f32;
    var distMult: f32;
    var u: f32;
    var rot: f32;
    var xy: vec2<f32>;
    var angle: f32;
    var noise: f32;
    var param_6: vec2<f32>;
    var param_7: f32;
    var param_8: vec2<f32>;
    var param_9: f32;
    var extraWidth: f32;
    var alpha: f32;
    var col: vec3<f32>;

    let _e118 = (*steps);
    (*steps) = max(_e118, 1f);
    let _e120 = (*steps);
    invSteps = (1f / _e120);
    let _e122 = (*zeroPos);
    position = _e122;
    let _e123 = position;
    lengthPos = length(_e123.xz);
    let _e126 = lengthPos;
    let _e132 = invSteps;
    let _e135 = (*ray)[1u];
    dist = ((((min(1f, ((_e126 * 2.857143f) * 0.5f)) * 0.35f) * 0.4f) * _e132) / max(abs(_e135), 0.001f));
    let _e139 = dist;
    let _e140 = (*steps);
    let _e142 = (*ray);
    let _e145 = position;
    position = (_e145 + ((_e142 * (_e139 * _e140)) * 0.5f));
    let _e148 = (*zeroPos)[2u];
    let _e152 = (*zeroPos)[0u];
    deltaPos[0u] = ((-(_e148) * 0.01f) + _e152);
    let _e156 = (*zeroPos)[0u];
    let _e159 = (*zeroPos)[2u];
    deltaPos[1u] = ((_e156 * 0.01f) + _e159);
    let _e162 = deltaPos;
    let _e163 = (*zeroPos);
    deltaPos = normalize((_e162 - _e163.xz));
    let _e167 = (*ray);
    let _e169 = deltaPos;
    let _e171 = lengthPos;
    parallel = ((dot(_e167.xz, _e169) / sqrt(max(_e171, 0.001f))) * 0.5f);
    let _e176 = parallel;
    redShift = clamp(pow((_e176 + 0.3f), 2f), 0f, 1f);
    let _e180 = lengthPos;
    disMix = clamp((((_e180 - 0.7f) * 2.857143f) * 0.24f), 0f, 1f);
    let _e185 = disMix;
    insideCol = mix(vec3<f32>(1f, 0.82f, 0.3f), vec3<f32>(0.1f, 0.026f, 0.004f), vec3(_e185));
    let _e188 = redShift;
    let _e192 = insideCol;
    insideCol = (_e192 * (mix(vec3<f32>(0.4f, 0.2f, 0.1f), vec3<f32>(1.6f, 2.4f, 4f), vec3(_e188)) * 1.25f));
    o = vec4<f32>(0f, 0f, 0f, 0f);
    i = 0i;
    loop {
        let _e194 = i;
        if (_e194 < 12i) {
            let _e196 = i;
            let _e198 = (*steps);
            if (f32(_e196) >= _e198) {
                break;
            }
            let _e200 = dist;
            let _e201 = (*ray);
            let _e203 = position;
            position = (_e203 - (_e201 * _e200));
            let _e205 = i;
            let _e208 = invSteps;
            intensity = clamp((1f - abs((((f32(_e205) - 0.8f) * _e208) * 2f))), 0f, 1f);
            let _e214 = position;
            lPos = length(_e214.xz);
            let _e217 = lPos;
            distMult = clamp((((_e217 - 0.2625f) * 2.857143f) * 1.5f), 0f, 1f);
            let _e222 = lPos;
            let _e227 = distMult;
            distMult = (_e227 * clamp((((3.5f - _e222) * 2.857143f) * 0.2f), 0f, 1f));
            let _e229 = distMult;
            let _e230 = distMult;
            distMult = (_e230 * _e229);
            let _e232 = lPos;
            let _e233 = (*u_time);
            let _e237 = intensity;
            u = ((_e232 + ((_e233 * 0.35f) * 0.3f)) + ((_e237 * 0.35f) * 0.2f));
            let _e241 = (*u_time);
            let _e242 = (_e241 * 3f);
            rot = (_e242 - (floor((_e242 / 8192f)) * 8192f));
            let _e248 = position[2u];
            let _e250 = rot;
            let _e254 = position[0u];
            let _e255 = rot;
            xy[0u] = ((-(_e248) * sin(_e250)) + (_e254 * cos(_e255)));
            let _e261 = position[0u];
            let _e262 = rot;
            let _e266 = position[2u];
            let _e267 = rot;
            xy[1u] = ((_e261 * sin(_e262)) + (_e266 * cos(_e267)));
            let _e273 = xy[0u];
            let _e275 = xy[1u];
            angle = (0.02f * atan(abs((_e273 / max(abs(_e275), 0.0001f)))));
            let _e282 = angle;
            let _e283 = u;
            param_6 = vec2<f32>(_e282, ((_e283 * 2.857143f) * 0.05f));
            param_7 = 70f;
            let _e287 = value_u0028_vf2_u003b_f1_u003b((&param_6), (&param_7));
            let _e289 = angle;
            let _e290 = u;
            param_8 = vec2<f32>(_e289, ((_e290 * 2.857143f) * 0.05f));
            param_9 = 140f;
            let _e294 = value_u0028_vf2_u003b_f1_u003b((&param_8), (&param_9));
            noise = ((_e287 * 0.66f) + (_e294 * 0.33f));
            let _e297 = noise;
            let _e298 = i;
            let _e300 = invSteps;
            extraWidth = (_e297 * (1f - clamp((((f32(_e298) * _e300) * 2f) - 1f), 0f, 1f)));
            let _e307 = noise;
            let _e308 = intensity;
            let _e309 = extraWidth;
            let _e313 = dist;
            let _e315 = distMult;
            alpha = clamp(((((_e307 * (_e308 + _e309)) * 28.581429f) * _e313) * _e315), 0f, 1f);
            let _e318 = insideCol;
            let _e320 = insideCol;
            let _e321 = intensity;
            col = (mix((vec3<f32>(0.3f, 0.2f, 0.15f) * _e318), _e320, vec3(min(1f, (_e321 * 2f)))) * 2f);
            let _e327 = col;
            let _e328 = alpha;
            let _e330 = o;
            let _e332 = alpha;
            let _e335 = ((_e327 * _e328) + (_e330.xyz * (1f - _e332)));
            let _e337 = o[3u];
            let _e338 = alpha;
            let _e341 = alpha;
            o = clamp(vec4<f32>(_e335.x, _e335.y, _e335.z, ((_e337 * (1f - _e338)) + _e341)), vec4<f32>(0f, 0f, 0f, 0f), vec4<f32>(1f, 1f, 1f, 1f));
            let _e348 = lPos;
            lPos = (_e348 * 2.857143f);
            let _e350 = redShift;
            let _e351 = intensity;
            let _e354 = invSteps;
            let _e357 = distMult;
            let _e359 = lPos;
            let _e360 = lPos;
            let _e364 = o;
            let _e367 = (_e364.xyz + vec3((((((_e350 * (_e351 + 0.5f)) * _e354) * 100f) * _e357) / max((_e359 * _e360), 0.01f))));
            o[0u] = _e367.x;
            o[1u] = _e367.y;
            o[2u] = _e367.z;
            continue;
        } else {
            break;
        }
        continuing {
            let _e374 = i;
            i = (_e374 + 1i);
        }
    }
    let _e376 = o;
    return clamp((_e376 - vec4(0.005f)), vec4(0f), vec4(1f));
}

fn background_u0028_vf3_u003b(ray_1: ptr<function, vec3<f32>>) -> vec4<f32> {
    var uv: vec2<f32>;
    var skyUV: vec2<f32>;
    var bg: vec4<f32>;
    var brightness: f32;
    var param_10: vec2<f32>;
    var param_11: f32;
    var stars: vec3<f32>;

    let _e96 = (*ray_1);
    uv = _e96.xy;
    let _e99 = (*ray_1)[0u];
    if (abs(_e99) > 0.5f) {
        let _e103 = (*ray_1)[2u];
        uv[0u] = _e103;
    } else {
        let _e106 = (*ray_1)[1u];
        if (abs(_e106) > 0.5f) {
            let _e110 = (*ray_1)[2u];
            uv[1u] = _e110;
        }
    }
    let _e112 = uv;
    skyUV = fract(((_e112 * 0.5f) + vec2(0.5f)));
    let _e117 = skyUV;
    let _e118 = textureSample(skyboxTex_texture, skyboxTex_sampler, _e117);
    bg = _e118;
    let _e119 = uv;
    param_10 = (_e119 * 3f);
    param_11 = 100f;
    let _e121 = value_u0028_vf2_u003b_f1_u003b((&param_10), (&param_11));
    brightness = (pow(_e121, 256f) * 100f);
    let _e124 = brightness;
    stars = (vec3<f32>(0.9f, 0.95f, 1f) * clamp(_e124, 0f, 1f));
    let _e127 = bg;
    let _e128 = stars;
    return (_e127 + vec4<f32>(_e128.x, _e128.y, _e128.z, 0f));
}

fn Rotate_u0028_vf3_u003b_vf2_u003b(v: ptr<function, vec3<f32>>, a: ptr<function, vec2<f32>>) {
    let _e91 = (*a)[1u];
    let _e93 = (*v);
    let _e97 = (*a)[1u];
    let _e100 = (*v);
    let _e103 = ((_e93.yz * cos(_e91)) + ((vec2<f32>(-1f, 1f) * sin(_e97)) * _e100.zy));
    (*v)[1u] = _e103.x;
    (*v)[2u] = _e103.y;
    let _e109 = (*a)[0u];
    let _e111 = (*v);
    let _e115 = (*a)[0u];
    let _e118 = (*v);
    let _e121 = ((_e111.xz * cos(_e109)) + ((vec2<f32>(-1f, 1f) * sin(_e115)) * _e118.zx));
    (*v)[0u] = _e121.x;
    (*v)[2u] = _e121.y;
    return;
}

fn main_1() {
    var resolution: vec2<f32>;
    var u_time_1: f32;
    var u_cameraPitch: f32;
    var u_blackHoleScreenPos: vec2<f32>;
    var u_maxDiskSteps: f32;
    var u_maxGeodesicDisks: f32;
    var fragCoord: vec2<f32>;
    var colOut: vec3<f32>;
    var ray_2: vec3<f32>;
    var pos: vec3<f32>;
    var angle_1: vec2<f32>;
    var param_12: vec3<f32>;
    var param_13: vec2<f32>;
    var param_14: vec3<f32>;
    var param_15: vec2<f32>;
    var col_1: vec4<f32>;
    var glow: vec4<f32>;
    var outCol: vec4<f32>;
    var hitCore: bool;
    var disks: i32;
    var h: i32;
    var dotpos: f32;
    var invDist: f32;
    var centDist: f32;
    var stepDist: f32;
    var invDistSqr: f32;
    var bendForce: f32;
    var dist2_: f32;
    var bg_1: vec4<f32>;
    var param_16: vec3<f32>;
    var diskCol: vec4<f32>;
    var param_17: vec3<f32>;
    var param_18: vec3<f32>;
    var param_19: f32;
    var param_20: f32;
    var phi_885_: bool;

    let _e124 = params.hdr0_;
    resolution = max(_e124.xy, vec2<f32>(1f, 1f));
    let _e129 = params.hdr0_[2u];
    u_time_1 = _e129;
    let _e132 = params.hdr0_[3u];
    u_cameraPitch = _e132;
    let _e134 = params.hdr1_;
    u_blackHoleScreenPos = _e134.xy;
    let _e138 = params.hdr1_[2u];
    u_maxDiskSteps = max(_e138, 1f);
    let _e142 = params.hdr1_[3u];
    u_maxGeodesicDisks = max(_e142, 1f);
    let _e144 = inUV_1;
    let _e145 = resolution;
    let _e147 = u_blackHoleScreenPos;
    let _e149 = resolution;
    fragCoord = (((_e144 * _e145) - _e147) + (_e149 * 0.5f));
    colOut = vec3<f32>(0f, 0f, 0f);
    let _e152 = fragCoord;
    let _e153 = resolution;
    let _e157 = resolution[0u];
    let _e159 = ((_e152 - (_e153 * 0.5f)) / vec2(_e157));
    ray_2 = normalize(vec3<f32>(_e159.x, _e159.y, 1f));
    pos = vec3<f32>(0f, 0.2f, -7.5f);
    let _e164 = u_cameraPitch;
    angle_1 = vec2<f32>(0f, _e164);
    let _e166 = pos;
    param_12 = _e166;
    let _e167 = angle_1;
    param_13 = _e167;
    Rotate_u0028_vf3_u003b_vf2_u003b((&param_12), (&param_13));
    let _e168 = param_12;
    pos = _e168;
    let _e169 = ray_2;
    param_14 = _e169;
    let _e170 = angle_1;
    param_15 = _e170;
    Rotate_u0028_vf3_u003b_vf2_u003b((&param_14), (&param_15));
    let _e171 = param_14;
    ray_2 = _e171;
    col_1 = vec4<f32>(0f, 0f, 0f, 0f);
    glow = vec4<f32>(0f, 0f, 0f, 0f);
    outCol = vec4<f32>(100f, 100f, 100f, 100f);
    hitCore = false;
    disks = 0i;
    loop {
        let _e172 = disks;
        if (_e172 < 20i) {
            let _e174 = disks;
            let _e176 = u_maxGeodesicDisks;
            if (f32(_e174) >= _e176) {
                break;
            }
            h = 0i;
            loop {
                let _e178 = h;
                if (_e178 < 6i) {
                    let _e180 = pos;
                    let _e181 = pos;
                    dotpos = dot(_e180, _e181);
                    let _e183 = dotpos;
                    invDist = inverseSqrt(max(_e183, 0.0001f));
                    let _e186 = dotpos;
                    let _e187 = invDist;
                    centDist = (_e186 * _e187);
                    let _e190 = pos[1u];
                    let _e192 = ray_2[1u];
                    let _e198 = centDist;
                    let _e200 = centDist;
                    let _e202 = centDist;
                    let _e204 = centDist;
                    stepDist = min((0.92f * abs((_e190 / max(abs(_e192), 0.001f)))), min((_e198 * 0.5f), ((_e200 * 0.1f) + (((0.05f * _e202) * _e204) * 2.857143f))));
                    let _e210 = invDist;
                    let _e211 = invDist;
                    invDistSqr = (_e210 * _e211);
                    let _e213 = stepDist;
                    let _e214 = invDistSqr;
                    bendForce = (((_e213 * _e214) * 0.35f) * 0.625f);
                    let _e218 = ray_2;
                    let _e219 = bendForce;
                    let _e220 = invDist;
                    let _e222 = pos;
                    ray_2 = normalize((_e218 - (_e222 * (_e219 * _e220))));
                    let _e226 = stepDist;
                    let _e227 = ray_2;
                    let _e229 = pos;
                    pos = (_e229 + (_e227 * _e226));
                    let _e231 = stepDist;
                    let _e233 = invDistSqr;
                    let _e235 = invDistSqr;
                    let _e237 = centDist;
                    let _e243 = glow;
                    glow = (_e243 + (vec4<f32>(1.2f, 1.05f, 0.9f, 1f) * ((((0.01f * _e231) * _e233) * _e235) * clamp(((_e237 * 2f) - 1.2f), 0f, 1f))));
                    continue;
                } else {
                    break;
                }
                continuing {
                    let _e245 = h;
                    h = (_e245 + 1i);
                }
            }
            let _e247 = pos;
            dist2_ = length(_e247);
            let _e249 = dist2_;
            if (_e249 < 0.035f) {
                outCol = vec4<f32>(0f, 0f, 0f, 1f);
                hitCore = true;
                break;
            } else {
                let _e251 = dist2_;
                if (_e251 > 350f) {
                    let _e253 = ray_2;
                    param_16 = _e253;
                    let _e254 = background_u0028_vf3_u003b((&param_16));
                    bg_1 = _e254;
                    let _e256 = col_1[3u];
                    if (_e256 <= 0.001f) {
                        let _e258 = bg_1;
                        let _e259 = _e258.xyz;
                        outCol = vec4<f32>(_e259.x, _e259.y, _e259.z, 1f);
                    } else {
                        let _e264 = col_1;
                        let _e267 = col_1[3u];
                        let _e269 = bg_1;
                        let _e272 = col_1[3u];
                        let _e276 = glow;
                        let _e279 = col_1[3u];
                        let _e281 = (((_e264.xyz * _e267) + (_e269.xyz * (1f - _e272))) + (_e276.xyz * _e279));
                        outCol = vec4<f32>(_e281.x, _e281.y, _e281.z, 1f);
                    }
                    break;
                } else {
                    let _e287 = pos[1u];
                    if (abs(_e287) <= 0.0007f) {
                        let _e290 = ray_2;
                        param_17 = _e290;
                        let _e291 = pos;
                        param_18 = _e291;
                        let _e292 = u_time_1;
                        param_19 = _e292;
                        let _e293 = u_maxDiskSteps;
                        param_20 = _e293;
                        let _e294 = raymarchDisk_u0028_vf3_u003b_vf3_u003b_f1_u003b_f1_u003b((&param_17), (&param_18), (&param_19), (&param_20));
                        diskCol = _e294;
                        pos[1u] = 0f;
                        let _e297 = ray_2[1u];
                        let _e302 = ray_2;
                        let _e304 = pos;
                        pos = (_e304 + (_e302 * abs((0.00035f / max(abs(_e297), 0.0001f)))));
                        let _e306 = diskCol;
                        let _e309 = col_1[3u];
                        let _e312 = col_1;
                        let _e314 = ((_e306.xyz * (1f - _e309)) + _e312.xyz);
                        let _e316 = col_1[3u];
                        let _e318 = diskCol[3u];
                        let _e320 = col_1[3u];
                        col_1 = vec4<f32>(_e314.x, _e314.y, _e314.z, (_e316 + (_e318 * (1f - _e320))));
                    }
                }
            }
            continue;
        } else {
            break;
        }
        continuing {
            let _e328 = disks;
            disks = (_e328 + 1i);
        }
    }
    let _e330 = hitCore;
    let _e331 = !(_e330);
    phi_885_ = _e331;
    if _e331 {
        let _e333 = outCol[0u];
        phi_885_ = (_e333 == 100f);
    }
    let _e336 = phi_885_;
    if _e336 {
        let _e338 = col_1[3u];
        if (_e338 <= 0.001f) {
            outCol = vec4<f32>(0f, 0f, 0f, 1f);
        } else {
            let _e340 = col_1;
            let _e343 = col_1[3u];
            let _e345 = glow;
            let _e348 = col_1[3u];
            let _e350 = ((_e340.xyz * _e343) + (_e345.xyz * _e348));
            outCol = vec4<f32>(_e350.x, _e350.y, _e350.z, 1f);
        }
    }
    let _e355 = outCol;
    colOut = pow(_e355.xyz, vec3<f32>(0.6f, 0.6f, 0.6f));
    let _e358 = colOut;
    outFragColor = vec4<f32>(_e358.x, _e358.y, _e358.z, 1f);
    return;
}

@fragment
fn main(@location(0) inUV: vec2<f32>) -> @location(0) vec4<f32> {
    inUV_1 = inUV;
    main_1();
    let _e3 = outFragColor;
    return _e3;
}
