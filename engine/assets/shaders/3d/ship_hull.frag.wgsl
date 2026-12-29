diagnostic(off, derivative_uniformity);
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

struct ShipSurfaceUBO {
    panelSeamWearMetal: vec4<f32>,
    hueOrganicMicro: vec4<f32>,
}

struct MaterialFragmentUBO {
    baseColor: vec4<f32>,
    materialParams: vec4<f32>,
}

@group(2) @binding(0)
var uHullDetail_texture: texture_2d<f32>;
@group(2) @binding(1)
var uHullDetail_sampler: sampler;
@group(3) @binding(0)
var<uniform> scene: SceneFragmentUBO;
var<private> inWorldPos_1: vec3<f32>;
@group(3) @binding(2)
var<uniform> surface: ShipSurfaceUBO;
var<private> inWorldNormal_1: vec3<f32>;
var<private> inLocalPos_1: vec3<f32>;
var<private> inColor_1: vec4<f32>;
@group(3) @binding(1)
var<uniform> mat: MaterialFragmentUBO;
var<private> outFragColor: vec4<f32>;

fn coneFactor_u0028_f1_u003b_f1_u003b_f1_u003b(cosTheta: ptr<function, f32>, cosInner: ptr<function, f32>, cosOuter: ptr<function, f32>) -> f32 {
    var x: f32;

    let _e95 = (*cosTheta);
    let _e96 = (*cosInner);
    if (_e95 >= _e96) {
        return 1f;
    }
    let _e98 = (*cosTheta);
    let _e99 = (*cosOuter);
    if (_e98 <= _e99) {
        return 0f;
    }
    let _e101 = (*cosTheta);
    let _e102 = (*cosOuter);
    let _e104 = (*cosInner);
    let _e105 = (*cosOuter);
    x = ((_e101 - _e102) / max((_e104 - _e105), 0.00001f));
    let _e109 = x;
    let _e110 = x;
    let _e112 = x;
    return ((_e109 * _e110) * (3f - (2f * _e112)));
}

fn distAtten_u0028_f1_u003b_f1_u003b_f1_u003b(dist: ptr<function, f32>, range: ptr<function, f32>, attenuation: ptr<function, f32>) -> f32 {
    var t: f32;
    var fall: f32;
    var a: f32;

    let _e97 = (*range);
    if (_e97 < 0.0001f) {
        return 0f;
    }
    let _e99 = (*dist);
    let _e100 = (*range);
    t = (_e99 / _e100);
    let _e102 = t;
    if (_e102 >= 1f) {
        return 0f;
    }
    let _e104 = t;
    fall = (1f - _e104);
    let _e106 = fall;
    let _e107 = fall;
    a = (_e106 * _e107);
    let _e109 = (*attenuation);
    if (_e109 > 1f) {
        let _e111 = fall;
        let _e112 = a;
        a = (_e112 * _e111);
    }
    let _e114 = (*attenuation);
    if (_e114 > 2f) {
        let _e116 = fall;
        let _e117 = a;
        a = (_e117 * _e116);
    }
    let _e119 = a;
    return _e119;
}

