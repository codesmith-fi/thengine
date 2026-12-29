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

struct StationSurfaceUBO {
    accentAndSeed: vec4<f32>,
    panelAndLod: vec4<f32>,
}

struct MaterialFragmentUBO {
    baseColor: vec4<f32>,
    materialParams: vec4<f32>,
}

@group(2) @binding(0)
var uStationTex_texture: texture_2d<f32>;
@group(2) @binding(1)
var uStationTex_sampler: sampler;
@group(3) @binding(0)
var<uniform> scene: SceneFragmentUBO;
var<private> inWorldPos_1: vec3<f32>;
@group(3) @binding(2)
var<uniform> st: StationSurfaceUBO;
var<private> inWorldNormal_1: vec3<f32>;
var<private> inColor_1: vec4<f32>;
var<private> inLocalPos_1: vec3<f32>;
var<private> outFragColor: vec4<f32>;
@group(3) @binding(1)
var<uniform> mat: MaterialFragmentUBO;

fn triplanarSample_u0028_vf3_u003b_vf3_u003b_f1_u003b(pos: ptr<function, vec3<f32>>, n: ptr<function, vec3<f32>>, scale: ptr<function, f32>) -> vec3<f32> {
    var an: vec3<f32>;
    var px: vec3<f32>;
    var py: vec3<f32>;
    var pz: vec3<f32>;

    let _e122 = (*n);
    an = abs(_e122);
    let _e124 = an;
    an = max(_e124, vec3<f32>(0.0001f, 0.0001f, 0.0001f));
    let _e127 = an[0u];
    let _e129 = an[1u];
    let _e132 = an[2u];
    let _e134 = an;
    an = (_e134 / vec3(((_e127 + _e129) + _e132)));
    let _e137 = (*pos);
    let _e139 = (*scale);
    let _e143 = textureSample(uStationTex_texture, uStationTex_sampler, ((_e137.yz * _e139) + vec2(0.5f)));
    px = _e143.xyz;
    let _e145 = (*pos);
    let _e147 = (*scale);
    let _e151 = textureSample(uStationTex_texture, uStationTex_sampler, ((_e145.xz * _e147) + vec2(0.5f)));
    py = _e151.xyz;
    let _e153 = (*pos);
    let _e155 = (*scale);
    let _e159 = textureSample(uStationTex_texture, uStationTex_sampler, ((_e153.xy * _e155) + vec2(0.5f)));
    pz = _e159.xyz;
    let _e161 = px;
    let _e163 = an[0u];
    let _e165 = py;
    let _e167 = an[1u];
    let _e170 = pz;
    let _e172 = an[2u];
    return (((_e161 * _e163) + (_e165 * _e167)) + (_e170 * _e172));
}

fn coneFactor_u0028_f1_u003b_f1_u003b_f1_u003b(cosTheta: ptr<function, f32>, cosInner: ptr<function, f32>, cosOuter: ptr<function, f32>) -> f32 {
    var x: f32;

    let _e119 = (*cosTheta);
    let _e120 = (*cosInner);
    if (_e119 >= _e120) {
        return 1f;
    }
    let _e122 = (*cosTheta);
    let _e123 = (*cosOuter);
    if (_e122 <= _e123) {
        return 0f;
    }
    let _e125 = (*cosTheta);
    let _e126 = (*cosOuter);
    let _e128 = (*cosInner);
    let _e129 = (*cosOuter);
    x = ((_e125 - _e126) / max((_e128 - _e129), 0.00001f));
    let _e133 = x;
    let _e134 = x;
    let _e136 = x;
    return ((_e133 * _e134) * (3f - (2f * _e136)));
}

