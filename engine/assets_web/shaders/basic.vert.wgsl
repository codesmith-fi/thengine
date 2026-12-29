diagnostic(off, derivative_uniformity);
struct Constants {
    transform: mat4x4<f32>,
    tint: vec4<f32>,
}

struct gl_PerVertex {
    @builtin(position) gl_Position: vec4<f32>,
    gl_PointSize: f32,
    gl_ClipDistance: array<f32, 1>,
    gl_CullDistance: array<f32, 1>,
}

struct VertexOutput {
    @location(0) member: vec2<f32>,
    @location(1) member_1: vec4<f32>,
    @location(2) member_2: vec2<f32>,
    @builtin(position) gl_Position: vec4<f32>,
}

var<private> outUV: vec2<f32>;
var<private> inUV_1: vec2<f32>;
var<private> outColor: vec4<f32>;
var<private> inColor_1: vec4<f32>;
@group(1) @binding(0)
var<uniform> pc: Constants;
var<private> outWorldPos: vec2<f32>;
var<private> inPos_1: vec2<f32>;
var<private> unnamed: gl_PerVertex = gl_PerVertex(vec4<f32>(0f, 0f, 0f, 1f), 1f, array<f32, 1>(), array<f32, 1>());

fn main_1() {
    let _e13 = inUV_1;
    outUV = _e13;
    let _e14 = inColor_1;
    let _e16 = pc.tint;
    outColor = (_e14 * _e16);
    let _e18 = inPos_1;
    outWorldPos = _e18;
    let _e20 = pc.transform;
    let _e21 = inPos_1;
    unnamed.gl_Position = (_e20 * vec4<f32>(_e21.x, _e21.y, 0f, 1f));
    return;
}

@vertex
fn main(@location(1) inUV: vec2<f32>, @location(2) inColor: vec4<f32>, @location(0) inPos: vec2<f32>) -> VertexOutput {
    inUV_1 = inUV;
    inColor_1 = inColor;
    inPos_1 = inPos;
    main_1();
    let _e11 = outUV;
    let _e12 = outColor;
    let _e13 = outWorldPos;
    let _e14 = unnamed.gl_Position;
    return VertexOutput(_e11, _e12, _e13, _e14);
}
