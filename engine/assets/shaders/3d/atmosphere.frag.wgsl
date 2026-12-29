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
    var dayMask: f32;
    var sunsetBand: f32;
    var rayleighBlue: vec3<f32>;
    var sunsetOrange: vec3<f32>;
    var scatterCol: vec3<f32>;
    var intensity: f32;
    var finalCol: vec3<f32>;
    var alpha: f32;

    let _e47 = inWorldNormal_1;
    N = normalize(_e47);
    let _e50 = scene.cameraPosPad;
    let _e52 = inWorldPos_1;
    V = normalize((_e50.xyz - _e52));
    let _e56 = scene.lightPosIntensity;
    let _e58 = inWorldPos_1;
    L = normalize((_e56.xyz - _e58));
    let _e61 = N;
    let _e62 = V;
    ndotv = max(dot(_e61, _e62), 0f);
    let _e65 = N;
    let _e66 = L;
    ndotl = dot(_e65, _e66);
    let _e68 = ndotv;
    outerFade = smoothstep(0f, 0.46f, _e68);
    let _e70 = ndotv;
    fresnel = pow((1f - _e70), 2.5f);
    let _e73 = fresnel;
    let _e74 = outerFade;
    limbProfile = ((_e73 * _e74) * 2.8f);
    let _e77 = ndotl;
    dayMask = smoothstep(-0.18f, 0.32f, _e77);
    let _e79 = ndotl;
    let _e81 = ndotl;
    sunsetBand = (smoothstep(-0.2f, 0.02f, _e79) * (1f - smoothstep(0.02f, 0.28f, _e81)));
    rayleighBlue = vec3<f32>(0.2f, 0.56f, 1f);
    sunsetOrange = vec3<f32>(1f, 0.38f, 0.1f);
    let _e85 = rayleighBlue;
    let _e86 = sunsetOrange;
    let _e87 = sunsetBand;
    scatterCol = mix(_e85, _e86, vec3((_e87 * 0.72f)));
    let _e91 = limbProfile;
    let _e92 = dayMask;
    let _e93 = sunsetBand;
    let _e99 = mat.materialParams[0u];
    intensity = ((_e91 * (_e92 + (_e93 * 0.45f))) * max(_e99, 0.5f));
    let _e102 = scatterCol;
    let _e104 = mat.baseColor;
    let _e108 = scene.lightColorTime;
    let _e111 = intensity;
    finalCol = (((_e102 * _e104.xyz) * _e108.xyz) * _e111);
    let _e113 = intensity;
    let _e116 = mat.baseColor[3u];
    alpha = clamp((_e113 * _e116), 0f, 1f);
    let _e119 = finalCol;
    let _e120 = alpha;
    outFragColor = vec4<f32>(_e119.x, _e119.y, _e119.z, _e120);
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