fn evalDynamicLights_u0028_vf3_u003b_vf3_u003b_vf3_u003b_f1_u003b_f1_u003b(N: ptr<function, vec3<f32>>, V: ptr<function, vec3<f32>>, albedo: ptr<function, vec3<f32>>, specular: ptr<function, f32>, shininess: ptr<function, f32>) -> vec3<f32> {
    var sum: vec3<f32>;
    var count: i32;
    var i: i32;
    var L: GpuLight;
    var typeId: f32;
    var lightColor: vec3<f32>;
    var atten: f32;
    var ldir: vec3<f32>;
    var toLight: vec3<f32>;
    var dist_1: f32;
    var param: f32;
    var param_1: f32;
    var param_2: f32;
    var cosTheta_1: f32;
    var param_3: f32;
    var param_4: f32;
    var param_5: f32;
    var ndotl: f32;
    var spec: f32;
    var H: vec3<f32>;

    sum = vec3<f32>(0f, 0f, 0f);
    let _e118 = scene.lightMeta[0u];
    count = clamp(i32((_e118 + 0.5f)), 0i, 8i);
    i = 0i;
    loop {
        let _e122 = i;
        let _e123 = count;
        if (_e122 < _e123) {
            let _e125 = i;
            let _e128 = scene.lights[_e125];
            L.posDirIntensity = _e128.posDirIntensity;
            L.colorRange = _e128.colorRange;
            L.dirAtten = _e128.dirAtten;
            L.coneType = _e128.coneType;
            let _e139 = L.coneType[3u];
            if (_e139 < 0.5f) {
                continue;
            }
            let _e143 = L.coneType[2u];
            typeId = _e143;
            let _e145 = L.colorRange;
            let _e149 = L.posDirIntensity[3u];
            lightColor = (_e145.xyz * _e149);
            atten = 1f;
            let _e151 = typeId;
            if (_e151 < 0.5f) {
                let _e154 = L.posDirIntensity;
                ldir = normalize(-(_e154.xyz));
            } else {
                let _e159 = L.posDirIntensity;
                let _e161 = inWorldPos_1;
                toLight = (_e159.xyz - _e161);
                let _e163 = toLight;
                dist_1 = length(_e163);
                let _e165 = dist_1;
                if (_e165 < 0.00001f) {
                    continue;
                }
                let _e167 = toLight;
                let _e168 = dist_1;
                ldir = (_e167 / vec3(_e168));
                let _e171 = dist_1;
                param = _e171;
                let _e174 = L.colorRange[3u];
                param_1 = _e174;
                let _e177 = L.dirAtten[3u];
                param_2 = _e177;
                let _e178 = distAtten_u0028_f1_u003b_f1_u003b_f1_u003b((&param), (&param_1), (&param_2));
                atten = _e178;
                let _e179 = typeId;
                if (_e179 > 1.5f) {
                    let _e181 = ldir;
                    let _e184 = L.dirAtten;
                    cosTheta_1 = dot(-(_e181), normalize(_e184.xyz));
                    let _e188 = cosTheta_1;
                    param_3 = _e188;
                    let _e191 = L.coneType[0u];
                    param_4 = _e191;
                    let _e194 = L.coneType[1u];
                    param_5 = _e194;
                    let _e195 = coneFactor_u0028_f1_u003b_f1_u003b_f1_u003b((&param_3), (&param_4), (&param_5));
                    let _e196 = atten;
                    atten = (_e196 * _e195);
                }
            }
            let _e198 = atten;
            if (_e198 <= 0.00001f) {
                continue;
            }
            let _e200 = (*N);
            let _e201 = ldir;
            ndotl = max(dot(_e200, _e201), 0f);
            spec = 0f;
            let _e204 = ndotl;
            if (_e204 > 0f) {
                let _e206 = ldir;
                let _e207 = (*V);
                H = normalize((_e206 + _e207));
                let _e210 = (*N);
                let _e211 = H;
                let _e214 = (*shininess);
                let _e217 = (*specular);
                spec = (pow(max(dot(_e210, _e211), 0f), max(_e214, 1f)) * _e217);
            }
            let _e219 = (*albedo);
            let _e220 = ndotl;
            let _e222 = spec;
            let _e225 = lightColor;
            let _e227 = atten;
            let _e229 = sum;
            sum = (_e229 + ((((_e219 * _e220) + vec3(_e222)) * _e225) * _e227));
            continue;
        } else {
            break;
        }
        continuing {
            let _e231 = i;
            i = (_e231 + 1i);
        }
    }
    let _e233 = sum;
    return _e233;
}

