diagnostic(off, derivative_uniformity);
struct ScreenBlurParams {
    texelSizeX: f32,
    texelSizeY: f32,
    blurAmount: f32,
    fadeAlpha: f32,
}

var<private> inUV_1: vec2<f32>;
@group(3) @binding(0)
var<uniform> params: ScreenBlurParams;
@group(2) @binding(0)
var u_texture_texture: texture_2d<f32>;
@group(2) @binding(1)
var u_texture_sampler: sampler;
var<private> outFragColor: vec4<f32>;

fn main_1() {
    var uv: vec2<f32>;
    var texelSize: vec2<f32>;
    var blurAmount: f32;
    var sum: vec3<f32>;
    var radius: f32;
    var i: i32;
    var t: f32;
    var r: f32;
    var theta: f32;
    var offset: vec2<f32>;
    var sampleUv: vec2<f32>;
    var fade: f32;
    var d: vec2<f32>;
    var vignette: f32;
    var darken: f32;

    let _e43 = inUV_1;
    uv = _e43;
    let _e45 = params.texelSizeX;
    let _e47 = params.texelSizeY;
    texelSize = vec2<f32>(_e45, _e47);
    let _e50 = params.blurAmount;
    blurAmount = _e50;
    let _e51 = blurAmount;
    if (_e51 <= 0.001f) {
        let _e53 = uv;
        let _e54 = textureSample(u_texture_texture, u_texture_sampler, _e53);
        sum = _e54.xyz;
    } else {
        let _e56 = blurAmount;
        radius = (_e56 * 14f);
        let _e58 = uv;
        let _e59 = textureSample(u_texture_texture, u_texture_sampler, _e58);
        sum = (_e59.xyz * 0.2f);
        i = 0i;
        loop {
            let _e62 = i;
            if (_e62 < 12i) {
                let _e64 = i;
                t = ((f32(_e64) + 0.5f) / 12f);
                let _e68 = t;
                let _e70 = radius;
                r = (sqrt(_e68) * _e70);
                let _e72 = i;
                theta = (f32(_e72) * 2.3999631f);
                let _e75 = theta;
                let _e77 = theta;
                let _e80 = r;
                let _e82 = texelSize;
                offset = ((vec2<f32>(cos(_e75), sin(_e77)) * _e80) * _e82);
                let _e84 = uv;
                let _e85 = offset;
                sampleUv = clamp((_e84 + _e85), vec2<f32>(0.001f, 0.001f), vec2<f32>(0.999f, 0.999f));
                let _e88 = sampleUv;
                let _e89 = textureSample(u_texture_texture, u_texture_sampler, _e88);
                let _e92 = sum;
                sum = (_e92 + (_e89.xyz * 0.06666667f));
                continue;
            } else {
                break;
            }
            continuing {
                let _e94 = i;
                i = (_e94 + 1i);
            }
        }
    }
    let _e97 = params.fadeAlpha;
    fade = clamp(_e97, 0f, 1f);
    let _e99 = fade;
    if (_e99 > 0.001f) {
        let _e101 = uv;
        d = (_e101 - vec2<f32>(0.5f, 0.5f));
        let _e103 = d;
        let _e104 = d;
        vignette = smoothstep(0.15f, 0.95f, (dot(_e103, _e104) * 2.8f));
        let _e108 = fade;
        let _e109 = vignette;
        darken = (_e108 * (0.55f + (0.45f * _e109)));
        let _e113 = darken;
        let _e115 = sum;
        sum = (_e115 * (1f - _e113));
    }
    let _e117 = sum;
    outFragColor = vec4<f32>(_e117.x, _e117.y, _e117.z, 1f);
    return;
}

@fragment
fn main(@location(0) inUV: vec2<f32>) -> @location(0) vec4<f32> {
    inUV_1 = inUV;
    main_1();
    let _e3 = outFragColor;
    return _e3;
}
