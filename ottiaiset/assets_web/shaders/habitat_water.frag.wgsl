diagnostic(off, derivative_uniformity);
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

struct MaterialFragmentUBO {
    baseColor: vec4<f32>,
    materialParams: vec4<f32>,
}

@group(3) @binding(0)
var<uniform> scene: SceneFragmentUBO;
var<private> inWorldPos_1: vec3<f32>;
var<private> inLocalPos_1: vec3<f32>;
@group(3) @binding(1)
var<uniform> mat: MaterialFragmentUBO;
var<private> outFragColor: vec4<f32>;
var<private> inWorldNormal_1: vec3<f32>;
var<private> inColor_1: vec4<f32>;

fn coneFactor_u0028_f1_u003b_f1_u003b_f1_u003b(cosTheta: ptr<function, f32>, cosInner: ptr<function, f32>, cosOuter: ptr<function, f32>) -> f32 {
    var x: f32;

    let _e92 = (*cosTheta);
    let _e93 = (*cosInner);
    if (_e92 >= _e93) {
        return 1f;
    }
    let _e95 = (*cosTheta);
    let _e96 = (*cosOuter);
    if (_e95 <= _e96) {
        return 0f;
    }
    let _e98 = (*cosTheta);
    let _e99 = (*cosOuter);
    let _e101 = (*cosInner);
    let _e102 = (*cosOuter);
    x = ((_e98 - _e99) / max((_e101 - _e102), 0.00001f));
    let _e106 = x;
    let _e107 = x;
    let _e109 = x;
    return ((_e106 * _e107) * (3f - (2f * _e109)));
}

fn distAtten_u0028_f1_u003b_f1_u003b_f1_u003b(dist: ptr<function, f32>, range: ptr<function, f32>, attenuation: ptr<function, f32>) -> f32 {
    var t: f32;
    var fall: f32;
    var a: f32;

    let _e94 = (*range);
    if (_e94 < 0.0001f) {
        return 0f;
    }
    let _e96 = (*dist);
    let _e97 = (*range);
    t = (_e96 / _e97);
    let _e99 = t;
    if (_e99 >= 1f) {
        return 0f;
    }
    let _e101 = t;
    fall = (1f - _e101);
    let _e103 = fall;
    let _e104 = fall;
    a = (_e103 * _e104);
    let _e106 = (*attenuation);
    if (_e106 > 1f) {
        let _e108 = fall;
        let _e109 = a;
        a = (_e109 * _e108);
    }
    let _e111 = (*attenuation);
    if (_e111 > 2f) {
        let _e113 = fall;
        let _e114 = a;
        a = (_e114 * _e113);
    }
    let _e116 = a;
    return _e116;
}

fn evalDynamicLights_u0028_vf3_u003b_vf3_u003b_vf3_u003b_f1_u003b_f1_u003b(N: ptr<function, vec3<f32>>, V: ptr<function, vec3<f32>>, albedo: ptr<function, vec3<f32>>, specular: ptr<function, f32>, shininess: ptr<function, f32>) -> vec3<f32> {
    var sum: vec3<f32>;
    var count: i32;
    var i: i32;
    var L: GpuLight;
    var typeId: f32;
    var lightColor: vec3<f32>;
    var atten: f32;
    var ldir: vec3<f32>;
    var toLight: vec3<f32>;
    var dist_1: f32;
    var param: f32;
    var param_1: f32;
    var param_2: f32;
    var cosTheta_1: f32;
    var param_3: f32;
    var param_4: f32;
    var param_5: f32;
    var ndotl: f32;
    var spec: f32;
    var H: vec3<f32>;

    sum = vec3<f32>(0f, 0f, 0f);
    let _e115 = scene.lightMeta[0u];
    count = clamp(i32((_e115 + 0.5f)), 0i, 8i);
    i = 0i;
    loop {
        let _e119 = i;
        let _e120 = count;
        if (_e119 < _e120) {
            let _e122 = i;
            let _e125 = scene.lights[_e122];
            L.posDirIntensity = _e125.posDirIntensity;
            L.colorRange = _e125.colorRange;
            L.dirAtten = _e125.dirAtten;
            L.coneType = _e125.coneType;
            let _e136 = L.coneType[3u];
            if (_e136 < 0.5f) {
                continue;
            }
            let _e140 = L.coneType[2u];
            typeId = _e140;
            let _e142 = L.colorRange;
            let _e146 = L.posDirIntensity[3u];
            lightColor = (_e142.xyz * _e146);
            atten = 1f;
            let _e148 = typeId;
            if (_e148 < 0.5f) {
                let _e151 = L.posDirIntensity;
                ldir = normalize(-(_e151.xyz));
            } else {
                let _e156 = L.posDirIntensity;
                let _e158 = inWorldPos_1;
                toLight = (_e156.xyz - _e158);
                let _e160 = toLight;
                dist_1 = length(_e160);
                let _e162 = dist_1;
                if (_e162 < 0.00001f) {
                    continue;
                }
                let _e164 = toLight;
                let _e165 = dist_1;
                ldir = (_e164 / vec3(_e165));
                let _e168 = dist_1;
                param = _e168;
                let _e171 = L.colorRange[3u];
                param_1 = _e171;
                let _e174 = L.dirAtten[3u];
                param_2 = _e174;
                let _e175 = distAtten_u0028_f1_u003b_f1_u003b_f1_u003b((&param), (&param_1), (&param_2));
                atten = _e175;
                let _e176 = typeId;
                if (_e176 > 1.5f) {
                    let _e178 = ldir;
                    let _e181 = L.dirAtten;
                    cosTheta_1 = dot(-(_e178), normalize(_e181.xyz));
                    let _e185 = cosTheta_1;
                    param_3 = _e185;
                    let _e188 = L.coneType[0u];
                    param_4 = _e188;
                    let _e191 = L.coneType[1u];
                    param_5 = _e191;
                    let _e192 = coneFactor_u0028_f1_u003b_f1_u003b_f1_u003b((&param_3), (&param_4), (&param_5));
                    let _e193 = atten;
                    atten = (_e193 * _e192);
                }
            }
            let _e195 = atten;
            if (_e195 <= 0.00001f) {
                continue;
            }
            let _e197 = (*N);
            let _e198 = ldir;
            ndotl = max(dot(_e197, _e198), 0f);
            spec = 0f;
            let _e201 = ndotl;
            if (_e201 > 0f) {
                let _e203 = ldir;
                let _e204 = (*V);
                H = normalize((_e203 + _e204));
                let _e207 = (*N);
                let _e208 = H;
                let _e211 = (*shininess);
                let _e214 = (*specular);
                spec = (pow(max(dot(_e207, _e208), 0f), max(_e211, 1f)) * _e214);
            }
            let _e216 = (*albedo);
            let _e217 = ndotl;
            let _e219 = spec;
            let _e222 = lightColor;
            let _e224 = atten;
            let _e226 = sum;
            sum = (_e226 + ((((_e216 * _e217) + vec3(_e219)) * _e222) * _e224));
            continue;
        } else {
            break;
        }
        continuing {
            let _e228 = i;
            i = (_e228 + 1i);
        }
    }
    let _e230 = sum;
    return _e230;
}