fn hash21_u0028_vf2_u003b(p: ptr<function, vec2<f32>>) -> f32 {
    var q: vec2<u32>;
    var h: u32;

    let _e94 = (*p);
    q = (bitcast<vec2<u32>>(vec2<i32>(floor(_e94))) * vec2<u32>(1597334673u, 3812015801u));
    let _e100 = q[0u];
    let _e102 = q[1u];
    h = ((_e100 ^ _e102) * 1597334673u);
    let _e105 = h;
    return (f32(_e105) * 0.00000000023283064f);
}

fn noise2_u0028_vf2_u003b(p_1: ptr<function, vec2<f32>>) -> f32 {
    var i_1: vec2<f32>;
    var f: vec2<f32>;
    var a_1: f32;
    var param_6: vec2<f32>;
    var b: f32;
    var param_7: vec2<f32>;
    var c: f32;
    var param_8: vec2<f32>;
    var d: f32;
    var param_9: vec2<f32>;
    var u: vec2<f32>;

    let _e103 = (*p_1);
    i_1 = floor(_e103);
    let _e105 = (*p_1);
    f = fract(_e105);
    let _e107 = i_1;
    param_6 = _e107;
    let _e108 = hash21_u0028_vf2_u003b((&param_6));
    a_1 = _e108;
    let _e109 = i_1;
    param_7 = (_e109 + vec2<f32>(1f, 0f));
    let _e111 = hash21_u0028_vf2_u003b((&param_7));
    b = _e111;
    let _e112 = i_1;
    param_8 = (_e112 + vec2<f32>(0f, 1f));
    let _e114 = hash21_u0028_vf2_u003b((&param_8));
    c = _e114;
    let _e115 = i_1;
    param_9 = (_e115 + vec2<f32>(1f, 1f));
    let _e117 = hash21_u0028_vf2_u003b((&param_9));
    d = _e117;
    let _e118 = f;
    let _e119 = f;
    let _e121 = f;
    u = ((_e118 * _e119) * (vec2(3f) - (_e121 * 2f)));
    let _e126 = a_1;
    let _e127 = b;
    let _e129 = u[0u];
    let _e131 = c;
    let _e132 = a_1;
    let _e135 = u[1u];
    let _e138 = u[0u];
    let _e142 = d;
    let _e143 = b;
    let _e146 = u[0u];
    let _e149 = u[1u];
    return ((mix(_e126, _e127, _e129) + (((_e131 - _e132) * _e135) * (1f - _e138))) + (((_e142 - _e143) * _e146) * _e149));
}

fn fbm2_u0028_vf2_u003b(p_2: ptr<function, vec2<f32>>) -> f32 {
    var v: f32;
    var a_2: f32;
    var i_2: i32;
    var param_10: vec2<f32>;

    v = 0f;
    a_2 = 0.5f;
    i_2 = 0i;
    loop {
        let _e96 = i_2;
        if (_e96 < 4i) {
            let _e98 = a_2;
            let _e99 = (*p_2);
            param_10 = _e99;
            let _e100 = noise2_u0028_vf2_u003b((&param_10));
            let _e102 = v;
            v = (_e102 + (_e98 * _e100));
            let _e104 = (*p_2);
            (*p_2) = ((_e104 * 2.13f) + vec2<f32>(17.1f, 9.7f));
            let _e107 = a_2;
            a_2 = (_e107 * 0.5f);
            continue;
        } else {
            break;
        }
        continuing {
            let _e109 = i_2;
            i_2 = (_e109 + 1i);
        }
    }
    let _e111 = v;
    return _e111;
}

