diagnostic(off, derivative_uniformity);
struct SpaceDustUBO {
    cameraPosBoxSize: vec4<f32>,
    velocityStreak: vec4<f32>,
    streakLimits: vec4<f32>,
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
    @location(0) member: vec4<f32>,
    @builtin(position) gl_Position: vec4<f32>,
}

@group(1) @binding(1)
var<uniform> dust: SpaceDustUBO;
var<private> inParams_1: vec3<f32>;
var<private> inSeedPos_1: vec3<f32>;
var<private> inColor_1: vec4<f32>;
var<private> outColor: vec4<f32>;
var<private> unnamed: gl_PerVertex = gl_PerVertex(vec4<f32>(0f, 0f, 0f, 1f), 1f, array<f32, 1>(), array<f32, 1>());
@group(1) @binding(0)
var<uniform> scene: SceneVertexUBO;
var<private> inUnused_1: vec3<f32>;

fn main_1() {
    var boxSize: f32;
    var isTail: f32;
    var brightness: f32;
    var relPos: vec3<f32>;
    var vel: vec3<f32>;
    var speed: f32;
    var minLen: f32;
    var maxLen: f32;
    var streakLen: f32;
    var streakVec: vec3<f32>;
    var refUp: vec3<f32>;
    var perp: vec3<f32>;
    var finalPos: vec3<f32>;
    var edgeDist: vec3<f32>;
    var minEdge: f32;
    var edgeFade: f32;
    var dist: f32;
    var nearDist: f32;
    var nearFade: f32;
    var tailFade: f32;
    var speedBoost: f32;
    var alpha: f32;

    let _e53 = dust.cameraPosBoxSize[3u];
    boxSize = max(_e53, 1f);
    let _e56 = inParams_1[0u];
    isTail = _e56;
    let _e58 = inParams_1[1u];
    brightness = _e58;
    let _e59 = inSeedPos_1;
    let _e61 = dust.cameraPosBoxSize;
    let _e64 = boxSize;
    let _e70 = boxSize;
    relPos = ((fract(((_e59 - _e61.xyz) / vec3(_e64))) - vec3(0.5f)) * _e70);
    let _e73 = dust.velocityStreak;
    vel = _e73.xyz;
    let _e75 = vel;
    speed = length(_e75);
    let _e79 = dust.streakLimits[0u];
    minLen = _e79;
    let _e82 = dust.streakLimits[1u];
    maxLen = _e82;
    let _e83 = speed;
    if (_e83 > 0.15f) {
        let _e85 = speed;
        let _e88 = dust.velocityStreak[3u];
        let _e90 = minLen;
        let _e91 = maxLen;
        streakLen = clamp((_e85 * _e88), _e90, _e91);
        let _e93 = vel;
        let _e94 = speed;
        let _e97 = streakLen;
        streakVec = ((_e93 / vec3(_e94)) * _e97);
    } else {
        let _e100 = relPos[1u];
        let _e102 = relPos;
        refUp = select(vec3<f32>(1f, 0f, 0f), vec3<f32>(0f, 1f, 0f), vec3((abs(_e100) < (0.9f * max(length(_e102), 0.001f)))));
        let _e109 = relPos;
        let _e110 = refUp;
        perp = normalize(cross(_e109, _e110));
        let _e113 = perp;
        let _e114 = minLen;
        streakVec = (_e113 * (_e114 * 0.45f));
    }
    let _e117 = relPos;
    let _e118 = streakVec;
    let _e119 = isTail;
    finalPos = (_e117 - (_e118 * _e119));
    let _e122 = boxSize;
    let _e124 = relPos;
    edgeDist = (vec3((_e122 * 0.5f)) - abs(_e124));
    let _e129 = edgeDist[0u];
    let _e131 = edgeDist[1u];
    let _e133 = edgeDist[2u];
    minEdge = min(_e129, min(_e131, _e133));
    let _e136 = boxSize;
    let _e139 = dust.streakLimits[3u];
    let _e141 = minEdge;
    edgeFade = smoothstep(0f, (_e136 * _e139), _e141);
    let _e143 = relPos;
    dist = length(_e143);
    let _e147 = dust.streakLimits[2u];
    nearDist = max(_e147, 0.5f);
    let _e149 = nearDist;
    let _e150 = nearDist;
    let _e152 = dist;
    nearFade = smoothstep(_e149, (_e150 * 2.8f), _e152);
    let _e154 = isTail;
    tailFade = mix(1f, 0.18f, _e154);
    let _e156 = speed;
    speedBoost = mix(0.75f, 1.15f, clamp((_e156 / 60f), 0f, 1f));
    let _e160 = edgeFade;
    let _e161 = nearFade;
    let _e163 = tailFade;
    let _e165 = brightness;
    let _e168 = inColor_1[3u];
    let _e170 = speedBoost;
    alpha = (((((_e160 * _e161) * _e163) * _e165) * _e168) * _e170);
    let _e172 = inColor_1;
    let _e174 = brightness;
    let _e175 = (_e172.xyz * _e174);
    let _e176 = alpha;
    outColor = vec4<f32>(_e175.x, _e175.y, _e175.z, clamp(_e176, 0f, 1f));
    let _e183 = scene.viewProj;
    let _e184 = finalPos;
    unnamed.gl_Position = (_e183 * vec4<f32>(_e184.x, _e184.y, _e184.z, 1f));
    return;
}

@vertex
fn main(@location(1) inParams: vec3<f32>, @location(0) inSeedPos: vec3<f32>, @location(3) inColor: vec4<f32>, @location(2) inUnused: vec3<f32>) -> VertexOutput {
    inParams_1 = inParams;
    inSeedPos_1 = inSeedPos;
    inColor_1 = inColor;
    inUnused_1 = inUnused;
    main_1();
    let _e11 = outColor;
    let _e12 = unnamed.gl_Position;
    return VertexOutput(_e11, _e12);
}
