diagnostic(off, derivative_uniformity);
struct SkyboxUBO {
    camRight: vec4<f32>,
    camUp: vec4<f32>,
    camForward: vec4<f32>,
}

struct gl_PerVertex {
    @builtin(position) gl_Position: vec4<f32>,
    gl_PointSize: f32,
    gl_ClipDistance: array<f32, 1>,
    gl_CullDistance: array<f32, 1>,
}

struct VertexOutput {
    @location(0) member: vec3<f32>,
    @builtin(position) gl_Position: vec4<f32>,
}

var<private> gl_VertexIndex_1: i32;
var<private> outRayDir: vec3<f32>;
@group(1) @binding(1)
var<uniform> sky: SkyboxUBO;
var<private> unnamed: gl_PerVertex = gl_PerVertex(vec4<f32>(0f, 0f, 0f, 1f), 1f, array<f32, 1>(), array<f32, 1>());

fn main_1() {
    var ndc: vec2<f32>;

    let _e15 = gl_VertexIndex_1;
    let _e18 = gl_VertexIndex_1;
    ndc = vec2<f32>(select(-1f, 3f, (_e15 == 1i)), select(-1f, 3f, (_e18 == 2i)));
    let _e23 = sky.camForward;
    let _e26 = sky.camRight;
    let _e29 = ndc[0u];
    let _e32 = sky.camRight[3u];
    let _e37 = sky.camUp;
    let _e40 = ndc[1u];
    let _e43 = sky.camUp[3u];
    outRayDir = ((_e23.xyz + (_e26.xyz * (_e29 * _e32))) + (_e37.xyz * (_e40 * _e43)));
    let _e47 = ndc;
    unnamed.gl_Position = vec4<f32>(_e47.x, _e47.y, 0f, 1f);
    return;
}

@vertex
fn main(@builtin(vertex_index) gl_VertexIndex: u32) -> VertexOutput {
    gl_VertexIndex_1 = i32(gl_VertexIndex);
    main_1();
    let _e6 = outRayDir;
    let _e7 = unnamed.gl_Position;
    return VertexOutput(_e6, _e7);
}