fn triplanarSample_u0028_vf3_u003b_vf3_u003b(pos: ptr<function, vec3<f32>>, n: ptr<function, vec3<f32>>) -> vec3<f32> {
    var an: vec3<f32>;
    var px: vec3<f32>;
    var py: vec3<f32>;
    var pz: vec3<f32>;

    let _e97 = (*n);
    an = abs(_e97);
    let _e99 = an;
    an = max(_e99, vec3<f32>(0.0001f, 0.0001f, 0.0001f));
    let _e102 = an[0u];
    let _e104 = an[1u];
    let _e107 = an[2u];
    let _e109 = an;
    an = (_e109 / vec3(((_e102 + _e104) + _e107)));
    let _e112 = (*pos);
    let _e117 = textureSample(uHullDetail_texture, uHullDetail_sampler, ((_e112.yz * 0.18f) + vec2(0.5f)));
    px = _e117.xyz;
    let _e119 = (*pos);
    let _e124 = textureSample(uHullDetail_texture, uHullDetail_sampler, ((_e119.xz * 0.18f) + vec2(0.5f)));
    py = _e124.xyz;
    let _e126 = (*pos);
    let _e131 = textureSample(uHullDetail_texture, uHullDetail_sampler, ((_e126.xy * 0.18f) + vec2(0.5f)));
    pz = _e131.xyz;
    let _e133 = px;
    let _e135 = an[0u];
    let _e137 = py;
    let _e139 = an[1u];
    let _e142 = pz;
    let _e144 = an[2u];
    return (((_e133 * _e135) + (_e137 * _e139)) + (_e142 * _e144));
}