fn main_1() {
    var p: vec2<f32>;
    var t_1: f32;
    var shore: f32;
    var depth: f32;
    var wave: f32;
    var wave2_: f32;
    var slope: vec2<f32>;
    var rings: f32;
    var i_1: i32;
    var f: f32;
    var cycle: f32;
    var delta: vec2<f32>;
    var d: f32;
    var q: f32;
    var envelope: f32;
    var ripple: f32;
    var N_1: vec3<f32>;
    var V_1: vec3<f32>;
    var fresnel: f32;
    var base: vec3<f32>;
    var caustic: f32;
    var foam: f32;
    var L_1: vec3<f32>;
    var highlight: f32;
    var lit: vec3<f32>;
    var param_6: vec3<f32>;
    var param_7: vec3<f32>;
    var param_8: vec3<f32>;
    var param_9: f32;
    var param_10: f32;
    var alpha: f32;

    let _e119 = inLocalPos_1;
    p = _e119.xz;
    let _e123 = mat.materialParams[3u];
    t_1 = _e123;
    let _e125 = p[1u];
    let _e130 = p[1u];
    shore = ((32f * sin((_e125 * 0.014f))) + (14f * cos((_e130 * 0.031f))));
    let _e135 = shore;
    let _e137 = p[0u];
    depth = clamp(((_e135 - _e137) / 115f), 0f, 1f);
    let _e142 = p[0u];
    let _e145 = p[1u];
    let _e148 = t_1;
    wave = sin((((_e142 * 0.055f) + (_e145 * 0.031f)) + (_e148 * 1.7f)));
    let _e153 = p[0u];
    let _e156 = p[1u];
    let _e159 = t_1;
    wave2_ = cos((((_e153 * 0.027f) - (_e156 * 0.065f)) - (_e159 * 1.3f)));
    let _e163 = wave;
    let _e165 = wave2_;
    let _e168 = wave;
    let _e170 = wave2_;
    slope = vec2<f32>(((0.065f * _e163) + (0.035f * _e165)), ((0.04f * _e168) - (0.075f * _e170)));
    rings = 0f;
    i_1 = 0i;
    loop {
        let _e174 = i_1;
        if (_e174 < 3i) {
            let _e176 = i_1;
            f = f32(_e176);
            let _e178 = t_1;
            let _e180 = f;
            cycle = fract(((_e178 * 0.26f) + (_e180 * 0.333f)));
            let _e184 = p;
            let _e185 = f;
            let _e188 = f;
            delta = (_e184 - vec2<f32>((-140f - (_e185 * 115f)), (-135f + (_e188 * 128f))));
            let _e193 = delta;
            d = length(_e193);
            let _e195 = d;
            let _e196 = cycle;
            q = (_e195 - (_e196 * 125f));
            let _e199 = q;
            let _e201 = q;
            let _e205 = cycle;
            envelope = (exp(((-(_e199) * _e201) * 0.013f)) * sin((_e205 * 3.14159f)));
            let _e209 = q;
            let _e212 = envelope;
            ripple = (cos((_e209 * 0.42f)) * _e212);
            let _e214 = ripple;
            let _e215 = rings;
            rings = (_e215 + _e214);
            let _e217 = delta;
            let _e218 = d;
            let _e222 = ripple;
            let _e225 = slope;
            slope = (_e225 + (((_e217 / vec2(max(_e218, 1f))) * _e222) * 0.17f));
            continue;
        } else {
            break;
        }
        continuing {
            let _e227 = i_1;
            i_1 = (_e227 + 1i);
        }
    }
    let _e230 = slope[0u];
    let _e232 = slope[1u];
    N_1 = normalize(vec3<f32>(_e230, 1f, _e232));
    let _e236 = scene.cameraPosPad;
    let _e238 = inWorldPos_1;
    V_1 = normalize((_e236.xyz - _e238));
    let _e241 = N_1;
    let _e242 = V_1;
    fresnel = pow((1f - clamp(abs(dot(_e241, _e242)), 0f, 1f)), 4f);
    let _e248 = depth;
    base = mix(vec3<f32>(0.2f, 0.57f, 0.53f), vec3<f32>(0.035f, 0.2f, 0.32f), vec3(_e248));
    let _e252 = p[0u];
    let _e255 = p[1u];
    let _e258 = wave2_;
    let _e261 = t_1;
    let _e266 = p[1u];
    let _e269 = p[0u];
    let _e272 = wave;
    let _e275 = t_1;
    caustic = pow(abs((sin(((((_e252 * 0.052f) + (_e255 * 0.043f)) + (_e258 * 0.6f)) + (_e261 * 0.43f))) * sin(((((_e266 * 0.056f) - (_e269 * 0.035f)) + (_e272 * 0.6f)) - (_e275 * 0.51f))))), 9f);
    let _e282 = caustic;
    let _e284 = depth;
    let _e288 = base;
    base = (_e288 + ((vec3<f32>(0.16f, 0.27f, 0.25f) * _e282) * (1f - (_e284 * 0.65f))));
    let _e290 = shore;
    let _e292 = p[0u];
    let _e296 = wave2_;
    foam = ((1f - smoothstep(1f, 7f, (_e290 - _e292))) * (0.4f + (0.3f * _e296)));
    let _e300 = base;
    let _e301 = foam;
    base = mix(_e300, vec3<f32>(0.6f, 0.83f, 0.8f), vec3(_e301));
    let _e305 = scene.lightPosIntensity;
    let _e307 = inWorldPos_1;
    L_1 = normalize((_e305.xyz - _e307));
    let _e310 = N_1;
    let _e311 = L_1;
    let _e312 = V_1;
    highlight = (pow(max(dot(_e310, normalize((_e311 + _e312))), 0f), 80f) * 0.55f);
    let _e319 = base;
    let _e321 = scene.ambientColorIntensity;
    let _e325 = scene.ambientColorIntensity[3u];
    let _e330 = highlight;
    let _e333 = N_1;
    param_6 = _e333;
    let _e334 = V_1;
    param_7 = _e334;
    let _e335 = base;
    param_8 = _e335;
    param_9 = 0.75f;
    param_10 = 75f;
    let _e336 = evalDynamicLights_u0028_vf3_u003b_vf3_u003b_vf3_u003b_f1_u003b_f1_u003b((&param_6), (&param_7), (&param_8), (&param_9), (&param_10));
    lit = (((_e319 * ((_e321.xyz * _e325) + vec3(0.65f))) + vec3(_e330)) + _e336);
    let _e338 = fresnel;
    let _e340 = rings;
    let _e344 = lit;
    lit = (_e344 + ((vec3<f32>(0.27f, 0.4f, 0.48f) * _e338) + vec3((_e340 * 0.07f))));
    let _e346 = depth;
    let _e348 = fresnel;
    let _e351 = foam;
    alpha = ((mix(0.4f, 0.65f, _e346) + (_e348 * 0.19f)) + (_e351 * 0.13f));
    let _e354 = lit;
    let _e355 = clamp(_e354, vec3<f32>(0f, 0f, 0f), vec3<f32>(1f, 1f, 1f));
    let _e356 = alpha;
    outFragColor = vec4<f32>(_e355.x, _e355.y, _e355.z, clamp(_e356, 0.35f, 0.92f));
    return;
}

@fragment
fn main(@location(0) inWorldPos: vec3<f32>, @location(2) inLocalPos: vec3<f32>, @location(1) inWorldNormal: vec3<f32>, @location(3) inColor: vec4<f32>) -> @location(0) vec4<f32> {
    inWorldPos_1 = inWorldPos;
    inLocalPos_1 = inLocalPos;
    inWorldNormal_1 = inWorldNormal;
    inColor_1 = inColor;
    main_1();
    let _e9 = outFragColor;
    return _e9;
}
