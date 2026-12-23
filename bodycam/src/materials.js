// Surface shading. Everything is MeshStandardMaterial with a few chunks swapped:
//  - two photoscanned layers blended by world-space noise, so nothing visibly tiles
//  - baked indirect light from a lightmap, from vertices, or from a probe grid
//  - box-projected reflections, normalised by the baked light so dark corners stay dark
import * as THREE from 'three';

const LIGHT_DECODE = 'vec3 decodeLight(vec3 c) { return pow(c, vec3(2.4)) * LIGHT_RANGE; }';

const PARS = /* glsl */`
varying vec3 vWPos;
varying vec3 vWNrm;
uniform vec3 uBoxMin, uBoxMax, uBoxPos;
#define LIGHT_RANGE 4.0
${LIGHT_DECODE}
#ifdef BAKED_VERTEX
  varying vec3 vBaked;
#endif
#ifdef PROBE_LIT
  uniform vec3 uProbe[6]; uniform vec4 uBody;
#endif
#if defined( CLOTH ) || defined( DUSTY ) || defined( KIT )
  uniform sampler2D tNoise;
#endif
#ifdef KIT
  varying vec3 vBind; uniform int uWounds; uniform vec4 uWound[6], uFall[6]; float gWetK;
#endif
float gDust;
#ifdef LAYERED
  uniform sampler2D tB, tBn, tBr, tC, tNoise, tMask;
  uniform vec4 uScale;   // A, B, C tiles per metre, unused
  uniform vec3 uTintA, uTintB, uTintC;
  uniform vec4 uBlend;   // threshold, softness, noise frequency, saturation
  uniform vec4 uExtra;   // band height, puddle amount, hazard paint, grime
  uniform vec4 uMaskRect;
  float gWet;
#endif
vec3 boxProject(vec3 r) {
  vec3 a = (uBoxMax - vWPos) / r, b = (uBoxMin - vWPos) / r;
  vec3 m = max(a, b);
  float t = min(min(m.x, m.y), m.z);
  return t > 0.0 && uBoxMax.x < 900.0 ? normalize(vWPos + r * t - uBoxPos) : r;
}
`;

const LAYER_MAP = /* glsl */`
vec2 uvA = vMapUv * uScale.x, uvB = vMapUv * uScale.y;
bool onFloor = vWNrm.y > 0.7;
vec2 np = onFloor || vWNrm.y < -0.7 ? vWPos.xz : vec2(vWPos.x + vWPos.z, vWPos.y);
vec4 n1 = texture2D(tNoise, np * uBlend.z);
vec4 n2 = texture2D(tNoise, np * uBlend.z * 5.3 + 0.37);
vec4 n3 = texture2D(tNoise, np * 0.043 + 0.13);
// Second, rotated sample hides the repeat.
vec2 uvA2 = mat2(0.8, 0.6, -0.6, 0.8) * uvA * 0.73 + 0.31;
float tm = ANTI_TILE * smoothstep(0.42, 0.58, n3.g);
vec3 cA = mix(texture2D(map, uvA).rgb, texture2D(map, uvA2).rgb, tm) * uTintA;
vec3 cB = texture2D(tB, uvB).rgb * uTintB;
float mask = n1.r * 0.72 + n2.g * 0.28;
vec4 fm = vec4(0.0);
if (onFloor) {
  fm = texture2D(tMask, (vec2(vWPos.x, -vWPos.z) - uMaskRect.xy) / uMaskRect.zw);
  mask += fm.r * 0.16 + fm.b * 0.42;
}
float hgt = dot(cA, vec3(0.33)) / max(dot(uTintA, vec3(0.33)), 0.01);
float kB = smoothstep(uBlend.x - uBlend.y, uBlend.x + uBlend.y, mask + (0.35 - hgt) * 0.10);
if (uExtra.x > 0.0) {
  // Two-tone institutional paint: a darker gloss dado with a chipped edge.
  float e = vWPos.y - uExtra.x + (n2.r - 0.5) * 0.05;
  float band = (1.0 - smoothstep(-0.004, 0.004, e)) * smoothstep(0.62, 0.50, n2.b * 0.55 + n1.g * 0.45 + (0.4 - vWPos.y) * 0.12);
  cA = mix(cA, texture2D(tC, vMapUv * uScale.z).rgb * uTintC, band);
  cA *= 1.0 - 0.35 * smoothstep(0.012, 0.0, abs(e)) * (1.0 - kB);
}
if (uExtra.z > 0.0 && vWPos.y < 1.5) {
  float st = step(0.5, fract((vWPos.y * 1.0 + (vWPos.x + vWPos.z) * 1.0) * 2.2));
  float wear = smoothstep(0.62, 0.45, n2.r * 0.6 + n1.b * 0.4 + 0.05);
  cA = mix(cA, mix(vec3(0.035), vec3(0.42, 0.27, 0.03), st) * (0.6 + 0.6 * n2.g), wear * 0.9);
}
vec3 col = mix(cA, cB, kB);
// Broad tonal drift, dirt rising from the floor, and rain streaks.
col *= mix(0.72, 1.22, n3.r) * mix(0.86, 1.1, n1.b);
if (!onFloor && vWNrm.y > -0.7) {
  float g = exp(-max(vWPos.y, 0.0) * 3.2) * (0.55 + 0.6 * n2.r);
  // Runs are thin, start and stop, and only show where water once got in.
  float streak = texture2D(tNoise, vec2(np.x * 1.63 + n2.r * 0.012, np.y * 0.11)).g;
  float damp = smoothstep(0.50, 0.68, n1.g * 0.7 + n3.b * 0.3);
  col *= 1.0 - uExtra.w * clamp(g * 0.75 + smoothstep(0.55, 0.82, streak) * damp * 0.42, 0.0, 0.8);
} else if (onFloor) {
  col *= 1.0 - uExtra.w * (0.42 * fm.r * (0.5 + n2.r));
}
float gl = dot(col, vec3(0.2126, 0.7152, 0.0722));
col = mix(vec3(gl), col, uBlend.w);
gWet = 0.0;
if (onFloor && uExtra.y > 0.0) {
  float p = fm.g * uExtra.y + (n2.r - 0.5) * 0.25 - hgt * 0.25;
  gWet = smoothstep(0.28, 0.5, p) * (1.0 - kB * 0.75);
  col *= 1.0 - 0.55 * smoothstep(0.02, 0.4, p);
}
diffuseColor.rgb *= col;
`;

