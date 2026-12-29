diagnostic(off, derivative_uniformity);
@group(2) @binding(0)
var u_field_texture: texture_2d<f32>;
@group(2) @binding(1)
var u_field_sampler: sampler;
var<private> inUV_1: vec2<f32>;
var<private> outColor: vec4<f32>;

fn main_1() {
    var v: f32;
    var body: f32;
    var skin: f32;
    var depth: f32;
    var color: vec3<f32>;

    let _e29 = inUV_1;
    let _e30 = textureSample(u_field_texture, u_field_sampler, _e29);
    v = _e30.x;
    let _e32 = v;
    body = smoothstep(0.37f, 0.47f, _e32);
    let _e34 = body;
    if (_e34 <= 0f) {
        discard;
    }
    let _e36 = v;
    skin = (1f - smoothstep(0.47f, 0.7f, _e36));
    let _e39 = v;
    depth = smoothstep(0.42f, 0.7f, _e39);
    let _e41 = depth;
    color = mix(vec3<f32>(0.1f, 0.4f, 0.9f), vec3<f32>(0.02f, 0.17f, 0.55f), vec3(_e41));
    let _e44 = color;
    let _e45 = skin;
    color = mix(_e44, vec3<f32>(0.45f, 0.85f, 1f), vec3(_e45));
    let _e48 = color;
    let _e49 = body;
    let _e50 = skin;
    outColor = vec4<f32>(_e48.x, _e48.y, _e48.z, (_e49 * mix(0.72f, 0.95f, _e50)));
    return;
}

@fragment
fn main(@location(0) inUV: vec2<f32>) -> @location(0) vec4<f32> {
    inUV_1 = inUV;
    main_1();
    let _e3 = outColor;
    return _e3;
}