fn distAtten_u0028_f1_u003b_f1_u003b_f1_u003b(dist: ptr<function, f32>, range: ptr<function, f32>, attenuation: ptr<function, f32>) -> f32 {
    var t: f32;
    var fall: f32;
    var a: f32;

    let _e121 = (*range);
    if (_e121 < 0.0001f) {
        return 0f;
    }
    let _e123 = (*dist);
    let _e124 = (*range);
    t = (_e123 / _e124);
    let _e126 = t;
    if (_e126 >= 1f) {
        return 0f;
    }
    let _e128 = t;
    fall = (1f - _e128);
    let _e130 = fall;
    let _e131 = fall;
    a = (_e130 * _e131);
    let _e133 = (*attenuation);
    if (_e133 > 1f) {
        let _e135 = fall;
        let _e136 = a;
        a = (_e136 * _e135);
    }
    let _e138 = (*attenuation);
    if (_e138 > 2f) {
        let _e140 = fall;
        let _e141 = a;
        a = (_e141 * _e140);
    }
    let _e143 = a;
    return _e143;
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
    let _e142 = scene.lightMeta[0u];
    count = clamp(i32((_e142 + 0.5f)), 0i, 8i);
    i = 0i;
    loop {
        let _e146 = i;
        let _e147 = count;
        if (_e146 < _e147) {
            let _e149 = i;
            let _e152 = scene.lights[_e149];
            L.posDirIntensity = _e152.posDirIntensity;
            L.colorRange = _e152.colorRange;
            L.dirAtten = _e152.dirAtten;
            L.coneType = _e152.coneType;
            let _e163 = L.coneType[3u];
            if (_e163 < 0.5f) {
                continue;
            }
            let _e167 = L.coneType[2u];
            typeId = _e167;
            let _e169 = L.colorRange;
            let _e173 = L.posDirIntensity[3u];
            lightColor = (_e169.xyz * _e173);
            atten = 1f;
            let _e175 = typeId;
            if (_e175 < 0.5f) {
                let _e178 = L.posDirIntensity;
                ldir = normalize(-(_e178.xyz));
            } else {
                let _e183 = L.posDirIntensity;
                let _e185 = inWorldPos_1;
                toLight = (_e183.xyz - _e185);
                let _e187 = toLight;
                dist_1 = length(_e187);
                let _e189 = dist_1;
                if (_e189 < 0.00001f) {
                    continue;
                }
                let _e191 = toLight;
                let _e192 = dist_1;
                ldir = (_e191 / vec3(_e192));
                let _e195 = dist_1;
                param = _e195;
                let _e198 = L.colorRange[3u];
                param_1 = _e198;
                let _e201 = L.dirAtten[3u];
                param_2 = _e201;
                let _e202 = distAtten_u0028_f1_u003b_f1_u003b_f1_u003b((&param), (&param_1), (&param_2));
                atten = _e202;
                let _e203 = typeId;
                if (_e203 > 1.5f) {
                    let _e205 = ldir;
                    let _e208 = L.dirAtten;
                    cosTheta_1 = dot(-(_e205), normalize(_e208.xyz));
                    let _e212 = cosTheta_1;
                    param_3 = _e212;
                    let _e215 = L.coneType[0u];
                    param_4 = _e215;
                    let _e218 = L.coneType[1u];
                    param_5 = _e218;
                    let _e219 = coneFactor_u0028_f1_u003b_f1_u003b_f1_u003b((&param_3), (&param_4), (&param_5));
                    let _e220 = atten;
                    atten = (_e220 * _e219);
                }
            }
            let _e222 = atten;
            if (_e222 <= 0.00001f) {
                continue;
            }
            let _e224 = (*N);
            let _e225 = ldir;
            ndotl = max(dot(_e224, _e225), 0f);
            spec = 0f;
            let _e228 = ndotl;
            if (_e228 > 0f) {
                let _e230 = ldir;
                let _e231 = (*V);
                H = normalize((_e230 + _e231));
                let _e234 = (*N);
                let _e235 = H;
                let _e238 = (*shininess);
                let _e241 = (*specular);
                spec = (pow(max(dot(_e234, _e235), 0f), max(_e238, 1f)) * _e241);
            }
            let _e243 = (*albedo);
            let _e244 = ndotl;
            let _e246 = spec;
            let _e249 = lightColor;
            let _e251 = atten;
            let _e253 = sum;
            sum = (_e253 + ((((_e243 * _e244) + vec3(_e246)) * _e249) * _e251));
            continue;
        } else {
            break;
        }
        continuing {
            let _e255 = i;
            i = (_e255 + 1i);
        }
    }
    let _e257 = sum;
    return _e257;
}

