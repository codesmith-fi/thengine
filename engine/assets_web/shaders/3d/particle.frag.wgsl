diagnostic(off, derivative_uniformity);
struct MaterialFragmentUBO {
    baseColor: vec4<f32>,
    materialParams: vec4<f32>,
}

struct SceneFragmentUBO {
    lightPosIntensity: vec4<f32>,
    lightColorTime: vec4<f32>,
    ambientColorIntensity: vec4<f32>,
    cameraPosPad: vec4<f32>,
}

var<private> inLocalPos_1: vec3<f32>;
var<private> inWorldPos_1: vec3<f32>;
var<private> inColor_1: vec4<f32>;
@group(3) @binding(1)
var<uniform> mat: MaterialFragmentUBO;
var<private> outFragColor: vec4<f32>;
var<private> inWorldNormal_1: vec3<f32>;
@group(3) @binding(0)
var<uniform> scene: SceneFragmentUBO;

fn main_1() {
    var radial: f32;
    var soft: f32;
    var viewDist: f32;
    var nearFade: f32;
    var angProxy: f32;
    var ndcFade: f32;
    var local: f32;
    var gate: f32;
    var rgb: vec3<f32>;
    var alpha: f32;
    var emissive: f32;

    let _e31 = inLocalPos_1;
    radial = clamp((1f - length(_e31.xy)), 0f, 1f);
    let _e36 = radial;
    let _e37 = radial;
    let _e39 = radial;
    soft = ((_e36 * _e37) * (3f - (2f * _e39)));
    let _e43 = inWorldPos_1;
    viewDist = length(_e43);
    let _e45 = viewDist;
    nearFade = smoothstep(4f, 18f, _e45);
    let _e47 = inLocalPos_1;
    let _e50 = viewDist;
    angProxy = (length(_e47.xy) / max(_e50, 0.25f));
    let _e53 = angProxy;
    if (_e53 > 0.045f) {
        let _e55 = angProxy;
        let _e57 = angProxy;
        local = ((0.045f / _e55) * (0.045f / _e57));
    } else {
        local = 1f;
    }
    let _e60 = local;
    ndcFade = _e60;
    let _e61 = nearFade;
    let _e62 = ndcFade;
    gate = (_e61 * _e62);
    let _e64 = gate;
    if (_e64 < 0.01f) {
        discard;
    }
    let _e66 = inColor_1;
    let _e69 = mat.baseColor;
    rgb = (_e66.xyz * _e69.xyz);
    let _e73 = inColor_1[3u];
    let _e76 = mat.baseColor[3u];
    let _e78 = soft;
    let _e80 = gate;
    alpha = (((_e73 * _e76) * _e78) * _e80);
    let _e84 = mat.materialParams[0u];
    emissive = _e84;
    let _e85 = rgb;
    let _e86 = emissive;
    let _e89 = gate;
    let _e90 = ((_e85 * (1f + _e86)) * _e89);
    let _e91 = alpha;
    outFragColor = vec4<f32>(_e90.x, _e90.y, _e90.z, _e91);
    let _e97 = outFragColor[3u];
    if (_e97 < 0.01f) {
        discard;
    }
    return;
}

@fragment
fn main(@location(2) inLocalPos: vec3<f32>, @location(0) inWorldPos: vec3<f32>, @location(3) inColor: vec4<f32>, @location(1) inWorldNormal: vec3<f32>) -> @location(0) vec4<f32> {
    inLocalPos_1 = inLocalPos;
    inWorldPos_1 = inWorldPos;
    inColor_1 = inColor;
    inWorldNormal_1 = inWorldNormal;
    main_1();
    let _e9 = outFragColor;
    return _e9;
}
