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

var<private> inWorldNormal_1: vec3<f32>;
@group(3) @binding(0)
var<uniform> scene: SceneFragmentUBO;
var<private> inWorldPos_1: vec3<f32>;
@group(3) @binding(1)
var<uniform> mat: MaterialFragmentUBO;
var<private> outFragColor: vec4<f32>;
var<private> inLocalPos_1: vec3<f32>;
var<private> inColor_1: vec4<f32>;

fn main_1() {
    var N: vec3<f32>;
    var V: vec3<f32>;
    var L: vec3<f32>;
    var ndotv: f32;
    var ndotl: f32;
    var outerFade: f32;
    var fresnel: f32;
    var limbProfile: f32;
    var cosTheta: f32;
    var mieForward: f32;
    var dayMask: f32;
    var terminatorGlow: f32;
    var atmoBase: vec3<f32>;
    var warmRim: vec3<f32>;
    var scatterCol: vec3<f32>;
    var intensity: f32;
    var finalCol: vec3<f32>;
    var alpha: f32;

    let _e49 = inWorldNormal_1;
    N = normalize(_e49);
    let _e52 = scene.cameraPosPad;
    let _e54 = inWorldPos_1;
    V = normalize((_e52.xyz - _e54));
    let _e58 = scene.lightPosIntensity;
    let _e60 = inWorldPos_1;
    L = normalize((_e58.xyz - _e60));
    let _e63 = N;
    let _e64 = V;
    ndotv = max(dot(_e63, _e64), 0f);
    let _e67 = N;
    let _e68 = L;
    ndotl = dot(_e67, _e68);
    let _e70 = ndotv;
    outerFade = smoothstep(0f, 0.39f, _e70);
    let _e72 = ndotv;
    fresnel = pow((1f - _e72), 2.3f);
    let _e75 = fresnel;
    let _e76 = outerFade;
    limbProfile = ((_e75 * _e76) * 2.6f);
    let _e79 = V;
    let _e81 = L;
    cosTheta = dot(-(_e79), _e81);
    let _e83 = cosTheta;
    mieForward = (pow(max(_e83, 0f), 5f) * 0.45f);
    let _e87 = ndotl;
    dayMask = smoothstep(-0.22f, 0.34f, _e87);
    let _e89 = ndotl;
    let _e91 = ndotl;
    terminatorGlow = (smoothstep(-0.24f, 0.04f, _e89) * (1f - smoothstep(0.04f, 0.32f, _e91)));
    let _e96 = mat.baseColor;
    atmoBase = _e96.xyz;
    let _e98 = atmoBase;
    warmRim = mix(_e98, vec3<f32>(1f, 0.54f, 0.22f), vec3(0.55f));
    let _e101 = atmoBase;
    let _e102 = warmRim;
    let _e103 = terminatorGlow;
    scatterCol = mix(_e101, _e102, vec3((_e103 * 0.65f)));
    let _e107 = limbProfile;
    let _e108 = dayMask;
    let _e109 = mieForward;
    let _e112 = terminatorGlow;
    let _e118 = mat.materialParams[0u];
    intensity = ((_e107 * ((_e108 * (1f + _e109)) + (_e112 * 0.38f))) * max(_e118, 0.5f));
    let _e121 = scatterCol;
    let _e123 = scene.lightColorTime;
    let _e126 = intensity;
    finalCol = ((_e121 * _e123.xyz) * _e126);
    let _e128 = intensity;
    let _e131 = mat.baseColor[3u];
    alpha = clamp((_e128 * _e131), 0f, 1f);
    let _e134 = finalCol;
    let _e135 = alpha;
    outFragColor = vec4<f32>(_e134.x, _e134.y, _e134.z, _e135);
    return;
}

@fragment
fn main(@location(1) inWorldNormal: vec3<f32>, @location(0) inWorldPos: vec3<f32>, @location(2) inLocalPos: vec3<f32>, @location(3) inColor: vec4<f32>) -> @location(0) vec4<f32> {
    inWorldNormal_1 = inWorldNormal;
    inWorldPos_1 = inWorldPos;
    inLocalPos_1 = inLocalPos;
    inColor_1 = inColor;
    main_1();
    let _e9 = outFragColor;
    return _e9;
}