fn shadePbrLit_u0028_vf3_u003b_vf3_u003b_vf3_u003b_f1_u003b_f1_u003b_f1_u003b(N_1: ptr<function, vec3<f32>>, V_1: ptr<function, vec3<f32>>, albedo_1: ptr<function, vec3<f32>>, specStr: ptr<function, f32>, shiny: ptr<function, f32>, metalness: ptr<function, f32>) -> vec3<f32> {
    var L_1: vec3<f32>;
    var H_1: vec3<f32>;
    var ndotl_1: f32;
    var ndotv: f32;
    var fres: f32;
    var spec_1: f32;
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
    var param_6: vec3<f32>;
    var param_7: vec3<f32>;
    var param_8: vec3<f32>;
    var param_9: f32;
    var param_10: f32;

    let _e148 = scene.lightPosIntensity;
    let _e150 = inWorldPos_1;
    L_1 = normalize((_e148.xyz - _e150));
    let _e153 = L_1;
    let _e154 = (*V_1);
    H_1 = normalize((_e153 + _e154));
    let _e157 = (*N_1);
    let _e158 = L_1;
    ndotl_1 = max(dot(_e157, _e158), 0f);
    let _e161 = (*N_1);
    let _e162 = (*V_1);
    ndotv = clamp(dot(_e161, _e162), 0f, 1f);
    let _e165 = ndotv;
    fres = pow((1f - _e165), 3f);
    spec_1 = 0f;
    let _e168 = ndotl_1;
    if (_e168 > 0f) {
        let _e170 = (*N_1);
        let _e171 = H_1;
        let _e174 = (*shiny);
        let _e177 = (*specStr);
        spec_1 = (pow(max(dot(_e170, _e171), 0f), max(_e174, 8f)) * _e177);
    }
    let _e180 = scene.lightColorTime;
    let _e184 = scene.lightPosIntensity[3u];
    lightColor_1 = (_e180.xyz * _e184);
    let _e187 = scene.ambientColorIntensity;
    let _e191 = scene.ambientColorIntensity[3u];
    ambient = (_e187.xyz * _e191);
    let _e193 = (*V_1);
    let _e195 = L_1;
    backlit = smoothstep(-0.2f, 0.9f, dot(-(_e193), _e195));
    let _e198 = (*albedo_1);
    let _e201 = lightColor_1;
    let _e203 = fres;
    let _e205 = backlit;
    let _e209 = (*metalness);
    solarRim = ((((mix(_e198, vec3<f32>(1f, 1f, 1f), vec3(0.48f)) * _e201) * _e203) * (0.14f + (0.34f * _e205))) * (0.45f + (0.55f * _e209)));
    let _e213 = (*albedo_1);
    let _e214 = ambient;
    let _e215 = lightColor_1;
    let _e216 = ndotl_1;
    let _e220 = lightColor_1;
    let _e221 = spec_1;
    let _e224 = solarRim;
    lit = (((_e213 * (_e214 + (_e215 * _e216))) + (_e220 * _e221)) + _e224);
    let _e228 = scene.secondaryPosIntensity[3u];
    if (_e228 > 0.0001f) {
        let _e231 = scene.secondaryPosIntensity;
        let _e233 = inWorldPos_1;
        L2_ = normalize((_e231.xyz - _e233));
        let _e236 = (*N_1);
        let _e237 = L2_;
        ndotl2_ = max(dot(_e236, _e237), 0f);
        let _e241 = scene.secondaryColorPad;
        let _e245 = scene.secondaryPosIntensity[3u];
        secCol = (_e241.xyz * _e245);
        spec2_ = 0f;
        let _e247 = ndotl2_;
        if (_e247 > 0f) {
            let _e249 = L2_;
            let _e250 = (*V_1);
            H2_ = normalize((_e249 + _e250));
            let _e253 = (*N_1);
            let _e254 = H2_;
            let _e257 = (*shiny);
            let _e260 = (*specStr);
            spec2_ = (pow(max(dot(_e253, _e254), 0f), max(_e257, 8f)) * _e260);
        }
        let _e262 = (*V_1);
        let _e264 = L2_;
        backlit2_ = smoothstep(-0.2f, 0.9f, dot(-(_e262), _e264));
        let _e267 = (*albedo_1);
        let _e270 = secCol;
        let _e272 = fres;
        let _e274 = backlit2_;
        let _e278 = (*metalness);
        secRim = ((((mix(_e267, vec3<f32>(1f, 1f, 1f), vec3(0.45f)) * _e270) * _e272) * (0.1f + (0.26f * _e274))) * (0.45f + (0.55f * _e278)));
        let _e282 = (*albedo_1);
        let _e283 = secCol;
        let _e284 = ndotl2_;
        let _e287 = secCol;
        let _e288 = spec2_;
        let _e291 = secRim;
        let _e293 = lit;
        lit = (_e293 + (((_e282 * (_e283 * _e284)) + (_e287 * _e288)) + _e291));
    }
    let _e297 = scene.skyBounceDirIntensity[3u];
    if (_e297 > 0.0001f) {
        let _e300 = scene.skyBounceDirIntensity;
        bounceL = normalize(-(_e300.xyz));
        let _e304 = (*N_1);
        let _e305 = bounceL;
        bounceNdotL = (0.32f + (0.68f * max(dot(_e304, _e305), 0f)));
        let _e311 = scene.skyBounceColorPad;
        let _e315 = scene.skyBounceDirIntensity[3u];
        bounceCol = (_e311.xyz * _e315);
        let _e317 = (*albedo_1);
        let _e318 = bounceCol;
        let _e320 = bounceNdotL;
        let _e322 = (*albedo_1);
        let _e323 = bounceCol;
        let _e326 = bounceCol;
        let _e328 = fres;
        let _e332 = lit;
        lit = (_e332 + (((_e317 * _e318) * _e320) + (((mix(_e322, _e323, vec3(0.55f)) * _e326) * _e328) * 0.42f)));
    }
    let _e334 = (*N_1);
    param_6 = _e334;
    let _e335 = (*V_1);
    param_7 = _e335;
    let _e336 = (*albedo_1);
    param_8 = _e336;
    let _e337 = (*specStr);
    param_9 = _e337;
    let _e338 = (*shiny);
    param_10 = _e338;
    let _e339 = evalDynamicLights_u0028_vf3_u003b_vf3_u003b_vf3_u003b_f1_u003b_f1_u003b((&param_6), (&param_7), (&param_8), (&param_9), (&param_10));
    let _e340 = lit;
    lit = (_e340 + _e339);
    let _e342 = lit;
    return _e342;
}

