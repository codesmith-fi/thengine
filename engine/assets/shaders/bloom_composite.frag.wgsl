diagnostic(off, derivative_uniformity);
struct CompositeParams {
    intensity: f32,
    glitchIntensity: f32,
    glitchTime: f32,
    glitchSeed: f32,
    radialImplosion: f32,
    radialEdgeR: f32,
    radialEdgeG: f32,
    radialEdgeB: f32,
}

var<private> inUV_1: vec2<f32>;
@group(3) @binding(0)
var<uniform> params: CompositeParams;
@group(2) @binding(0)
var sceneTex_texture: texture_2d<f32>;
@group(2) @binding(1)
var sceneTex_sampler: sampler;
@group(2) @binding(2)
var bloomTex_texture: texture_2d<f32>;
@group(2) @binding(3)
var bloomTex_sampler: sampler;
var<private> outFragColor: vec4<f32>;

fn hash21_u0028_vf2_u003b(p: ptr<function, vec2<f32>>) -> f32 {
    let _e61 = (*p);
    (*p) = fract((_e61 * vec2<f32>(123.34f, 456.21f)));
    let _e64 = (*p);
    let _e65 = (*p);
    let _e69 = (*p);
    (*p) = (_e69 + vec2(dot(_e64, (_e65 + vec2(45.32f)))));
    let _e73 = (*p)[0u];
    let _e75 = (*p)[1u];
    return fract((_e73 * _e75));
}