const LAYER_ROUGH = /* glsl */`
float roughnessFactor = mix(mix(texture2D(roughnessMap, uvA).g, texture2D(roughnessMap, uvA2).g, tm), texture2D(tBr, uvB).g, kB) * roughness;
roughnessFactor = mix(roughnessFactor, 0.045, gWet);
`;
const LAYER_NORMAL = /* glsl */`
vec3 mapN = mix(texture2D(normalMap, uvA).xyz, texture2D(tBn, uvB).xyz, kB) * 2.0 - 1.0;
mapN.xy *= normalScale * (1.0 - tm * 0.6) * (1.0 - gWet * 0.985);
normal = normalize(tbn * mapN);
`;

// Sleeves this close to the lens need folds, dust and wear that the character's own texture never had.
const CLOTH_MAP = /* glsl */`
#ifdef CLOTH
  float cSkin = smoothstep(1.25, 1.6, diffuseColor.r / max(diffuseColor.b, 1e-3));
  vec4 cn1 = texture2D(tNoise, vMapUv * vec2(2.6, 3.4)), cn2 = texture2D(tNoise, vMapUv * vec2(17.0, 21.0) + cn1.xy * 0.1);
  float cH = (texture2D(tNoise, vMapUv * vec2(3.1, 6.3) + cn1.zw * 0.35).b * 0.0105 + abs(texture2D(tNoise, vMapUv * vec2(7.0, 11.0)).a - 0.5) * 0.0060 + cn2.r * 0.0011) * (1.0 - cSkin);
  diffuseColor.rgb *= mix(0.62 + 0.62 * cn1.r + 0.35 * (cn2.g - 0.5), 1.0, cSkin);
  diffuseColor.rgb += vec3(0.020, 0.018, 0.015) * smoothstep(0.55, 0.85, cn1.g + (cn2.b - 0.5) * 0.5) * (1.0 - cSkin);
#endif
`;
const CLOTH_NORMAL = /* glsl */`
#ifdef CLOTH
{ vec3 sx = dFdx(-vViewPosition), sy = dFdy(-vViewPosition), r1 = cross(sy, normal), r2 = cross(normal, sx); float dt = dot(sx, r1) * faceDirection;
  normal = normalize(abs(dt) * normal - sign(dt) * (dFdx(cH) * r1 + dFdy(cH) * r2)); }
#endif
`;

