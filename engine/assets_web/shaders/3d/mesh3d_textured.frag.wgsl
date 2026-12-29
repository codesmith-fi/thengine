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
var<private> inColor_1: vec4<f32>;
@group(3) @binding(1)
var<uniform> mat: MaterialFragmentUBO;
@group(2) @binding(0)
var baseColorTexture_texture: texture_2d<f32>;
@group(2) @binding(1)
var baseColorTexture_sampler: sampler;
var<private> inLocalPos_1: vec3<f32>;
var<private> outFragColor: vec4<f32>;
var<private> inWorldNormal_1: vec3<f32>;

fn coneFactor_u0028_f1_u003b_f1_u003b_f1_u003b(cosTheta: ptr<function, f32>, cosInner: ptr<function, f32>, cosOuter: ptr<function, f32>) -> f32 {
    var x: f32;

    let _e39 = (*cosTheta);
    let _e40 = (*cosInner);
    if (_e39 >= _e40) {
        return 1f;
    }
    let _e42 = (*cosTheta);
    let _e43 = (*cosOuter);
    if (_e42 <= _e43) {
        return 0f;
    }
    let _e45 = (*cosTheta);
    let _e46 = (*cosOuter);
    let _e48 = (*cosInner);
    let _e49 = (*cosOuter);
    x = ((_e45 - _e46) / max((_e48 - _e49), 0.00001f));
    let _e53 = x;
    let _e54 = x;
    let _e56 = x;
    return ((_e53 * _e54) * (3f - (2f * _e56)));
}

fn distAtten_u0028_f1_u003b_f1_u003b_f1_u003b(dist: ptr<function, f32>, range: ptr<function, f32>, attenuation: ptr<function, f32>) -> f32 {
    var t: f32;
    var fall: f32;
    var a: f32;

    let _e41 = (*range);
    if (_e41 < 0.0001f) {
        return 0f;
    }
    let _e43 = (*dist);
    let _e44 = (*range);
    t = (_e43 / _e44);
    let _e46 = t;
    if (_e46 >= 1f) {
        return 0f;
    }
    let _e48 = t;
    fall = (1f - _e48);
    let _e50 = fall;
    let _e51 = fall;
    a = (_e50 * _e51);
    let _e53 = (*attenuation);
    if (_e53 > 1f) {
        let _e55 = fall;
        let _e56 = a;
        a = (_e56 * _e55);
    }
    let _e58 = (*attenuation);
    if (_e58 > 2f) {
        let _e60 = fall;
        let _e61 = a;
        a = (_e61 * _e60);
    }
    let _e63 = a;
    return _e63;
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
    let _e62 = scene.lightMeta[0u];
    count = clamp(i32((_e62 + 0.5f)), 0i, 8i);
    i = 0i;
    loop {
        let _e66 = i;
        let _e67 = count;
        if (_e66 < _e67) {
            let _e69 = i;
            let _e72 = scene.lights[_e69];
            L.posDirIntensity = _e72.posDirIntensity;
            L.colorRange = _e72.colorRange;
            L.dirAtten = _e72.dirAtten;
            L.coneType = _e72.coneType;
            let _e83 = L.coneType[3u];
            if (_e83 < 0.5f) {
                continue;
            }
            let _e87 = L.coneType[2u];
            typeId = _e87;
            let _e89 = L.colorRange;
            let _e93 = L.posDirIntensity[3u];
            lightColor = (_e89.xyz * _e93);
            atten = 1f;
            let _e95 = typeId;
            if (_e95 < 0.5f) {
                let _e98 = L.posDirIntensity;
                ldir = normalize(-(_e98.xyz));
            } else {
                let _e103 = L.posDirIntensity;
                let _e105 = inWorldPos_1;
                toLight = (_e103.xyz - _e105);
                let _e107 = toLight;
                dist_1 = length(_e107);
                let _e109 = dist_1;
                if (_e109 < 0.00001f) {
                    continue;
                }
                let _e111 = toLight;
                let _e112 = dist_1;
                ldir = (_e111 / vec3(_e112));
                let _e115 = dist_1;
                param = _e115;
                let _e118 = L.colorRange[3u];
                param_1 = _e118;
                let _e121 = L.dirAtten[3u];
                param_2 = _e121;
                let _e122 = distAtten_u0028_f1_u003b_f1_u003b_f1_u003b((&param), (&param_1), (&param_2));
                atten = _e122;
                let _e123 = typeId;
                if (_e123 > 1.5f) {
                    let _e125 = ldir;
                    let _e128 = L.dirAtten;
                    cosTheta_1 = dot(-(_e125), normalize(_e128.xyz));
                    let _e132 = cosTheta_1;
                    param_3 = _e132;
                    let _e135 = L.coneType[0u];
                    param_4 = _e135;
                    let _e138 = L.coneType[1u];
                    param_5 = _e138;
                    let _e139 = coneFactor_u0028_f1_u003b_f1_u003b_f1_u003b((&param_3), (&param_4), (&param_5));
                    let _e140 = atten;
                    atten = (_e140 * _e139);
                }
            }
            let _e142 = atten;
            if (_e142 <= 0.00001f) {
                continue;
            }
            let _e144 = (*N);
            let _e145 = ldir;
            ndotl = max(dot(_e144, _e145), 0f);
            spec = 0f;
            let _e148 = ndotl;
            if (_e148 > 0f) {
                let _e150 = ldir;
                let _e151 = (*V);
                H = normalize((_e150 + _e151));
                let _e154 = (*N);
                let _e155 = H;
                let _e158 = (*shininess);
                let _e161 = (*specular);
                spec = (pow(max(dot(_e154, _e155), 0f), max(_e158, 1f)) * _e161);
            }
            let _e163 = (*albedo);
            let _e164 = ndotl;
            let _e166 = spec;
            let _e169 = lightColor;
            let _e171 = atten;
            let _e173 = sum;
            sum = (_e173 + ((((_e163 * _e164) + vec3(_e166)) * _e169) * _e171));
            continue;
        } else {
            break;
        }
        continuing {
            let _e175 = i;
            i = (_e175 + 1i);
        }
    }
    let _e177 = sum;
    return _e177;
}

