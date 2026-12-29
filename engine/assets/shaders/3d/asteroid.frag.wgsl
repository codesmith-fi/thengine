diagnostic(off, derivative_uniformity);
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

var<private> inLocalPos_1: vec3<f32>;
var<private> inWorldNormal_1: vec3<f32>;
@group(3) @binding(0)
var<uniform> scene: SceneFragmentUBO;
var<private> inWorldPos_1: vec3<f32>;
@group(3) @binding(1)
var<uniform> mat: MaterialFragmentUBO;
var<private> inColor_1: vec4<f32>;
var<private> outFragColor: vec4<f32>;

fn hash33grad_u0028_vf3_u003b(p: ptr<function, vec3<f32>>) -> vec3<f32> {
    var q: vec3<u32>;
    var v: vec3<f32>;

    let _e62 = (*p);
    q = (bitcast<vec3<u32>>(vec3<i32>(floor(_e62))) * vec3<u32>(1597334673u, 3812015801u, 2798796415u));
    let _e68 = q[0u];
    let _e70 = q[1u];
    let _e73 = q[2u];
    q = (vec3(((_e68 ^ _e70) ^ _e73)) * vec3<u32>(1597334673u, 3812015801u, 2798796415u));
    let _e77 = q;
    v = (((vec3<f32>(_e77) * 0.00000000023283064f) * 2f) - vec3(1f));
    let _e83 = v;
    return normalize((_e83 + vec3<f32>(0.00001f, 0.00001f, 0.00001f)));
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

    let _e85 = (*p_1);
    i = floor(_e85);
    let _e87 = (*p_1);
    f = fract(_e87);
    let _e89 = f;
    let _e90 = f;
    let _e92 = f;
    let _e94 = f;
    let _e95 = f;
    u = (((_e89 * _e90) * _e92) * ((_e94 * ((_e95 * 6f) - vec3(15f))) + vec3(10f)));
    let _e103 = i;
    param = (_e103 + vec3<f32>(0f, 0f, 0f));
    let _e105 = hash33grad_u0028_vf3_u003b((&param));
    let _e106 = f;
    n000_ = dot(_e105, (_e106 - vec3<f32>(0f, 0f, 0f)));
    let _e109 = i;
    param_1 = (_e109 + vec3<f32>(1f, 0f, 0f));
    let _e111 = hash33grad_u0028_vf3_u003b((&param_1));
    let _e112 = f;
    n100_ = dot(_e111, (_e112 - vec3<f32>(1f, 0f, 0f)));
    let _e115 = i;
    param_2 = (_e115 + vec3<f32>(0f, 1f, 0f));
    let _e117 = hash33grad_u0028_vf3_u003b((&param_2));
    let _e118 = f;
    n010_ = dot(_e117, (_e118 - vec3<f32>(0f, 1f, 0f)));
    let _e121 = i;
    param_3 = (_e121 + vec3<f32>(1f, 1f, 0f));
    let _e123 = hash33grad_u0028_vf3_u003b((&param_3));
    let _e124 = f;
    n110_ = dot(_e123, (_e124 - vec3<f32>(1f, 1f, 0f)));
    let _e127 = i;
    param_4 = (_e127 + vec3<f32>(0f, 0f, 1f));
    let _e129 = hash33grad_u0028_vf3_u003b((&param_4));
    let _e130 = f;
    n001_ = dot(_e129, (_e130 - vec3<f32>(0f, 0f, 1f)));
    let _e133 = i;
    param_5 = (_e133 + vec3<f32>(1f, 0f, 1f));
    let _e135 = hash33grad_u0028_vf3_u003b((&param_5));
    let _e136 = f;
    n101_ = dot(_e135, (_e136 - vec3<f32>(1f, 0f, 1f)));
    let _e139 = i;
    param_6 = (_e139 + vec3<f32>(0f, 1f, 1f));
    let _e141 = hash33grad_u0028_vf3_u003b((&param_6));
    let _e142 = f;
    n011_ = dot(_e141, (_e142 - vec3<f32>(0f, 1f, 1f)));
    let _e145 = i;
    param_7 = (_e145 + vec3<f32>(1f, 1f, 1f));
    let _e147 = hash33grad_u0028_vf3_u003b((&param_7));
    let _e148 = f;
    n111_ = dot(_e147, (_e148 - vec3<f32>(1f, 1f, 1f)));
    let _e151 = n000_;
    let _e152 = n100_;
    let _e154 = u[0u];
    nx00_ = mix(_e151, _e152, _e154);
    let _e156 = n010_;
    let _e157 = n110_;
    let _e159 = u[0u];
    nx10_ = mix(_e156, _e157, _e159);
    let _e161 = n001_;
    let _e162 = n101_;
    let _e164 = u[0u];
    nx01_ = mix(_e161, _e162, _e164);
    let _e166 = n011_;
    let _e167 = n111_;
    let _e169 = u[0u];
    nx11_ = mix(_e166, _e167, _e169);
    let _e171 = nx00_;
    let _e172 = nx10_;
    let _e174 = u[1u];
    nxy0_ = mix(_e171, _e172, _e174);
    let _e176 = nx01_;
    let _e177 = nx11_;
    let _e179 = u[1u];
    nxy1_ = mix(_e176, _e177, _e179);
    let _e181 = nxy0_;
    let _e182 = nxy1_;
    let _e184 = u[2u];
    return ((mix(_e181, _e182, _e184) * 0.5f) + 0.5f);
}