fn hash21_u0028_vf2_u003b(p: ptr<function, vec2<f32>>) -> f32 {
    var q: vec2<u32>;
    var h: u32;

    let _e118 = (*p);
    q = (bitcast<vec2<u32>>(vec2<i32>(floor(_e118))) * vec2<u32>(1597334673u, 3812015801u));
    let _e124 = q[0u];
    let _e126 = q[1u];
    h = ((_e124 ^ _e126) * 1597334673u);
    let _e129 = h;
    return (f32(_e129) * 0.00000000023283064f);
}

fn main_1() {
    var panelScale: f32;
    var lodDetail: f32;
    var emissiveBoost: f32;
    var time: f32;
    var seed: f32;
    var accent: vec3<f32>;
    var N_2: vec3<f32>;
    var V_2: vec3<f32>;
    var matTag: f32;
    var wave: f32;
    var beaconCol: vec3<f32>;
    var angle: f32;
    var winUv: vec2<f32>;
    var cellId: vec2<f32>;
    var cellF: vec2<f32>;
    var paneX: f32;
    var paneY: f32;
    var paneMask: f32;
    var rnd: f32;
    var param_11: vec2<f32>;
    var isLit: f32;
    var warmOrCool: f32;
    var param_12: vec2<f32>;
    var warmWin: vec3<f32>;
    var coolWin: vec3<f32>;
    var winColor: vec3<f32>;
    var brightness: f32;
    var param_13: vec2<f32>;
    var bulkhead: vec3<f32>;
    var litBulkhead: vec3<f32>;
    var param_14: vec3<f32>;
    var param_15: vec3<f32>;
    var param_16: vec3<f32>;
    var param_17: f32;
    var param_18: f32;
    var param_19: f32;
    var emissiveWin: vec3<f32>;
    var cellUv: vec2<f32>;
    var cf: vec2<f32>;
    var gridLine: f32;
    var busBar: f32;
    var silicon: vec3<f32>;
    var litSolar: vec3<f32>;
    var param_20: vec3<f32>;
    var param_21: vec3<f32>;
    var param_22: vec3<f32>;
    var param_23: f32;
    var param_24: f32;
    var param_25: f32;
    var texDetail: vec3<f32>;
    var param_26: vec3<f32>;
    var param_27: vec3<f32>;
    var param_28: f32;
    var pCoord: vec3<f32>;
    var pCell: vec3<f32>;
    var pFrac: vec3<f32>;
    var seam: f32;
    var plateTone: f32;
    var param_29: vec2<f32>;
    var micro: f32;
    var texFine: vec3<f32>;
    var param_30: vec3<f32>;
    var param_31: vec3<f32>;
    var param_32: f32;
    var baseHull: vec3<f32>;
    var albedo_2: vec3<f32>;
    var metalness_1: f32;
    var specStr_1: f32;
    var shiny_1: f32;
    var lit_1: vec3<f32>;
    var param_33: vec3<f32>;
    var param_34: vec3<f32>;
    var param_35: vec3<f32>;
    var param_36: f32;
    var param_37: f32;
    var param_38: f32;

    let _e193 = st.panelAndLod[0u];
    panelScale = max(_e193, 0.25f);
    let _e197 = st.panelAndLod[1u];
    lodDetail = clamp(_e197, 0f, 1f);
    let _e201 = st.panelAndLod[2u];
    emissiveBoost = max(_e201, 0.2f);
    let _e205 = st.panelAndLod[3u];
    time = _e205;
    let _e208 = st.accentAndSeed[3u];
    seed = _e208;
    let _e210 = st.accentAndSeed;
    accent = _e210.xyz;
    let _e212 = inWorldNormal_1;
    N_2 = normalize(_e212);
    let _e215 = scene.cameraPosPad;
    let _e217 = inWorldPos_1;
    V_2 = normalize((_e215.xyz - _e217));
    let _e221 = inColor_1[3u];
    matTag = _e221;
    let _e222 = matTag;
    let _e224 = matTag;
    if ((_e222 > 0.52f) && (_e224 <= 0.72f)) {
        let _e227 = time;
        let _e229 = inLocalPos_1;
        let _e232 = seed;
        wave = (0.62f + (0.38f * sin((((_e227 * 3.8f) + dot(_e229, vec3<f32>(3.1f, 5.2f, 3.1f))) + _e232))));
        let _e237 = inColor_1;
        let _e239 = accent;
        let _e242 = wave;
        let _e246 = emissiveBoost;
        beaconCol = ((mix(_e237.xyz, _e239, vec3(0.35f)) * (1.55f + (0.85f * _e242))) * _e246);
        let _e248 = beaconCol;
        outFragColor = vec4<f32>(_e248.x, _e248.y, _e248.z, 1f);
        return;
    }
    let _e253 = matTag;
    let _e255 = matTag;
    if ((_e253 > 0.72f) && (_e255 <= 0.9f)) {
        let _e259 = inLocalPos_1[2u];
        let _e261 = inLocalPos_1[0u];
        angle = atan2(_e259, _e261);
        let _e263 = angle;
        let _e266 = inLocalPos_1[1u];
        winUv = vec2<f32>((_e263 * 7.639437f), (_e266 * 18f));
        let _e269 = winUv;
        cellId = floor(_e269);
        let _e271 = winUv;
        cellF = fract(_e271);
        let _e274 = cellF[0u];
        let _e277 = cellF[0u];
        paneX = (step(0.16f, _e274) * step(_e277, 0.84f));
        let _e281 = cellF[1u];
        let _e284 = cellF[1u];
        paneY = (step(0.24f, _e281) * step(_e284, 0.76f));
        let _e287 = paneX;
        let _e288 = paneY;
        paneMask = (_e287 * _e288);
        let _e290 = cellId;
        let _e291 = seed;
        let _e293 = seed;
        param_11 = (_e290 + vec2<f32>((_e291 * 0.13f), (_e293 * 0.29f)));
        let _e297 = hash21_u0028_vf2_u003b((&param_11));
        rnd = _e297;
        let _e298 = rnd;
        isLit = step(0.26f, _e298);
        let _e300 = cellId;
        param_12 = ((_e300 * 1.7f) + vec2<f32>(11.3f, 4.7f));
        let _e303 = hash21_u0028_vf2_u003b((&param_12));
        warmOrCool = _e303;
        warmWin = vec3<f32>(1f, 0.84f, 0.56f);
        let _e304 = accent;
        coolWin = mix(vec3<f32>(0.76f, 0.94f, 1f), _e304, vec3(0.3f));
        let _e307 = warmWin;
        let _e308 = coolWin;
        let _e309 = warmOrCool;
        winColor = mix(_e307, _e308, vec3(smoothstep(0.35f, 0.75f, _e309)));
        let _e313 = cellId;
        param_13 = (_e313 + vec2<f32>(3.1f, 9.2f));
        let _e315 = hash21_u0028_vf2_u003b((&param_13));
        let _e318 = emissiveBoost;
        brightness = ((0.75f + (0.55f * _e315)) * _e318);
        let _e320 = inColor_1;
        bulkhead = (_e320.xyz * 0.22f);
        let _e323 = N_2;
        param_14 = _e323;
        let _e324 = V_2;
        param_15 = _e324;
        let _e325 = bulkhead;
        param_16 = _e325;
        param_17 = 0.35f;
        param_18 = 32f;
        param_19 = 0.65f;
        let _e326 = shadePbrLit_u0028_vf3_u003b_vf3_u003b_vf3_u003b_f1_u003b_f1_u003b_f1_u003b((&param_14), (&param_15), (&param_16), (&param_17), (&param_18), (&param_19));
        litBulkhead = _e326;
        let _e327 = winColor;
        let _e328 = brightness;
        let _e331 = paneMask;
        let _e333 = isLit;
        emissiveWin = (((_e327 * (1.45f * _e328)) * _e331) * _e333);
        let _e335 = litBulkhead;
        let _e336 = emissiveWin;
        let _e337 = (_e335 + _e336);
        outFragColor = vec4<f32>(_e337.x, _e337.y, _e337.z, 1f);
        return;
    }
    let _e342 = matTag;
    if (_e342 <= 0.52f) {
        let _e344 = inLocalPos_1;
        let _e346 = panelScale;
        cellUv = (_e344.xz * (_e346 * 6.5f));
        let _e349 = cellUv;
        cf = abs((fract(_e349) - vec2(0.5f)));
        let _e355 = cf[0u];
        let _e357 = cf[1u];
        gridLine = smoothstep(0.43f, 0.48f, max(_e355, _e357));
        let _e361 = inLocalPos_1[0u];
        let _e362 = panelScale;
        busBar = smoothstep(0.45f, 0.49f, abs((fract(((_e361 * _e362) * 1.6f)) - 0.5f)));
        let _e369 = inColor_1;
        silicon = mix(vec3<f32>(0.06f, 0.13f, 0.28f), (_e369.xyz * 0.55f), vec3(0.45f));
        let _e374 = silicon;
        let _e375 = gridLine;
        silicon = mix(_e374, vec3<f32>(0.62f, 0.72f, 0.84f), vec3((_e375 * 0.45f)));
        let _e379 = silicon;
        let _e380 = busBar;
        silicon = mix(_e379, vec3<f32>(0.88f, 0.74f, 0.42f), vec3((_e380 * 0.65f)));
        let _e384 = N_2;
        param_20 = _e384;
        let _e385 = V_2;
        param_21 = _e385;
        let _e386 = silicon;
        param_22 = _e386;
        param_23 = 0.95f;
        param_24 = 72f;
        param_25 = 0.85f;
        let _e387 = shadePbrLit_u0028_vf3_u003b_vf3_u003b_vf3_u003b_f1_u003b_f1_u003b_f1_u003b((&param_20), (&param_21), (&param_22), (&param_23), (&param_24), (&param_25));
        litSolar = _e387;
        let _e388 = litSolar;
        outFragColor = vec4<f32>(_e388.x, _e388.y, _e388.z, 1f);
        return;
    }
    let _e393 = panelScale;
    let _e395 = inLocalPos_1;
    param_26 = _e395;
    let _e396 = N_2;
    param_27 = _e396;
    param_28 = (_e393 * 0.45f);
    let _e397 = triplanarSample_u0028_vf3_u003b_vf3_u003b_f1_u003b((&param_26), (&param_27), (&param_28));
    texDetail = _e397;
    let _e398 = inLocalPos_1;
    let _e399 = panelScale;
    pCoord = (_e398 * (_e399 * 1.45f));
    let _e402 = pCoord;
    pCell = floor(_e402);
    let _e404 = pCoord;
    pFrac = abs((fract(_e404) - vec3(0.5f)));
    let _e410 = pFrac[0u];
    let _e412 = pFrac[1u];
    let _e414 = pFrac[2u];
    seam = smoothstep(0.44f, 0.49f, max(_e410, max(_e412, _e414)));
    let _e418 = pCell;
    let _e421 = pCell[1u];
    let _e423 = seed;
    param_29 = (_e418.xz + vec2<f32>(((_e421 * 7.3f) + (_e423 * 0.07f)), 3.1f));
    let _e428 = hash21_u0028_vf2_u003b((&param_29));
    plateTone = (0.84f + (0.3f * _e428));
    micro = 1f;
    let _e431 = lodDetail;
    if (_e431 > 0.35f) {
        let _e433 = panelScale;
        let _e435 = inLocalPos_1;
        param_30 = _e435;
        let _e436 = N_2;
        param_31 = _e436;
        param_32 = (_e433 * 1.65f);
        let _e437 = triplanarSample_u0028_vf3_u003b_vf3_u003b_f1_u003b((&param_30), (&param_31), (&param_32));
        texFine = _e437;
        let _e439 = texFine[0u];
        let _e442 = lodDetail;
        micro = mix(1f, (0.82f + (0.36f * _e439)), (_e442 * 0.65f));
    }
    let _e445 = inColor_1;
    let _e448 = mat.baseColor;
    baseHull = (_e445.xyz * _e448.xyz);
    let _e451 = baseHull;
    let _e452 = texDetail;
    let _e457 = plateTone;
    let _e459 = micro;
    albedo_2 = (((_e451 * (vec3(0.64f) + (_e452 * 0.48f))) * _e457) * _e459);
    let _e461 = seam;
    let _e463 = albedo_2;
    albedo_2 = (_e463 * mix(1f, 0.46f, _e461));
    let _e466 = texDetail[2u];
    let _e469 = seam;
    metalness_1 = clamp(((0.48f + (0.35f * _e466)) - (0.25f * _e469)), 0.15f, 0.92f);
    let _e475 = mat.materialParams[1u];
    let _e476 = metalness_1;
    let _e480 = seam;
    specStr_1 = ((_e475 * (0.45f + (0.75f * _e476))) * (1f - (_e480 * 0.65f)));
    let _e484 = metalness_1;
    shiny_1 = mix(24f, 68f, _e484);
    let _e486 = N_2;
    param_33 = _e486;
    let _e487 = V_2;
    param_34 = _e487;
    let _e488 = albedo_2;
    param_35 = _e488;
    let _e489 = specStr_1;
    param_36 = _e489;
    let _e490 = shiny_1;
    param_37 = _e490;
    let _e491 = metalness_1;
    param_38 = _e491;
    let _e492 = shadePbrLit_u0028_vf3_u003b_vf3_u003b_vf3_u003b_f1_u003b_f1_u003b_f1_u003b((&param_33), (&param_34), (&param_35), (&param_36), (&param_37), (&param_38));
    lit_1 = _e492;
    let _e493 = lit_1;
    outFragColor = vec4<f32>(_e493.x, _e493.y, _e493.z, 1f);
    return;
}

@fragment
fn main(@location(0) inWorldPos: vec3<f32>, @location(1) inWorldNormal: vec3<f32>, @location(3) inColor: vec4<f32>, @location(2) inLocalPos: vec3<f32>) -> @location(0) vec4<f32> {
    inWorldPos_1 = inWorldPos;
    inWorldNormal_1 = inWorldNormal;
    inColor_1 = inColor;
    inLocalPos_1 = inLocalPos;
    main_1();
    let _e9 = outFragColor;
    return _e9;
}