// Years in an empty factory: paint has faded and dust lies on everything that faces up or stands near the floor.
const DUST_MAP = /* glsl */`
gDust = 0.0;
#ifdef DUSTY
{ vec4 d1 = texture2D(tNoise, vWPos.xz * 0.83 + vWPos.y * 0.31), d2 = texture2D(tNoise, vWPos.xz * 4.7 + vWPos.yy * vec2(2.3, 1.7));
  float hi = max(diffuseColor.r, max(diffuseColor.g, diffuseColor.b)), lo = min(diffuseColor.r, min(diffuseColor.g, diffuseColor.b)), sat = (hi - lo) / max(hi, 1e-3), l = dot(diffuseColor.rgb, vec3(0.2126, 0.7152, 0.0722));
  diffuseColor.rgb = mix(vec3(l), diffuseColor.rgb, mix(0.90, 0.46, smoothstep(0.55, 0.95, sat))) * mix(0.82, 1.1, d1.b);
  float up = smoothstep(0.30, 0.95, normalize(vWNrm).y), low = exp(-max(vWPos.y, 0.0) * 5.0);
  gDust = clamp((up * 0.62 + low * 0.34 + 0.07) * smoothstep(0.22, 0.66, d1.g * 0.55 + d2.r * 0.45), 0.0, 0.62);
  diffuseColor.rgb = mix(diffuseColor.rgb, vec3(0.165, 0.150, 0.130) * mix(0.8, 1.2, d2.g), gDust); }
#endif
#ifdef KIT
{ // Worn, washed, and walked through all of that dust.
  vec4 k1 = texture2D(tNoise, vMapUv * vec2(5.0, 2.5)), k2 = texture2D(tNoise, vMapUv * vec2(31.0, 15.5));
  float hi = max(diffuseColor.r, max(diffuseColor.g, diffuseColor.b)), lo = min(diffuseColor.r, min(diffuseColor.g, diffuseColor.b)), sat = (hi - lo) / max(hi, 1e-3), l = dot(diffuseColor.rgb, vec3(0.2126, 0.7152, 0.0722));
  diffuseColor.rgb = mix(vec3(l), diffuseColor.rgb, mix(1.0, 0.74, smoothstep(0.6, 0.95, sat)));
  diffuseColor.rgb = diffuseColor.rgb * mix(0.92, 1.42, k1.r) + vec3(0.0075, 0.0072, 0.0068) * (0.5 + k2.g);
  gDust = clamp(exp(-max(vWPos.y - 0.04, 0.0) * 5.5) * 0.55 + 0.16, 0.0, 0.6) * smoothstep(0.36, 0.74, k1.g * 0.55 + k2.r * 0.45);
  diffuseColor.rgb = mix(diffuseColor.rgb, vec3(0.150, 0.135, 0.115), gDust);
  // Blood soaking outwards through the weave, further down than up.
  gWetK = 0.0; for (int i = 0; i < 6; i++) { if (i >= uWounds) break; vec4 w = uWound[i], f = uFall[i]; vec3 q = vBind - w.xyz; float al = dot(q, f.xyz); q += f.xyz * (al > 0.0 ? -0.55 * al : 0.35 * al); float l = length(q) * (0.62 + 0.55 * k1.b + 0.35 * k2.b); gWetK = max(gWetK, smoothstep(w.w, w.w * 0.74, l)); diffuseColor.rgb *= 1.0 - 0.92 * smoothstep(0.0075, 0.0045, length(vBind - w.xyz) / f.w); }
  gDust *= 1.0 - gWetK; diffuseColor.rgb = mix(diffuseColor.rgb, diffuseColor.rgb * vec3(0.30, 0.075, 0.065) + vec3(0.0125, 0.0008, 0.0007), gWetK * 0.95); }
#endif
`;

