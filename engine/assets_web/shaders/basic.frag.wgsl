diagnostic(off, derivative_uniformity);
struct PointLight {
    position: vec2<f32>,
    radius: f32,
    intensity: f32,
    color: vec4<f32>,
}

struct LightingConstants {
    ambientColor: vec4<f32>,
    ambientIntensity: f32,
    activeLightCount: i32,
    padding1_: array<f32, 2>,
    lights: array<PointLight, 10>,
}

@group(2) @binding(0)
var texSampler_texture: texture_2d<f32>;
@group(2) @binding(1)
var texSampler_sampler: sampler;
var<private> inUV_1: vec2<f32>;
var<private> inColor_1: vec4<f32>;
@group(3) @binding(0)
var<uniform> lighting: LightingConstants;
var<private> outWorldPos_1: vec2<f32>;
var<private> outFragColor: vec4<f32>;

fn main_1() {
    var texColor: vec4<f32>;
    var tintedColor: vec4<f32>;
    var finalLight: vec3<f32>;
    var i: i32;
    var diff: vec2<f32>;
    var dist: f32;
    var atten: f32;

    let _e24 = inUV_1;
    let _e25 = textureSample(texSampler_texture, texSampler_sampler, _e24);
    texColor = _e25;
    let _e26 = texColor;
    let _e27 = inColor_1;
    tintedColor = (_e26 * _e27);
    let _e30 = lighting.ambientColor;
    let _e33 = lighting.ambientIntensity;
    finalLight = (_e30.xyz * _e33);
    i = 0i;
    loop {
        let _e35 = i;
        let _e37 = lighting.activeLightCount;
        if (_e35 < _e37) {
            let _e39 = i;
            let _e43 = lighting.lights[_e39].position;
            let _e44 = outWorldPos_1;
            diff = (_e43 - _e44);
            let _e46 = diff;
            dist = length(_e46);
            let _e48 = dist;
            let _e49 = i;
            let _e53 = lighting.lights[_e49].radius;
            if (_e48 < _e53) {
                let _e55 = dist;
                let _e56 = i;
                let _e60 = lighting.lights[_e56].radius;
                atten = clamp((1f - (_e55 / _e60)), 0f, 1f);
                let _e64 = i;
                let _e68 = lighting.lights[_e64].color;
                let _e70 = i;
                let _e74 = lighting.lights[_e70].intensity;
                let _e76 = atten;
                let _e78 = finalLight;
                finalLight = (_e78 + ((_e68.xyz * _e74) * _e76));
            }
            continue;
        } else {
            break;
        }
        continuing {
            let _e80 = i;
            i = (_e80 + 1i);
        }
    }
    let _e82 = tintedColor;
    let _e84 = finalLight;
    let _e85 = (_e82.xyz * _e84);
    let _e87 = tintedColor[3u];
    outFragColor = vec4<f32>(_e85.x, _e85.y, _e85.z, _e87);
    return;
}

@fragment
fn main(@location(0) inUV: vec2<f32>, @location(1) inColor: vec4<f32>, @location(2) outWorldPos: vec2<f32>) -> @location(0) vec4<f32> {
    inUV_1 = inUV;
    inColor_1 = inColor;
    outWorldPos_1 = outWorldPos;
    main_1();
    let _e7 = outFragColor;
    return _e7;
}
