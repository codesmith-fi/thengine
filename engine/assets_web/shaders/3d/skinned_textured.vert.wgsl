diagnostic(off, derivative_uniformity);
struct Skin {
    bones: array<mat4x4<f32>, 64>,
}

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

var<private> inLocalPos_1: vec3<f32>;
var<private> inColor_1: vec4<f32>;
@group(1) @binding(2)
var<uniform> skin: Skin;
@group(1) @binding(1)
var<uniform> obj: ObjectVertexUBO;
var<private> inPos_1: vec3<f32>;
var<private> inNormal_1: vec3<f32>;
var<private> outWorldPos: vec3<f32>;
var<private> outWorldNormal: vec3<f32>;
var<private> outLocalPos: vec3<f32>;
var<private> outColor: vec4<f32>;
var<private> unnamed: gl_PerVertex = gl_PerVertex(vec4<f32>(0f, 0f, 0f, 1f), 1f, array<f32, 1>(), array<f32, 1>());
@group(1) @binding(0)
var<uniform> scene: SceneVertexUBO;

fn main_1() {
    var packed: u32;
    var transform: mat4x4<f32>;
    var i: u32;
    var world: vec4<f32>;
    var linear: mat3x3<f32>;
    var n: vec3<f32>;

    let _e33 = inLocalPos_1[0u];
    packed = u32(_e33);
    transform = mat4x4<f32>(vec4<f32>(0f, 0f, 0f, 0f), vec4<f32>(0f, 0f, 0f, 0f), vec4<f32>(0f, 0f, 0f, 0f), vec4<f32>(0f, 0f, 0f, 0f));
    i = 0u;
    loop {
        let _e35 = i;
        if (_e35 < 4u) {
            let _e37 = i;
            let _e39 = inColor_1[_e37];
            let _e40 = packed;
            let _e44 = skin.bones[(_e40 & 63u)];
            let _e45 = (_e44 * _e39);
            let _e46 = transform;
            transform = mat4x4<f32>((_e46[0] + _e45[0]), (_e46[1] + _e45[1]), (_e46[2] + _e45[2]), (_e46[3] + _e45[3]));
            let _e60 = packed;
            packed = (_e60 >> u32(6u));
            continue;
        } else {
            break;
        }
        continuing {
            let _e63 = i;
            i = (_e63 + u32(1i));
        }
    }
    let _e67 = obj.model;
    let _e68 = transform;
    let _e70 = inPos_1;
    world = ((_e67 * _e68) * vec4<f32>(_e70.x, _e70.y, _e70.z, 1f));
    let _e76 = transform;
    linear = mat3x3<f32>(_e76[0].xyz, _e76[1].xyz, _e76[2].xyz);
    let _e84 = inNormal_1;
    n = _e84;
    let _e85 = linear;
    if (abs(determinant(_e85)) > 0.0000001f) {
        let _e89 = linear;
        let _e92 = n;
        n = (transpose(_naga_inverse_3x3_f32(_e89)) * _e92);
    }
    let _e94 = world;
    outWorldPos = _e94.xyz;
    let _e97 = obj.normalMatrix;
    let _e105 = n;
    outWorldNormal = normalize((mat3x3<f32>(_e97[0].xyz, _e97[1].xyz, _e97[2].xyz) * _e105));
    let _e108 = inLocalPos_1;
    let _e109 = _e108.yz;
    outLocalPos = vec3<f32>(_e109.x, _e109.y, 0f);
    outColor = vec4<f32>(1f, 1f, 1f, 1f);
    let _e114 = scene.viewProj;
    let _e115 = world;
    unnamed.gl_Position = (_e114 * _e115);
    return;
}

@vertex
fn main(@location(2) inLocalPos: vec3<f32>, @location(3) inColor: vec4<f32>, @location(0) inPos: vec3<f32>, @location(1) inNormal: vec3<f32>) -> VertexOutput {
    inLocalPos_1 = inLocalPos;
    inColor_1 = inColor;
    inPos_1 = inPos;
    inNormal_1 = inNormal;
    main_1();
    let _e14 = outWorldPos;
    let _e15 = outWorldNormal;
    let _e16 = outLocalPos;
    let _e17 = outColor;
    let _e18 = unnamed.gl_Position;
    return VertexOutput(_e14, _e15, _e16, _e17, _e18);
}

fn _naga_inverse_3x3_f32(m: mat3x3<f32>) -> mat3x3<f32> {
    var adj: mat3x3<f32>;

    adj[0][0] =   (m[1][1] * m[2][2] - m[2][1] * m[1][2]);
    adj[1][0] = - (m[1][0] * m[2][2] - m[2][0] * m[1][2]);
    adj[2][0] =   (m[1][0] * m[2][1] - m[2][0] * m[1][1]);
    adj[0][1] = - (m[0][1] * m[2][2] - m[2][1] * m[0][2]);
    adj[1][1] =   (m[0][0] * m[2][2] - m[2][0] * m[0][2]);
    adj[2][1] = - (m[0][0] * m[2][1] - m[2][0] * m[0][1]);
    adj[0][2] =   (m[0][1] * m[1][2] - m[1][1] * m[0][2]);
    adj[1][2] = - (m[0][0] * m[1][2] - m[1][0] * m[0][2]);
    adj[2][2] =   (m[0][0] * m[1][1] - m[1][0] * m[0][1]);

    let det: f32 = (m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1])
    		- m[0][1] * (m[1][0] * m[2][2] - m[1][2] * m[2][0])
    		+ m[0][2] * (m[1][0] * m[2][1] - m[1][1] * m[2][0]));

    return adj * (1 / det);
}
