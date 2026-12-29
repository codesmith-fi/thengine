diagnostic(off, derivative_uniformity);
struct LensParams {
    hdr0_: vec4<f32>,
    hdr1_: vec4<f32>,
    gravitySources: array<vec4<f32>, 8>,
    shockA: array<vec4<f32>, 8>,
    shockB: array<vec4<f32>, 8>,
}

var<private> inUV_1: vec2<f32>;
@group(3) @binding(0)
var<uniform> params: LensParams;
@group(2) @binding(0)
var sceneTex_texture: texture_2d<f32>;
@group(2) @binding(1)
var sceneTex_sampler: sampler;
var<private> outFragColor: vec4<f32>;

fn main_1() {
    var uv: vec2<f32>;
    var aspect: f32;
    var srcCount: i32;
    var shockCount: i32;
    var totalDisplacement: vec2<f32>;
    var chromaAxis: vec2<f32>;
    var lensShade: f32;
    var transitFlash: vec3<f32>;
    var i: i32;
    var screenPos: vec2<f32>;
    var massSigned: f32;
    var mass: f32;
    var radiusRaw: f32;
    var isConvexWormhole: bool;
    var radius: f32;
    var delta: vec2<f32>;
    var aspectDelta: vec2<f32>;
    var dist: f32;
    var radial: vec2<f32>;
    var t: f32;
    var peak: f32;
    var tunnelEnv: f32;
    var local: f32;
    var sphereR: f32;
    var expandR: f32;
    var d: f32;
    var twist: f32;
    var cs: f32;
    var sn: f32;
    var twistedAspect: vec2<f32>;
    var twistDeltaUv: vec2<f32>;
    var dir: vec2<f32>;
    var radialPull: f32;
    var local_1: f32;
    var dWell: vec2<f32>;
    var swapFlash: f32;
    var sphereR_1: f32;
    var d_1: f32;
    var dir_1: vec2<f32>;
    var strength: f32;
    var bend: f32;
    var z: f32;
    var dWell_1: vec2<f32>;
    var rimChroma: f32;
    var local_2: f32;
    var wStrength: f32;
    var force: f32;
    var dWell_2: vec2<f32>;
    var heat: f32;
    var s: i32;
    var c: vec2<f32>;
    var r: f32;
    var intens: f32;
    var rMax: f32;
    var d_2: vec2<f32>;
    var dist_1: f32;
    var ring: f32;
    var thick: f32;
    var mask: f32;
    var radial_1: vec2<f32>;
    var kick: f32;
    var aspectDisp: vec2<f32>;
    var bendStrength: f32;
    var caDir: vec2<f32>;
    var local_3: vec2<f32>;
    var nearStar: f32;
    var j: i32;
    var m: f32;
    var rad: f32;
    var pd: vec2<f32>;
    var apPd: vec2<f32>;
    var pdist: f32;
    var edge: f32;
    var split: f32;
    var shift: vec2<f32>;
    var uvR: vec2<f32>;
    var uvG: vec2<f32>;
    var uvB: vec2<f32>;
    var r_1: f32;
    var g: f32;
    var b: f32;
    var a: f32;

    let _e139 = inUV_1;
    uv = _e139;
    let _e142 = params.hdr0_[0u];
    let _e145 = params.hdr0_[1u];
    aspect = (_e142 / max(_e145, 0.00001f));
    let _e150 = params.hdr0_[3u];
    srcCount = i32((_e150 + 0.5f));
    let _e155 = params.hdr1_[0u];
    shockCount = i32((_e155 + 0.5f));
    totalDisplacement = vec2<f32>(0f, 0f);
    chromaAxis = vec2<f32>(0f, 0f);
    lensShade = 1f;
    transitFlash = vec3<f32>(0f, 0f, 0f);
    i = 0i;
    loop {
        let _e158 = i;
        if (_e158 < 8i) {
            let _e160 = i;
            let _e161 = srcCount;
            if (_e160 >= _e161) {
                break;
            }
            let _e163 = i;
            let _e166 = params.gravitySources[_e163];
            screenPos = _e166.xy;
            let _e168 = i;
            let _e172 = params.gravitySources[_e168][2u];
            massSigned = _e172;
            let _e173 = massSigned;
            mass = abs(_e173);
            let _e175 = i;
            let _e179 = params.gravitySources[_e175][3u];
            radiusRaw = _e179;
            let _e180 = radiusRaw;
            isConvexWormhole = (_e180 < 0f);
            let _e182 = radiusRaw;
            radius = abs(_e182);
            let _e184 = screenPos;
            let _e185 = uv;
            delta = (_e184 - _e185);
            let _e188 = delta[0u];
            let _e189 = aspect;
            let _e192 = delta[1u];
            aspectDelta = vec2<f32>((_e188 * _e189), _e192);
            let _e194 = aspectDelta;
            dist = length(_e194);
            let _e196 = dist;
            if (_e196 > 0.001f) {
                let _e198 = delta;
                radial = normalize(_e198);
                let _e200 = isConvexWormhole;
                let _e201 = massSigned;
                if (_e200 && (_e201 <= -2f)) {
                    let _e204 = massSigned;
                    t = clamp((-(_e204) - 2f), 0f, 1f);
                    peak = 0.5536f;
                    let _e208 = t;
                    let _e209 = peak;
                    if (_e208 < _e209) {
                        let _e211 = t;
                        let _e212 = peak;
                        local = pow(clamp((_e211 / _e212), 0f, 1f), 1.8f);
                    } else {
                        let _e216 = t;
                        let _e217 = peak;
                        let _e219 = peak;
                        local = pow(clamp((1f - ((_e216 - _e217) / (1f - _e219))), 0f, 1f), 1.6f);
                    }
                    let _e225 = local;
                    tunnelEnv = _e225;
                    let _e226 = radius;
                    sphereR = max(_e226, 0.012f);
                    let _e228 = sphereR;
                    let _e229 = tunnelEnv;
                    expandR = mix(_e228, 1.45f, _e229);
                    let _e231 = dist;
                    let _e232 = expandR;
                    d = (_e231 / _e232);
                    let _e234 = d;
                    if (_e234 < 2.6f) {
                        let _e236 = tunnelEnv;
                        let _e237 = d;
                        let _e241 = t;
                        let _e242 = peak;
                        twist = ((_e236 * (3.6f / (0.28f + _e237))) * select(-0.85f, 1f, (_e241 < _e242)));
                        let _e246 = twist;
                        cs = cos(_e246);
                        let _e248 = twist;
                        sn = sin(_e248);
                        let _e251 = aspectDelta[0u];
                        let _e252 = cs;
                        let _e255 = aspectDelta[1u];
                        let _e256 = sn;
                        let _e260 = aspectDelta[0u];
                        let _e261 = sn;
                        let _e264 = aspectDelta[1u];
                        let _e265 = cs;
                        twistedAspect = vec2<f32>(((_e251 * _e252) - (_e255 * _e256)), ((_e260 * _e261) + (_e264 * _e265)));
                        let _e270 = twistedAspect[0u];
                        let _e271 = aspect;
                        let _e274 = twistedAspect[1u];
                        let _e276 = delta;
                        twistDeltaUv = (vec2<f32>((_e270 / _e271), _e274) - _e276);
                        let _e279 = aspectDelta[0u];
                        let _e281 = dist;
                        let _e283 = aspect;
                        let _e286 = aspectDelta[1u];
                        let _e288 = dist;
                        dir = vec2<f32>(((-(_e279) / _e281) / _e283), (-(_e286) / _e288));
                        let _e291 = expandR;
                        let _e292 = tunnelEnv;
                        let _e296 = d;
                        if (_e296 < 1f) {
                            let _e298 = d;
                            local_1 = _e298;
                        } else {
                            let _e299 = d;
                            let _e300 = d;
                            let _e303 = d;
                            local_1 = ((1f / (_e299 * _e300)) * smoothstep(2.6f, 1f, _e303));
                        }
                        let _e306 = local_1;
                        radialPull = ((_e291 * (0.55f + (0.35f * _e292))) * _e306);
                        let _e308 = dir;
                        let _e309 = radialPull;
                        let _e311 = twistDeltaUv;
                        let _e312 = tunnelEnv;
                        dWell = ((_e308 * _e309) + (_e311 * (0.45f * _e312)));
                        let _e316 = dWell;
                        let _e317 = totalDisplacement;
                        totalDisplacement = (_e317 + _e316);
                        let _e319 = dir;
                        let _e320 = radialPull;
                        let _e322 = twistDeltaUv;
                        let _e325 = tunnelEnv;
                        let _e329 = chromaAxis;
                        chromaAxis = (_e329 + (((_e319 * _e320) + (_e322 * 0.5f)) * (1f + (2.8f * _e325))));
                        let _e331 = peak;
                        let _e332 = t;
                        let _e334 = peak;
                        let _e335 = t;
                        swapFlash = (smoothstep(0.42f, _e331, _e332) * (1f - smoothstep(_e334, 0.72f, _e335)));
                        let _e339 = swapFlash;
                        let _e342 = transitFlash;
                        transitFlash = (_e342 + ((vec3<f32>(0.55f, 0.82f, 1f) * _e339) * 0.65f));
                    }
                } else {
                    let _e344 = isConvexWormhole;
                    if _e344 {
                        let _e345 = radius;
                        sphereR_1 = max(_e345, 0.012f);
                        let _e347 = dist;
                        let _e348 = sphereR_1;
                        d_1 = (_e347 / _e348);
                        let _e350 = d_1;
                        if (_e350 < 2.6f) {
                            let _e353 = aspectDelta[0u];
                            let _e355 = dist;
                            let _e357 = aspect;
                            let _e360 = aspectDelta[1u];
                            let _e362 = dist;
                            dir_1 = vec2<f32>(((-(_e353) / _e355) / _e357), (-(_e360) / _e362));
                            let _e365 = sphereR_1;
                            let _e367 = mass;
                            strength = ((_e365 * 0.85f) * clamp(_e367, 0f, 2f));
                            bend = 0f;
                            z = 0f;
                            let _e370 = d_1;
                            if (_e370 >= 1f) {
                                let _e372 = strength;
                                let _e373 = d_1;
                                let _e374 = d_1;
                                let _e377 = d_1;
                                bend = ((_e372 / (_e373 * _e374)) * smoothstep(2.6f, 1f, _e377));
                            } else {
                                let _e380 = d_1;
                                let _e381 = d_1;
                                z = sqrt(max(0f, (1f - (_e380 * _e381))));
                                let _e386 = strength;
                                let _e387 = d_1;
                                let _e389 = z;
                                bend = ((_e386 * _e387) * (1f + (1.45f * _e389)));
                            }
                            let _e393 = dir_1;
                            let _e394 = bend;
                            dWell_1 = (_e393 * _e394);
                            let _e396 = dWell_1;
                            let _e397 = totalDisplacement;
                            totalDisplacement = (_e397 + _e396);
                            let _e399 = d_1;
                            if (_e399 < 1f) {
                                let _e401 = d_1;
                                local_2 = smoothstep(0.75f, 1f, _e401);
                            } else {
                                let _e403 = d_1;
                                local_2 = smoothstep(1.85f, 1f, _e403);
                            }
                            let _e405 = local_2;
                            rimChroma = _e405;
                            let _e406 = dir_1;
                            let _e407 = bend;
                            let _e409 = rimChroma;
                            let _e413 = chromaAxis;
                            chromaAxis = (_e413 + ((_e406 * _e407) * (0.45f + (1.45f * _e409))));
                            let _e415 = d_1;
                            if (_e415 < 1f) {
                                let _e417 = mass;
                                wStrength = clamp(_e417, 0f, 1f);
                                let _e419 = lensShade;
                                let _e420 = z;
                                let _e422 = wStrength;
                                lensShade = min(_e419, mix(1f, mix(0.92f, 1f, _e420), _e422));
                            }
                        }
                    } else {
                        let _e425 = mass;
                        let _e426 = dist;
                        let _e427 = dist;
                        let _e429 = radius;
                        force = (_e425 / ((_e426 * _e427) + _e429));
                        let _e432 = radial;
                        let _e433 = force;
                        dWell_2 = ((_e432 * _e433) * 0.003f);
                        let _e436 = dWell_2;
                        let _e437 = totalDisplacement;
                        totalDisplacement = (_e437 + _e436);
                        let _e439 = dWell_2;
                        let _e440 = mass;
                        let _e441 = mass;
                        let _e445 = chromaAxis;
                        chromaAxis = (_e445 + (_e439 * (_e440 / (0.35f + _e441))));
                        let _e447 = dist;
                        let _e449 = massSigned;
                        if ((_e447 < 0.25f) && (_e449 > 0.5f)) {
                            let _e452 = dist;
                            let _e456 = params.hdr0_[2u];
                            let _e461 = dist;
                            heat = ((sin(((_e452 * 80f) - (_e456 * 6f))) * 0.0015f) * (1f - (_e461 / 0.25f)));
                            let _e465 = radial;
                            let _e466 = heat;
                            let _e468 = totalDisplacement;
                            totalDisplacement = (_e468 + (_e465 * _e466));
                        }
                    }
                }
            }
            continue;
        } else {
            break;
        }
        continuing {
            let _e470 = i;
            i = (_e470 + 1i);
        }
    }
    s = 0i;
    loop {
        let _e472 = s;
        if (_e472 < 8i) {
            let _e474 = s;
            let _e475 = shockCount;
            if (_e474 >= _e475) {
                break;
            }
            let _e477 = s;
            let _e480 = params.shockA[_e477];
            c = _e480.xy;
            let _e482 = s;
            let _e486 = params.shockA[_e482][2u];
            r = max(_e486, 0.00001f);
            let _e488 = s;
            let _e492 = params.shockA[_e488][3u];
            intens = _e492;
            let _e493 = s;
            let _e497 = params.shockB[_e493][0u];
            let _e498 = r;
            rMax = max(_e497, _e498);
            let _e500 = uv;
            let _e501 = c;
            d_2 = (_e500 - _e501);
            let _e503 = d_2;
            dist_1 = length(_e503);
            let _e505 = dist_1;
            let _e506 = r;
            ring = abs((_e505 - _e506));
            let _e509 = intens;
            thick = (0.012f * (0.35f + _e509));
            let _e512 = thick;
            let _e513 = ring;
            let _e515 = intens;
            let _e517 = rMax;
            let _e519 = rMax;
            let _e520 = r;
            mask = ((smoothstep(_e512, 0f, _e513) * _e515) * (1f - smoothstep((_e517 * 0.85f), _e519, _e520)));
            let _e524 = mask;
            let _e526 = dist_1;
            if ((_e524 > 0.0001f) && (_e526 > 0.001f)) {
                let _e529 = d_2;
                radial_1 = normalize(_e529);
                let _e531 = mask;
                kick = (_e531 * 0.014f);
                let _e533 = radial_1;
                let _e534 = kick;
                let _e536 = totalDisplacement;
                totalDisplacement = (_e536 + (_e533 * _e534));
                let _e538 = radial_1;
                let _e539 = kick;
                let _e542 = chromaAxis;
                chromaAxis = (_e542 + ((_e538 * _e539) * 2.5f));
            }
            continue;
        } else {
            break;
        }
        continuing {
            let _e544 = s;
            s = (_e544 + 1i);
        }
    }
    let _e547 = totalDisplacement[0u];
    let _e548 = aspect;
    let _e551 = totalDisplacement[1u];
    aspectDisp = vec2<f32>((_e547 / _e548), _e551);
    let _e553 = aspectDisp;
    bendStrength = length(_e553);
    let _e555 = chromaAxis;
    if (length(_e555) > 0.00001f) {
        let _e558 = chromaAxis;
        local_3 = normalize(_e558);
    } else {
        let _e560 = totalDisplacement;
        local_3 = normalize((_e560 + vec2<f32>(0.0001f, 0.0001f)));
    }
    let _e563 = local_3;
    caDir = _e563;
    nearStar = 0f;
    j = 0i;
    loop {
        let _e564 = j;
        if (_e564 < 8i) {
            let _e566 = j;
            let _e567 = srcCount;
            if (_e566 >= _e567) {
                break;
            }
            let _e569 = j;
            let _e573 = params.gravitySources[_e569][2u];
            m = _e573;
            let _e574 = j;
            let _e578 = params.gravitySources[_e574][3u];
            rad = max(abs(_e578), 0.0001f);
            let _e581 = j;
            let _e584 = params.gravitySources[_e581];
            let _e586 = uv;
            pd = (_e584.xy - _e586);
            let _e589 = pd[0u];
            let _e590 = aspect;
            let _e593 = pd[1u];
            apPd = vec2<f32>((_e589 * _e590), _e593);
            let _e595 = apPd;
            pdist = length(_e595);
            let _e597 = rad;
            let _e599 = rad;
            let _e601 = pdist;
            edge = smoothstep((_e597 * 0.25f), (_e599 * 2.8f), _e601);
            let _e603 = edge;
            let _e605 = m;
            let _e608 = nearStar;
            nearStar = (_e608 + ((1f - _e603) * clamp(_e605, 0f, 2f)));
            continue;
        } else {
            break;
        }
        continuing {
            let _e610 = j;
            j = (_e610 + 1i);
        }
    }
    let _e612 = nearStar;
    nearStar = clamp(_e612, 0f, 2.5f);
    let _e614 = bendStrength;
    let _e616 = nearStar;
    split = ((0.055f * _e614) * (0.35f + (_e616 * 0.85f)));
    let _e620 = caDir;
    let _e621 = split;
    shift = (_e620 * _e621);
    let _e623 = uv;
    let _e624 = totalDisplacement;
    let _e626 = shift;
    uvR = ((_e623 - _e624) - (_e626 * 1f));
    let _e629 = uv;
    let _e630 = totalDisplacement;
    uvG = (_e629 - _e630);
    let _e632 = uv;
    let _e633 = totalDisplacement;
    let _e635 = shift;
    uvB = ((_e632 - _e633) + (_e635 * 0.92f));
    let _e638 = uvR;
    let _e639 = textureSample(sceneTex_texture, sceneTex_sampler, _e638);
    r_1 = _e639.x;
    let _e641 = uvG;
    let _e642 = textureSample(sceneTex_texture, sceneTex_sampler, _e641);
    g = _e642.y;
    let _e644 = uvB;
    let _e645 = textureSample(sceneTex_texture, sceneTex_sampler, _e644);
    b = _e645.z;
    let _e647 = uv;
    let _e648 = totalDisplacement;
    let _e650 = textureSample(sceneTex_texture, sceneTex_sampler, (_e647 - _e648));
    a = _e650.w;
    let _e652 = r_1;
    let _e653 = g;
    let _e654 = b;
    let _e656 = lensShade;
    let _e658 = transitFlash;
    let _e659 = ((vec3<f32>(_e652, _e653, _e654) * _e656) + _e658);
    let _e660 = a;
    outFragColor = vec4<f32>(_e659.x, _e659.y, _e659.z, _e660);
    return;
}

@fragment
fn main(@location(0) inUV: vec2<f32>) -> @location(0) vec4<f32> {
    inUV_1 = inUV;
    main_1();
    let _e3 = outFragColor;
    return _e3;
}
