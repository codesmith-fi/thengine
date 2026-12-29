diagnostic(off, derivative_uniformity);
struct ObjectVertexUBO {
    model: mat4x4<f32>,
    normalMatrix: mat4x4<f32>,
}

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

@group(1) @binding(1)
var<uniform> obj: ObjectVertexUBO;
var<private> inPos_1: vec3<f32>;
var<private> outWorldPos: vec3<f32>;
var<private> outWorldNormal: vec3<f32>;
var<private> inNormal_1: vec3<f32>;
var<private> outLocalPos: vec3<f32>;
var<private> inLocalPos_1: vec3<f32>;
var<private> outColor: vec4<f32>;
var<private> inColor_1: vec4<f32>;
var<private> unnamed: gl_PerVertex = gl_PerVertex(vec4<f32>(0f, 0f, 0f, 1f), 1f, array<f32, 1>(), array<f32, 1>());
@group(1) @binding(0)
var<uniform> scene: SceneVertexUBO;

fn main_1() {
    var worldPos: vec4<f32>;

    let _e17 = obj.model;
    let _e18 = inPos_1;
    worldPos = (_e17 * vec4<f32>(_e18.x, _e18.y, _e18.z, 1f));
    let _e24 = worldPos;
    outWorldPos = _e24.xyz;
    let _e27 = obj.normalMatrix;
    let _e35 = inNormal_1;
    outWorldNormal = normalize((mat3x3<f32>(_e27[0].xyz, _e27[1].xyz, _e27[2].xyz) * _e35));
    let _e38 = inLocalPos_1;
    outLocalPos = _e38;
    let _e39 = inColor_1;
    outColor = _e39;
    let _e41 = scene.viewProj;
    let _e42 = worldPos;
    unnamed.gl_Position = (_e41 * _e42);
    return;
}

@vertex
fn main(@location(0) inPos: vec3<f32>, @location(1) inNormal: vec3<f32>, @location(2) inLocalPos: vec3<f32>, @location(3) inColor: vec4<f32>) -> VertexOutput {
    inPos_1 = inPos;
    inNormal_1 = inNormal;
    inLocalPos_1 = inLocalPos;
    inColor_1 = inColor;
    main_1();
    let _e14 = outWorldPos;
    let _e15 = outWorldNormal;
    let _e16 = outLocalPos;
    let _e17 = outColor;
    let _e18 = unnamed.gl_Position;
    return VertexOutput(_e14, _e15, _e16, _e17, _e18);
}
