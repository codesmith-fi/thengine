diagnostic(off, derivative_uniformity);
struct BlurParams {
    texelSize: vec2<f32>,
    direction: vec2<f32>,
    spread: f32,
    _pad0_: f32,
    _pad1_: f32,
    _pad2_: f32,
}

@group(3) @binding(0)
var<uniform> params: BlurParams;
@group(2) @binding(0)
var srcTex_texture: texture_2d<f32>;
@group(2) @binding(1)
var srcTex_sampler: sampler;
var<private> inUV_1: vec2<f32>;
var<private> outFragColor: vec4<f32>;

fn main_1() {
    var step_: vec2<f32>;
    var color: vec3<f32>;
    var i: i32;
    var offset: vec2<f32>;
    var indexable: array<f32, 5>;
    var indexable_1: array<f32, 5>;

    let _e24 = params.texelSize;
    let _e26 = params.direction;
    let _e29 = params.spread;
    step_ = ((_e24 * _e26) * _e29);
    let _e31 = inUV_1;
    let _e32 = textureSample(srcTex_texture, srcTex_sampler, _e31);
    color = (_e32.xyz * 0.227027f);
    i = 1i;
    loop {
        let _e35 = i;
        if (_e35 < 5i) {
            let _e37 = step_;
            let _e38 = i;
            offset = (_e37 * f32(_e38));
            let _e41 = inUV_1;
            let _e42 = offset;
            let _e44 = textureSample(srcTex_texture, srcTex_sampler, (_e41 + _e42));
            let _e46 = i;
            indexable = array<f32, 5>(0.227027f, 0.1945946f, 0.1216216f, 0.054054f, 0.016216f);
            let _e48 = indexable[_e46];
            let _e50 = color;
            color = (_e50 + (_e44.xyz * _e48));
            let _e52 = inUV_1;
            let _e53 = offset;
            let _e55 = textureSample(srcTex_texture, srcTex_sampler, (_e52 - _e53));
            let _e57 = i;
            indexable_1 = array<f32, 5>(0.227027f, 0.1945946f, 0.1216216f, 0.054054f, 0.016216f);
            let _e59 = indexable_1[_e57];
            let _e61 = color;
            color = (_e61 + (_e55.xyz * _e59));
            continue;
        } else {
            break;
        }
        continuing {
            let _e63 = i;
            i = (_e63 + 1i);
        }
    }
    let _e65 = color;
    outFragColor = vec4<f32>(_e65.x, _e65.y, _e65.z, 1f);
    return;
}

@fragment
fn main(@location(0) inUV: vec2<f32>) -> @location(0) vec4<f32> {
    inUV_1 = inUV;
    main_1();
    let _e3 = outFragColor;
    return _e3;
}
