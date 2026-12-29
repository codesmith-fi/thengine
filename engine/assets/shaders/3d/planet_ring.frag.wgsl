diagnostic(off, derivative_uniformity);
struct MaterialFragmentUBO {
    baseColor: vec4<f32>,
    materialParams: vec4<f32>,
}

struct PlanetRingUBO {
    colorA: vec4<f32>,
    colorB: vec4<f32>,
    planetCenterRad: vec4<f32>,
}

struct SceneFragmentUBO {
    lightPosIntensity: vec4<f32>,
    lightColorTime: vec4<f32>,
    ambientColorIntensity: vec4<f32>,
    cameraPosPad: vec4<f32>,
}

var<private> inLocalPos_1: vec3<f32>;
@group(3) @binding(1)
var<uniform> mat: MaterialFragmentUBO;
@group(3) @binding(2)
var<uniform> ring: PlanetRingUBO;
var<private> inWorldPos_1: vec3<f32>;
@group(3) @binding(0)
var<uniform> scene: SceneFragmentUBO;
var<private> outFragColor: vec4<f32>;
var<private> inWorldNormal_1: vec3<f32>;
var<private> inColor_1: vec4<f32>;

fn hash11_u0028_f1_u003b(p: ptr<function, f32>) -> f32 {
    var q: u32;

    let _e65 = (*p);
    q = (bitcast<u32>(i32(floor(_e65))) * 1597334673u);
    let _e70 = q;
    let _e71 = q;
    q = ((_e70 ^ (_e71 >> u32(15i))) * 3812015801u);
    let _e76 = q;
    return (f32(_e76) * 0.00000000023283064f);
}

fn noise1D_u0028_f1_u003b(x: ptr<function, f32>) -> f32 {
    var i: f32;
    var f: f32;
    var u: f32;
    var param: f32;
    var param_1: f32;

    let _e69 = (*x);
    i = floor(_e69);
    let _e71 = (*x);
    f = fract(_e71);
    let _e73 = f;
    let _e74 = f;
    let _e76 = f;
    u = ((_e73 * _e74) * (3f - (2f * _e76)));
    let _e80 = i;
    param = _e80;
    let _e81 = hash11_u0028_f1_u003b((&param));
    let _e82 = i;
    param_1 = (_e82 + 1f);
    let _e84 = hash11_u0028_f1_u003b((&param_1));
    let _e85 = u;
    return mix(_e81, _e84, _e85);
}

