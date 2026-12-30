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

@group(1) @binding(2)
var<uniform> skin: Skin;
var<private> inLocalPos_1: vec3<f32>;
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
var<private> inColor_1: vec4<f32>;

fn main_1() {
    var bone: mat4x4<f32>;
    var world: vec4<f32>;
    var m: mat3x3<f32>;
    var n: vec3<f32>;
    var kind: i32;
    var colour: vec3<f32>;
    var local: vec3<f32>;
    var local_1: vec3<f32>;
    var local_2: vec3<f32>;
    var local_3: vec3<f32>;

    let _e48 = inLocalPos_1[0u];
    let _e53 = skin.bones[(u32(_e48) & 63u)];
    bone = _e53;
    let _e55 = obj.model;
    let _e56 = bone;
    let _e58 = inPos_1;
    world = ((_e55 * _e56) * vec4<f32>(_e58.x, _e58.y, _e58.z, 1f));
    let _e64 = bone;
    m = mat3x3<f32>(_e64[0].xyz, _e64[1].xyz, _e64[2].xyz);
    let _e73 = m[1];
    let _e75 = m[2];
    let _e76 = cross(_e73, _e75);
    let _e78 = m[2];
    let _e80 = m[0];
    let _e81 = cross(_e78, _e80);
    let _e83 = m[0];
    let _e85 = m[1];
    let _e86 = cross(_e83, _e85);
    let _e100 = inNormal_1;
    n = (mat3x3<f32>(vec3<f32>(_e76.x, _e76.y, _e76.z), vec3<f32>(_e81.x, _e81.y, _e81.z), vec3<f32>(_e86.x, _e86.y, _e86.z)) * _e100);
    let _e103 = inLocalPos_1[1u];
    kind = i32((_e103 + 0.5f));
    let _e106 = kind;
    if (_e106 == 1i) {
        local = vec3<f32>(0.95f, 0.96f, 1f);
    } else {
        let _e108 = kind;
        if (_e108 == 2i) {
            local_1 = vec3<f32>(0.03f, 0.03f, 0.06f);
        } else {
            let _e110 = kind;
            if (_e110 == 3i) {
                local_2 = vec3<f32>(1f, 0.22f, 0.2f);
            } else {
                let _e112 = kind;
                if (_e112 == 4i) {
                    let _e117 = skin.bones[63i][0];
                    local_3 = (_e117.xyz * 0.6f);
                } else {
                    let _e123 = skin.bones[63i][0];
                    local_3 = _e123.xyz;
                }
                let _e125 = local_3;
                local_2 = _e125;
            }
            let _e126 = local_2;
            local_1 = _e126;
        }
        let _e127 = local_1;
        local = _e127;
    }
    let _e128 = local;
    colour = _e128;
    let _e129 = world;
    outWorldPos = _e129.xyz;
    let _e132 = obj.normalMatrix;
    let _e140 = n;
    outWorldNormal = normalize(((mat3x3<f32>(_e132[0].xyz, _e132[1].xyz, _e132[2].xyz) * _e140) + vec3<f32>(0f, 0.000001f, 0f)));
    let _e144 = inPos_1;
    outLocalPos = _e144;
    let _e145 = colour;
    outColor = vec4<f32>(_e145.x, _e145.y, _e145.z, 1f);
    let _e151 = scene.viewProj;
    let _e152 = world;
    unnamed.gl_Position = (_e151 * _e152);
    return;
}

@vertex
fn main(@location(2) inLocalPos: vec3<f32>, @location(0) inPos: vec3<f32>, @location(1) inNormal: vec3<f32>, @location(3) inColor: vec4<f32>) -> VertexOutput {
    inLocalPos_1 = inLocalPos;
    inPos_1 = inPos;
    inNormal_1 = inNormal;
    inColor_1 = inColor;
    main_1();
    let _e14 = outWorldPos;
    let _e15 = outWorldNormal;
    let _e16 = outLocalPos;
    let _e17 = outColor;
    let _e18 = unnamed.gl_Position;
    return VertexOutput(_e14, _e15, _e16, _e17, _e18);
}