fn main_1() {
    var p_2: vec3<f32>;
    var rock: f32;
    var param_8: vec3<f32>;
    var param_9: vec3<f32>;
    var param_10: vec3<f32>;
    var N: vec3<f32>;
    var L: vec3<f32>;
    var V: vec3<f32>;
    var H: vec3<f32>;
    var ndotl: f32;
    var spec: f32;
    var metalMask: f32;
    var albedo: vec3<f32>;
    var starLight: vec3<f32>;
    var ambient: vec3<f32>;
    var finalCol: vec3<f32>;

    let _e75 = inLocalPos_1;
    p_2 = (_e75 * 4.5f);
    let _e77 = p_2;
    param_8 = _e77;
    let _e78 = perlin3D_u0028_vf3_u003b((&param_8));
    let _e80 = p_2;
    param_9 = ((_e80 * 2.15f) + vec3<f32>(4.1f, -2.7f, 6.3f));
    let _e83 = perlin3D_u0028_vf3_u003b((&param_9));
    let _e86 = p_2;
    param_10 = ((_e86 * 4.4f) + vec3<f32>(-7.2f, 5.1f, -3.9f));
    let _e89 = perlin3D_u0028_vf3_u003b((&param_10));
    rock = (((0.55f * _e78) + (0.3f * _e83)) + (0.15f * _e89));
    let _e92 = inWorldNormal_1;
    N = normalize(_e92);
    let _e95 = scene.lightPosIntensity;
    let _e97 = inWorldPos_1;
    L = normalize((_e95.xyz - _e97));
    let _e101 = scene.cameraPosPad;
    let _e103 = inWorldPos_1;
    V = normalize((_e101.xyz - _e103));
    let _e106 = L;
    let _e107 = V;
    H = normalize((_e106 + _e107));
    let _e110 = N;
    let _e111 = L;
    ndotl = max(dot(_e110, _e111), 0f);
    spec = 0f;
    let _e114 = ndotl;
    if (_e114 > 0f) {
        let _e116 = rock;
        metalMask = smoothstep(0.58f, 0.82f, _e116);
        let _e118 = N;
        let _e119 = H;
        let _e124 = mat.materialParams[2u];
        let _e129 = mat.materialParams[1u];
        let _e131 = metalMask;
        spec = ((pow(max(dot(_e118, _e119), 0f), max(_e124, 16f)) * _e129) * (0.25f + (0.75f * _e131)));
    }
    let _e135 = inColor_1;
    let _e138 = mat.baseColor;
    let _e141 = rock;
    albedo = ((_e135.xyz * _e138.xyz) * (0.62f + (0.76f * _e141)));
    let _e146 = scene.lightColorTime;
    let _e150 = scene.lightPosIntensity[3u];
    starLight = (_e146.xyz * _e150);
    let _e153 = scene.ambientColorIntensity;
    let _e157 = scene.ambientColorIntensity[3u];
    ambient = ((_e153.xyz * _e157) * 0.12f);
    let _e160 = albedo;
    let _e161 = ambient;
    let _e162 = starLight;
    let _e163 = ndotl;
    let _e167 = starLight;
    let _e168 = spec;
    finalCol = ((_e160 * (_e161 + (_e162 * _e163))) + (_e167 * _e168));
    let _e171 = finalCol;
    outFragColor = vec4<f32>(_e171.x, _e171.y, _e171.z, 1f);
    return;
}

@fragment
fn main(@location(2) inLocalPos: vec3<f32>, @location(1) inWorldNormal: vec3<f32>, @location(0) inWorldPos: vec3<f32>, @location(3) inColor: vec4<f32>) -> @location(0) vec4<f32> {
    inLocalPos_1 = inLocalPos;
    inWorldNormal_1 = inWorldNormal;
    inWorldPos_1 = inWorldPos;
    inColor_1 = inColor;
    main_1();
    let _e9 = outFragColor;
    return _e9;
}
