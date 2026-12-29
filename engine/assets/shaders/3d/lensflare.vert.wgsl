diagnostic(off, derivative_uniformity);
struct gl_PerVertex {
    @builtin(position) gl_Position: vec4<f32>,
    gl_PointSize: f32,
    gl_ClipDistance: array<f32, 1>,
    gl_CullDistance: array<f32, 1>,
}

struct VertexOutput {
    @location(0) member: vec2<f32>,
    @builtin(position) gl_Position: vec4<f32>,
}

var<private> gl_VertexIndex_1: i32;
var<private> outUV: vec2<f32>;
var<private> unnamed: gl_PerVertex = gl_PerVertex(vec4<f32>(0f, 0f, 0f, 1f), 1f, array<f32, 1>(), array<f32, 1>());

fn main_1() {
    var ndc: vec2<f32>;

    let _e14 = gl_VertexIndex_1;
    let _e17 = gl_VertexIndex_1;
    ndc = vec2<f32>(select(-1f, 3f, (_e14 == 1i)), select(-1f, 3f, (_e17 == 2i)));
    let _e22 = ndc[0u];
    let _e26 = ndc[1u];
    outUV = vec2<f32>(((_e22 * 0.5f) + 0.5f), (0.5f - (_e26 * 0.5f)));
    let _e30 = ndc;
    unnamed.gl_Position = vec4<f32>(_e30.x, _e30.y, 0f, 1f);
    return;
}

@vertex
fn main(@builtin(vertex_index) gl_VertexIndex: u32) -> VertexOutput {
    gl_VertexIndex_1 = i32(gl_VertexIndex);
    main_1();
    let _e6 = outUV;
    let _e7 = unnamed.gl_Position;
    return VertexOutput(_e6, _e7);
}
