diagnostic(off, derivative_uniformity);
struct gl_PerVertex {
    @builtin(position) gl_Position: vec4<f32>,
    gl_PointSize: f32,
    gl_ClipDistance: array<f32, 1>,
    gl_CullDistance: array<f32, 1>,
}

struct Constants {
    transform: mat4x4<f32>,
    tint: vec4<f32>,
}

struct VertexOutput {
    @location(0) member: vec2<f32>,
    @location(1) member_1: vec2<f32>,
    @builtin(position) gl_Position: vec4<f32>,
}

var<private> outUV: vec2<f32>;
var<private> inUV_1: vec2<f32>;
var<private> outWorldPos: vec2<f32>;
var<private> inPos_1: vec2<f32>;
var<private> unnamed: gl_PerVertex = gl_PerVertex(vec4<f32>(0f, 0f, 0f, 1f), 1f, array<f32, 1>(), array<f32, 1>());
@group(1) @binding(0)
var<uniform> pc: Constants;
var<private> inColor_1: vec4<f32>;

fn main_1() {
    let _e11 = inUV_1;
    outUV = _e11;
    let _e12 = inPos_1;
    outWorldPos = _e12;
    let _e14 = pc.transform;
    let _e15 = inPos_1;
    unnamed.gl_Position = (_e14 * vec4<f32>(_e15.x, _e15.y, 0f, 1f));
    return;
}

@vertex
fn main(@location(1) inUV: vec2<f32>, @location(0) inPos: vec2<f32>, @location(2) inColor: vec4<f32>) -> VertexOutput {
    inUV_1 = inUV;
    inPos_1 = inPos;
    inColor_1 = inColor;
    main_1();
    let _e10 = outUV;
    let _e11 = outWorldPos;
    let _e12 = unnamed.gl_Position;
    return VertexOutput(_e10, _e11, _e12);
}
