diagnostic(off, derivative_uniformity);
struct GargantuaParams {
    holePosTime: vec4<f32>,
    radii: vec4<f32>,
    diskNormalSpin: vec4<f32>,
    diskTangentSeed: vec4<f32>,
    qualityParams: vec4<f32>,
    opticalParams: vec4<f32>,
}

struct MaterialFragmentUBO {
    baseColor: vec4<f32>,
    materialParams: vec4<f32>,
}

struct GpuLight {
    posDirIntensity: vec4<f32>,
    colorRange: vec4<f32>,
    dirAtten: vec4<f32>,
    coneType: vec4<f32>,
}

struct SceneFragmentUBO {
    lightPosIntensity: vec4<f32>,
    lightColorTime: vec4<f32>,
    ambientColorIntensity: vec4<f32>,
    cameraPosPad: vec4<f32>,
    lightMeta: vec4<f32>,
    lights: array<GpuLight, 8>,
    secondaryPosIntensity: vec4<f32>,
    secondaryColorPad: vec4<f32>,
    skyBounceDirIntensity: vec4<f32>,
    skyBounceColorPad: vec4<f32>,
}

var<private> inWorldPos_1: vec3<f32>;
@group(3) @binding(2)
var<uniform> bh: GargantuaParams;
var<private> outFragColor: vec4<f32>;
@group(3) @binding(1)
var<uniform> mat: MaterialFragmentUBO;
var<private> inWorldNormal_1: vec3<f32>;
var<private> inLocalPos_1: vec3<f32>;
var<private> inColor_1: vec4<f32>;
@group(3) @binding(0)
var<uniform> scene: SceneFragmentUBO;

fn filmicAccretionTonemap_u0028_vf3_u003b(hdr: ptr<function, vec3<f32>>) -> vec3<f32> {
    var x: vec3<f32>;
    var lum: f32;
    var mapped: vec3<f32>;
    var whiteBleach: f32;
    var mappedLum: f32;

    let _e184 = (*hdr);
    x = max(_e184, vec3<f32>(0f, 0f, 0f));
    let _e186 = x;
    lum = dot(_e186, vec3<f32>(0.2126f, 0.7152f, 0.0722f));
    let _e188 = x;
    let _e189 = x;
    let _e194 = x;
    let _e195 = x;
    mapped = ((_e188 * ((_e189 * 2.35f) + vec3(0.06f))) / ((_e194 * ((_e195 * 2.25f) + vec3(1.55f))) + vec3(0.14f)));
    let _e203 = lum;
    whiteBleach = smoothstep(0.95f, 4.2f, _e203);
    let _e205 = mapped;
    mappedLum = dot(_e205, vec3<f32>(0.2126f, 0.7152f, 0.0722f));
    let _e207 = mapped;
    let _e208 = mappedLum;
    let _e212 = whiteBleach;
    return clamp(mix(_e207, vec3(min(1f, (_e208 * 1.08f))), vec3((_e212 * 0.58f))), vec3(0f), vec3(1f));
}

fn accretionBlackbody_u0028_f1_u003b(temp: ptr<function, f32>) -> vec3<f32> {
    var darkEmber: vec3<f32>;
    var copperAmber: vec3<f32>;
    var warmGold: vec3<f32>;
    var hotCream: vec3<f32>;
    var blueWhite: vec3<f32>;

    darkEmber = vec3<f32>(0.24f, 0.04f, 0.008f);
    copperAmber = vec3<f32>(0.88f, 0.27f, 0.045f);
    warmGold = vec3<f32>(1f, 0.64f, 0.19f);
    hotCream = vec3<f32>(1f, 0.93f, 0.76f);
    blueWhite = vec3<f32>(0.95f, 0.98f, 1f);
    let _e184 = (*temp);
    if (_e184 < 0.28f) {
        let _e186 = darkEmber;
        let _e187 = copperAmber;
        let _e188 = (*temp);
        return mix(_e186, _e187, vec3(clamp((_e188 / 0.28f), 0f, 1f)));
    }
    let _e193 = (*temp);
    if (_e193 < 0.62f) {
        let _e195 = copperAmber;
        let _e196 = warmGold;
        let _e197 = (*temp);
        return mix(_e195, _e196, vec3(((_e197 - 0.28f) / 0.34f)));
    }
    let _e202 = (*temp);
    if (_e202 < 0.98f) {
        let _e204 = warmGold;
        let _e205 = hotCream;
        let _e206 = (*temp);
        return mix(_e204, _e205, vec3(((_e206 - 0.62f) / 0.36f)));
    }
    let _e211 = hotCream;
    let _e212 = blueWhite;
    let _e213 = (*temp);
    return mix(_e211, _e212, vec3(clamp(((_e213 - 0.98f) / 0.55f), 0f, 1f)));
}

fn hash33grad_u0028_vf3_u003b(p: ptr<function, vec3<f32>>) -> vec3<f32> {
    var q: vec3<u32>;
    var v: vec3<f32>;

    let _e181 = (*p);
    q = (bitcast<vec3<u32>>(vec3<i32>(floor(_e181))) * vec3<u32>(1597334673u, 3812015801u, 2798796415u));
    let _e187 = q[0u];
    let _e189 = q[1u];
    let _e192 = q[2u];
    q = (vec3(((_e187 ^ _e189) ^ _e192)) * vec3<u32>(1597334673u, 3812015801u, 2798796415u));
    let _e196 = q;
    v = (((vec3<f32>(_e196) * 0.00000000023283064f) * 2f) - vec3(1f));
    let _e202 = v;
    return normalize((_e202 + vec3<f32>(0.00001f, 0.00001f, 0.00001f)));
}

fn perlin3D_u0028_vf3_u003b(p_1: ptr<function, vec3<f32>>) -> f32 {
    var i: vec3<f32>;
    var f: vec3<f32>;
    var u: vec3<f32>;
    var n000_: f32;
    var param: vec3<f32>;
    var n100_: f32;
    var param_1: vec3<f32>;
    var n010_: f32;
    var param_2: vec3<f32>;
    var n110_: f32;
    var param_3: vec3<f32>;
    var n001_: f32;
    var param_4: vec3<f32>;
    var n101_: f32;
    var param_5: vec3<f32>;
    var n011_: f32;
    var param_6: vec3<f32>;
    var n111_: f32;
    var param_7: vec3<f32>;
    var nx00_: f32;
    var nx10_: f32;
    var nx01_: f32;
    var nx11_: f32;
    var nxy0_: f32;
    var nxy1_: f32;

    let _e204 = (*p_1);
    i = floor(_e204);
    let _e206 = (*p_1);
    f = fract(_e206);
    let _e208 = f;
    let _e209 = f;
    let _e211 = f;
    let _e213 = f;
    let _e214 = f;
    u = (((_e208 * _e209) * _e211) * ((_e213 * ((_e214 * 6f) - vec3(15f))) + vec3(10f)));
    let _e222 = i;
    param = (_e222 + vec3<f32>(0f, 0f, 0f));
    let _e224 = hash33grad_u0028_vf3_u003b((&param));
    let _e225 = f;
    n000_ = dot(_e224, (_e225 - vec3<f32>(0f, 0f, 0f)));
    let _e228 = i;
    param_1 = (_e228 + vec3<f32>(1f, 0f, 0f));
    let _e230 = hash33grad_u0028_vf3_u003b((&param_1));
    let _e231 = f;
    n100_ = dot(_e230, (_e231 - vec3<f32>(1f, 0f, 0f)));
    let _e234 = i;
    param_2 = (_e234 + vec3<f32>(0f, 1f, 0f));
    let _e236 = hash33grad_u0028_vf3_u003b((&param_2));
    let _e237 = f;
    n010_ = dot(_e236, (_e237 - vec3<f32>(0f, 1f, 0f)));
    let _e240 = i;
    param_3 = (_e240 + vec3<f32>(1f, 1f, 0f));
    let _e242 = hash33grad_u0028_vf3_u003b((&param_3));
    let _e243 = f;
    n110_ = dot(_e242, (_e243 - vec3<f32>(1f, 1f, 0f)));
    let _e246 = i;
    param_4 = (_e246 + vec3<f32>(0f, 0f, 1f));
    let _e248 = hash33grad_u0028_vf3_u003b((&param_4));
    let _e249 = f;
    n001_ = dot(_e248, (_e249 - vec3<f32>(0f, 0f, 1f)));
    let _e252 = i;
    param_5 = (_e252 + vec3<f32>(1f, 0f, 1f));
    let _e254 = hash33grad_u0028_vf3_u003b((&param_5));
    let _e255 = f;
    n101_ = dot(_e254, (_e255 - vec3<f32>(1f, 0f, 1f)));
    let _e258 = i;
    param_6 = (_e258 + vec3<f32>(0f, 1f, 1f));
    let _e260 = hash33grad_u0028_vf3_u003b((&param_6));
    let _e261 = f;
    n011_ = dot(_e260, (_e261 - vec3<f32>(0f, 1f, 1f)));
    let _e264 = i;
    param_7 = (_e264 + vec3<f32>(1f, 1f, 1f));
    let _e266 = hash33grad_u0028_vf3_u003b((&param_7));
    let _e267 = f;
    n111_ = dot(_e266, (_e267 - vec3<f32>(1f, 1f, 1f)));
    let _e270 = n000_;
    let _e271 = n100_;
    let _e273 = u[0u];
    nx00_ = mix(_e270, _e271, _e273);
    let _e275 = n010_;
    let _e276 = n110_;
    let _e278 = u[0u];
    nx10_ = mix(_e275, _e276, _e278);
    let _e280 = n001_;
    let _e281 = n101_;
    let _e283 = u[0u];
    nx01_ = mix(_e280, _e281, _e283);
    let _e285 = n011_;
    let _e286 = n111_;
    let _e288 = u[0u];
    nx11_ = mix(_e285, _e286, _e288);
    let _e290 = nx00_;
    let _e291 = nx10_;
    let _e293 = u[1u];
    nxy0_ = mix(_e290, _e291, _e293);
    let _e295 = nx01_;
    let _e296 = nx11_;
    let _e298 = u[1u];
    nxy1_ = mix(_e295, _e296, _e298);
    let _e300 = nxy0_;
    let _e301 = nxy1_;
    let _e303 = u[2u];
    return ((mix(_e300, _e301, _e303) * 0.5f) + 0.5f);
}

