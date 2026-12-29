diagnostic(off, derivative_uniformity);
struct BlackHoleParams {
    hdr0_: vec4<f32>,
    cam0_: vec4<f32>,
    cam1_: vec4<f32>,
    hole0_: vec4<f32>,
    hole1_: vec4<f32>,
}

@group(3) @binding(0)
var<uniform> params: BlackHoleParams;
var<private> inUV_1: vec2<f32>;
var<private> outFragColor: vec4<f32>;
@group(2) @binding(0)
var backgroundTex_texture: texture_2d<f32>;
@group(2) @binding(1)
var backgroundTex_sampler: sampler;

fn screenToWorld_u0028_vf2_u003b(uv: ptr<function, vec2<f32>>) -> vec2<f32> {
    var res: vec2<f32>;
    var screen: vec2<f32>;
    var centered: vec2<f32>;
    var zoom: f32;
    var cosR: f32;
    var sinR: f32;
    var unrot: vec2<f32>;

    let _e67 = params.hdr0_;
    res = max(_e67.xy, vec2<f32>(1f, 1f));
    let _e70 = (*uv);
    let _e71 = res;
    screen = (_e70 * _e71);
    let _e73 = screen;
    let _e74 = res;
    centered = (_e73 - (_e74 * 0.5f));
    let _e79 = params.cam0_[2u];
    zoom = max(_e79, 0.0001f);
    let _e83 = params.cam1_[0u];
    cosR = _e83;
    let _e86 = params.cam1_[1u];
    sinR = _e86;
    let _e88 = centered[0u];
    let _e89 = cosR;
    let _e92 = centered[1u];
    let _e93 = sinR;
    let _e97 = centered[0u];
    let _e99 = sinR;
    let _e102 = centered[1u];
    let _e103 = cosR;
    unrot = vec2<f32>(((_e88 * _e89) + (_e92 * _e93)), ((-(_e97) * _e99) + (_e102 * _e103)));
    let _e108 = params.cam0_;
    let _e110 = unrot;
    let _e111 = zoom;
    return (_e108.xy + (_e110 / vec2(_e111)));
}