fn main_1() {
    var r: f32;
    var innerRatio: f32;
    var pRad: f32;
    var fragDist: f32;
    var rd: vec3<f32>;
    var camToPlanet: vec3<f32>;
    var tPlanetClosest: f32;
    var impactDist: f32;
    var t: f32;
    var seed: f32;
    var nCoarse: f32;
    var param_2: f32;
    var nMid: f32;
    var param_3: f32;
    var nFine: f32;
    var param_4: f32;
    var ringlets: f32;
    var density: f32;
    var cassiniCenter: f32;
    var param_5: f32;
    var cassiniDist: f32;
    var cassiniMask: f32;
    var enckeDist: f32;
    var enckeMask: f32;
    var edgeFade: f32;
    var alpha: f32;
    var colorMix: f32;
    var albedo: vec3<f32>;
    var toStar: vec3<f32>;
    var starDist: f32;
    var L: vec3<f32>;
    var shadow: f32;
    var toPlanet: vec3<f32>;
    var tProj: f32;
    var perpDist: f32;
    var pRad_1: f32;
    var V: vec3<f32>;
    var forwardScatter: f32;
    var lightCol: vec3<f32>;
    var ambient: vec3<f32>;
    var lit: vec3<f32>;

    let _e104 = inLocalPos_1;
    r = length(_e104.xz);
    let _e109 = mat.materialParams[0u];
    innerRatio = clamp(_e109, 0.25f, 0.92f);
    let _e111 = r;
    let _e112 = innerRatio;
    let _e114 = r;
    if ((_e111 < _e112) || (_e114 > 1f)) {
        discard;
    }
    let _e119 = ring.planetCenterRad[3u];
    pRad = _e119;
    let _e120 = inWorldPos_1;
    fragDist = length(_e120);
    let _e122 = inWorldPos_1;
    let _e123 = fragDist;
    rd = (_e122 / vec3(max(_e123, 0.0001f)));
    let _e128 = ring.planetCenterRad;
    camToPlanet = _e128.xyz;
    let _e130 = camToPlanet;
    let _e131 = rd;
    tPlanetClosest = dot(_e130, _e131);
    let _e133 = tPlanetClosest;
    let _e135 = fragDist;
    let _e136 = tPlanetClosest;
    if ((_e133 > 0f) && (_e135 > _e136)) {
        let _e139 = camToPlanet;
        let _e140 = rd;
        let _e141 = tPlanetClosest;
        impactDist = length((_e139 - (_e140 * _e141)));
        let _e145 = impactDist;
        let _e146 = pRad;
        if (_e145 <= (_e146 * 1.002f)) {
            discard;
        }
    }
    let _e149 = r;
    let _e150 = innerRatio;
    let _e152 = innerRatio;
    t = ((_e149 - _e150) / max((1f - _e152), 0.001f));
    let _e158 = mat.materialParams[2u];
    seed = _e158;
    let _e159 = t;
    let _e161 = seed;
    param_2 = ((_e159 * 14f) + _e161);
    let _e163 = noise1D_u0028_f1_u003b((&param_2));
    nCoarse = _e163;
    let _e164 = t;
    let _e166 = seed;
    param_3 = ((_e164 * 42f) + (_e166 * 1.7f));
    let _e169 = noise1D_u0028_f1_u003b((&param_3));
    nMid = _e169;
    let _e170 = t;
    let _e172 = seed;
    param_4 = ((_e170 * 115f) + (_e172 * 2.9f));
    let _e175 = noise1D_u0028_f1_u003b((&param_4));
    nFine = _e175;
    let _e176 = t;
    let _e178 = nCoarse;
    let _e181 = seed;
    ringlets = (0.5f + (0.5f * sin((((_e176 * 95f) + (_e178 * 5f)) + _e181))));
    let _e186 = nCoarse;
    let _e188 = nMid;
    let _e191 = nFine;
    let _e194 = ringlets;
    density = ((((0.42f * _e186) + (0.34f * _e188)) + (0.14f * _e191)) + (0.1f * _e194));
    let _e197 = density;
    density = smoothstep(0.16f, 0.86f, _e197);
    let _e199 = seed;
    param_5 = (_e199 + 13f);
    let _e201 = hash11_u0028_f1_u003b((&param_5));
    cassiniCenter = (0.61f + ((_e201 - 0.5f) * 0.06f));
    let _e205 = t;
    let _e206 = cassiniCenter;
    cassiniDist = abs((_e205 - _e206));
    let _e209 = cassiniDist;
    cassiniMask = smoothstep(0.022f, 0.052f, _e209);
    let _e211 = t;
    enckeDist = abs((_e211 - 0.855f));
    let _e214 = enckeDist;
    enckeMask = smoothstep(0.006f, 0.018f, _e214);
    let _e216 = t;
    let _e218 = t;
    edgeFade = (smoothstep(0f, 0.075f, _e216) * smoothstep(1f, 0.91f, _e218));
    let _e221 = density;
    let _e222 = cassiniMask;
    let _e224 = enckeMask;
    let _e226 = edgeFade;
    alpha = clamp(((((_e221 * _e222) * _e224) * _e226) * 0.86f), 0f, 0.9f);
    let _e230 = alpha;
    if (_e230 < 0.01f) {
        discard;
    }
    let _e232 = nMid;
    let _e234 = nCoarse;
    colorMix = clamp(((0.55f * _e232) + (0.45f * smoothstep(0.2f, 0.8f, _e234))), 0f, 1f);
    let _e240 = ring.colorB;
    let _e243 = ring.colorA;
    let _e245 = colorMix;
    albedo = mix(_e240.xyz, _e243.xyz, vec3(_e245));
    let _e249 = scene.lightPosIntensity;
    let _e251 = inWorldPos_1;
    toStar = (_e249.xyz - _e251);
    let _e253 = toStar;
    starDist = length(_e253);
    let _e255 = toStar;
    let _e256 = starDist;
    L = (_e255 / vec3(max(_e256, 0.001f)));
    shadow = 1f;
    let _e261 = ring.planetCenterRad;
    let _e263 = inWorldPos_1;
    toPlanet = (_e261.xyz - _e263);
    let _e265 = toPlanet;
    let _e266 = L;
    tProj = dot(_e265, _e266);
    let _e268 = tProj;
    let _e270 = tProj;
    let _e271 = starDist;
    if ((_e268 > 0f) && (_e270 < _e271)) {
        let _e274 = toPlanet;
        let _e275 = L;
        let _e276 = tProj;
        perpDist = length((_e274 - (_e275 * _e276)));
        let _e282 = ring.planetCenterRad[3u];
        pRad_1 = _e282;
        let _e283 = pRad_1;
        let _e285 = pRad_1;
        let _e287 = perpDist;
        shadow = smoothstep((_e283 * 0.94f), (_e285 * 1.06f), _e287);
    }
    let _e289 = inWorldPos_1;
    V = normalize(-(_e289));
    let _e292 = V;
    let _e294 = L;
    forwardScatter = (pow(max(dot(-(_e292), _e294), 0f), 4f) * 0.28f);
    let _e300 = scene.lightColorTime;
    let _e304 = scene.lightPosIntensity[3u];
    lightCol = (_e300.xyz * _e304);
    let _e307 = scene.ambientColorIntensity;
    let _e311 = scene.ambientColorIntensity[3u];
    ambient = ((_e307.xyz * _e311) * 1.35f);
    let _e314 = albedo;
    let _e315 = ambient;
    let _e316 = lightCol;
    let _e317 = forwardScatter;
    let _e320 = shadow;
    lit = (_e314 * (_e315 + ((_e316 * (0.85f + _e317)) * _e320)));
    let _e324 = lit;
    let _e325 = alpha;
    outFragColor = vec4<f32>(_e324.x, _e324.y, _e324.z, _e325);
    return;
}

@fragment
fn main(@location(2) inLocalPos: vec3<f32>, @location(0) inWorldPos: vec3<f32>, @location(1) inWorldNormal: vec3<f32>, @location(3) inColor: vec4<f32>) -> @location(0) vec4<f32> {
    inLocalPos_1 = inLocalPos;
    inWorldPos_1 = inWorldPos;
    inWorldNormal_1 = inWorldNormal;
    inColor_1 = inColor;
    main_1();
    let _e9 = outFragColor;
    return _e9;
}