fn main_1() {
    var albedo_1: vec4<f32>;
    var emissive: f32;
    var N_1: vec3<f32>;
    var L_1: vec3<f32>;
    var V_1: vec3<f32>;
    var H_1: vec3<f32>;
    var shininess_1: f32;
    var specular_1: f32;
    var ndotl_1: f32;
    var spec_1: f32;
    var local: f32;
    var lightColor_1: vec3<f32>;
    var ambient: vec3<f32>;
    var lit: vec3<f32>;
    var L2_: vec3<f32>;
    var ndotl2_: f32;
    var H2_: vec3<f32>;
    var spec2_: f32;
    var secCol: vec3<f32>;
    var bounceL: vec3<f32>;
    var hemi: f32;
    var param_6: vec3<f32>;
    var param_7: vec3<f32>;
    var param_8: vec3<f32>;
    var param_9: f32;
    var param_10: f32;

    let _e61 = inColor_1;
    let _e63 = mat.baseColor;
    let _e65 = inLocalPos_1;
    let _e67 = textureSample(baseColorTexture_texture, baseColorTexture_sampler, _e65.xy);
    albedo_1 = ((_e61 * _e63) * _e67);
    let _e71 = mat.materialParams[0u];
    emissive = _e71;
    let _e72 = emissive;
    if (_e72 > 0f) {
        let _e74 = albedo_1;
        let _e76 = emissive;
        let _e78 = (_e74.xyz * (1f + _e76));
        let _e80 = albedo_1[3u];
        outFragColor = vec4<f32>(_e78.x, _e78.y, _e78.z, _e80);
        return;
    }
    let _e85 = inWorldNormal_1;
    N_1 = normalize(_e85);
    let _e88 = scene.lightPosIntensity;
    let _e90 = inWorldPos_1;
    L_1 = normalize((_e88.xyz - _e90));
    let _e94 = scene.cameraPosPad;
    let _e96 = inWorldPos_1;
    V_1 = normalize((_e94.xyz - _e96));
    let _e99 = L_1;
    let _e100 = V_1;
    H_1 = normalize((_e99 + _e100));
    let _e105 = mat.materialParams[2u];
    shininess_1 = max(_e105, 1f);
    let _e109 = mat.materialParams[1u];
    specular_1 = _e109;
    let _e110 = N_1;
    let _e111 = L_1;
    ndotl_1 = max(dot(_e110, _e111), 0f);
    let _e114 = ndotl_1;
    if (_e114 > 0f) {
        let _e116 = N_1;
        let _e117 = H_1;
        let _e120 = shininess_1;
        let _e122 = specular_1;
        local = (pow(max(dot(_e116, _e117), 0f), _e120) * _e122);
    } else {
        local = 0f;
    }
    let _e124 = local;
    spec_1 = _e124;
    let _e126 = scene.lightColorTime;
    let _e130 = scene.lightPosIntensity[3u];
    lightColor_1 = (_e126.xyz * _e130);
    let _e133 = scene.ambientColorIntensity;
    let _e137 = scene.ambientColorIntensity[3u];
    ambient = (_e133.xyz * _e137);
    let _e139 = albedo_1;
    let _e141 = ambient;
    let _e142 = lightColor_1;
    let _e143 = ndotl_1;
    let _e147 = lightColor_1;
    let _e148 = spec_1;
    lit = ((_e139.xyz * (_e141 + (_e142 * _e143))) + (_e147 * _e148));
    let _e153 = scene.secondaryPosIntensity[3u];
    if (_e153 > 0.0001f) {
        let _e156 = scene.secondaryPosIntensity;
        let _e158 = inWorldPos_1;
        L2_ = normalize((_e156.xyz - _e158));
        let _e161 = N_1;
        let _e162 = L2_;
        ndotl2_ = max(dot(_e161, _e162), 0f);
        let _e165 = ndotl2_;
        if (_e165 > 0f) {
            let _e167 = L2_;
            let _e168 = V_1;
            H2_ = normalize((_e167 + _e168));
            let _e171 = N_1;
            let _e172 = H2_;
            let _e175 = shininess_1;
            let _e177 = specular_1;
            spec2_ = (pow(max(dot(_e171, _e172), 0f), _e175) * _e177);
            let _e180 = scene.secondaryColorPad;
            let _e184 = scene.secondaryPosIntensity[3u];
            secCol = (_e180.xyz * _e184);
            let _e186 = albedo_1;
            let _e188 = secCol;
            let _e189 = ndotl2_;
            let _e192 = secCol;
            let _e193 = spec2_;
            let _e196 = lit;
            lit = (_e196 + ((_e186.xyz * (_e188 * _e189)) + (_e192 * _e193)));
        }
    }
    let _e200 = scene.skyBounceDirIntensity[3u];
    if (_e200 > 0.0001f) {
        let _e203 = scene.skyBounceDirIntensity;
        bounceL = normalize(-(_e203.xyz));
        let _e207 = N_1;
        let _e208 = bounceL;
        hemi = (0.35f + (0.65f * max(dot(_e207, _e208), 0f)));
        let _e213 = albedo_1;
        let _e216 = scene.skyBounceColorPad;
        let _e221 = scene.skyBounceDirIntensity[3u];
        let _e222 = hemi;
        let _e225 = lit;
        lit = (_e225 + ((_e213.xyz * _e216.xyz) * (_e221 * _e222)));
    }
    let _e227 = N_1;
    param_6 = _e227;
    let _e228 = V_1;
    param_7 = _e228;
    let _e229 = albedo_1;
    param_8 = _e229.xyz;
    let _e231 = specular_1;
    param_9 = _e231;
    let _e232 = shininess_1;
    param_10 = _e232;
    let _e233 = evalDynamicLights_u0028_vf3_u003b_vf3_u003b_vf3_u003b_f1_u003b_f1_u003b((&param_6), (&param_7), (&param_8), (&param_9), (&param_10));
    let _e234 = lit;
    lit = (_e234 + _e233);
    let _e236 = lit;
    let _e238 = albedo_1[3u];
    outFragColor = vec4<f32>(_e236.x, _e236.y, _e236.z, _e238);
    return;
}

@fragment
fn main(@location(0) inWorldPos: vec3<f32>, @location(3) inColor: vec4<f32>, @location(2) inLocalPos: vec3<f32>, @location(1) inWorldNormal: vec3<f32>) -> @location(0) vec4<f32> {
    inWorldPos_1 = inWorldPos;
    inColor_1 = inColor;
    inLocalPos_1 = inLocalPos;
    inWorldNormal_1 = inWorldNormal;
    main_1();
    let _e9 = outFragColor;
    return _e9;
}