const LIGHT_MAPS = /* glsl */`
#if defined( RE_IndirectDiffuse )
  vec3 bakedIrr = vec3(0.0);
  #if defined( USE_LIGHTMAP )
    bakedIrr = decodeLight(texture2D(lightMap, vLightMapUv).rgb) * PI;
  #elif defined( BAKED_VERTEX )
    bakedIrr = decodeLight(vBaked) * PI;
  #elif defined( PROBE_LIT )
    vec3 wn = normalize((vec4(geometryNormal, 0.0) * viewMatrix).xyz);
    vec3 w2 = wn * wn;
    bakedIrr = (w2.x * (wn.x > 0.0 ? uProbe[0] : uProbe[1]) + w2.y * (wn.y > 0.0 ? uProbe[2] : uProbe[3]) + w2.z * (wn.z > 0.0 ? uProbe[4] : uProbe[5])) * PI;
  #elif defined( USE_ENVMAP )
    bakedIrr = getIBLIrradiance(geometryNormal);
  #endif
  irradiance += bakedIrr;
#endif
#if defined( USE_ENVMAP ) && defined( RE_IndirectSpecular )
  vec3 iblR = getIBLRadiance(geometryViewDir, geometryNormal, material.roughness);
  #if defined( USE_LIGHTMAP ) || defined( BAKED_VERTEX ) || defined( PROBE_LIT )
    float have = dot(bakedIrr, vec3(0.33)), expected = dot(getIBLIrradiance(geometryNormal), vec3(0.33));
    float k = clamp(have / max(expected, 1e-3), 0.0, 2.0);
    iblR *= mix(1.0, k, smoothstep(0.05, 0.45, material.roughness));
  #endif
  #if defined( PROBE_LIT )
    // The operator's own body blocks whatever a gun or glove would reflect from behind.
    vec3 rw = normalize((vec4(reflect(-geometryViewDir, geometryNormal), 0.0) * viewMatrix).xyz);
    iblR *= 1.0 - uBody.w * smoothstep(-0.35, 0.65, dot(rw, uBody.xyz));
  #endif
  radiance += iblR;
#endif
`;

const defaults = {
  uBoxMin: new THREE.Vector3(-1e3, -1e3, -1e3), uBoxMax: new THREE.Vector3(1e3, 1e3, 1e3), uBoxPos: new THREE.Vector3(),
};