fn sampleAccretionDisk_u0028_vf3_u003b_vf3_u003b_f1_u003b_f1_u003b_f1_u003b_f1_u003b_f1_u003b_f1_u003b_i1_u003b_f1_u003b_vf3_u003b_f1_u003b(hitPos: ptr<function, vec3<f32>>, rayVel: ptr<function, vec3<f32>>, u_eh: ptr<function, f32>, rInner: ptr<function, f32>, rOuter: ptr<function, f32>, spin: ptr<function, f32>, u_time: ptr<function, f32>, seedOffset: ptr<function, f32>, maxOctaves: ptr<function, i32>, lensQuality: ptr<function, f32>, outEmission: ptr<function, vec3<f32>>, outOpacity: ptr<function, f32>) {
    var r: f32;
    var span: f32;
    var rNorm: f32;
    var spinSign: f32;
    var spinMag: f32;
    var phi: f32;
    var logR: f32;
    var rigidRot: f32;
    var baseSpiral: f32;
    var keplerShear: f32;
    var cycle: f32;
    var ph0_: f32;
    var ph1_: f32;
    var w0_: f32;
    var phi0_: f32;
    var phi1_: f32;
    var flowCoord0_: vec3<f32>;
    var flowCoord1_: vec3<f32>;
    var coarseFlow: f32;
    var param_8: vec3<f32>;
    var param_9: vec3<f32>;
    var warpedRNorm: f32;
    var phiMain: f32;
    var fbmSum: f32;
    var fbmWeight: f32;
    var amp: f32;
    var azimRadius: f32;
    var radFreq: f32;
    var oct: i32;
    var octTwist: f32;
    var nPos: vec3<f32>;
    var n: f32;
    var param_10: vec3<f32>;
    var ridge: f32;
    var layer: f32;
    var filaments: f32;
    var local: f32;
    var fineRings: f32;
    var innerFade: f32;
    var outerBase: f32;
    var radialEnv: f32;
    var dustRift: f32;
    var density: f32;
    var radialDir: vec3<f32>;
    var local_1: vec3<f32>;
    var orbitDir: vec3<f32>;
    var rayDirNorm: vec3<f32>;
    var beta: f32;
    var gamma: f32;
    var muLos: f32;
    var gravRedshift: f32;
    var dopplerD: f32;
    var beaming: f32;
    var radialTemp: f32;
    var emitTemp: f32;
    var obsTemp: f32;
    var plasmaCol: vec3<f32>;
    var param_11: f32;
    var innerCoreBoost: f32;
    var emissionStrength: f32;
    var coreOpacity: f32;

    let _e251 = (*hitPos);
    r = length(_e251.xz);
    let _e254 = (*rOuter);
    let _e255 = (*rInner);
    span = max((_e254 - _e255), 1f);
    let _e258 = r;
    let _e259 = (*rInner);
    let _e261 = span;
    rNorm = ((_e258 - _e259) / _e261);
    let _e263 = rNorm;
    let _e265 = rNorm;
    if ((_e263 <= -0.04f) || (_e265 >= 1.04f)) {
        (*outEmission) = vec3<f32>(0f, 0f, 0f);
        (*outOpacity) = 0f;
        return;
    }
    let _e268 = (*spin);
    spinSign = select(-1f, 1f, (_e268 >= 0f));
    let _e271 = (*spin);
    spinMag = max(abs(_e271), 0.08f);
    let _e275 = (*hitPos)[2u];
    let _e277 = (*hitPos)[0u];
    phi = atan2(_e275, _e277);
    let _e279 = r;
    let _e281 = (*rInner);
    logR = log((max(_e279, 1f) / max(_e281, 1f)));
    let _e285 = (*u_time);
    let _e286 = (*spin);
    rigidRot = ((_e285 * _e286) * 0.62f);
    let _e289 = spinSign;
    let _e292 = logR;
    baseSpiral = ((-(_e289) * 3.85f) * _e292);
    let _e294 = (*spin);
    let _e295 = rNorm;
    keplerShear = (_e294 * (1.45f / pow((1f + (max(_e295, 0f) * 3.4f)), 1.15f)));
    let _e302 = (*u_time);
    let _e303 = spinMag;
    cycle = ((_e302 * _e303) * 0.22f);
    let _e306 = cycle;
    ph0_ = fract(_e306);
    let _e308 = cycle;
    ph1_ = fract((_e308 + 0.5f));
    let _e311 = ph0_;
    w0_ = (0.5f - (0.5f * cos((6.2831855f * _e311))));
    let _e316 = phi;
    let _e317 = rigidRot;
    let _e319 = baseSpiral;
    let _e321 = keplerShear;
    let _e322 = ph0_;
    phi0_ = (((_e316 + _e317) + _e319) + ((_e321 * (_e322 - 0.5f)) * 2.8f));
    let _e327 = phi;
    let _e328 = rigidRot;
    let _e330 = baseSpiral;
    let _e332 = keplerShear;
    let _e333 = ph1_;
    phi1_ = (((_e327 + _e328) + _e330) + ((_e332 * (_e333 - 0.5f)) * 2.8f));
    let _e338 = phi0_;
    let _e341 = phi0_;
    let _e344 = rNorm;
    let _e346 = (*seedOffset);
    flowCoord0_ = vec3<f32>((cos(_e338) * 1.85f), (sin(_e341) * 1.85f), ((_e344 * 7.5f) + _e346));
    let _e349 = phi1_;
    let _e352 = phi1_;
    let _e355 = rNorm;
    let _e357 = (*seedOffset);
    flowCoord1_ = vec3<f32>((cos(_e349) * 1.85f), (sin(_e352) * 1.85f), (((_e355 * 7.5f) + _e357) + 19.3f));
    let _e361 = flowCoord1_;
    param_8 = _e361;
    let _e362 = perlin3D_u0028_vf3_u003b((&param_8));
    let _e363 = flowCoord0_;
    param_9 = _e363;
    let _e364 = perlin3D_u0028_vf3_u003b((&param_9));
    let _e365 = w0_;
    coarseFlow = mix(_e362, _e364, _e365);
    let _e367 = rNorm;
    let _e368 = coarseFlow;
    warpedRNorm = (_e367 + ((_e368 - 0.5f) * 0.075f));
    let _e372 = phi;
    let _e373 = rigidRot;
    let _e375 = baseSpiral;
    let _e377 = coarseFlow;
    phiMain = (((_e372 + _e373) + _e375) + ((_e377 - 0.5f) * 0.55f));
    fbmSum = 0f;
    fbmWeight = 0f;
    amp = 0.55f;
    azimRadius = 2.35f;
    radFreq = 16.5f;
    oct = 0i;
    loop {
        let _e381 = oct;
        if (_e381 < 6i) {
            let _e383 = oct;
            let _e384 = (*maxOctaves);
            if (_e383 >= _e384) {
                break;
            }
            let _e386 = phiMain;
            let _e387 = spinSign;
            let _e388 = oct;
            let _e392 = logR;
            octTwist = (_e386 - (((_e387 * f32(_e388)) * 0.65f) * _e392));
            let _e395 = octTwist;
            let _e397 = azimRadius;
            let _e399 = octTwist;
            let _e401 = azimRadius;
            let _e403 = warpedRNorm;
            let _e404 = radFreq;
            let _e406 = (*seedOffset);
            let _e408 = oct;
            nPos = vec3<f32>((cos(_e395) * _e397), (sin(_e399) * _e401), (((_e403 * _e404) + _e406) + (f32(_e408) * 13.7f)));
            let _e413 = nPos;
            param_10 = _e413;
            let _e414 = perlin3D_u0028_vf3_u003b((&param_10));
            n = _e414;
            let _e415 = n;
            ridge = (1f - abs(((_e415 * 2f) - 1f)));
            let _e420 = n;
            let _e421 = ridge;
            let _e422 = ridge;
            let _e424 = oct;
            layer = mix(_e420, (_e421 * _e422), (0.42f + (0.08f * f32(_e424))));
            let _e429 = amp;
            let _e430 = layer;
            let _e432 = fbmSum;
            fbmSum = (_e432 + (_e429 * _e430));
            let _e434 = amp;
            let _e435 = fbmWeight;
            fbmWeight = (_e435 + _e434);
            let _e437 = amp;
            amp = (_e437 * 0.52f);
            let _e439 = azimRadius;
            azimRadius = (_e439 * 1.62f);
            let _e441 = radFreq;
            radFreq = (_e441 * 2.06f);
            continue;
        } else {
            break;
        }
        continuing {
            let _e443 = oct;
            oct = (_e443 + 1i);
        }
    }
    let _e445 = fbmWeight;
    if (_e445 > 0f) {
        let _e447 = fbmSum;
        let _e448 = fbmWeight;
        local = (_e447 / _e448);
    } else {
        local = 0.5f;
    }
    let _e450 = local;
    filaments = _e450;
    let _e451 = warpedRNorm;
    let _e453 = coarseFlow;
    fineRings = (0.5f + (0.5f * sin(((_e451 * 46f) + (_e453 * 4.2f)))));
    let _e459 = filaments;
    let _e460 = filaments;
    let _e461 = fineRings;
    let _e465 = (*lensQuality);
    filaments = clamp(mix(_e459, (_e460 * (0.68f + (0.58f * _e461))), (0.35f + (0.35f * _e465))), 0f, 1.25f);
    let _e470 = rNorm;
    innerFade = smoothstep(-0.015f, 0.055f, _e470);
    let _e472 = rNorm;
    let _e473 = filaments;
    outerBase = (1f - smoothstep(0.28f, 1.02f, (_e472 + ((_e473 - 0.5f) * 0.14f))));
    let _e479 = innerFade;
    let _e480 = outerBase;
    radialEnv = (_e479 * pow(clamp(_e480, 0f, 1f), 1.28f));
    let _e484 = filaments;
    let _e486 = rNorm;
    dustRift = (smoothstep(0.52f, 0.16f, _e484) * smoothstep(0.14f, 0.58f, _e486));
    let _e489 = radialEnv;
    let _e490 = filaments;
    density = (_e489 * mix(0.22f, 1.28f, smoothstep(0.12f, 0.86f, _e490)));
    let _e494 = r;
    if (_e494 > 0.0001f) {
        let _e497 = (*hitPos)[0u];
        let _e498 = r;
        let _e501 = (*hitPos)[2u];
        let _e502 = r;
        local_1 = vec3<f32>((_e497 / _e498), 0f, (_e501 / _e502));
    } else {
        local_1 = vec3<f32>(1f, 0f, 0f);
    }
    let _e505 = local_1;
    radialDir = _e505;
    let _e506 = spinSign;
    let _e508 = radialDir[2u];
    let _e511 = radialDir[0u];
    orbitDir = (vec3<f32>(-(_e508), 0f, _e511) * _e506);
    let _e514 = (*rayVel);
    rayDirNorm = normalize(_e514);
    let _e516 = (*u_eh);
    let _e518 = r;
    let _e519 = (*u_eh);
    let _e522 = (*u_eh);
    beta = clamp(sqrt(((0.54f * _e516) / max((_e518 - (0.5f * _e519)), (0.35f * _e522)))), 0.08f, 0.56f);
    let _e528 = beta;
    let _e529 = beta;
    gamma = inverseSqrt(max((1f - (_e528 * _e529)), 0.25f));
    let _e534 = orbitDir;
    let _e535 = rayDirNorm;
    muLos = dot(_e534, -(_e535));
    let _e538 = (*u_eh);
    let _e539 = r;
    let _e540 = (*u_eh);
    gravRedshift = sqrt(clamp((1f - (_e538 / max(_e539, (1.15f * _e540)))), 0.24f, 1f));
    let _e547 = gravRedshift;
    let _e548 = gamma;
    let _e549 = beta;
    let _e550 = muLos;
    dopplerD = (_e547 / (_e548 * (1f - (_e549 * _e550))));
    let _e555 = dopplerD;
    beaming = pow(clamp(_e555, 0.38f, 1.82f), 2.75f);
    let _e558 = rNorm;
    radialTemp = pow(clamp((1f - (_e558 * 0.92f)), 0f, 1f), 0.78f);
    let _e563 = radialTemp;
    let _e565 = filaments;
    let _e568 = dustRift;
    emitTemp = (((_e563 * 0.86f) + (_e565 * 0.26f)) - (_e568 * 0.28f));
    let _e571 = emitTemp;
    let _e572 = dopplerD;
    obsTemp = clamp((_e571 * pow(clamp(_e572, 0.45f, 1.75f), 0.82f)), 0.04f, 1.55f);
    let _e577 = obsTemp;
    param_11 = _e577;
    let _e578 = accretionBlackbody_u0028_f1_u003b((&param_11));
    plasmaCol = _e578;
    let _e579 = rNorm;
    innerCoreBoost = (1f + (1.65f * exp((-(max(_e579, 0f)) * 7.2f))));
    let _e586 = density;
    let _e587 = beaming;
    let _e589 = innerCoreBoost;
    let _e591 = dustRift;
    emissionStrength = ((((_e586 * _e587) * _e589) * (1f - (_e591 * 0.6f))) * 2.05f);
    let _e596 = plasmaCol;
    let _e597 = emissionStrength;
    (*outEmission) = (_e596 * _e597);
    let _e599 = rNorm;
    coreOpacity = pow(clamp((1f - max(_e599, 0f)), 0f, 1f), 1.55f);
    let _e604 = radialEnv;
    let _e605 = coreOpacity;
    let _e607 = filaments;
    let _e611 = dustRift;
    (*outOpacity) = clamp((_e604 * ((0.16f + ((0.66f * _e605) * smoothstep(0.14f, 0.78f, _e607))) + (0.32f * _e611))), 0f, 0.94f);
    return;
}

