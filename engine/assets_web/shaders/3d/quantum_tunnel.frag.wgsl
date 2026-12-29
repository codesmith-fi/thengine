diagnostic(off, derivative_uniformity);
struct QuantumTunnelUBO {
    warpTimeAspect: vec4<f32>,
    tintColor: vec4<f32>,
}

struct SceneFragmentUBO {
    lightPosIntensity: vec4<f32>,
    lightColorTime: vec4<f32>,
    ambientColorIntensity: vec4<f32>,
    cameraPosPad: vec4<f32>,
}

@group(3) @binding(1)
var<uniform> qt: QuantumTunnelUBO;
var<private> vUV_1: vec2<f32>;
var<private> outFragColor: vec4<f32>;
@group(3) @binding(0)
var<uniform> scene: SceneFragmentUBO;

fn hash21_u0028_vf2_u003b(p: ptr<function, vec2<f32>>) -> f32 {
    var q: vec2<u32>;
    var n: u32;

    let _e80 = (*p);
    q = (bitcast<vec2<u32>>(vec2<i32>(floor(_e80))) * vec2<u32>(1597334673u, 3812015801u));
    let _e86 = q[0u];
    let _e88 = q[1u];
    n = ((_e86 ^ _e88) * 1597334673u);
    let _e91 = n;
    return (f32(_e91) * 0.00000000023283064f);
}