/** Patch a MeshStandardMaterial. mode: 'lightmap' | 'vertex' | 'probe' | 'env'. */
export function patch(mat, mode, { layers = null, zone = null, probe = null, noise = null, wear = null } = {}) {
  mat.defines = { ...(mat.defines || {}) };
  if (mode === 'vertex') mat.defines.BAKED_VERTEX = '';
  if (mode === 'probe') mat.defines.PROBE_LIT = '';
  if (layers) { mat.defines.LAYERED = ''; mat.defines.ANTI_TILE = layers.antiTile === false ? '0.0' : '1.0'; }
  const u = {
    uBoxMin: { value: zone?.boxMin || defaults.uBoxMin },
    uBoxMax: { value: zone?.boxMax || defaults.uBoxMax },
    uBoxPos: { value: zone?.pos || defaults.uBoxPos },
  };
  if (mode === 'probe') { u.uProbe = { value: probe }; u.uBody = { value: probe.body || (probe.body = new THREE.Vector4()) }; }
  if (wear) { mat.defines[wear] = ''; u.tNoise = { value: noise }; }
  if (wear === 'KIT') Object.assign(u, { uWounds: { value: 0 }, uWound: { value: Array.from({ length: 6 }, () => new THREE.Vector4()) }, uFall: { value: Array.from({ length: 6 }, () => new THREE.Vector4(0, -1, 0, 1)) } });
  if (layers) Object.assign(u, layers.uniforms);
  mat.userData.u = u;
  mat.onBeforeCompile = (s) => {
    Object.assign(s.uniforms, u);
    s.vertexShader = s.vertexShader
      .replace('#include <common>', `#include <common>
varying vec3 vWPos; varying vec3 vWNrm;
#ifdef KIT
varying vec3 vBind;
#endif
#ifdef BAKED_VERTEX
attribute vec4 bl; varying vec3 vBaked;
#endif`)
      .replace('#include <project_vertex>', `#include <project_vertex>
vWPos = (modelMatrix * vec4(transformed, 1.0)).xyz;
vWNrm = mat3(modelMatrix) * objectNormal;
#ifdef KIT
vBind = position;
#endif
#ifdef BAKED_VERTEX
vBaked = bl.rgb;
#endif`);
    let f = s.fragmentShader.replace('#include <common>', '#include <common>\n' + PARS)
      .replace('#include <lights_fragment_maps>', LIGHT_MAPS)
      // A sensor clips. Without a ceiling one sunlit pixel of polished steel blooms across the frame.
      .replace('#include <opaque_fragment>', 'outgoingLight = min(outgoingLight, vec3(26.0));\n#include <opaque_fragment>')
      .replace('#include <envmap_physical_pars_fragment>', THREE.ShaderChunk.envmap_physical_pars_fragment
        .replace(/envMapRotation \* reflectVec/g, 'envMapRotation * boxProject(reflectVec)'));
    // Cloth and skin scatter light past the terminator; without this, close flashes draw the mesh facets.
    if (mode === 'probe') f = f.replace('#include <lights_physical_pars_fragment>', THREE.ShaderChunk.lights_physical_pars_fragment.replace('float dotNL = saturate( dot( geometryNormal, directLight.direction ) );', 'float dn = dot( geometryNormal, directLight.direction ); float dotNL = dn > 0.3 ? dn : dn < -0.3 ? 0.0 : (dn + 0.3) * (dn + 0.3) / 1.2;')
      // Highlights keep the true angle: past it the microfacet term divides by almost nothing and the outline lights up.
      .replace('reflectedLight.directSpecular += irradiance *', 'reflectedLight.directSpecular += saturate( dn ) * directLight.color *'));
    if (!layers) f = f.replace('#include <map_fragment>', '#include <map_fragment>\n' + DUST_MAP).replace('#include <metalnessmap_fragment>', '#include <metalnessmap_fragment>\nroughnessFactor = mix(roughnessFactor, 0.95, gDust); metalnessFactor *= 1.0 - gDust;\n#ifdef KIT\nroughnessFactor = mix(roughnessFactor, 0.34, gWetK * 0.85);\n#endif');
    if (mode === 'probe') f = f.replace(DUST_MAP, DUST_MAP + CLOTH_MAP).replace('#include <normal_fragment_maps>', '#include <normal_fragment_maps>\n' + CLOTH_NORMAL)
      .replace('#include <metalnessmap_fragment>', '#include <metalnessmap_fragment>\n#ifdef CLOTH\nroughnessFactor = mix(max(roughnessFactor, 0.92), roughnessFactor, cSkin); metalnessFactor *= cSkin;\n#endif')
      // Woven cotton has no mirror edge, however close the flash.
      .replace('#include <lights_fragment_end>', '#include <lights_fragment_end>\n#ifdef CLOTH\nreflectedLight.directSpecular *= mix(0.06, 0.5, cSkin);\n#endif');
    if (layers) {
      f = f.replace('#include <map_fragment>', LAYER_MAP)
        .replace('#include <roughnessmap_fragment>', LAYER_ROUGH)
        .replace('#include <normal_fragment_maps>', LAYER_NORMAL)
        .replace('#include <metalnessmap_fragment>', 'float metalnessFactor = metalness;');
    }
    s.fragmentShader = f;
  };
  mat.customProgramCacheKey = () => `${mode}|${layers ? 'L' + (layers.antiTile === false ? 0 : 1) : ''}`;
  return mat;
}

/** Tileable RGBA value noise; four independent octave stacks. */
export function noiseTexture(size = 256) {
  let seed = 1337;
  const rnd = () => ((seed = (seed * 16807) % 2147483647) - 1) / 2147483646;
  const out = new Uint8Array(size * size * 4);
  for (let ch = 0; ch < 4; ch++) {
    const acc = new Float32Array(size * size);
    let amp = 1, tot = 0;
    for (let f = 4; f <= 128; f *= 2) {
      const g = new Float32Array(f * f).map(rnd);
      for (let y = 0; y < size; y++) for (let x = 0; x < size; x++) {
        const fx = (x / size) * f, fy = (y / size) * f, x0 = fx | 0, y0 = fy | 0;
        let tx = fx - x0, ty = fy - y0; tx = tx * tx * (3 - 2 * tx); ty = ty * ty * (3 - 2 * ty);
        const x1 = (x0 + 1) % f, y1 = (y0 + 1) % f;
        acc[y * size + x] += amp * ((g[y0 * f + x0] * (1 - tx) + g[y0 * f + x1] * tx) * (1 - ty) + (g[y1 * f + x0] * (1 - tx) + g[y1 * f + x1] * tx) * ty);
      }
      tot += amp; amp *= 0.55;
    }
    for (let i = 0; i < acc.length; i++) out[i * 4 + ch] = Math.max(0, Math.min(255, ((acc[i] / tot - 0.5) * 1.7 + 0.5) * 255));
  }
  const t = new THREE.DataTexture(out, size, size, THREE.RGBAFormat);
  t.wrapS = t.wrapT = THREE.RepeatWrapping;
  t.magFilter = THREE.LinearFilter; t.minFilter = THREE.LinearMipmapLinearFilter; t.generateMipmaps = true;
  t.needsUpdate = true;
  return t;
}