fn main_1() {
    var rd: vec3<f32>;
    var pixelAngle: f32;
    var geomVis: f32;
    var hole: vec3<f32>;
    var u_time_1: f32;
    var u_eh_1: f32;
    var u_pr: f32;
    var u_di: f32;
    var u_do: f32;
    var rInnerEff: f32;
    var shellR: f32;
    var spin_1: f32;
    var spinSign_1: f32;
    var seedOffset_1: f32;
    var maxSteps: i32;
    var stepScale: f32;
    var maxOctaves_1: i32;
    var lensQuality_1: f32;
    var lensSmooth: f32;
    var maxCrossings: i32;
    var N: vec3<f32>;
    var T: vec3<f32>;
    var B: vec3<f32>;
    var toLocal: mat3x3<f32>;
    var roL: vec3<f32>;
    var rdL: vec3<f32>;
    var camDist: f32;
    var pixelWorldWidth: f32;
    var marchR: f32;
    var bMarch: f32;
    var cMarch: f32;
    var discMarch: f32;
    var sqrtMarch: f32;
    var tExitMarch: f32;
    var tEntry: f32;
    var p_2: vec3<f32>;
    var r0_: f32;
    var rHat0_: vec3<f32>;
    var vRad0_: f32;
    var lapseInv: f32;
    var v_1: vec3<f32>;
    var hVec: vec3<f32>;
    var h2_: f32;
    var bImpact: f32;
    var bCrit: f32;
    var r2_: f32;
    var invR: f32;
    var invR2_: f32;
    var acc: vec3<f32>;
    var accumRGB: vec3<f32>;
    var transmittance: f32;
    var slabWeightSum: f32;
    var slabOpticalPath: f32;
    var slabPosAccum: vec3<f32>;
    var slabVelAccum: vec3<f32>;
    var hitHorizon: bool;
    var diskCrossings: i32;
    var rMin: f32;
    var marchEscapeR2_: f32;
    var diskEscapeMinR2_: f32;
    var i_1: i32;
    var rCur: f32;
    var dr: f32;
    var outboundBoost: f32;
    var ds: f32;
    var dLambda: f32;
    var pNext: vec3<f32>;
    var rNext2_: f32;
    var invRNext: f32;
    var invRNext2_: f32;
    var accNext: vec3<f32>;
    var vNext: vec3<f32>;
    var seg: vec3<f32>;
    var segLen2_: f32;
    var tSegClosest: f32;
    var pSegClosest: vec3<f32>;
    var rSegMin2_: f32;
    var capturedThisStep: bool;
    var pEnd: vec3<f32>;
    var vEnd: vec3<f32>;
    var local_2: vec3<f32>;
    var denomY: f32;
    var tau: f32;
    var local_3: f32;
    var hitPos_1: vec3<f32>;
    var hitVel: vec3<f32>;
    var rHit: f32;
    var sampleE: vec3<f32>;
    var sampleA: f32;
    var param_12: vec3<f32>;
    var param_13: vec3<f32>;
    var param_14: f32;
    var param_15: f32;
    var param_16: f32;
    var param_17: f32;
    var param_18: f32;
    var param_19: f32;
    var param_20: i32;
    var param_21: f32;
    var param_22: vec3<f32>;
    var param_23: f32;
    var hitDir: vec3<f32>;
    var sheetWeight: f32;
    var isBackLensed: bool;
    var lensedBoost: f32;
    var local_4: f32;
    var midP: vec3<f32>;
    var rMid: f32;
    var rMidNorm: f32;
    var halfThick: f32;
    var absY: f32;
    var vertProfile: f32;
    var radProfile: f32;
    var segLen: f32;
    var midDir: vec3<f32>;
    var edgeFactor: f32;
    var stepW: f32;
    var tRem: f32;
    var hitPos_2: vec3<f32>;
    var rHit_1: f32;
    var sampleE_1: vec3<f32>;
    var sampleA_1: f32;
    var param_24: vec3<f32>;
    var param_25: vec3<f32>;
    var param_26: f32;
    var param_27: f32;
    var param_28: f32;
    var param_29: f32;
    var param_30: f32;
    var param_31: f32;
    var param_32: i32;
    var param_33: f32;
    var param_34: vec3<f32>;
    var param_35: f32;
    var hitDir_1: vec3<f32>;
    var sheetWeight_1: f32;
    var lensedBoost_1: f32;
    var avgSlabPos: vec3<f32>;
    var avgSlabVel: vec3<f32>;
    var volOctaves: i32;
    var volE: vec3<f32>;
    var volA: f32;
    var param_36: vec3<f32>;
    var param_37: vec3<f32>;
    var param_38: f32;
    var param_39: f32;
    var param_40: f32;
    var param_41: f32;
    var param_42: f32;
    var param_43: f32;
    var param_44: i32;
    var param_45: f32;
    var param_46: vec3<f32>;
    var param_47: f32;
    var slabStrength: f32;
    var approachingHemisphere: bool;
    var shadowEdgeAA: f32;
    var shadowMask: f32;
    var closestUnbent: vec3<f32>;
    var photonRGB: vec3<f32>;
    var ringWidth: f32;
    var ringCenter: f32;
    var dRing: f32;
    var outsideShadow: f32;
    var primaryRing: f32;
    var innerHalo: f32;
    var spinAlign: f32;
    var ringDoppler: f32;
    var ringTint: vec3<f32>;
    var eqAlign: f32;
    var horizSpan: f32;
    var anamorphicTint: vec3<f32>;
    var closePull: f32;
    var exposure: f32;
    var totalHDR: vec3<f32>;
    var tonemapped: vec3<f32>;
    var param_48: vec3<f32>;
    var rayPerp: f32;
    var outerFade: f32;
    var diskOpacity: f32;
    var occlusionAlpha: f32;
    var peakEmission: f32;
    var outA: f32;
    var srcRGB: vec3<f32>;
    var phi_1254_: bool;
    var phi_1376_: bool;
    var phi_1456_: bool;
    var phi_1560_: bool;
    var phi_1693_: bool;
    var phi_1719_: bool;
    var phi_1726_: bool;
    var phi_1735_: bool;
    var phi_1742_: bool;
    var phi_1776_: bool;
    var phi_1936_: bool;

    let _e362 = inWorldPos_1;
    rd = normalize(_e362);
    let _e364 = rd;
    let _e365 = dpdx(_e364);
    let _e367 = rd;
    let _e368 = dpdy(_e367);
    pixelAngle = max(length(_e365), length(_e368));
    let _e373 = bh.opticalParams[3u];
    geomVis = _e373;
    let _e374 = geomVis;
    if (_e374 <= 0.002f) {
        discard;
    }
    let _e377 = bh.holePosTime;
    hole = _e377.xyz;
    let _e381 = bh.holePosTime[3u];
    u_time_1 = _e381;
    let _e384 = bh.radii[0u];
    u_eh_1 = max(_e384, 1f);
    let _e388 = bh.radii[1u];
    let _e389 = u_eh_1;
    u_pr = max(_e388, (_e389 * 1.45f));
    let _e394 = bh.radii[2u];
    let _e395 = u_pr;
    u_di = max(_e394, (_e395 * 1.02f));
    let _e400 = bh.radii[3u];
    let _e401 = u_di;
    u_do = max(_e400, (_e401 + 4f));
    let _e404 = u_pr;
    let _e406 = u_di;
    rInnerEff = mix((_e404 * 1.03f), _e406, 0.4f);
    let _e410 = bh.opticalParams[0u];
    let _e411 = u_do;
    shellR = max(_e410, (_e411 * 1.75f));
    let _e416 = bh.diskNormalSpin[3u];
    spin_1 = _e416;
    let _e417 = spin_1;
    spinSign_1 = select(-1f, 1f, (_e417 >= 0f));
    let _e422 = bh.diskTangentSeed[3u];
    seedOffset_1 = _e422;
    let _e425 = bh.qualityParams[0u];
    maxSteps = clamp(i32((_e425 + 0.5f)), 16i, 96i);
    let _e431 = bh.qualityParams[1u];
    stepScale = clamp(_e431, 0.15f, 2.4f);
    let _e435 = bh.qualityParams[2u];
    maxOctaves_1 = clamp(i32((_e435 + 0.5f)), 2i, 6i);
    let _e441 = bh.qualityParams[3u];
    lensQuality_1 = clamp(_e441, 0f, 1f);
    let _e445 = bh.opticalParams[1u];
    lensSmooth = max(_e445, 0.75f);
    let _e449 = bh.opticalParams[2u];
    maxCrossings = clamp(i32((_e449 + 0.5f)), 2i, 3i);
    let _e454 = bh.diskNormalSpin;
    N = normalize(_e454.xyz);
    let _e458 = bh.diskTangentSeed;
    T = normalize(_e458.xyz);
    let _e461 = T;
    let _e462 = N;
    let _e463 = T;
    let _e464 = N;
    T = normalize((_e461 - (_e462 * dot(_e463, _e464))));
    let _e469 = N;
    let _e470 = T;
    B = cross(_e469, _e470);
    let _e472 = T;
    let _e473 = N;
    let _e474 = B;
    toLocal = transpose(mat3x3<f32>(vec3<f32>(_e472.x, _e472.y, _e472.z), vec3<f32>(_e473.x, _e473.y, _e473.z), vec3<f32>(_e474.x, _e474.y, _e474.z)));
    let _e489 = toLocal;
    let _e490 = hole;
    roL = (_e489 * -(_e490));
    let _e493 = toLocal;
    let _e494 = rd;
    rdL = (_e493 * _e494);
    let _e496 = roL;
    camDist = length(_e496);
    let _e498 = pixelAngle;
    let _e499 = camDist;
    let _e500 = u_eh_1;
    let _e504 = u_eh_1;
    pixelWorldWidth = max((_e498 * max(_e499, (_e500 * 2f))), (_e504 * 0.012f));
    let _e507 = shellR;
    let _e509 = u_do;
    let _e511 = u_eh_1;
    marchR = min((_e507 * 0.98f), max((_e509 * 1.72f), (_e511 * 15f)));
    let _e515 = roL;
    let _e516 = rdL;
    bMarch = dot(_e515, _e516);
    let _e518 = roL;
    let _e519 = roL;
    let _e521 = marchR;
    let _e522 = marchR;
    cMarch = (dot(_e518, _e519) - (_e521 * _e522));
    let _e525 = bMarch;
    let _e526 = bMarch;
    let _e528 = cMarch;
    discMarch = ((_e525 * _e526) - _e528);
    let _e530 = discMarch;
    if (_e530 < 0f) {
        discard;
    }
    let _e532 = discMarch;
    sqrtMarch = sqrt(_e532);
    let _e534 = bMarch;
    let _e536 = sqrtMarch;
    tExitMarch = (-(_e534) + _e536);
    let _e538 = tExitMarch;
    if (_e538 <= 0f) {
        discard;
    }
    let _e540 = bMarch;
    let _e542 = sqrtMarch;
    tEntry = max((-(_e540) - _e542), 0f);
    let _e545 = roL;
    let _e546 = rdL;
    let _e547 = tEntry;
    p_2 = (_e545 + (_e546 * _e547));
    let _e550 = p_2;
    r0_ = length(_e550);
    let _e552 = r0_;
    let _e553 = u_eh_1;
    if (_e552 <= (_e553 * 1.005f)) {
        let _e556 = geomVis;
        outFragColor = vec4<f32>(0f, 0f, 0f, _e556);
        return;
    }
    let _e558 = p_2;
    let _e559 = r0_;
    rHat0_ = (_e558 / vec3(_e559));
    let _e562 = rHat0_;
    let _e563 = rdL;
    vRad0_ = dot(_e562, _e563);
    let _e565 = u_eh_1;
    let _e566 = r0_;
    lapseInv = inverseSqrt(max((1f - (_e565 / _e566)), 0.06f));
    let _e571 = rHat0_;
    let _e572 = vRad0_;
    let _e574 = rdL;
    let _e575 = rHat0_;
    let _e576 = vRad0_;
    let _e579 = lapseInv;
    v_1 = ((_e571 * _e572) + ((_e574 - (_e575 * _e576)) * _e579));
    let _e582 = p_2;
    let _e583 = v_1;
    hVec = cross(_e582, _e583);
    let _e585 = hVec;
    let _e586 = hVec;
    h2_ = dot(_e585, _e586);
    let _e588 = h2_;
    bImpact = sqrt(_e588);
    let _e590 = u_eh_1;
    bCrit = (2.598076f * _e590);
    let _e592 = p_2;
    let _e593 = p_2;
    r2_ = dot(_e592, _e593);
    let _e595 = r2_;
    invR = inverseSqrt(max(_e595, 0.0001f));
    let _e598 = invR;
    let _e599 = invR;
    invR2_ = (_e598 * _e599);
    let _e601 = p_2;
    let _e602 = u_eh_1;
    let _e604 = h2_;
    let _e606 = invR2_;
    let _e608 = invR2_;
    let _e610 = invR;
    acc = (_e601 * (((((-1.5f * _e602) * _e604) * _e606) * _e608) * _e610));
    accumRGB = vec3<f32>(0f, 0f, 0f);
    transmittance = 1f;
    slabWeightSum = 0f;
    slabOpticalPath = 0f;
    slabPosAccum = vec3<f32>(0f, 0f, 0f);
    slabVelAccum = vec3<f32>(0f, 0f, 0f);
    hitHorizon = false;
    diskCrossings = 0i;
    let _e613 = r0_;
    rMin = _e613;
    let _e614 = marchR;
    let _e616 = marchR;
    marchEscapeR2_ = ((_e614 * 1.12f) * (_e616 * 1.12f));
    let _e619 = u_do;
    let _e621 = u_do;
    diskEscapeMinR2_ = ((_e619 * 1.18f) * (_e621 * 1.18f));
    i_1 = 0i;
    loop {
        let _e624 = i_1;
        if (_e624 < 96i) {
            let _e626 = i_1;
            let _e627 = maxSteps;
            let _e629 = transmittance;
            if ((_e626 >= _e627) || (_e629 < 0.015f)) {
                break;
            }
            let _e632 = r2_;
            rCur = sqrt(_e632);
            let _e634 = rMin;
            let _e635 = rCur;
            rMin = min(_e634, _e635);
            let _e637 = rCur;
            let _e638 = u_eh_1;
            let _e640 = u_eh_1;
            dr = max((_e637 - _e638), (0.12f * _e640));
            let _e643 = p_2;
            let _e644 = v_1;
            let _e646 = (dot(_e643, _e644) > 0f);
            phi_1254_ = _e646;
            if _e646 {
                let _e647 = rCur;
                let _e648 = u_eh_1;
                phi_1254_ = (_e647 > (2.35f * _e648));
            }
            let _e652 = phi_1254_;
            outboundBoost = select(1f, 1.35f, _e652);
            let _e654 = stepScale;
            let _e655 = outboundBoost;
            let _e657 = u_eh_1;
            let _e659 = u_eh_1;
            let _e661 = dr;
            let _e662 = dr;
            let _e665 = u_eh_1;
            ds = ((_e654 * _e655) * min((4.8f * _e657), ((0.24f * _e659) + ((0.16f * (_e661 * _e662)) / _e665))));
            let _e670 = ds;
            let _e671 = v_1;
            dLambda = (_e670 / max(length(_e671), 1f));
            let _e675 = p_2;
            let _e676 = v_1;
            let _e677 = dLambda;
            let _e680 = dLambda;
            let _e682 = dLambda;
            let _e684 = acc;
            pNext = ((_e675 + (_e676 * _e677)) + (_e684 * ((0.5f * _e680) * _e682)));
            let _e687 = pNext;
            let _e688 = pNext;
            rNext2_ = dot(_e687, _e688);
            let _e690 = rNext2_;
            invRNext = inverseSqrt(max(_e690, 0.0001f));
            let _e693 = invRNext;
            let _e694 = invRNext;
            invRNext2_ = (_e693 * _e694);
            let _e696 = pNext;
            let _e697 = u_eh_1;
            let _e699 = h2_;
            let _e701 = invRNext2_;
            let _e703 = invRNext2_;
            let _e705 = invRNext;
            accNext = (_e696 * (((((-1.5f * _e697) * _e699) * _e701) * _e703) * _e705));
            let _e708 = v_1;
            let _e709 = dLambda;
            let _e711 = acc;
            let _e712 = accNext;
            vNext = (_e708 + ((_e711 + _e712) * (0.5f * _e709)));
            let _e716 = pNext;
            let _e717 = p_2;
            seg = (_e716 - _e717);
            let _e719 = seg;
            let _e720 = seg;
            segLen2_ = max(dot(_e719, _e720), 0.000001f);
            let _e723 = p_2;
            let _e724 = seg;
            let _e727 = segLen2_;
            tSegClosest = clamp((-(dot(_e723, _e724)) / _e727), 0f, 1f);
            let _e730 = p_2;
            let _e731 = seg;
            let _e732 = tSegClosest;
            pSegClosest = (_e730 + (_e731 * _e732));
            let _e735 = pSegClosest;
            let _e736 = pSegClosest;
            rSegMin2_ = dot(_e735, _e736);
            let _e738 = rMin;
            let _e739 = rSegMin2_;
            rMin = min(_e738, sqrt(_e739));
            let _e742 = rNext2_;
            let _e743 = u_eh_1;
            let _e744 = u_eh_1;
            let _e746 = (_e742 <= (_e743 * _e744));
            phi_1376_ = _e746;
            if !(_e746) {
                let _e748 = rSegMin2_;
                let _e749 = u_eh_1;
                let _e750 = u_eh_1;
                phi_1376_ = (_e748 <= ((_e749 * _e750) * 1.004f));
            }
            let _e755 = phi_1376_;
            capturedThisStep = _e755;
            let _e756 = capturedThisStep;
            let _e757 = pSegClosest;
            let _e758 = pNext;
            pEnd = select(_e758, _e757, vec3(_e756));
            let _e761 = capturedThisStep;
            if _e761 {
                let _e762 = v_1;
                let _e763 = vNext;
                let _e764 = tSegClosest;
                local_2 = mix(_e762, _e763, vec3(_e764));
            } else {
                let _e767 = vNext;
                local_2 = _e767;
            }
            let _e768 = local_2;
            vEnd = _e768;
            let _e770 = p_2[1u];
            let _e772 = pEnd[1u];
            let _e775 = diskCrossings;
            let _e776 = maxCrossings;
            if (((_e770 * _e772) <= 0f) && (_e775 < _e776)) {
                let _e780 = p_2[1u];
                let _e782 = pEnd[1u];
                denomY = (_e780 - _e782);
                let _e784 = denomY;
                if (abs(_e784) > 0.000001f) {
                    let _e788 = p_2[1u];
                    let _e789 = denomY;
                    local_3 = clamp((_e788 / _e789), 0f, 1f);
                } else {
                    local_3 = 0.5f;
                }
                let _e792 = local_3;
                tau = _e792;
                let _e793 = p_2;
                let _e794 = pEnd;
                let _e795 = tau;
                hitPos_1 = mix(_e793, _e794, vec3(_e795));
                let _e798 = v_1;
                let _e799 = vEnd;
                let _e800 = tau;
                hitVel = mix(_e798, _e799, vec3(_e800));
                let _e803 = hitPos_1;
                rHit = length(_e803.xz);
                let _e806 = rHit;
                let _e807 = rInnerEff;
                let _e809 = (_e806 > (_e807 * 0.96f));
                phi_1456_ = _e809;
                if _e809 {
                    let _e810 = rHit;
                    let _e811 = u_do;
                    phi_1456_ = (_e810 < (_e811 * 1.04f));
                }
                let _e815 = phi_1456_;
                if _e815 {
                    let _e816 = hitPos_1;
                    param_12 = _e816;
                    let _e817 = hitVel;
                    param_13 = _e817;
                    let _e818 = u_eh_1;
                    param_14 = _e818;
                    let _e819 = rInnerEff;
                    param_15 = _e819;
                    let _e820 = u_do;
                    param_16 = _e820;
                    let _e821 = spin_1;
                    param_17 = _e821;
                    let _e822 = u_time_1;
                    param_18 = _e822;
                    let _e823 = seedOffset_1;
                    param_19 = _e823;
                    let _e824 = maxOctaves_1;
                    param_20 = _e824;
                    let _e825 = lensQuality_1;
                    param_21 = _e825;
                    sampleAccretionDisk_u0028_vf3_u003b_vf3_u003b_f1_u003b_f1_u003b_f1_u003b_f1_u003b_f1_u003b_f1_u003b_i1_u003b_f1_u003b_vf3_u003b_f1_u003b((&param_12), (&param_13), (&param_14), (&param_15), (&param_16), (&param_17), (&param_18), (&param_19), (&param_20), (&param_21), (&param_22), (&param_23));
                    let _e826 = param_22;
                    sampleE = _e826;
                    let _e827 = param_23;
                    sampleA = _e827;
                    let _e828 = hitVel;
                    hitDir = normalize(_e828);
                    let _e831 = hitDir[1u];
                    sheetWeight = smoothstep(0.004f, 0.028f, abs(_e831));
                    let _e834 = hitPos_1;
                    let _e836 = roL;
                    let _e840 = diskCrossings;
                    isBackLensed = ((dot(_e834.xz, _e836.xz) < 0f) || (_e840 >= 1i));
                    let _e843 = isBackLensed;
                    if _e843 {
                        let _e844 = u_do;
                        let _e846 = rInnerEff;
                        let _e847 = rHit;
                        local_4 = mix(1.16f, 1.38f, smoothstep((_e844 * 0.7f), _e846, _e847));
                    } else {
                        local_4 = 1f;
                    }
                    let _e850 = local_4;
                    lensedBoost = _e850;
                    let _e851 = transmittance;
                    let _e852 = sampleE;
                    let _e854 = sheetWeight;
                    let _e856 = lensedBoost;
                    let _e858 = accumRGB;
                    accumRGB = (_e858 + (((_e852 * _e851) * _e854) * _e856));
                    let _e860 = sampleA;
                    let _e861 = sheetWeight;
                    let _e865 = transmittance;
                    transmittance = (_e865 * (1f - clamp((_e860 * _e861), 0f, 0.94f)));
                    let _e867 = diskCrossings;
                    diskCrossings = (_e867 + 1i);
                }
            }
            let _e869 = p_2;
            let _e870 = pEnd;
            midP = ((_e869 + _e870) * 0.5f);
            let _e873 = midP;
            rMid = length(_e873.xz);
            let _e876 = rMid;
            let _e877 = rInnerEff;
            let _e879 = (_e876 > (_e877 * 0.94f));
            phi_1560_ = _e879;
            if _e879 {
                let _e880 = rMid;
                let _e881 = u_do;
                phi_1560_ = (_e880 < (_e881 * 1.05f));
            }
            let _e885 = phi_1560_;
            if _e885 {
                let _e886 = rMid;
                let _e887 = rInnerEff;
                let _e889 = u_do;
                let _e890 = rInnerEff;
                rMidNorm = clamp(((_e886 - _e887) / max((_e889 - _e890), 1f)), 0f, 1f);
                let _e895 = u_eh_1;
                let _e896 = rMidNorm;
                halfThick = (_e895 * (0.16f + (0.52f * _e896)));
                let _e901 = midP[1u];
                absY = abs(_e901);
                let _e903 = absY;
                let _e904 = halfThick;
                if (_e903 < (_e904 * 2.4f)) {
                    let _e907 = absY;
                    let _e908 = absY;
                    let _e911 = halfThick;
                    let _e912 = halfThick;
                    vertProfile = exp((-((_e907 * _e908)) / max((_e911 * _e912), 0.001f)));
                    let _e917 = rInnerEff;
                    let _e919 = rInnerEff;
                    let _e921 = rMid;
                    let _e923 = u_do;
                    let _e925 = u_do;
                    let _e927 = rMid;
                    radProfile = (smoothstep((_e917 * 0.94f), (_e919 * 1.08f), _e921) * (1f - smoothstep((_e923 * 0.55f), (_e925 * 1.05f), _e927)));
                    let _e931 = segLen2_;
                    segLen = sqrt(_e931);
                    let _e933 = v_1;
                    let _e934 = vEnd;
                    midDir = normalize(((_e933 + _e934) * 0.5f));
                    let _e939 = midDir[1u];
                    edgeFactor = mix(1.65f, 0.22f, smoothstep(0.006f, 0.065f, abs(_e939)));
                    let _e943 = vertProfile;
                    let _e944 = radProfile;
                    let _e946 = segLen;
                    let _e947 = halfThick;
                    let _e952 = edgeFactor;
                    let _e954 = transmittance;
                    stepW = ((((_e943 * _e944) * (_e946 / max((_e947 * 2.6f), 1f))) * _e952) * _e954);
                    let _e956 = stepW;
                    let _e957 = slabOpticalPath;
                    slabOpticalPath = (_e957 + _e956);
                    let _e959 = stepW;
                    let _e960 = slabWeightSum;
                    slabWeightSum = (_e960 + _e959);
                    let _e962 = midP;
                    let _e963 = stepW;
                    let _e965 = slabPosAccum;
                    slabPosAccum = (_e965 + (_e962 * _e963));
                    let _e967 = midDir;
                    let _e968 = stepW;
                    let _e970 = slabVelAccum;
                    slabVelAccum = (_e970 + (_e967 * _e968));
                }
            }
            let _e972 = capturedThisStep;
            if _e972 {
                hitHorizon = true;
                break;
            }
            let _e973 = pNext;
            p_2 = _e973;
            let _e974 = vNext;
            v_1 = _e974;
            let _e975 = rNext2_;
            r2_ = _e975;
            let _e976 = accNext;
            acc = _e976;
            let _e977 = p_2;
            let _e978 = v_1;
            let _e981 = r2_;
            let _e982 = diskEscapeMinR2_;
            let _e984 = ((dot(_e977, _e978) > 0f) && (_e981 > _e982));
            phi_1693_ = _e984;
            if _e984 {
                let _e986 = p_2[1u];
                let _e988 = v_1[1u];
                let _e991 = r2_;
                let _e992 = marchEscapeR2_;
                phi_1693_ = (((_e986 * _e988) >= 0f) || (_e991 > _e992));
            }
            let _e996 = phi_1693_;
            if _e996 {
                break;
            }
            continue;
        } else {
            break;
        }
        continuing {
            let _e997 = i_1;
            i_1 = (_e997 + 1i);
        }
    }
    let _e999 = hitHorizon;
    let _e1001 = diskCrossings;
    let _e1002 = maxCrossings;
    let _e1005 = transmittance;
    let _e1007 = ((!(_e999) && (_e1001 < _e1002)) && (_e1005 > 0.02f));
    phi_1719_ = _e1007;
    if _e1007 {
        let _e1008 = r2_;
        let _e1009 = u_eh_1;
        let _e1011 = u_eh_1;
        phi_1719_ = (_e1008 > ((_e1009 * 1.56f) * (_e1011 * 1.56f)));
    }
    let _e1016 = phi_1719_;
    phi_1726_ = _e1016;
    if _e1016 {
        let _e1017 = p_2;
        let _e1018 = v_1;
        phi_1726_ = (dot(_e1017, _e1018) > 0f);
    }
    let _e1022 = phi_1726_;
    phi_1735_ = _e1022;
    if _e1022 {
        let _e1024 = p_2[1u];
        let _e1026 = v_1[1u];
        phi_1735_ = ((_e1024 * _e1026) < 0f);
    }
    let _e1030 = phi_1735_;
    phi_1742_ = _e1030;
    if _e1030 {
        let _e1032 = v_1[1u];
        phi_1742_ = (abs(_e1032) > 0.00001f);
    }
    let _e1036 = phi_1742_;
    if _e1036 {
        let _e1038 = p_2[1u];
        let _e1041 = v_1[1u];
        tRem = (-(_e1038) / _e1041);
        let _e1043 = tRem;
        if (_e1043 > 0f) {
            let _e1045 = p_2;
            let _e1046 = v_1;
            let _e1047 = tRem;
            hitPos_2 = (_e1045 + (_e1046 * _e1047));
            let _e1050 = hitPos_2;
            rHit_1 = length(_e1050.xz);
            let _e1053 = rHit_1;
            let _e1054 = rInnerEff;
            let _e1056 = (_e1053 > (_e1054 * 0.96f));
            phi_1776_ = _e1056;
            if _e1056 {
                let _e1057 = rHit_1;
                let _e1058 = u_do;
                phi_1776_ = (_e1057 < (_e1058 * 1.04f));
            }
            let _e1062 = phi_1776_;
            if _e1062 {
                let _e1063 = hitPos_2;
                param_24 = _e1063;
                let _e1064 = v_1;
                param_25 = _e1064;
                let _e1065 = u_eh_1;
                param_26 = _e1065;
                let _e1066 = rInnerEff;
                param_27 = _e1066;
                let _e1067 = u_do;
                param_28 = _e1067;
                let _e1068 = spin_1;
                param_29 = _e1068;
                let _e1069 = u_time_1;
                param_30 = _e1069;
                let _e1070 = seedOffset_1;
                param_31 = _e1070;
                let _e1071 = maxOctaves_1;
                param_32 = _e1071;
                let _e1072 = lensQuality_1;
                param_33 = _e1072;
                sampleAccretionDisk_u0028_vf3_u003b_vf3_u003b_f1_u003b_f1_u003b_f1_u003b_f1_u003b_f1_u003b_f1_u003b_i1_u003b_f1_u003b_vf3_u003b_f1_u003b((&param_24), (&param_25), (&param_26), (&param_27), (&param_28), (&param_29), (&param_30), (&param_31), (&param_32), (&param_33), (&param_34), (&param_35));
                let _e1073 = param_34;
                sampleE_1 = _e1073;
                let _e1074 = param_35;
                sampleA_1 = _e1074;
                let _e1075 = v_1;
                hitDir_1 = normalize(_e1075);
                let _e1078 = hitDir_1[1u];
                sheetWeight_1 = smoothstep(0.004f, 0.028f, abs(_e1078));
                let _e1081 = u_do;
                let _e1083 = rInnerEff;
                let _e1084 = rHit_1;
                lensedBoost_1 = mix(1.16f, 1.38f, smoothstep((_e1081 * 0.7f), _e1083, _e1084));
                let _e1087 = transmittance;
                let _e1088 = sampleE_1;
                let _e1090 = sheetWeight_1;
                let _e1092 = lensedBoost_1;
                let _e1094 = accumRGB;
                accumRGB = (_e1094 + (((_e1088 * _e1087) * _e1090) * _e1092));
                let _e1096 = sampleA_1;
                let _e1097 = sheetWeight_1;
                let _e1101 = transmittance;
                transmittance = (_e1101 * (1f - clamp((_e1096 * _e1097), 0f, 0.94f)));
                let _e1103 = diskCrossings;
                diskCrossings = (_e1103 + 1i);
            }
        }
    }
    let _e1105 = slabWeightSum;
    let _e1107 = transmittance;
    if ((_e1105 > 0.001f) && (_e1107 > 0.02f)) {
        let _e1110 = slabPosAccum;
        let _e1111 = slabWeightSum;
        avgSlabPos = (_e1110 / vec3(_e1111));
        let _e1114 = slabVelAccum;
        let _e1115 = slabVelAccum;
        avgSlabVel = (_e1114 / vec3(max(length(_e1115), 0.0001f)));
        let _e1120 = maxOctaves_1;
        volOctaves = max(2i, (_e1120 - 1i));
        let _e1123 = seedOffset_1;
        let _e1125 = avgSlabPos;
        param_36 = _e1125;
        let _e1126 = avgSlabVel;
        param_37 = _e1126;
        let _e1127 = u_eh_1;
        param_38 = _e1127;
        let _e1128 = rInnerEff;
        param_39 = _e1128;
        let _e1129 = u_do;
        param_40 = _e1129;
        let _e1130 = spin_1;
        param_41 = _e1130;
        let _e1131 = u_time_1;
        param_42 = _e1131;
        param_43 = (_e1123 + 7.1f);
        let _e1132 = volOctaves;
        param_44 = _e1132;
        let _e1133 = lensQuality_1;
        param_45 = _e1133;
        sampleAccretionDisk_u0028_vf3_u003b_vf3_u003b_f1_u003b_f1_u003b_f1_u003b_f1_u003b_f1_u003b_f1_u003b_i1_u003b_f1_u003b_vf3_u003b_f1_u003b((&param_36), (&param_37), (&param_38), (&param_39), (&param_40), (&param_41), (&param_42), (&param_43), (&param_44), (&param_45), (&param_46), (&param_47));
        let _e1134 = param_46;
        volE = _e1134;
        let _e1135 = param_47;
        volA = _e1135;
        let _e1136 = slabOpticalPath;
        slabStrength = clamp(_e1136, 0f, 1.35f);
        let _e1138 = transmittance;
        let _e1139 = volE;
        let _e1141 = slabStrength;
        let _e1144 = accumRGB;
        accumRGB = (_e1144 + (((_e1139 * _e1138) * _e1141) * 0.82f));
        let _e1146 = volA;
        let _e1147 = slabStrength;
        let _e1152 = transmittance;
        transmittance = (_e1152 * (1f - clamp(((_e1146 * _e1147) * 0.65f), 0f, 0.88f)));
    }
    let _e1154 = roL;
    let _e1155 = rdL;
    approachingHemisphere = (dot(_e1154, _e1155) < 0f);
    let _e1158 = pixelWorldWidth;
    let _e1160 = u_eh_1;
    let _e1163 = lensSmooth;
    shadowEdgeAA = (max((_e1158 * 0.9f), (_e1160 * 0.02f)) * _e1163);
    shadowMask = 0f;
    let _e1165 = hitHorizon;
    if _e1165 {
        shadowMask = 1f;
    } else {
        let _e1166 = approachingHemisphere;
        phi_1936_ = _e1166;
        if _e1166 {
            let _e1167 = r0_;
            let _e1168 = u_eh_1;
            phi_1936_ = (_e1167 > (_e1168 * 1.55f));
        }
        let _e1172 = phi_1936_;
        if _e1172 {
            let _e1173 = bCrit;
            let _e1174 = shadowEdgeAA;
            let _e1177 = bCrit;
            let _e1178 = shadowEdgeAA;
            let _e1181 = bImpact;
            shadowMask = smoothstep((_e1173 + (_e1174 * 0.45f)), (_e1177 - (_e1178 * 0.55f)), _e1181);
        }
    }
    let _e1183 = roL;
    let _e1184 = rdL;
    let _e1185 = roL;
    let _e1186 = rdL;
    closestUnbent = (_e1183 - (_e1184 * dot(_e1185, _e1186)));
    photonRGB = vec3<f32>(0f, 0f, 0f);
    let _e1190 = approachingHemisphere;
    if _e1190 {
        let _e1191 = u_eh_1;
        let _e1193 = pixelWorldWidth;
        let _e1196 = lensSmooth;
        ringWidth = (max((_e1191 * 0.038f), (_e1193 * 1.15f)) * _e1196);
        let _e1198 = bCrit;
        let _e1199 = ringWidth;
        ringCenter = (_e1198 + (_e1199 * 0.55f));
        let _e1202 = bImpact;
        let _e1203 = ringCenter;
        let _e1205 = ringWidth;
        dRing = ((_e1202 - _e1203) / _e1205);
        let _e1207 = bCrit;
        let _e1208 = ringWidth;
        let _e1211 = bCrit;
        let _e1212 = ringWidth;
        let _e1215 = bImpact;
        outsideShadow = smoothstep((_e1207 - (_e1208 * 0.45f)), (_e1211 + (_e1212 * 0.3f)), _e1215);
        let _e1217 = dRing;
        let _e1219 = dRing;
        let _e1223 = outsideShadow;
        primaryRing = (exp(((-(_e1217) * _e1219) * 1.75f)) * _e1223);
        let _e1225 = bImpact;
        let _e1226 = bCrit;
        let _e1230 = u_eh_1;
        let _e1234 = outsideShadow;
        innerHalo = ((exp((-(max((_e1225 - _e1226), 0f)) / (_e1230 * 0.44f))) * _e1234) * 0.36f);
        let _e1237 = spinSign_1;
        let _e1239 = hVec[1u];
        let _e1240 = bImpact;
        spinAlign = (_e1237 * (_e1239 / max(_e1240, 0.001f)));
        let _e1244 = spinAlign;
        ringDoppler = mix(0.65f, 1.48f, clamp((0.5f + (0.5f * _e1244)), 0f, 1f));
        let _e1249 = spinAlign;
        ringTint = mix(vec3<f32>(1f, 0.82f, 0.48f), vec3<f32>(1f, 0.98f, 0.92f), vec3(clamp((0.45f + (0.45f * _e1249)), 0f, 1f)));
        let _e1255 = ringTint;
        let _e1256 = primaryRing;
        let _e1258 = innerHalo;
        let _e1261 = ringDoppler;
        let _e1263 = transmittance;
        photonRGB = (((_e1255 * ((_e1256 * 2.25f) + _e1258)) * _e1261) * _e1263);
        let _e1265 = lensQuality_1;
        if (_e1265 > 0.4f) {
            let _e1268 = closestUnbent[1u];
            let _e1271 = u_eh_1;
            eqAlign = exp((-(abs(_e1268)) / max((_e1271 * 0.62f), 1f)));
            let _e1276 = closestUnbent;
            let _e1279 = bCrit;
            let _e1283 = u_do;
            horizSpan = exp((-(abs((length(_e1276.xz) - _e1279))) / max((_e1283 * 0.62f), 1f)));
            anamorphicTint = vec3<f32>(0.6f, 0.82f, 1f);
            let _e1288 = anamorphicTint;
            let _e1289 = eqAlign;
            let _e1290 = horizSpan;
            let _e1293 = lensQuality_1;
            let _e1295 = outsideShadow;
            let _e1298 = photonRGB;
            photonRGB = (_e1298 + (_e1288 * ((((_e1289 * _e1290) * 0.16f) * _e1293) * _e1295)));
        }
    }
    let _e1300 = u_eh_1;
    let _e1302 = u_do;
    let _e1304 = camDist;
    closePull = (1f - smoothstep((_e1300 * 3.5f), (_e1302 * 2.4f), _e1304));
    let _e1307 = closePull;
    exposure = mix(1.08f, 0.78f, _e1307);
    let _e1309 = accumRGB;
    let _e1310 = photonRGB;
    let _e1312 = exposure;
    totalHDR = ((_e1309 + _e1310) * _e1312);
    let _e1314 = totalHDR;
    param_48 = _e1314;
    let _e1315 = filmicAccretionTonemap_u0028_vf3_u003b((&param_48));
    let _e1316 = geomVis;
    tonemapped = (_e1315 * _e1316);
    let _e1318 = closestUnbent;
    rayPerp = length(_e1318);
    let _e1320 = shellR;
    let _e1322 = shellR;
    let _e1324 = rayPerp;
    outerFade = smoothstep((_e1320 * 0.98f), (_e1322 * 0.72f), _e1324);
    let _e1326 = transmittance;
    diskOpacity = clamp((1f - _e1326), 0f, 1f);
    let _e1329 = shadowMask;
    let _e1330 = diskOpacity;
    let _e1332 = outerFade;
    let _e1334 = geomVis;
    occlusionAlpha = ((max(_e1329, _e1330) * _e1332) * _e1334);
    let _e1337 = tonemapped[0u];
    let _e1339 = tonemapped[1u];
    let _e1341 = tonemapped[2u];
    let _e1344 = outerFade;
    peakEmission = (max(_e1337, max(_e1339, _e1341)) * _e1344);
    let _e1346 = occlusionAlpha;
    let _e1347 = peakEmission;
    outA = clamp(max(_e1346, _e1347), 0f, 1f);
    let _e1350 = outA;
    if (_e1350 < 0.003f) {
        discard;
    }
    let _e1352 = tonemapped;
    let _e1353 = outerFade;
    let _e1355 = outA;
    srcRGB = clamp(((_e1352 * _e1353) / vec3(max(_e1355, 0.0001f))), vec3(0f), vec3(1f));
    let _e1362 = srcRGB;
    let _e1364 = mat.baseColor;
    let _e1366 = (_e1362 * _e1364.xyz);
    let _e1367 = outA;
    outFragColor = vec4<f32>(_e1366.x, _e1366.y, _e1366.z, _e1367);
    return;
}

@fragment
fn main(@location(0) inWorldPos: vec3<f32>, @location(1) inWorldNormal: vec3<f32>, @location(2) inLocalPos: vec3<f32>, @location(3) inColor: vec4<f32>) -> @location(0) vec4<f32> {
    inWorldPos_1 = inWorldPos;
    inWorldNormal_1 = inWorldNormal;
    inLocalPos_1 = inLocalPos;
    inColor_1 = inColor;
    main_1();
    let _e9 = outFragColor;
    return _e9;
}