fn main_1() {
    var warp: f32;
    var time: f32;
    var aspect: f32;
    var p_1: vec2<f32>;
    var r: f32;
    var angle: f32;
    var normAngle: f32;
    var tunnelZ: f32;
    var speed: f32;
    var streaks: vec3<f32>;
    var layer: i32;
    var fl: f32;
    var angCells: f32;
    var zScale: f32;
    var layerSpeed: f32;
    var aCoord: f32;
    var zCoord: f32;
    var cell: vec2<f32>;
    var f: vec2<f32>;
    var rnd: f32;
    var param: vec2<f32>;
    var angJitter: f32;
    var param_1: vec2<f32>;
    var angDist: f32;
    var streakWidth: f32;
    var angMask: f32;
    var tailLen: f32;
    var zMask: f32;
    var brightness: f32;
    var starHue: vec3<f32>;
    var param_2: vec2<f32>;
    var wave1_: f32;
    var wave2_: f32;
    var energyWall: f32;
    var centerHole: f32;
    var outerVignette: f32;
    var conduitColor: vec3<f32>;
    var energy: vec3<f32>;
    var ringDist: f32;
    var ring: f32;
    var total: vec3<f32>;
    var veil: f32;
    var rgb: vec3<f32>;

    let _e122 = qt.warpTimeAspect[0u];
    warp = _e122;
    let _e123 = warp;
    if (_e123 <= 0.001f) {
        discard;
    }
    let _e127 = qt.warpTimeAspect[1u];
    time = _e127;
    let _e130 = qt.warpTimeAspect[2u];
    aspect = max(_e130, 0.5f);
    let _e132 = vUV_1;
    p_1 = (_e132 - vec2<f32>(0.5f, 0.5f));
    let _e134 = aspect;
    let _e136 = p_1[0u];
    p_1[0u] = (_e136 * _e134);
    let _e139 = p_1;
    r = length(_e139);
    let _e142 = p_1[1u];
    let _e144 = p_1[0u];
    angle = atan2(_e142, _e144);
    let _e146 = angle;
    normAngle = ((_e146 + 3.1415927f) / 6.2831855f);
    let _e149 = r;
    tunnelZ = (0.36f / (_e149 + 0.055f));
    let _e152 = warp;
    speed = (3.2f + (7.5f * _e152));
    streaks = vec3<f32>(0f, 0f, 0f);
    layer = 0i;
    loop {
        let _e155 = layer;
        if (_e155 < 3i) {
            let _e157 = layer;
            fl = f32(_e157);
            let _e159 = fl;
            angCells = (42f + (_e159 * 26f));
            let _e162 = fl;
            zScale = (2.6f + (_e162 * 1.4f));
            let _e165 = speed;
            let _e166 = fl;
            layerSpeed = (_e165 * (0.75f + (_e166 * 0.35f)));
            let _e170 = normAngle;
            let _e171 = angCells;
            aCoord = (_e170 * _e171);
            let _e173 = tunnelZ;
            let _e174 = zScale;
            let _e176 = time;
            let _e177 = layerSpeed;
            zCoord = ((_e173 * _e174) - (_e176 * _e177));
            let _e180 = aCoord;
            let _e182 = zCoord;
            cell = vec2<f32>(floor(_e180), floor(_e182));
            let _e185 = aCoord;
            let _e187 = zCoord;
            f = vec2<f32>(fract(_e185), fract(_e187));
            let _e190 = cell;
            let _e191 = fl;
            let _e193 = fl;
            param = (_e190 + vec2<f32>((_e191 * 73.1f), (_e193 * 19.7f)));
            let _e197 = hash21_u0028_vf2_u003b((&param));
            rnd = _e197;
            let _e198 = rnd;
            if (_e198 > 0.62f) {
                let _e200 = cell;
                param_1 = (_e200 + vec2<f32>(11.3f, 47.9f));
                let _e202 = hash21_u0028_vf2_u003b((&param_1));
                angJitter = ((_e202 * 0.6f) + 0.2f);
                let _e206 = f[0u];
                let _e207 = angJitter;
                angDist = abs((_e206 - _e207));
                let _e210 = warp;
                streakWidth = mix(0.09f, 0.045f, _e210);
                let _e212 = angDist;
                let _e213 = angDist;
                let _e216 = streakWidth;
                let _e217 = streakWidth;
                angMask = exp((-((_e212 * _e213)) / (_e216 * _e217)));
                let _e221 = warp;
                tailLen = mix(0.28f, 0.92f, _e221);
                let _e224 = f[1u];
                let _e226 = tailLen;
                let _e227 = tailLen;
                let _e230 = f[1u];
                zMask = (smoothstep(0f, 0.14f, _e224) * smoothstep(_e226, (_e227 * 0.25f), _e230));
                let _e233 = rnd;
                brightness = ((_e233 - 0.62f) / 0.38f);
                let _e236 = cell;
                param_2 = (_e236 + vec2<f32>(91f, 3f));
                let _e238 = hash21_u0028_vf2_u003b((&param_2));
                starHue = mix(vec3<f32>(0.55f, 0.82f, 1f), vec3<f32>(1f, 0.96f, 0.88f), vec3(_e238));
                let _e241 = starHue;
                let _e242 = angMask;
                let _e243 = zMask;
                let _e245 = brightness;
                let _e248 = fl;
                let _e252 = streaks;
                streaks = (_e252 + ((_e241 * ((_e242 * _e243) * _e245)) * (0.65f + (0.35f * _e248))));
            }
            continue;
        } else {
            break;
        }
        continuing {
            let _e254 = layer;
            layer = (_e254 + 1i);
        }
    }
    let _e256 = tunnelZ;
    let _e258 = time;
    let _e259 = speed;
    let _e263 = angle;
    wave1_ = ((sin((((_e256 * 4.5f) - ((_e258 * _e259) * 1.6f)) + (sin((_e263 * 4f)) * 0.5f))) * 0.5f) + 0.5f);
    let _e271 = angle;
    let _e273 = tunnelZ;
    let _e276 = time;
    wave2_ = ((sin((((_e271 * 10f) + (_e273 * 2f)) - (_e276 * 5f))) * 0.5f) + 0.5f);
    let _e282 = wave1_;
    let _e284 = wave2_;
    energyWall = (pow(_e282, 3f) * (0.35f + (0.65f * _e284)));
    let _e288 = r;
    centerHole = smoothstep(0.04f, 0.28f, _e288);
    let _e290 = r;
    outerVignette = smoothstep(0.1f, 0.82f, _e290);
    let _e293 = qt.tintColor;
    let _e295 = wave2_;
    conduitColor = mix(_e293.xyz, vec3<f32>(0.62f, 0.44f, 1f), vec3((_e295 * 0.45f)));
    let _e299 = conduitColor;
    let _e300 = energyWall;
    let _e302 = outerVignette;
    let _e306 = centerHole;
    energy = ((_e299 * ((_e300 * 0.52f) + (_e302 * 0.28f))) * _e306);
    let _e308 = r;
    let _e309 = warp;
    ringDist = abs((_e308 - mix(0.22f, 0.11f, _e309)));
    let _e313 = ringDist;
    let _e314 = ringDist;
    let _e320 = warp;
    ring = ((exp((-((_e313 * _e314)) / 0.0018f)) * 0.35f) * _e320);
    let _e322 = streaks;
    let _e323 = centerHole;
    let _e326 = energy;
    let _e328 = conduitColor;
    let _e329 = ring;
    let _e332 = warp;
    let _e336 = qt.tintColor[3u];
    total = ((((((_e322 * _e323) * 0.95f) + _e326) + (_e328 * _e329)) * _e332) * _e336);
    let _e340 = qt.warpTimeAspect[3u];
    veil = clamp(_e340, 0f, 1f);
    let _e342 = total;
    let _e343 = veil;
    rgb = (_e342 + (vec3<f32>(0.01f, 0.02f, 0.04f) * _e343));
    let _e346 = rgb;
    let _e347 = veil;
    let _e348 = warp;
    outFragColor = vec4<f32>(_e346.x, _e346.y, _e346.z, max(_e347, (_e348 * 0.35f)));
    return;
}

@fragment
fn main(@location(0) vUV: vec2<f32>) -> @location(0) vec4<f32> {
    vUV_1 = vUV;
    main_1();
    let _e3 = outFragColor;
    return _e3;
}
