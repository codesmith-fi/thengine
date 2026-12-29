diagnostic(off, derivative_uniformity);
struct gl_PerVertex {
    @builtin(position) gl_Position: vec4<f32>,
    gl_PointSize: f32,
    gl_ClipDistance: array<f32, 1>,
    gl_CullDistance: array<f32, 1>,
}

struct SceneVertexUBO {
    viewProj: mat4x4<f32>,
}

struct VertexOutput {
    @location(0) member: vec3<f32>,
    @location(1) member_1: vec3<f32>,
    @location(2) member_2: vec3<f32>,
    @location(3) member_3: vec4<f32>,
    @builtin(position) gl_Position: vec4<f32>,
}

var<private> inInstModel0_1: vec4<f32>;
var<private> inInstModel1_1: vec4<f32>;
var<private> inInstModel2_1: vec4<f32>;
var<private> inInstModel3_1: vec4<f32>;
var<private> inPos_1: vec3<f32>;
var<private> outWorldPos: vec3<f32>;
var<private> outWorldNormal: vec3<f32>;
var<private> inNormal_1: vec3<f32>;
var<private> outLocalPos: vec3<f32>;
var<private> inLocalPos_1: vec3<f32>;
var<private> outColor: vec4<f32>;
var<private> inColor_1: vec4<f32>;
var<private> inInstColor_1: vec4<f32>;
var<private> unnamed: gl_PerVertex = gl_PerVertex(vec4<f32>(0f, 0f, 0f, 1f), 1f, array<f32, 1>(), array<f32, 1>());
@group(1) @binding(0)
var<uniform> scene: SceneVertexUBO;

fn main_1() {
    var model: mat4x4<f32>;
    var worldPos: vec4<f32>;

    let _e21 = inInstModel0_1;
    let _e22 = inInstModel1_1;
    let _e23 = inInstModel2_1;
    let _e24 = inInstModel3_1;
    model = mat4x4<f32>(vec4<f32>(_e21.x, _e21.y, _e21.z, _e21.w), vec4<f32>(_e22.x, _e22.y, _e22.z, _e22.w), vec4<f32>(_e23.x, _e23.y, _e23.z, _e23.w), vec4<f32>(_e24.x, _e24.y, _e24.z, _e24.w));
    let _e46 = model;
    let _e47 = inPos_1;
    worldPos = (_e46 * vec4<f32>(_e47.x, _e47.y, _e47.z, 1f));
    let _e53 = worldPos;
    outWorldPos = _e53.xyz;
    let _e55 = model;
    let _e63 = inNormal_1;
    outWorldNormal = normalize((mat3x3<f32>(_e55[0].xyz, _e55[1].xyz, _e55[2].xyz) * _e63));
    let _e66 = inLocalPos_1;
    outLocalPos = _e66;
    let _e67 = inColor_1;
    let _e68 = inInstColor_1;
    outColor = (_e67 * _e68);
    let _e71 = scene.viewProj;
    let _e72 = worldPos;
    unnamed.gl_Position = (_e71 * _e72);
    return;
}

@vertex
fn main(@location(4) inInstModel0_: vec4<f32>, @location(5) inInstModel1_: vec4<f32>, @location(6) inInstModel2_: vec4<f32>, @location(7) inInstModel3_: vec4<f32>, @location(0) inPos: vec3<f32>, @location(1) inNormal: vec3<f32>, @location(2) inLocalPos: vec3<f32>, @location(3) inColor: vec4<f32>, @location(8) inInstColor: vec4<f32>) -> VertexOutput {
    inInstModel0_1 = inInstModel0_;
    inInstModel1_1 = inInstModel1_;
    inInstModel2_1 = inInstModel2_;
    inInstModel3_1 = inInstModel3_;
    inPos_1 = inPos;
    inNormal_1 = inNormal;
    inLocalPos_1 = inLocalPos;
    inColor_1 = inColor;
    inInstColor_1 = inInstColor;
    main_1();
    let _e24 = outWorldPos;
    let _e25 = outWorldNormal;
    let _e26 = outLocalPos;
    let _e27 = outColor;
    let _e28 = unnamed.gl_Position;
    return VertexOutput(_e24, _e25, _e26, _e27, _e28);
}