fn main_1() {
    var uv: vec2<f32>;
    var g: f32;
    var implosion: f32;
    var insideBounds: f32;
    var borderGlow: f32;
    var center: vec2<f32>;
    var dir: vec2<f32>;
    var r: f32;
    var invScale: f32;
    var pincushion: f32;
    var boxDist: f32;
    var edgeWidth: f32;
    var distToEdge: f32;
    var edgeMask: f32;
    var t: f32;
    var seed: f32;
    var band: f32;
    var tear: f32;
    var param: vec2<f32>;
    var tearOn: f32;
    var shift: f32;
    var param_1: vec2<f32>;
    var blockY: f32;
    var blockX: f32;
    var spike: f32;
    var param_2: vec2<f32>;
    var param_3: vec2<f32>;
    var color: vec3<f32>;
    var scene: vec3<f32>;
    var bloom: vec3<f32>;
    var aberr: f32;
    var r_1: f32;
    var b: f32;
    var scan: f32;
    var edgeCol: vec3<f32>;

    let _e95 = inUV_1;
    uv = _e95;
    let _e97 = params.glitchIntensity;
    g = clamp(_e97, 0f, 1f);
    let _e100 = params.radialImplosion;
    implosion = clamp(_e100, 0f, 1f);
    insideBounds = 1f;
    borderGlow = 0f;
    let _e102 = implosion;
    if (_e102 > 0.0005f) {
        center = vec2<f32>(0.5f, 0.5f);
        let _e104 = uv;
        let _e105 = center;
        dir = (_e104 - _e105);
        let _e107 = dir;
        r = length(_e107);
        let _e109 = implosion;
        invScale = max(pow((1f - _e109), 1.25f), 0.0008f);
        let _e113 = implosion;
        let _e115 = r;
        let _e116 = r;
        pincushion = (1f + ((0.45f * _e113) * (_e115 * _e116)));
        let _e120 = center;
        let _e121 = dir;
        let _e122 = invScale;
        let _e125 = pincushion;
        uv = (_e120 + ((_e121 / vec2(_e122)) * _e125));
        let _e129 = uv[0u];
        let _e133 = uv[1u];
        boxDist = max(abs((_e129 - 0.5f)), abs((_e133 - 0.5f)));
        let _e137 = boxDist;
        insideBounds = step(_e137, 0.5f);
        let _e139 = invScale;
        edgeWidth = (0.012f / _e139);
        let _e141 = boxDist;
        distToEdge = abs((_e141 - 0.5f));
        let _e144 = edgeWidth;
        let _e146 = distToEdge;
        edgeMask = (1f - smoothstep(0f, max(_e144, 0.002f), _e146));
        let _e149 = edgeMask;
        let _e150 = implosion;
        let _e153 = implosion;
        borderGlow = ((_e149 * smoothstep(0f, 0.06f, _e150)) * (1f - smoothstep(0.94f, 1f, _e153)));
    }
    let _e157 = g;
    let _e159 = insideBounds;
    if ((_e157 > 0.001f) && (_e159 > 0.5f)) {
        let _e163 = params.glitchTime;
        t = _e163;
        let _e165 = params.glitchSeed;
        seed = _e165;
        let _e167 = uv[1u];
        let _e168 = g;
        band = floor((_e167 * (18f + (40f * _e168))));
        let _e173 = band;
        let _e174 = t;
        let _e177 = seed;
        param = vec2<f32>(_e173, (floor((_e174 * 12f)) + _e177));
        let _e180 = hash21_u0028_vf2_u003b((&param));
        tear = _e180;
        let _e181 = g;
        let _e185 = tear;
        tearOn = step((1f - (0.08f + (0.55f * _e181))), _e185);
        let _e187 = band;
        let _e189 = seed;
        let _e190 = t;
        param_1 = vec2<f32>((_e187 * 3.1f), (_e189 + floor((_e190 * 7f))));
        let _e195 = hash21_u0028_vf2_u003b((&param_1));
        let _e197 = g;
        let _e201 = tearOn;
        shift = (((_e195 - 0.5f) * (0.012f + (0.055f * _e197))) * _e201);
        let _e204 = uv[0u];
        let _e205 = shift;
        uv[0u] = fract((_e204 + _e205));
        let _e210 = uv[1u];
        let _e211 = g;
        blockY = floor((_e210 * (6f + (10f * _e211))));
        let _e217 = uv[0u];
        let _e218 = g;
        blockX = floor((_e217 * (8f + (12f * _e218))));
        let _e223 = blockX;
        let _e224 = blockY;
        let _e226 = seed;
        let _e230 = t;
        param_2 = ((vec2<f32>(_e223, _e224) + vec2((_e226 * 0.01f))) + vec2(floor((_e230 * 5f))));
        let _e235 = hash21_u0028_vf2_u003b((&param_2));
        spike = _e235;
        let _e236 = spike;
        let _e237 = g;
        if (_e236 > (1f - (0.04f + (0.22f * _e237)))) {
            let _e243 = uv[1u];
            let _e244 = spike;
            let _e247 = g;
            uv[1u] = fract((_e243 + (((_e244 - 0.5f) * 0.04f) * _e247)));
            let _e253 = uv[0u];
            let _e254 = spike;
            let _e255 = t;
            param_3 = vec2<f32>(_e254, _e255);
            let _e257 = hash21_u0028_vf2_u003b((&param_3));
            let _e260 = g;
            uv[0u] = fract((_e253 + (((_e257 - 0.5f) * 0.03f) * _e260)));
        }
        let _e266 = uv[1u];
        let _e268 = t;
        let _e273 = g;
        let _e276 = uv[0u];
        uv[0u] = (_e276 + ((sin(((_e266 * 900f) + (_e268 * 40f))) * 0.0015f) * _e273));
    }
    color = vec3<f32>(0f, 0f, 0f);
    let _e279 = insideBounds;
    if (_e279 > 0.5f) {
        let _e281 = uv;
        let _e282 = textureSample(sceneTex_texture, sceneTex_sampler, _e281);
        scene = _e282.xyz;
        let _e284 = uv;
        let _e285 = textureSample(bloomTex_texture, bloomTex_sampler, _e284);
        bloom = _e285.xyz;
        let _e287 = g;
        if (_e287 > 0.001f) {
            let _e289 = g;
            aberr = (0.0025f * _e289);
            let _e291 = uv;
            let _e292 = aberr;
            let _e295 = textureSample(sceneTex_texture, sceneTex_sampler, (_e291 + vec2<f32>(_e292, 0f)));
            r_1 = _e295.x;
            let _e297 = uv;
            let _e298 = aberr;
            let _e301 = textureSample(sceneTex_texture, sceneTex_sampler, (_e297 - vec2<f32>(_e298, 0f)));
            b = _e301.z;
            let _e303 = r_1;
            let _e305 = scene[1u];
            let _e306 = b;
            scene = vec3<f32>(_e303, _e305, _e306);
            let _e309 = uv[1u];
            let _e312 = params.glitchTime;
            scan = (0.92f + (0.08f * sin(((_e309 * 1400f) + (_e312 * 25f)))));
            let _e318 = scan;
            let _e319 = g;
            let _e322 = scene;
            scene = (_e322 * mix(1f, _e318, (_e319 * 0.65f)));
        }
        let _e324 = scene;
        let _e325 = bloom;
        let _e327 = params.intensity;
        color = (_e324 + (_e325 * _e327));
    }
    let _e330 = borderGlow;
    if (_e330 > 0.001f) {
        let _e333 = params.radialEdgeR;
        let _e335 = params.radialEdgeG;
        let _e337 = params.radialEdgeB;
        edgeCol = vec3<f32>(_e333, _e335, _e337);
        let _e339 = edgeCol;
        let _e340 = borderGlow;
        let _e343 = color;
        color = (_e343 + ((_e339 * _e340) * 1.35f));
    }
    let _e345 = color;
    outFragColor = vec4<f32>(_e345.x, _e345.y, _e345.z, 1f);
    return;
}

@fragment
fn main(@location(0) inUV: vec2<f32>) -> @location(0) vec4<f32> {
    inUV_1 = inUV;
    main_1();
    let _e3 = outFragColor;
    return _e3;
}
