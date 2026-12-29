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
var<private> outFragColor: vec4<f32>;
var<private> inWorldNormal_1: vec3<f32>;
var<private> inLocalPos_1: vec3<f32>;

fn coneFactor_u0028_f1_u003b_f1_u003b_f1_u003b(cosTheta: ptr<function, f32>, cosInner: ptr<function, f32>, cosOuter: ptr<function, f32>) -> f32 {
    var x: f32;

    let _e37 = (*cosTheta);
    let _e38 = (*cosInner);
    if (_e37 >= _e38) {
        return 1f;
    }
    let _e40 = (*cosTheta);
    let _e41 = (*cosOuter);
    if (_e40 <= _e41) {
        return 0f;
    }
    let _e43 = (*cosTheta);
    let _e44 = (*cosOuter);
    let _e46 = (*cosInner);
    let _e47 = (*cosOuter);
    x = ((_e43 - _e44) / max((_e46 - _e47), 0.00001f));
    let _e51 = x;
    let _e52 = x;
    let _e54 = x;
    return ((_e51 * _e52) * (3f - (2f * _e54)));
}

fn distAtten_u0028_f1_u003b_f1_u003b_f1_u003b(dist: ptr<function, f32>, range: ptr<function, f32>, attenuation: ptr<function, f32>) -> f32 {
    var t: f32;
    var fall: f32;
    var a: f32;

    let _e39 = (*range);
    if (_e39 < 0.0001f) {
        return 0f;
    }
    let _e41 = (*dist);
    let _e42 = (*range);
    t = (_e41 / _e42);
    let _e44 = t;
    if (_e44 >= 1f) {
        return 0f;
    }
    let _e46 = t;
    fall = (1f - _e46);
    let _e48 = fall;
    let _e49 = fall;
    a = (_e48 * _e49);
    let _e51 = (*attenuation);
    if (_e51 > 1f) {
        let _e53 = fall;
        let _e54 = a;
        a = (_e54 * _e53);
    }
    let _e56 = (*attenuation);
    if (_e56 > 2f) {
        let _e58 = fall;
        let _e59 = a;
        a = (_e59 * _e58);
    }
    let _e61 = a;
    return _e61;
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
    let _e60 = scene.lightMeta[0u];
    count = clamp(i32((_e60 + 0.5f)), 0i, 8i);
    i = 0i;
    loop {
        let _e64 = i;
        let _e65 = count;
        if (_e64 < _e65) {
            let _e67 = i;
            let _e70 = scene.lights[_e67];
            L.posDirIntensity = _e70.posDirIntensity;
            L.colorRange = _e70.colorRange;
            L.dirAtten = _e70.dirAtten;
            L.coneType = _e70.coneType;
            let _e81 = L.coneType[3u];
            if (_e81 < 0.5f) {
                continue;
            }
            let _e85 = L.coneType[2u];
            typeId = _e85;
            let _e87 = L.colorRange;
            let _e91 = L.posDirIntensity[3u];
            lightColor = (_e87.xyz * _e91);
            atten = 1f;
            let _e93 = typeId;
            if (_e93 < 0.5f) {
                let _e96 = L.posDirIntensity;
                ldir = normalize(-(_e96.xyz));
            } else {
                let _e101 = L.posDirIntensity;
                let _e103 = inWorldPos_1;
                toLight = (_e101.xyz - _e103);
                let _e105 = toLight;
                dist_1 = length(_e105);
                let _e107 = dist_1;
                if (_e107 < 0.00001f) {
                    continue;
                }
                let _e109 = toLight;
                let _e110 = dist_1;
                ldir = (_e109 / vec3(_e110));
                let _e113 = dist_1;
                param = _e113;
                let _e116 = L.colorRange[3u];
                param_1 = _e116;
                let _e119 = L.dirAtten[3u];
                param_2 = _e119;
                let _e120 = distAtten_u0028_f1_u003b_f1_u003b_f1_u003b((&param), (&param_1), (&param_2));
                atten = _e120;
                let _e121 = typeId;
                if (_e121 > 1.5f) {
                    let _e123 = ldir;
                    let _e126 = L.dirAtten;
                    cosTheta_1 = dot(-(_e123), normalize(_e126.xyz));
                    let _e130 = cosTheta_1;
                    param_3 = _e130;
                    let _e133 = L.coneType[0u];
                    param_4 = _e133;
                    let _e136 = L.coneType[1u];
                    param_5 = _e136;
                    let _e137 = coneFactor_u0028_f1_u003b_f1_u003b_f1_u003b((&param_3), (&param_4), (&param_5));
                    let _e138 = atten;
                    atten = (_e138 * _e137);
                }
            }
            let _e140 = atten;
            if (_e140 <= 0.00001f) {
                continue;
            }
            let _e142 = (*N);
            let _e143 = ldir;
            ndotl = max(dot(_e142, _e143), 0f);
            spec = 0f;
            let _e146 = ndotl;
            if (_e146 > 0f) {
                let _e148 = ldir;
                let _e149 = (*V);
                H = normalize((_e148 + _e149));
                let _e152 = (*N);
                let _e153 = H;
                let _e156 = (*shininess);
                let _e159 = (*specular);
                spec = (pow(max(dot(_e152, _e153), 0f), max(_e156, 1f)) * _e159);
            }
            let _e161 = (*albedo);
            let _e162 = ndotl;
            let _e164 = spec;
            let _e167 = lightColor;
            let _e169 = atten;
            let _e171 = sum;
            sum = (_e171 + ((((_e161 * _e162) + vec3(_e164)) * _e167) * _e169));
            continue;
        } else {
            break;
        }
        continuing {
            let _e173 = i;
            i = (_e173 + 1i);
        }
    }
    let _e175 = sum;
    return _e175;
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

    let _e59 = inColor_1;
    let _e61 = mat.baseColor;
    albedo_1 = (_e59 * _e61);
    let _e65 = mat.materialParams[0u];
    emissive = _e65;
    let _e66 = emissive;
    if (_e66 > 0f) {
        let _e68 = albedo_1;
        let _e70 = emissive;
        let _e72 = (_e68.xyz * (1f + _e70));
        let _e74 = albedo_1[3u];
        outFragColor = vec4<f32>(_e72.x, _e72.y, _e72.z, _e74);
        return;
    }
    let _e79 = inWorldNormal_1;
    N_1 = normalize(_e79);
    let _e82 = scene.lightPosIntensity;
    let _e84 = inWorldPos_1;
    L_1 = normalize((_e82.xyz - _e84));
    let _e88 = scene.cameraPosPad;
    let _e90 = inWorldPos_1;
    V_1 = normalize((_e88.xyz - _e90));
    let _e93 = L_1;
    let _e94 = V_1;
    H_1 = normalize((_e93 + _e94));
    let _e99 = mat.materialParams[2u];
    shininess_1 = max(_e99, 1f);
    let _e103 = mat.materialParams[1u];
    specular_1 = _e103;
    let _e104 = N_1;
    let _e105 = L_1;
    ndotl_1 = max(dot(_e104, _e105), 0f);
    let _e108 = ndotl_1;
    if (_e108 > 0f) {
        let _e110 = N_1;
        let _e111 = H_1;
        let _e114 = shininess_1;
        let _e116 = specular_1;
        local = (pow(max(dot(_e110, _e111), 0f), _e114) * _e116);
    } else {
        local = 0f;
    }
    let _e118 = local;
    spec_1 = _e118;
    let _e120 = scene.lightColorTime;
    let _e124 = scene.lightPosIntensity[3u];
    lightColor_1 = (_e120.xyz * _e124);
    let _e127 = scene.ambientColorIntensity;
    let _e131 = scene.ambientColorIntensity[3u];
    ambient = (_e127.xyz * _e131);
    let _e133 = albedo_1;
    let _e135 = ambient;
    let _e136 = lightColor_1;
    let _e137 = ndotl_1;
    let _e141 = lightColor_1;
    let _e142 = spec_1;
    lit = ((_e133.xyz * (_e135 + (_e136 * _e137))) + (_e141 * _e142));
    let _e147 = scene.secondaryPosIntensity[3u];
    if (_e147 > 0.0001f) {
        let _e150 = scene.secondaryPosIntensity;
        let _e152 = inWorldPos_1;
        L2_ = normalize((_e150.xyz - _e152));
        let _e155 = N_1;
        let _e156 = L2_;
        ndotl2_ = max(dot(_e155, _e156), 0f);
        let _e159 = ndotl2_;
        if (_e159 > 0f) {
            let _e161 = L2_;
            let _e162 = V_1;
            H2_ = normalize((_e161 + _e162));
            let _e165 = N_1;
            let _e166 = H2_;
            let _e169 = shininess_1;
            let _e171 = specular_1;
            spec2_ = (pow(max(dot(_e165, _e166), 0f), _e169) * _e171);
            let _e174 = scene.secondaryColorPad;
            let _e178 = scene.secondaryPosIntensity[3u];
            secCol = (_e174.xyz * _e178);
            let _e180 = albedo_1;
            let _e182 = secCol;
            let _e183 = ndotl2_;
            let _e186 = secCol;
            let _e187 = spec2_;
            let _e190 = lit;
            lit = (_e190 + ((_e180.xyz * (_e182 * _e183)) + (_e186 * _e187)));
        }
    }
    let _e194 = scene.skyBounceDirIntensity[3u];
    if (_e194 > 0.0001f) {
        let _e197 = scene.skyBounceDirIntensity;
        bounceL = normalize(-(_e197.xyz));
        let _e201 = N_1;
        let _e202 = bounceL;
        hemi = (0.35f + (0.65f * max(dot(_e201, _e202), 0f)));
        let _e207 = albedo_1;
        let _e210 = scene.skyBounceColorPad;
        let _e215 = scene.skyBounceDirIntensity[3u];
        let _e216 = hemi;
        let _e219 = lit;
        lit = (_e219 + ((_e207.xyz * _e210.xyz) * (_e215 * _e216)));
    }
    let _e221 = N_1;
    param_6 = _e221;
    let _e222 = V_1;
    param_7 = _e222;
    let _e223 = albedo_1;
    param_8 = _e223.xyz;
    let _e225 = specular_1;
    param_9 = _e225;
    let _e226 = shininess_1;
    param_10 = _e226;
    let _e227 = evalDynamicLights_u0028_vf3_u003b_vf3_u003b_vf3_u003b_f1_u003b_f1_u003b((&param_6), (&param_7), (&param_8), (&param_9), (&param_10));
    let _e228 = lit;
    lit = (_e228 + _e227);
    let _e230 = lit;
    let _e232 = albedo_1[3u];
    outFragColor = vec4<f32>(_e230.x, _e230.y, _e230.z, _e232);
    return;
}

@fragment
fn main(@location(0) inWorldPos: vec3<f32>, @location(3) inColor: vec4<f32>, @location(1) inWorldNormal: vec3<f32>, @location(2) inLocalPos: vec3<f32>) -> @location(0) vec4<f32> {
    inWorldPos_1 = inWorldPos;
    inColor_1 = inColor;
    inWorldNormal_1 = inWorldNormal;
    inLocalPos_1 = inLocalPos;
    main_1();
    let _e9 = outFragColor;
    return _e9;
}
