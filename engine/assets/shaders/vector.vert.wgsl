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
    @location(0) member: vec4<f32>,
    @builtin(position) gl_Position: vec4<f32>,
}

var<private> outColor: vec4<f32>;
var<private> inColor_1: vec4<f32>;
@group(1) @binding(0)
var<uniform> pc: Constants;
var<private> unnamed: gl_PerVertex = gl_PerVertex(vec4<f32>(0f, 0f, 0f, 1f), 1f, array<f32, 1>(), array<f32, 1>());
var<private> inPos_1: vec2<f32>;
var<private> inUV_1: vec2<f32>;

fn main_1() {
    let _e11 = inColor_1;
    let _e13 = pc.tint;
    outColor = (_e11 * _e13);
    let _e16 = pc.transform;
    let _e17 = inPos_1;
    unnamed.gl_Position = (_e16 * vec4<f32>(_e17.x, _e17.y, 0f, 1f));
    return;
}

@vertex
fn main(@location(2) inColor: vec4<f32>, @location(0) inPos: vec2<f32>, @location(1) inUV: vec2<f32>) -> VertexOutput {
    inColor_1 = inColor;
    inPos_1 = inPos;
    inUV_1 = inUV;
    main_1();
    let _e9 = outColor;
    let _e10 = unnamed.gl_Position;
    return VertexOutput(_e9, _e10);
}