const v = (r, g = r, b = r) => new THREE.Vector3(r, g, b);
// a/b/c are texture sets, s* metres per tile, t* linear tints (also exposure correction).
export const SURFACES = {
  floor_hall:   { a: 'concrete_floor_damaged_01', sA: 4.2, tA: v(2.3, 2.3, 2.35), b: 'concrete_debris', sB: 1.9, tB: v(0.62), blend: [0.74, 0.06, 0.06, 0.8], puddle: 1, grime: 0.8, n: 1 },
  floor_bay:    { a: 'hangar_concrete_floor', sA: 4, tA: v(4.2, 4.1, 3.9), b: 'concrete_debris', sB: 1.9, tB: v(0.58), blend: [0.78, 0.07, 0.07, 0.8], puddle: 1, grime: 0.8, n: 1 },
  floor_corr:   { a: 'concrete_floor_damaged_01', sA: 3.4, tA: v(2.0, 2.05, 2.0), b: 'concrete_debris', sB: 1.7, tB: v(0.6), blend: [0.66, 0.06, 0.09, 0.8], grime: 0.9, n: 1 },
  floor_lobby:  { a: 'interior_tiles', sA: 1.8, tA: v(0.72, 0.72, 0.70), b: 'concrete_debris', sB: 1.8, tB: v(0.6), blend: [0.66, 0.05, 0.08, 0.7], grime: 0.9, tile: true, n: 1 },
  floor_cant:   { a: 'interior_tiles', sA: 1.8, tA: v(0.7, 0.72, 0.70), b: 'concrete_floor_damaged_01', sB: 3, tB: v(1.8), blend: [0.6, 0.03, 0.10, 0.6], grime: 0.9, tile: true, n: 1 },
  floor_wash:   { a: 'interior_tiles', sA: 1.2, tA: v(0.8, 0.84, 0.82), b: 'concrete_debris', sB: 1.5, tB: v(0.5), blend: [0.68, 0.04, 0.10, 0.45], puddle: 1.15, grime: 0.9, tile: true, n: 1 },
  floor_office: { a: 'old_linoleum_flooring_01', sA: 1.5, tA: v(0.42, 0.44, 0.44), b: 'concrete_floor_damaged_01', sB: 3, tB: v(1.9), blend: [0.56, 0.02, 0.07, 0.62], grime: 0.9, tile: true, n: 0.8 },
  wall_hall:    { a: 'worn_plaster_wall', sA: 3.4, tA: v(2.5, 2.5, 2.45), b: 'factory_brick', sB: 2.0, tB: v(0.95), blend: [0.62, 0.018, 0.045, 0.85], grime: 1, n: 1.2 },
  wall_corr:    { a: 'cracked_concrete_wall', sA: 3, tA: v(0.82), b: 'damaged_plaster', sB: 2.6, tB: v(0.85), c: 'blue_plaster_weathered', sC: 2.2, tC: v(0.42, 0.55, 0.47), blend: [0.61, 0.02, 0.07, 0.72], band: 1.55, grime: 1, n: 1 },
  wall_office:  { a: 'cracked_concrete_wall', sA: 3.2, tA: v(0.88, 0.86, 0.80), b: 'damaged_plaster', sB: 2.6, tB: v(0.9), blend: [0.60, 0.02, 0.07, 0.75], grime: 1, n: 1 },
  wall_lobby:   { a: 'cracked_concrete_wall', sA: 3, tA: v(0.86, 0.83, 0.77), b: 'damaged_plaster', sB: 2.6, tB: v(0.9), c: 'peeling_painted_wall', sC: 2.6, tC: v(0.62, 0.55, 0.50), blend: [0.62, 0.02, 0.07, 0.72], band: 1.4, grime: 1, n: 1 },
  wall_tile:    { a: 'long_white_tiles', sA: 1.6, tA: v(0.72, 0.76, 0.72), b: 'rough_concrete', sB: 2, tB: v(0.55), blend: [0.655, 0.008, 0.12, 0.6], grime: 1.2, tile: true, n: 0.9 },
  wall_brick:   { a: 'factory_brick', sA: 2.0, tA: v(1.15), b: 'whitewashed_brick', sB: 2.0, tB: v(0.85), blend: [0.52, 0.10, 0.05, 0.75], grime: 1, tile: true, n: 1.2 },
  ceil_hall:    { a: 'rough_concrete', sA: 4, tA: v(0.50, 0.49, 0.46), b: 'cracked_concrete_wall', sB: 4, tB: v(0.5), blend: [0.55, 0.05, 0.05, 0.7], grime: 0, n: 0.8 },
  ceil:         { a: 'cracked_concrete_wall', sA: 3.4, tA: v(0.9, 0.9, 0.86), b: 'rough_concrete', sB: 3, tB: v(0.42), blend: [0.57, 0.012, 0.09, 0.6], grime: 0, n: 0.9 },
  reveal:       { a: 'rough_concrete', sA: 1.6, tA: v(0.62), b: 'factory_brick', sB: 2.0, tB: v(0.8), blend: [0.56, 0.02, 0.14, 0.8], grime: 0.6, n: 1 },
  column:       { a: 'worn_plaster_wall', sA: 2.6, tA: v(2.4), b: 'rough_concrete', sB: 1.6, tB: v(0.55), blend: [0.58, 0.02, 0.13, 0.85], hazard: 1, grime: 1, n: 1 },
  beam:         { a: 'rough_concrete', sA: 2.4, tA: v(0.45, 0.44, 0.42), b: 'worn_plaster_wall', sB: 2.6, tB: v(2.1), blend: [0.52, 0.03, 0.09, 0.7], grime: 0, n: 0.8 },
  rubble:       { a: 'concrete_debris', sA: 1.5, tA: v(0.72), b: 'concrete_debris', sB: 0.7, tB: v(0.6), blend: [0.5, 0.2, 0.2, 0.8], grime: 0, n: 1.5 },
  ext:          { a: 'worn_plaster_wall', sA: 3.4, tA: v(2.0), b: 'factory_brick', sB: 2, tB: v(0.9), blend: [0.55, 0.02, 0.05, 0.8], grime: 0.6, n: 1 },
  ground:       { a: 'asphalt_04', sA: 4, tA: v(1), b: 'concrete_debris', sB: 2, tB: v(0.7), blend: [0.6, 0.06, 0.05, 0.8], grime: 0, n: 1 },
};
// Vertex-lit dressing: one texture set, a tint, and metalness.
export const DETAILS = {
  frame:    { t: 'rusty_painted_metal', s: 1.0, c: [0.42, 0.52, 0.48], sat: 0.35, m: 0.25 },
  steel:    { t: 'rusty_painted_metal', s: 1.6, c: [0.62, 0.55, 0.5], sat: 0.55, m: 0.35 },
  pipe:     { t: 'rusty_metal_02', s: 1.3, c: [0.34, 0.30, 0.27], m: 0.35 },
  rust:     { t: 'rusty_metal_02', s: 0.6, c: [0.24, 0.13, 0.07], m: 0.3 },
  cable:    { c: [0.018, 0.018, 0.018], r: 0.6 },
  mach:     { t: 'green_metal_rust', s: 1.5, c: [1.5, 1.45, 1.3], m: 0.3 },
  mach2:    { t: 'green_metal_rust', s: 1.3, c: [1.75, 1.35, 1.75], m: 0.3 },
  shutter:  { t: 'rusty_painted_metal', s: 2.2, c: [0.75, 0.95, 1.0], m: 0.4 },
  chunk:    { t: 'rough_concrete', s: 0.8, c: [0.62, 0.60, 0.56], n: 1.4 },
  tilechip: { t: 'long_white_tiles', s: 0.6, c: [0.8, 0.8, 0.77] },
  door:     { t: 'green_metal_rust', s: 1.2, c: [2.3, 1.9, 2.0], m: 0.1 },
  fixture:  { t: 'rough_concrete', s: 1.0, c: [0.75, 0.75, 0.72], n: 0.2 },
  tube_on:  { c: [0.9, 1.0, 0.92], e: 9 },
  tube_off: { c: [0.5, 0.5, 0.48], r: 0.25 },
  paper:    { paper: true, c: [0.85, 0.83, 0.76], r: 0.9 },
};