fn main_1() {
    var uv_1: vec2<f32>;
    var worldPos: vec2<f32>;
    var param: vec2<f32>;
    var bhPos: vec2<f32>;
    var u_eventHorizon: f32;
    var u_photonRing: f32;
    var u_diskInner: f32;
    var u_diskOuter: f32;
    var u_time: f32;
    var pos: vec2<f32>;
    var r: f32;
    var effectRadius: f32;
    var delta: f32;
    var deflection: f32;
    var dir: vec2<f32>;
    var warpedPos: vec2<f32>;
    var warpOffsetUV: vec2<f32>;
    var sampleUV: vec2<f32>;
    var spaceColor: vec3<f32>;
    var photonDist: f32;
    var photonGlow: f32;
    var photonColor: vec3<f32>;
    var diskEmission: vec3<f32>;
    var alpha: f32;
    var orbitSpeed: f32;
    var angle: f32;
    var diskProfile: f32;
    var bands: f32;
    var diskZFade: f32;
    var totalDisk: f32;
    var dopplerFactor: f32;
    var t: f32;
    var hotWhite: vec3<f32>;
    var deepOrange: vec3<f32>;
    var diskColor: vec3<f32>;
    var finalRGB: vec3<f32>;

    let _e94 = inUV_1;
    uv_1 = _e94;
    let _e95 = uv_1;
    param = _e95;
    let _e96 = screenToWorld_u0028_vf2_u003b((&param));
    worldPos = _e96;
    let _e98 = params.hole0_;
    bhPos = _e98.xy;
    let _e102 = params.hole0_[2u];
    u_eventHorizon = max(_e102, 1f);
    let _e106 = params.hole0_[3u];
    let _e107 = u_eventHorizon;
    u_photonRing = max(_e106, (_e107 + 1f));
    let _e112 = params.hole1_[0u];
    let _e113 = u_photonRing;
    u_diskInner = max(_e112, _e113);
    let _e117 = params.hole1_[1u];
    let _e118 = u_diskInner;
    u_diskOuter = max(_e117, (_e118 + 1f));
    let _e123 = params.hdr0_[2u];
    u_time = _e123;
    let _e124 = worldPos;
    let _e125 = bhPos;
    pos = (_e124 - _e125);
    let _e127 = pos;
    r = length(_e127);
    let _e129 = u_diskOuter;
    effectRadius = max((_e129 * 1.35f), 600f);
    let _e132 = r;
    let _e133 = effectRadius;
    if (_e132 > _e133) {
        let _e135 = uv_1;
        let _e136 = textureSample(backgroundTex_texture, backgroundTex_sampler, _e135);
        outFragColor = _e136;
        return;
    }
    let _e137 = r;
    let _e138 = u_eventHorizon;
    if (_e137 <= _e138) {
        outFragColor = vec4<f32>(0f, 0f, 0f, 1f);
        return;
    }
    let _e140 = r;
    let _e141 = u_eventHorizon;
    delta = (_e140 - _e141);
    let _e143 = u_photonRing;
    let _e144 = u_photonRing;
    let _e147 = delta;
    deflection = (((_e143 * _e144) * 0.45f) / max(_e147, 1f));
    let _e150 = pos;
    let _e151 = r;
    dir = (_e150 / vec2(max(_e151, 0.0001f)));
    let _e155 = pos;
    let _e156 = dir;
    let _e157 = deflection;
    warpedPos = (_e155 + (_e156 * _e157));
    let _e160 = warpedPos;
    let _e161 = pos;
    warpOffsetUV = ((_e160 - _e161) * 0.0008f);
    let _e166 = params.cam0_[2u];
    let _e168 = warpOffsetUV;
    warpOffsetUV = (_e168 * clamp(_e166, 0.35f, 2.5f));
    let _e170 = uv_1;
    let _e171 = warpOffsetUV;
    sampleUV = clamp((_e170 + _e171), vec2<f32>(0.001f, 0.001f), vec2<f32>(0.999f, 0.999f));
    let _e174 = sampleUV;
    let _e175 = textureSample(backgroundTex_texture, backgroundTex_sampler, _e174);
    spaceColor = _e175.xyz;
    let _e177 = r;
    let _e178 = u_photonRing;
    photonDist = abs((_e177 - _e178));
    let _e181 = photonDist;
    photonGlow = (smoothstep(3.5f, 0f, _e181) * 1.8f);
    let _e184 = photonGlow;
    photonColor = (vec3<f32>(1f, 0.96f, 0.82f) * _e184);
    diskEmission = vec3<f32>(0f, 0f, 0f);
    alpha = 0f;
    let _e186 = r;
    orbitSpeed = (2.8f / sqrt(max((_e186 * 0.02f), 0.1f)));
    let _e192 = pos[1u];
    let _e194 = pos[0u];
    let _e196 = u_time;
    let _e197 = orbitSpeed;
    angle = (atan2(_e192, _e194) + (_e196 * _e197));
    let _e200 = u_diskInner;
    let _e201 = u_diskInner;
    let _e203 = r;
    let _e205 = u_diskOuter;
    let _e206 = u_diskOuter;
    let _e208 = r;
    diskProfile = (smoothstep(_e200, (_e201 + 30f), _e203) * smoothstep(_e205, (_e206 - 100f), _e208));
    let _e211 = diskProfile;
    if (_e211 > 0f) {
        let _e213 = angle;
        let _e215 = r;
        let _e220 = angle;
        let _e222 = u_time;
        bands = (((sin(((_e213 * 10f) + (_e215 * 0.08f))) * 0.2f) + (cos(((_e220 * 3f) - (_e222 * 1.5f))) * 0.3f)) + 0.5f);
        let _e230 = pos[1u];
        let _e233 = r;
        diskZFade = exp((-(abs(_e230)) / ((_e233 * 0.22f) + 10f)));
        let _e238 = diskProfile;
        let _e239 = bands;
        let _e241 = diskZFade;
        totalDisk = ((_e238 * _e239) * _e241);
        let _e244 = pos[0u];
        let _e245 = r;
        dopplerFactor = clamp((1f - ((_e244 / max(_e245, 0.0001f)) * 0.75f)), 0.25f, 2.5f);
        let _e251 = r;
        let _e252 = u_diskInner;
        let _e254 = u_diskOuter;
        let _e255 = u_diskInner;
        t = clamp(((_e251 - _e252) / max((_e254 - _e255), 1f)), 0f, 1f);
        hotWhite = vec3<f32>(1f, 0.95f, 0.85f);
        deepOrange = vec3<f32>(1f, 0.42f, 0.05f);
        let _e260 = hotWhite;
        let _e261 = deepOrange;
        let _e262 = t;
        let _e266 = dopplerFactor;
        diskColor = (mix(_e260, _e261, vec3(pow(_e262, 0.6f))) * _e266);
        let _e268 = diskColor;
        let _e269 = totalDisk;
        diskEmission = ((_e268 * _e269) * 2.2f);
        let _e272 = totalDisk;
        let _e273 = dopplerFactor;
        alpha = clamp((_e272 * _e273), 0f, 1f);
    }
    let _e276 = spaceColor;
    let _e277 = alpha;
    let _e281 = diskEmission;
    let _e283 = photonColor;
    finalRGB = (((_e276 * (1f - (_e277 * 0.85f))) + _e281) + _e283);
    let _e285 = finalRGB;
    outFragColor = vec4<f32>(_e285.x, _e285.y, _e285.z, 1f);
    return;
}

@fragment
fn main(@location(0) inUV: vec2<f32>) -> @location(0) vec4<f32> {
    inUV_1 = inUV;
    main_1();
    let _e3 = outFragColor;
    return _e3;
}