fn main_1() {
    var panelScale: f32;
    var seamStrength: f32;
    var wearAmount: f32;
    var metalness: f32;
    var hueShift: f32;
    var organic: f32;
    var micro: f32;
    var iridescence: f32;
    var N_1: vec3<f32>;
    var detail: vec3<f32>;
    var param_11: vec3<f32>;
    var param_12: vec3<f32>;
    var gp: vec3<f32>;
    var seam: f32;
    var rivet: f32;
    var wearNoise: f32;
    var param_13: vec2<f32>;
    var wear: f32;
    var veins: f32;
    var param_14: vec2<f32>;
    var param_15: vec2<f32>;
    var microScratch: f32;
    var param_16: vec2<f32>;
    var metalAlbedo: vec3<f32>;
    var organicAlbedo: vec3<f32>;
    var albedo_1: vec3<f32>;
    var emissive: f32;
    var L_1: vec3<f32>;
    var V_1: vec3<f32>;
    var H_1: vec3<f32>;
    var ndotl_1: f32;
    var ndotv: f32;
    var shiny: f32;
    var specStr: f32;
    var spec_1: f32;
    var fres: f32;
    var irid: vec3<f32>;
    var lightColor_1: vec3<f32>;
    var ambient: vec3<f32>;
    var backlit: f32;
    var solarRim: vec3<f32>;
    var lit: vec3<f32>;
    var L2_: vec3<f32>;
    var ndotl2_: f32;
    var secCol: vec3<f32>;
    var spec2_: f32;
    var H2_: vec3<f32>;
    var backlit2_: f32;
    var secRim: vec3<f32>;
    var bounceL: vec3<f32>;
    var bounceNdotL: f32;
    var bounceCol: vec3<f32>;
    var param_17: vec3<f32>;
    var param_18: vec3<f32>;
    var param_19: vec3<f32>;
    var param_20: f32;
    var param_21: f32;

    let _e150 = surface.panelSeamWearMetal[0u];
    panelScale = max(_e150, 0.5f);
    let _e154 = surface.panelSeamWearMetal[1u];
    seamStrength = clamp(_e154, 0f, 1f);
    let _e158 = surface.panelSeamWearMetal[2u];
    wearAmount = clamp(_e158, 0f, 1f);
    let _e162 = surface.panelSeamWearMetal[3u];
    metalness = clamp(_e162, 0f, 1f);
    let _e166 = surface.hueOrganicMicro[0u];
    hueShift = clamp(_e166, -1f, 1f);
    let _e170 = surface.hueOrganicMicro[1u];
    organic = clamp(_e170, 0f, 1f);
    let _e174 = surface.hueOrganicMicro[2u];
    micro = clamp(_e174, 0f, 1f);
    let _e178 = surface.hueOrganicMicro[3u];
    iridescence = clamp(_e178, 0f, 1f);
    let _e180 = inWorldNormal_1;
    N_1 = normalize(_e180);
    let _e182 = inLocalPos_1;
    param_11 = _e182;
    let _e183 = N_1;
    param_12 = _e183;
    let _e184 = triplanarSample_u0028_vf3_u003b_vf3_u003b((&param_11), (&param_12));
    detail = _e184;
    let _e185 = inLocalPos_1;
    let _e186 = panelScale;
    gp = abs((fract((_e185 * _e186)) - vec3(0.5f)));
    let _e193 = gp[0u];
    let _e195 = gp[1u];
    let _e197 = gp[2u];
    seam = (1f - smoothstep(0.42f, 0.49f, max(_e193, max(_e195, _e197))));
    let _e203 = gp[0u];
    let _e205 = gp[2u];
    let _e209 = gp[1u];
    rivet = (step(0.47f, max(_e203, _e205)) * step(_e209, 0.08f));
    let _e212 = inLocalPos_1;
    let _e214 = panelScale;
    let _e218 = inLocalPos_1[1u];
    param_13 = ((_e212.xz * (_e214 * 1.35f)) + vec2((_e218 * 2.1f)));
    let _e222 = fbm2_u0028_vf2_u003b((&param_13));
    wearNoise = _e222;
    let _e223 = wearNoise;
    let _e224 = wearAmount;
    wear = (_e223 * _e224);
    let _e226 = inLocalPos_1;
    let _e228 = micro;
    let _e233 = inLocalPos_1[2u];
    param_14 = ((_e226.xy * (2.4f + (_e228 * 3f))) + vec2(_e233));
    let _e236 = fbm2_u0028_vf2_u003b((&param_14));
    let _e237 = inLocalPos_1;
    param_15 = ((_e237.yz * 3.1f) + vec2(8f));
    let _e242 = fbm2_u0028_vf2_u003b((&param_15));
    veins = (_e236 * _e242);
    let _e244 = veins;
    let _e246 = organic;
    veins = (smoothstep(0.55f, 0.85f, _e244) * _e246);
    let _e248 = inLocalPos_1;
    let _e250 = micro;
    param_16 = (_e248.xz * (18f + (_e250 * 40f)));
    let _e254 = noise2_u0028_vf2_u003b((&param_16));
    let _e255 = micro;
    microScratch = (_e254 * _e255);
    let _e257 = inColor_1;
    let _e260 = mat.baseColor;
    let _e263 = detail;
    metalAlbedo = ((_e257.xyz * _e260.xyz) * (vec3(0.62f) + (_e263 * 0.48f)));
    let _e268 = seam;
    let _e269 = seamStrength;
    let _e272 = metalAlbedo;
    metalAlbedo = (_e272 * mix(1f, 0.48f, (_e268 * _e269)));
    let _e274 = wear;
    let _e277 = metalAlbedo;
    metalAlbedo = (_e277 * (1f - (_e274 * 0.62f)));
    let _e279 = metalAlbedo;
    let _e280 = metalAlbedo;
    let _e282 = rivet;
    metalAlbedo = mix(_e279, (_e280 * vec3<f32>(1.15f, 0.92f, 0.78f)), vec3((_e282 * 0.35f)));
    let _e286 = microScratch;
    let _e289 = metalAlbedo;
    metalAlbedo = (_e289 * (1f - (_e286 * 0.22f)));
    let _e291 = metalAlbedo;
    let _e292 = metalAlbedo;
    organicAlbedo = mix(_e291, (_e292 * vec3<f32>(0.55f, 0.85f, 1.05f)), vec3(0.55f));
    let _e296 = organicAlbedo;
    let _e297 = veins;
    organicAlbedo = mix(_e296, vec3<f32>(0.35f, 0.75f, 0.95f), vec3((_e297 * 0.45f)));
    let _e301 = metalAlbedo;
    let _e302 = organicAlbedo;
    let _e303 = organic;
    albedo_1 = mix(_e301, _e302, vec3(_e303));
    let _e307 = albedo_1[0u];
    let _e308 = hueShift;
    albedo_1[0u] = clamp((_e307 + (_e308 * 0.05f)), 0f, 1.6f);
    let _e314 = albedo_1[2u];
    let _e315 = hueShift;
    albedo_1[2u] = clamp((_e314 - (_e315 * 0.035f)), 0f, 1.6f);
    let _e322 = mat.materialParams[0u];
    emissive = _e322;
    let _e323 = emissive;
    if (_e323 > 0f) {
        let _e325 = albedo_1;
        let _e326 = emissive;
        let _e328 = (_e325 * (1f + _e326));
        let _e330 = inColor_1[3u];
        let _e333 = mat.baseColor[3u];
        outFragColor = vec4<f32>(_e328.x, _e328.y, _e328.z, (_e330 * _e333));
        return;
    }
    let _e340 = scene.lightPosIntensity;
    let _e342 = inWorldPos_1;
    L_1 = normalize((_e340.xyz - _e342));
    let _e346 = scene.cameraPosPad;
    let _e348 = inWorldPos_1;
    V_1 = normalize((_e346.xyz - _e348));
    let _e351 = L_1;
    let _e352 = V_1;
    H_1 = normalize((_e351 + _e352));
    let _e355 = N_1;
    let _e356 = L_1;
    ndotl_1 = max(dot(_e355, _e356), 0f);
    let _e359 = N_1;
    let _e360 = V_1;
    ndotv = clamp(dot(_e359, _e360), 0f, 1f);
    let _e365 = mat.materialParams[2u];
    let _e368 = mat.materialParams[2u];
    let _e370 = metalness;
    shiny = mix(_e365, (_e368 * 1.6f), _e370);
    let _e374 = mat.materialParams[1u];
    let _e375 = metalness;
    let _e379 = organic;
    specStr = ((_e374 * (0.28f + (0.85f * _e375))) * (1f - (_e379 * 0.35f)));
    spec_1 = 0f;
    let _e383 = ndotv;
    fres = pow((1f - _e383), 3f);
    let _e386 = ndotl_1;
    if (_e386 > 0f) {
        let _e388 = N_1;
        let _e389 = H_1;
        let _e392 = shiny;
        let _e395 = specStr;
        spec_1 = (pow(max(dot(_e388, _e389), 0f), max(_e392, 8f)) * _e395);
        let _e397 = fres;
        let _e399 = iridescence;
        let _e401 = metalness;
        irid = (((vec3<f32>(0.45f, 0.75f, 1.1f) * _e397) * _e399) * _e401);
        let _e403 = irid;
        let _e405 = albedo_1;
        albedo_1 = (_e405 + (_e403 * 0.15f));
        let _e407 = fres;
        let _e408 = iridescence;
        let _e411 = spec_1;
        spec_1 = (_e411 + ((_e407 * _e408) * 0.35f));
    }
    let _e414 = scene.lightColorTime;
    let _e418 = scene.lightPosIntensity[3u];
    lightColor_1 = (_e414.xyz * _e418);
    let _e421 = scene.ambientColorIntensity;
    let _e425 = scene.ambientColorIntensity[3u];
    ambient = (_e421.xyz * _e425);
    let _e427 = V_1;
    let _e429 = L_1;
    backlit = smoothstep(-0.2f, 0.9f, dot(-(_e427), _e429));
    let _e432 = albedo_1;
    let _e435 = lightColor_1;
    let _e437 = fres;
    let _e439 = backlit;
    let _e443 = metalness;
    solarRim = ((((mix(_e432, vec3<f32>(1f, 1f, 1f), vec3(0.52f)) * _e435) * _e437) * (0.16f + (0.38f * _e439))) * (0.45f + (0.55f * _e443)));
    let _e447 = albedo_1;
    let _e448 = ambient;
    let _e449 = lightColor_1;
    let _e450 = ndotl_1;
    let _e454 = lightColor_1;
    let _e455 = spec_1;
    let _e458 = solarRim;
    lit = (((_e447 * (_e448 + (_e449 * _e450))) + (_e454 * _e455)) + _e458);
    let _e462 = scene.secondaryPosIntensity[3u];
    if (_e462 > 0.0001f) {
        let _e465 = scene.secondaryPosIntensity;
        let _e467 = inWorldPos_1;
        L2_ = normalize((_e465.xyz - _e467));
        let _e470 = N_1;
        let _e471 = L2_;
        ndotl2_ = max(dot(_e470, _e471), 0f);
        let _e475 = scene.secondaryColorPad;
        let _e479 = scene.secondaryPosIntensity[3u];
        secCol = (_e475.xyz * _e479);
        spec2_ = 0f;
        let _e481 = ndotl2_;
        if (_e481 > 0f) {
            let _e483 = L2_;
            let _e484 = V_1;
            H2_ = normalize((_e483 + _e484));
            let _e487 = N_1;
            let _e488 = H2_;
            let _e491 = shiny;
            let _e494 = specStr;
            spec2_ = (pow(max(dot(_e487, _e488), 0f), max(_e491, 8f)) * _e494);
        }
        let _e496 = V_1;
        let _e498 = L2_;
        backlit2_ = smoothstep(-0.2f, 0.9f, dot(-(_e496), _e498));
        let _e501 = albedo_1;
        let _e504 = secCol;
        let _e506 = fres;
        let _e508 = backlit2_;
        let _e512 = metalness;
        secRim = ((((mix(_e501, vec3<f32>(1f, 1f, 1f), vec3(0.45f)) * _e504) * _e506) * (0.12f + (0.28f * _e508))) * (0.45f + (0.55f * _e512)));
        let _e516 = albedo_1;
        let _e517 = secCol;
        let _e518 = ndotl2_;
        let _e521 = secCol;
        let _e522 = spec2_;
        let _e525 = secRim;
        let _e527 = lit;
        lit = (_e527 + (((_e516 * (_e517 * _e518)) + (_e521 * _e522)) + _e525));
    }
    let _e531 = scene.skyBounceDirIntensity[3u];
    if (_e531 > 0.0001f) {
        let _e534 = scene.skyBounceDirIntensity;
        bounceL = normalize(-(_e534.xyz));
        let _e538 = N_1;
        let _e539 = bounceL;
        bounceNdotL = (0.3f + (0.7f * max(dot(_e538, _e539), 0f)));
        let _e545 = scene.skyBounceColorPad;
        let _e549 = scene.skyBounceDirIntensity[3u];
        bounceCol = (_e545.xyz * _e549);
        let _e551 = albedo_1;
        let _e552 = bounceCol;
        let _e554 = bounceNdotL;
        let _e556 = albedo_1;
        let _e557 = bounceCol;
        let _e560 = bounceCol;
        let _e562 = fres;
        let _e566 = lit;
        lit = (_e566 + (((_e551 * _e552) * _e554) + (((mix(_e556, _e557, vec3(0.55f)) * _e560) * _e562) * 0.45f)));
    }
    let _e568 = N_1;
    param_17 = _e568;
    let _e569 = V_1;
    param_18 = _e569;
    let _e570 = albedo_1;
    param_19 = _e570;
    let _e571 = specStr;
    param_20 = _e571;
    let _e572 = shiny;
    param_21 = _e572;
    let _e573 = evalDynamicLights_u0028_vf3_u003b_vf3_u003b_vf3_u003b_f1_u003b_f1_u003b((&param_17), (&param_18), (&param_19), (&param_20), (&param_21));
    let _e574 = lit;
    lit = (_e574 + _e573);
    let _e576 = lit;
    let _e578 = inColor_1[3u];
    let _e581 = mat.baseColor[3u];
    outFragColor = vec4<f32>(_e576.x, _e576.y, _e576.z, (_e578 * _e581));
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
