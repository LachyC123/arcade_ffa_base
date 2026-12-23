// Surface shading. Everything is MeshStandardMaterial with a few chunks swapped:
//  - two photoscanned layers blended by world-space noise, so nothing visibly tiles
//  - baked indirect light from a lightmap, from vertices, or from a probe grid
//  - box-projected reflections, normalised by the baked light so dark corners stay dark
import * as THREE from 'three';

// Edge pixels can be worked out from a point just outside the triangle, where the stored light runs
// below zero. pow() has no answer there, and PC graphics cards turn that into a white or coloured speck.
const LIGHT_DECODE = 'vec3 decodeLight(vec3 c) { return pow(clamp(c, 0.0, 1.0), vec3(2.4)) * LIGHT_RANGE; }';
const INSIDE = (chunk) => THREE.ShaderChunk[chunk].replace('varying vec2 vLightMapUv;', 'centroid varying vec2 vLightMapUv;');

/** What the camera saw one frame ago, for wet and polished surfaces to mirror. Filled in by the camera. */
/** Three's own soft shadows take five scattered samples, which shows as a pattern of dots along every edge.
 *  Look at four first and only where they disagree take the rest. */
export function softShadows(taps) {
  const k = 'shadowmap_pars_fragment', c = THREE.ShaderChunk[k], a = c.indexOf('shadow = ('), b = c.indexOf(') * 0.2;', a); if (a < 0 || b < 0) return false;
  const one = (i) => `texture( shadowMap, vec3( shadowCoord.xy + vogelDiskSample( ${i}, ${taps}, phi ) * radius, shadowCoord.z ) )`, far = [taps - 1, taps - 2, taps - 3, taps - 4], rest = Array.from({ length: taps - 4 }, (_, i) => i);
  THREE.ShaderChunk[k] = `${c.slice(0, a)}shadow = ( ${far.map(one).join(' + ')} ) * 0.25; if ( shadow > 0.001 && shadow < 0.999 ) shadow = ( shadow * 4.0 + ${rest.map(one).join(' + ')} ) / ${taps}.0;${c.slice(b + 8)}`; return true;
}

export const MIRROR = { uSeen: { value: 0 }, tSeen: { value: null }, tFar: { value: null }, uSeenFrom: { value: new THREE.Matrix4() }, uTick: { value: 0 }, uRing: { value: Array.from({ length: 8 }, () => new THREE.Vector4(0, 0, -1, 0)) } };

const PARS = /* glsl */`
varying vec3 vWPos;
varying vec3 vWNrm;
uniform vec3 uBoxMin, uBoxMax, uBoxPos;
#define LIGHT_RANGE 4.0
${LIGHT_DECODE}
#ifdef BAKED_VERTEX
  centroid varying vec3 vBaked;
#endif
#ifdef PROBE_LIT
  uniform vec3 uProbe[6]; uniform vec4 uBody;
#endif
#if defined( CLOTH ) || defined( DUSTY ) || defined( KIT )
  uniform sampler2D tNoise;
#endif
#ifdef WORN
  uniform vec3 uBare; uniform vec4 uChip; centroid varying float vWear; float gChip, gChipH; // bare colour; how easily it chips, its roughness, its metalness, stripes
#endif
// Tilt a normal by a height in metres, from how the height changes across the screen.
vec3 lift(vec3 at, vec3 n, float h) {
  vec3 sx = dFdx(at), sy = dFdy(at), r1 = cross(sy, n), r2 = cross(n, sx); float dt = dot(sx, r1); if (abs(dt) < 1e-12) return n;
  vec3 g = sign(dt) * (dFdx(h) * r1 + dFdy(h) * r2) / abs(dt); float l = length(g); return normalize(n - g * min(1.0, 1.4 / max(l, 1e-5)));
}
#ifdef CLOTH
  varying vec3 vBind;
#endif
#ifdef KIT
  varying vec3 vBind; uniform int uWounds; uniform vec4 uWound[6], uFall[6]; float gWetK;
#endif
float gDust;
#ifdef LAYERED
  uniform sampler2D tB, tBn, tC, tNoise, tMask, tPaint; // normalMap and tBn carry roughness in blue: a browser only promises 16 pictures per surface
  float gLift = 0.0, gOil = 0.0, gPaint = 0.0;
  uniform vec4 uScale;   // A, B, C tiles per metre, unused
  uniform vec3 uTintA, uTintB, uTintC;
  uniform vec4 uBlend;   // threshold, softness, noise frequency, saturation
  uniform vec4 uExtra;   // band height, puddle amount, hazard paint, grime
  uniform vec4 uMaskRect;
  float gWet;
  uniform float uSeen, uTick; uniform sampler2D tSeen, tFar; uniform mat4 uSeenFrom;
  uniform vec4 uRing[8]; // rings on the water: x, north, age, strength
  // Follow the reflection through last frame's picture. w tells how much of it was found.
  vec4 mirror(vec3 from, vec3 dir, float rough) {
    float j = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))) + uTick * 0.61803);
    float t = 0.03, step_ = 0.10, last = 0.0; t += step_ * j * 0.2; vec4 c; vec2 uv; bool front = true; // hardly any scatter: it would show as a pattern of dots along bright edges
    for (int i = 0; i < 36; i++) {
      c = uSeenFrom * vec4(from + dir * t, 1.0); if (c.w < 0.06) return vec4(0.0);
      uv = c.xy / c.w * 0.5 + 0.5; if (uv.x < 0.0 || uv.x > 1.0 || uv.y < 0.0 || uv.y > 1.0) return vec4(0.0);
      bool now = c.w < textureLod(tFar, uv, 0.0).r;
      if (front && !now) { // went behind something: find where, and see whether it met the surface or only passed out of sight
        float a = last, b = t, d = 0.0;
        for (int k = 0; k < 7; k++) { float m = (a + b) * 0.5; c = uSeenFrom * vec4(from + dir * m, 1.0); d = c.w - textureLod(tFar, c.xy / c.w * 0.5 + 0.5, 0.0).r; if (d > 0.0) b = m; else a = m; }
        c = uSeenFrom * vec4(from + dir * b, 1.0); uv = c.xy / c.w * 0.5 + 0.5; d = c.w - textureLod(tFar, uv, 0.0).r;
        if (d < 0.10 + 0.025 * c.w) {
          vec2 e = smoothstep(vec2(0.0), vec2(0.10, 0.06), uv) * smoothstep(vec2(0.0), vec2(0.10, 0.06), 1.0 - uv);
          return vec4(min(textureLod(tSeen, uv, 0.0).rgb, vec3(26.0)), e.x * e.y);
        }
      }
      front = now; last = t; t += step_; step_ *= 1.135;
    }
    if (textureLod(tFar, uv, 0.0).r < 45.0) return vec4(0.0);
    vec2 e = smoothstep(vec2(0.0), vec2(0.10, 0.06), uv) * smoothstep(vec2(0.0), vec2(0.10, 0.06), 1.0 - uv); return vec4(min(textureLod(tSeen, uv, 0.0).rgb, vec3(26.0)), e.x * e.y);
  }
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
vec4 n4 = texture2D(tNoise, np * 0.91 + n2.xy * 0.03);
float away = length(vViewPosition), fine = 1.0 - smoothstep(9.0, 22.0, away);
// Second, rotated sample hides the repeat.
vec2 uvA2 = mat2(0.8, 0.6, -0.6, 0.8) * uvA * 0.73 + 0.31;
float tm = ANTI_TILE * smoothstep(0.42, 0.58, n3.g);
vec3 cA = mix(texture2D(map, uvA).rgb, texture2D(map, uvA2).rgb, tm) * uTintA;
vec3 cB = texture2D(tB, uvB).rgb * uTintB;
float mask = n1.r * 0.72 + n2.g * 0.28 + (n4.r - 0.5) * 0.085;
vec4 fm = vec4(0.0), fp = vec4(0.0);
if (onFloor) {
  vec2 fuv = (vec2(vWPos.x, -vWPos.z) - uMaskRect.xy) / uMaskRect.zw;
  fm = texture2D(tMask, fuv); fp = texture2D(tPaint, fuv);
  mask += fm.r * 0.16 + fm.b * 0.42;
} else if (vWNrm.y > -0.7) mask += 0.055 * exp(-max(vWPos.y - 0.1, 0.0) * 1.6); // damp comes up from the floor first
float hgt = dot(cA, vec3(0.33)) / max(dot(uTintA, vec3(0.33)), 0.01);
float soft = uBlend.y, over = mask + (0.35 - hgt) * 0.10 - uBlend.x, kB = smoothstep(-soft, soft, over);
bool wallLike = !onFloor && soft < 0.035;
if (uExtra.x > 0.0) {
  // Two-tone institutional paint: a darker gloss dado that has flaked in scales.
  float e = vWPos.y - uExtra.x + (n2.r - 0.5) * 0.02;
  float flake = n2.b * 0.34 + n1.g * 0.30 + n4.g * 0.22 + texture2D(tNoise, np * 4.3 + n4.xy * 0.05).r * 0.14 + (0.6 - vWPos.y) * 0.05;
  float band = (1.0 - smoothstep(-0.004, 0.004, e)) * smoothstep(0.606, 0.594, flake);
  cA = mix(cA, texture2D(tC, vMapUv * uScale.z).rgb * uTintC, band);
  cA *= 1.0 - 0.45 * smoothstep(0.010, 0.0, abs(e)) * (1.0 - kB);
  gPaint = band * 0.55; gLift += band * 0.0011;
}
if (uExtra.z > 0.0 && vWPos.y < 1.5) {
  float st = step(0.5, fract((vWPos.y * 1.0 + (vWPos.x + vWPos.z) * 1.0) * 2.2));
  float wear = smoothstep(0.60, 0.54, n2.r * 0.45 + n1.b * 0.30 + n4.g * 0.25 + 0.05);
  cA = mix(cA, mix(vec3(0.035), vec3(0.42, 0.27, 0.03), st) * (0.6 + 0.6 * n2.g), wear * 0.9); gPaint = max(gPaint, wear * 0.4); gLift += wear * 0.0008;
}
if (wallLike) {
  // Plaster is a centimetre thick: where it has come away there is a pale broken rim and a shadow under it.
  float rim = smoothstep(-soft * 3.4, -soft * 1.1, over) * (1.0 - kB), under = kB * smoothstep(soft * 4.5, soft * 0.6, over);
  cA = mix(cA, vec3(0.36, 0.34, 0.30) * (0.6 + 0.8 * n4.b), rim * 0.62); cB *= 1.0 - 0.62 * under; gLift += 0.012 * (1.0 - kB) - 0.0025 * rim * n4.a;
}
vec3 col = mix(cA, cB, kB);
// Broad tonal drift, dirt rising from the floor, and rain streaks.
col *= mix(0.74, 1.18, n3.r) * mix(0.86, 1.1, n1.b);
if (!onFloor && vWNrm.y > -0.7) {
  float g = exp(-max(vWPos.y, 0.0) * 3.2) * (0.55 + 0.6 * n2.r);
  // Runs start where water once got in, never at even distances, and fade on the way down.
  float where = texture2D(tNoise, vec2(np.x * 0.17, 0.371)).r, bend = texture2D(tNoise, vec2(np.x * 0.093, 0.713)).b;
  float streak = texture2D(tNoise, vec2(np.x * 0.62 + bend * 1.9 + n2.r * 0.02, np.y * 0.05 + 0.2)).g * 0.62 + texture2D(tNoise, vec2(np.x * 2.9 + where * 2.3 + n3.g * 0.04, np.y * 0.11)).r * 0.38;
  float damp = smoothstep(0.50, 0.68, n1.g * 0.7 + n3.b * 0.3) * smoothstep(0.46, 0.66, where * 0.6 + bend * 0.4);
  col *= 1.0 - uExtra.w * clamp(g * 0.75 + smoothstep(0.56, 0.78, streak) * damp * 0.40, 0.0, 0.8);
} else if (onFloor) {
  col *= 1.0 - uExtra.w * (0.42 * fm.r * (0.5 + n2.r));
  float solid = (1.0 - kB);
  // Marking paint, worn off by feet and forks.
  float left = smoothstep(0.42, 0.58, fp.r) * smoothstep(0.60, 0.50, n4.r * 0.5 + n2.b * 0.35 + n1.g * 0.15 + (0.35 - hgt) * 0.25) * solid;
  col = mix(col, vec3(0.34, 0.225, 0.035) * (0.62 + 0.5 * n4.g), left * 0.86); gPaint = max(gPaint, left * 0.6);
  // Oil that has soaked in for forty years, tyre rubber, and footpaths polished by boots.
  gOil = fp.g * solid * (0.75 + 0.5 * n4.b); col *= 1.0 - 0.74 * smoothstep(0.08, 0.85, gOil);
  // Cracks in the slab, and the saw cuts it was poured between.
  float gap = smoothstep(0.80, 0.93, fp.b + (n4.a - 0.5) * 0.10);
  #ifdef JOINTS
    vec2 jd = abs(fract(vec2((vWPos.x - 8.5) / 4.5, (-vWPos.z - 5.5) / 5.5) + 0.5) - 0.5) * vec2(4.5, 5.5); float jw = min(jd.x, jd.y) + (n4.g - 0.5) * 0.006, aa = away * 0.0016;
    gap = max(gap, 1.0 - smoothstep(0.004, 0.008 + aa, jw)); col *= 1.0 - 0.22 * smoothstep(0.10, 0.0, jw);
  #endif
  gap *= solid; col *= 1.0 - 0.80 * gap; col *= 1.0 - 0.18 * solid * smoothstep(0.35, 0.85, fp.b); gLift -= 0.006 * gap * fine;
}
float gl = dot(col, vec3(0.2126, 0.7152, 0.0722));
col = mix(vec3(gl), col, uBlend.w);
gWet = 0.0;
if (onFloor && uExtra.y > 0.0) {
  float p = fm.g * uExtra.y + (n2.r - 0.5) * 0.25 - hgt * 0.25 + smoothstep(0.7, 1.0, fp.b) * 0.10;
  gWet = smoothstep(0.28, 0.5, p) * (1.0 - kB * 0.75);
  col *= 1.0 - 0.55 * smoothstep(0.02, 0.4, p);
}
diffuseColor.rgb *= col;
`;

const LAYER_ROUGH = /* glsl */`
vec3 packA = texture2D(normalMap, uvA).xyz, packB = texture2D(tBn, uvB).xyz;
float roughnessFactor = mix(mix(packA.z, texture2D(normalMap, uvA2).z, tm), packB.z, kB) * roughness;
roughnessFactor = mix(roughnessFactor, 0.46, max(gPaint, smoothstep(0.15, 0.9, gOil) * 0.8));
roughnessFactor = mix(roughnessFactor, 0.045, gWet);
`;
const LAYER_NORMAL = /* glsl */`
packA.xy = packA.xy * 2.0 - 1.0; packB.xy = packB.xy * 2.0 - 1.0;
vec3 mapN = mix(vec3(packA.xy, sqrt(max(0.0, 1.0 - dot(packA.xy, packA.xy)))), vec3(packB.xy, sqrt(max(0.0, 1.0 - dot(packB.xy, packB.xy)))), kB);
mapN.xy *= normalScale * (1.0 - tm * 0.6) * (1.0 - gWet * 0.985);
if (gWet > 0.05) {
  vec2 at = vec2(vWPos.x, -vWPos.z), push = vec2(0.0);
  for (int i = 0; i < 8; i++) {
    vec4 q = uRing[i]; if (q.z < 0.0) continue; vec2 d = at - q.xy; float l = length(d), front = q.z * 0.62; if (l > front + 0.12) continue;
    push += d / max(l, 0.01) * sin((l - front) * 62.0) * exp(-abs(l - front) * 11.0) * q.w * exp(-q.z * 1.15) / (1.0 + l * 2.6);
  }
  mapN.xy += push * gWet;
}
normal = normalize(tbn * mapN);
if (fine > 0.01) normal = lift(-vViewPosition, normal, gLift * (1.0 - gWet) * fine);
`;

// Sleeves this close to the lens need folds, dust and wear that the character's own texture never had.
// Height of the cloth over the arm, in metres, from the place on the arm before it was bent: rings that gather
// at the elbow and above the cuff, long slack pulls between them, and a sewn hem.
const FOLDS = /* glsl */`
#ifdef CLOTH
vec4 armAt(vec3 b) { // along the arm from the shoulder (elbow .28, wrist .55), round it (joined underneath), side
  vec3 q = vec3(abs(b.x) - 0.210, b.y - 1.428, b.z + 0.025); const vec3 D = vec3(0.690, -0.697, 0.193), E1 = vec3(-0.711, -0.703, 0.0), E2 = vec3(0.136, -0.137, -0.981);
  float s = dot(q, D); vec3 r = q - D * s - vec3(0.012, -0.002, -0.048) * (1.0 - min(1.0, abs(s - 0.28) / 0.27)); return vec4(s, atan(dot(r, E2), -dot(r, E1)) / 6.2831853, sign(b.x), length(r));
}
float folds(vec4 a) {
  float s = a.x, t = a.y, o = a.z * 0.23; if (s < -0.02) return 0.0;
  float warp = textureLod(tNoise, vec2(s * 0.9 + o, t * 0.5), 3.0).r - 0.5;
  float n1 = textureLod(tNoise, vec2(s * 2.0 + warp * 0.34 + t * 0.16, t * 0.42 + o), 2.6).g, n2 = textureLod(tNoise, vec2(s * 3.7 - t * 0.22 + warp * 0.3 + 0.4, t * 0.7 - o), 2.4).b;
  float ring = 1.0 - abs(n1 * 2.0 - 1.0) * 2.4, small = 1.0 - abs(n2 * 2.0 - 1.0) * 2.4; ring = max(ring, 0.0); small = max(small, 0.0);
  float bend = exp(-pow((s - 0.29) / 0.075, 2.0)), stack = smoothstep(0.38, 0.48, s);
  float h = ring * ring * (0.0042 + 0.0060 * bend + 0.0048 * stack) + small * small * (0.0016 + 0.0024 * bend + 0.0022 * stack) + 0.0035;
  return h * (1.0 - smoothstep(0.500, 0.522, s)) * smoothstep(-0.02, 0.04, s) + 0.0034 * smoothstep(0.500, 0.505, s) * (1.0 - smoothstep(0.530, 0.535, s));
}
#endif
`;
const CLOTH_MAP = /* glsl */`
#ifdef CLOTH
  float cGlove = 0.0;
  float cSkin = smoothstep(1.25, 1.6, diffuseColor.r / max(diffuseColor.b, 1e-3));
  vec4 arm = armAt(vBind), cn1 = texture2D(tNoise, vMapUv * vec2(2.6, 3.4)), cn2 = texture2D(tNoise, vMapUv * vec2(17.0, 21.0) + cn1.xy * 0.1);
  float onArm = 1.0 - smoothstep(0.530, 0.540, arm.x), lay = folds(arm);
  // The scanned cloth is blacker than any real cotton: bring it up to a uniform that has been through the wash.
  { vec3 c = diffuseColor.rgb; float cl = dot(c, vec3(0.2126, 0.7152, 0.0722)); c = mix(vec3(cl), c, 0.7) * 3.5 / (1.0 + cl * 16.0) + vec3(0.013, 0.0145, 0.018); diffuseColor.rgb = mix(c, diffuseColor.rgb, cSkin); }
  // Washed and worn: raised folds have faded, creases hold the dirt.
  diffuseColor.rgb = mix(diffuseColor.rgb * mix(0.80, 1.18, cn1.r) * mix(1.0, mix(0.72, 1.42, smoothstep(0.002, 0.012, lay)), onArm), diffuseColor.rgb, cSkin);
  diffuseColor.rgb += vec3(0.022, 0.020, 0.017) * (0.35 + smoothstep(0.50, 0.85, cn1.g + (cn2.b - 0.5) * 0.5)) * (1.0 - cSkin);
  { float st = min(abs(arm.x - 0.5075), abs(arm.x - 0.5275)); diffuseColor.rgb *= 1.0 - 0.45 * onArm * smoothstep(0.0012, 0.0004, st) * step(0.35, fract(arm.y * 95.0)); }
  // Hands that have been on the floor, not wax.
  // Half-finger gloves: black synthetic leather, greyer where the grip has rubbed it, with a closing strap at the wrist.
  cGlove = (1.0 - cSkin) * smoothstep(0.542, 0.550, arm.x);
  { float gd = clamp(dot(texture2D(map, vMapUv).rgb, vec3(0.333)) * 34.0, 0.35, 1.9), strap = smoothstep(0.552, 0.555, arm.x) * smoothstep(0.581, 0.578, arm.x), rub = smoothstep(0.52, 0.78, cn1.b * 0.6 + cn2.g * 0.4);
    vec3 lea = vec3(0.0175, 0.0170, 0.0165) * gd + vec3(0.030, 0.028, 0.025) * rub; lea = mix(lea, vec3(0.034, 0.035, 0.037) * (0.8 + 0.4 * step(0.5, fract(arm.x * 900.0))), strap * 0.85); diffuseColor.rgb = mix(diffuseColor.rgb, lea, cGlove); }
  { float sl = dot(diffuseColor.rgb, vec3(0.2126, 0.7152, 0.0722)); vec3 sk = mix(vec3(sl), diffuseColor.rgb, 0.60) * 1.25 * mix(0.72, 1.10, cn1.b); sk = mix(sk, vec3(0.10, 0.085, 0.07), 0.35 * smoothstep(0.52, 0.75, cn2.g * 0.6 + cn1.a * 0.4)); diffuseColor.rgb = mix(diffuseColor.rgb, sk, cSkin); }
#endif
`;
const CLOTH_NORMAL = /* glsl */`
#ifdef CLOTH
if (onArm > 0.0) { // slopes measured on the cloth itself, not between screen pixels, so sunlit folds stay smooth
  float hs = (folds(arm + vec4(0.0015, 0.0, 0.0, 0.0)) - lay) / 0.0015, ht = (folds(arm + vec4(0.0, 0.006, 0.0, 0.0)) - lay) / 0.006;
  vec3 sx = dFdx(-vViewPosition), sy = dFdy(-vViewPosition), r1 = cross(sy, normal), r2 = cross(normal, sx); float dt = dot(sx, r1), dx = hs * dFdx(arm.x) + ht * clamp(dFdx(arm.y), -0.05, 0.05), dy = hs * dFdy(arm.x) + ht * clamp(dFdy(arm.y), -0.05, 0.05);
  vec3 g = sign(dt) * (dx * r1 + dy * r2) / max(abs(dt), 1e-12); float gn = length(g); normal = normalize(normal - g * min(1.0, 1.5 / max(gn, 1e-5)) * (1.0 - cSkin));
}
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
  diffuseColor.rgb = diffuseColor.rgb * mix(0.92, 1.42, k1.r) * (1.0 + 0.7 * exp(-l * 40.0)) + vec3(0.0050, 0.0050, 0.0054) * (0.5 + k2.g); // no cloth is as black as the scan
  gDust = clamp(exp(-max(vWPos.y - 0.04, 0.0) * 5.5) * 0.55 + 0.16, 0.0, 0.6) * smoothstep(0.36, 0.74, k1.g * 0.55 + k2.r * 0.45);
  diffuseColor.rgb = mix(diffuseColor.rgb, vec3(0.150, 0.135, 0.115), gDust);
  // Blood soaking outwards through the weave, further down than up.
  gWetK = 0.0; for (int i = 0; i < 6; i++) { if (i >= uWounds) break; vec4 w = uWound[i], f = uFall[i]; vec3 q = vBind - w.xyz; float al = dot(q, f.xyz); q += f.xyz * (al > 0.0 ? -0.55 * al : 0.35 * al); float l = length(q) * (0.62 + 0.55 * k1.b + 0.35 * k2.b); gWetK = max(gWetK, smoothstep(w.w, w.w * 0.74, l)); diffuseColor.rgb *= 1.0 - 0.92 * smoothstep(0.0075, 0.0045, length(vBind - w.xyz) / f.w); }
  gDust *= 1.0 - gWetK; diffuseColor.rgb = mix(diffuseColor.rgb, diffuseColor.rgb * vec3(0.30, 0.075, 0.065) + vec3(0.0125, 0.0008, 0.0007), gWetK * 0.95); }
#endif
`;

// Machines, tools and rubble: paint chips off the edges first, leaving dark iron and rust, or pale fresh concrete.
const WORN_MAP = /* glsl */`
#ifdef WORN
{ vec3 wq = abs(normalize(vWNrm)); vec2 wp = wq.y > 0.6 ? vWPos.xz : vec2(vWPos.x + vWPos.z, vWPos.y);
  vec4 c1 = texture2D(tNoise, wp * 1.7), c2 = texture2D(tNoise, wp * 7.3 + c1.xy * 0.1), c3 = texture2D(tNoise, wp * 0.37);
  float loose = c1.r * 0.42 + c2.g * 0.40 + c3.b * 0.18;
  #ifdef STRIPES
    diffuseColor.rgb = mix(vec3(0.02), diffuseColor.rgb, step(0.5, fract((wp.x + wp.y) * 5.0)));
  #endif
  // Hands and oil darken the paint, runs of rust come down from the bolts.
  diffuseColor.rgb *= mix(1.0, 0.66 + 0.5 * c3.r, 0.8) * (1.0 - 0.30 * smoothstep(0.52, 0.74, texture2D(tNoise, vec2(wp.x * 2.1, wp.y * 0.16)).a) * step(wq.y, 0.6));
  gChip = smoothstep(0.50, 0.56, loose * 0.62 + vWear * uChip.x + (uChip.x - 0.42) * 0.10);
  vec3 bare = uBare * (0.55 + 0.9 * c2.r); bare = mix(bare, bare.r > 0.2 ? bare : vec3(0.115, 0.052, 0.026) * (0.6 + c2.b), smoothstep(0.45, 0.62, c1.b));
  diffuseColor.rgb = mix(diffuseColor.rgb, bare, gChip); gChipH = -gChip * 0.0009; }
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
  #ifdef LAYERED
    // Water and polish show the room itself, people included; whatever is out of frame comes from the room's probe.
    float shine = smoothstep(0.34, 0.12, material.roughness) * uSeen;
    if (shine > 0.02) {
      vec3 wv = normalize((vec4(reflect(-geometryViewDir, geometryNormal), 0.0) * viewMatrix).xyz);
      vec4 m = mirror(vWPos, wv, material.roughness); iblR = mix(iblR, m.rgb, m.w * shine);
    }
  #endif
  radiance += iblR;
#endif
`;

const defaults = {
  uBoxMin: new THREE.Vector3(-1e3, -1e3, -1e3), uBoxMax: new THREE.Vector3(1e3, 1e3, 1e3), uBoxPos: new THREE.Vector3(),
};

/** Patch a MeshStandardMaterial. mode: 'lightmap' | 'vertex' | 'probe' | 'env'. */
export function patch(mat, mode, { layers = null, zone = null, probe = null, noise = null, wear = null, chip = null } = {}) {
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
  if (chip) { mat.defines.WORN = ''; if (chip.stripes) mat.defines.STRIPES = ''; u.uBare = { value: new THREE.Vector3(...(chip.bare || [0.10, 0.088, 0.078])) }; u.uChip = { value: new THREE.Vector4(chip.k ?? 0.42, chip.r ?? 0.55, chip.m ?? 0.6, 0) }; }
  if (layers?.joints) mat.defines.JOINTS = '';
  if (wear === 'KIT') Object.assign(u, { uWounds: { value: 0 }, uWound: { value: Array.from({ length: 6 }, () => new THREE.Vector4()) }, uFall: { value: Array.from({ length: 6 }, () => new THREE.Vector4(0, -1, 0, 1)) } });
  if (layers) Object.assign(u, layers.uniforms, MIRROR);
  mat.userData.u = u;
  mat.onBeforeCompile = (s) => {
    Object.assign(s.uniforms, u);
    s.vertexShader = s.vertexShader.replace('#include <uv_pars_vertex>', INSIDE('uv_pars_vertex'))
      .replace('#include <common>', `#include <common>
varying vec3 vWPos; varying vec3 vWNrm;
#if defined( KIT ) || defined( CLOTH )
varying vec3 vBind;
#endif
#ifdef CLOTH
uniform sampler2D tNoise;
#endif
${mode === 'probe' ? FOLDS : ''}
#ifdef BAKED_VERTEX
attribute vec4 bl; centroid varying vec3 vBaked;
#ifdef WORN
centroid varying float vWear;
#endif
#endif`)
      .replace('#include <begin_vertex>', '#include <begin_vertex>\n#ifdef CLOTH\n{ vec4 am = armAt(position); transformed += normalize(normal) * (folds(am) - 0.005 * (1.0 - smoothstep(0.49, 0.535, am.x))); }\n#endif')
      .replace('#include <project_vertex>', `#include <project_vertex>
vWPos = (modelMatrix * vec4(transformed, 1.0)).xyz;
vWNrm = mat3(modelMatrix) * objectNormal;
#if defined( KIT ) || defined( CLOTH )
vBind = position;
#endif
#ifdef BAKED_VERTEX
vBaked = bl.rgb;
#ifdef WORN
vWear = bl.a;
#endif
#endif`);
    let f = s.fragmentShader.replace('#include <uv_pars_fragment>', INSIDE('uv_pars_fragment')).replace('#include <common>', '#include <common>\n' + PARS + (mode === 'probe' ? FOLDS : ''))
      .replace('#include <lights_fragment_maps>', LIGHT_MAPS)
      // A sensor clips. Without a ceiling one sunlit pixel of polished steel blooms across the frame.
      .replace('#include <opaque_fragment>', 'outgoingLight = min(max(outgoingLight, vec3(0.0)), vec3(26.0));\n#include <opaque_fragment>')
      .replace('#include <envmap_physical_pars_fragment>', THREE.ShaderChunk.envmap_physical_pars_fragment
        .replace(/envMapRotation \* reflectVec/g, 'envMapRotation * boxProject(reflectVec)'));
    // Cloth and skin scatter light past the terminator; without this, close flashes draw the mesh facets.
    if (mode === 'probe') f = f.replace('#include <lights_physical_pars_fragment>', THREE.ShaderChunk.lights_physical_pars_fragment.replace('float dotNL = saturate( dot( geometryNormal, directLight.direction ) );', 'float dn = dot( geometryNormal, directLight.direction ); float dotNL = dn > 0.3 ? dn : dn < -0.3 ? 0.0 : (dn + 0.3) * (dn + 0.3) / 1.2;')
      // Highlights keep the true angle: past it the microfacet term divides by almost nothing and the outline lights up.
      .replace('reflectedLight.directSpecular += irradiance *', 'reflectedLight.directSpecular += saturate( dn ) * directLight.color *'));
    if (!layers) f = f.replace('#include <map_fragment>', '#include <map_fragment>\n' + WORN_MAP + DUST_MAP).replace('#include <metalnessmap_fragment>', '#include <metalnessmap_fragment>\n#ifdef WORN\nroughnessFactor = mix(roughnessFactor, uChip.y, gChip); metalnessFactor = mix(metalnessFactor, uChip.z, gChip);\n#endif\nroughnessFactor = mix(roughnessFactor, 0.95, gDust); metalnessFactor *= 1.0 - gDust;\n#ifdef KIT\nroughnessFactor = mix(roughnessFactor, 0.34, gWetK * 0.85);\n#endif');
    if (chip) f = f.replace('#include <normal_fragment_maps>', '#include <normal_fragment_maps>\nif (length(vViewPosition) < 9.0) normal = lift(-vViewPosition, normal, gChipH);');
    if (mode === 'probe') f = f.replace(DUST_MAP, DUST_MAP + CLOTH_MAP).replace('#include <normal_fragment_maps>', '#include <normal_fragment_maps>\n' + CLOTH_NORMAL)
      .replace('#include <metalnessmap_fragment>', '#include <metalnessmap_fragment>\n#ifdef CLOTH\nroughnessFactor = mix(mix(max(roughnessFactor, 0.92), roughnessFactor, cSkin), 0.66, cGlove); metalnessFactor *= cSkin;\n#endif')
      // Woven cotton has no mirror edge, however close the flash.
      .replace('#include <lights_fragment_end>', '#include <lights_fragment_end>\n#ifdef CLOTH\nreflectedLight.directSpecular *= mix(mix(0.06, 0.5, cSkin), 0.22, cGlove);\n#endif');
    if (layers) {
      f = f.replace('#include <map_fragment>', LAYER_MAP)
        .replace('#include <roughnessmap_fragment>', LAYER_ROUGH)
        .replace('#include <normal_fragment_maps>', LAYER_NORMAL)
        .replace('#include <metalnessmap_fragment>', 'float metalnessFactor = metalness;');
    }
    s.fragmentShader = f;
  };
  mat.customProgramCacheKey = () => `${mode}|${layers ? 'L' + (layers.antiTile === false ? 0 : 1) : ''}|${chip ? 'W' : ''}`;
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
  floor_hall:   { a: 'concrete_floor_damaged_01', sA: 4.2, tA: v(2.55, 2.75, 3.05), b: 'concrete_debris', sB: 1.9, tB: v(0.62), blend: [0.74, 0.06, 0.06, 0.66], puddle: 1, grime: 0.8, n: 1, joints: true },
  floor_bay:    { a: 'hangar_concrete_floor', sA: 4, tA: v(4.2, 4.2, 4.1), b: 'concrete_debris', sB: 1.9, tB: v(0.58), blend: [0.78, 0.07, 0.07, 0.7], puddle: 1, grime: 0.8, n: 1, joints: true },
  floor_corr:   { a: 'concrete_floor_damaged_01', sA: 3.4, tA: v(2.0, 2.05, 2.0), b: 'concrete_debris', sB: 1.7, tB: v(0.6), blend: [0.66, 0.06, 0.09, 0.8], grime: 0.9, n: 1 },
  floor_lobby:  { a: 'interior_tiles', sA: 1.8, tA: v(0.72, 0.72, 0.70), b: 'concrete_debris', sB: 1.8, tB: v(0.6), blend: [0.66, 0.05, 0.08, 0.7], grime: 0.9, tile: true, n: 1 },
  floor_cant:   { a: 'interior_tiles', sA: 1.8, tA: v(0.7, 0.72, 0.70), b: 'concrete_floor_damaged_01', sB: 3, tB: v(1.8), blend: [0.6, 0.03, 0.10, 0.6], grime: 0.9, tile: true, n: 1 },
  floor_wash:   { a: 'interior_tiles', sA: 1.2, tA: v(0.8, 0.84, 0.82), b: 'concrete_debris', sB: 1.5, tB: v(0.5), blend: [0.68, 0.04, 0.10, 0.45], puddle: 1.15, grime: 0.9, tile: true, n: 1 },
  floor_office: { a: 'old_linoleum_flooring_01', sA: 1.5, tA: v(0.42, 0.44, 0.44), b: 'concrete_floor_damaged_01', sB: 3, tB: v(1.9), blend: [0.56, 0.02, 0.07, 0.62], grime: 0.9, tile: true, n: 0.8 },
  wall_hall:    { a: 'plaster_grey_04', sA: 3.4, tA: v(1.16, 1.12, 1.08), b: 'wall_bricks_plaster', sB: 2.2, tB: v(0.92, 0.95, 1.0), c: 'painted_plaster_wall', sC: 2.6, tC: v(0.26, 0.335, 0.30), blend: [0.615, 0.007, 0.052, 0.86], band: 1.72, grime: 1, n: 1.1 },
  wall_corr:    { a: 'cracked_concrete_wall', sA: 3, tA: v(0.82), b: 'damaged_plaster', sB: 2.6, tB: v(0.85), c: 'blue_plaster_weathered', sC: 2.2, tC: v(0.42, 0.55, 0.47), blend: [0.61, 0.008, 0.07, 0.72], band: 1.55, grime: 1, n: 1 },
  wall_office:  { a: 'cracked_concrete_wall', sA: 3.2, tA: v(0.88, 0.86, 0.80), b: 'damaged_plaster', sB: 2.6, tB: v(0.9), blend: [0.60, 0.008, 0.07, 0.75], grime: 1, n: 1 },
  wall_lobby:   { a: 'cracked_concrete_wall', sA: 3, tA: v(0.86, 0.83, 0.77), b: 'damaged_plaster', sB: 2.6, tB: v(0.9), c: 'peeling_painted_wall', sC: 2.6, tC: v(0.62, 0.55, 0.50), blend: [0.62, 0.008, 0.07, 0.72], band: 1.4, grime: 1, n: 1 },
  wall_tile:    { a: 'long_white_tiles', sA: 1.6, tA: v(0.72, 0.76, 0.72), b: 'rough_concrete', sB: 2, tB: v(0.55), blend: [0.655, 0.008, 0.12, 0.6], grime: 1.2, tile: true, n: 0.9 },
  wall_brick:   { a: 'factory_brick', sA: 2.0, tA: v(1.15), b: 'whitewashed_brick', sB: 2.0, tB: v(0.85), blend: [0.52, 0.10, 0.05, 0.75], grime: 1, tile: true, n: 1.2 },
  ceil_hall:    { a: 'rough_concrete', sA: 4, tA: v(0.50, 0.49, 0.46), b: 'cracked_concrete_wall', sB: 4, tB: v(0.5), blend: [0.55, 0.05, 0.05, 0.7], grime: 0, n: 0.8 },
  ceil:         { a: 'cracked_concrete_wall', sA: 3.4, tA: v(0.9, 0.9, 0.86), b: 'rough_concrete', sB: 3, tB: v(0.42), blend: [0.57, 0.012, 0.09, 0.6], grime: 0, n: 0.9 },
  reveal:       { a: 'rough_concrete', sA: 1.6, tA: v(0.62), b: 'factory_brick', sB: 2.0, tB: v(0.8), blend: [0.56, 0.008, 0.14, 0.8], grime: 0.6, n: 1 },
  column:       { a: 'concrete_wall_007', sA: 2.6, tA: v(1.45, 1.55, 1.9), b: 'granular_concrete', sB: 0.9, tB: v(1.35, 1.35, 1.4), blend: [0.64, 0.006, 0.13, 0.8], hazard: 1, grime: 0.5, n: 1 },
  beam:         { a: 'concrete_wall_007', sA: 2.6, tA: v(1.15, 1.25, 1.5), b: 'granular_concrete', sB: 0.9, tB: v(0.95, 0.88, 0.80), blend: [0.63, 0.006, 0.13, 0.8], grime: 0, n: 1 },
  rubble:       { a: 'concrete_debris', sA: 1.5, tA: v(0.72), b: 'concrete_debris', sB: 0.7, tB: v(0.6), blend: [0.5, 0.2, 0.2, 0.8], grime: 0, n: 1.5 },
  ext:          { a: 'plaster_grey_04', sA: 3.4, tA: v(0.95), b: 'factory_brick', sB: 2, tB: v(0.9), blend: [0.55, 0.02, 0.05, 0.8], grime: 0.6, n: 1 },
  ground:       { a: 'asphalt_04', sA: 4, tA: v(1), b: 'concrete_debris', sB: 2, tB: v(0.7), blend: [0.6, 0.06, 0.05, 0.8], grime: 0, n: 1 },
};
// Vertex-lit dressing: one texture set, a tint, and metalness.
export const DETAILS = {
  frame:    { t: 'rusty_painted_metal', s: 1.0, c: [0.42, 0.52, 0.48], sat: 0.35, m: 0.25 },
  steel:    { t: 'metal_plate_02', s: 1.1, c: [1.15, 1.45, 1.5], sat: 0.5, m: 0.45, chip: { k: 0.46, bare: [0.17, 0.16, 0.15], r: 0.42, m: 0.8 } },
  pipe:     { t: 'rusty_metal_02', s: 1.3, c: [0.34, 0.30, 0.27], m: 0.35 },
  rust:     { t: 'rusty_metal_02', s: 0.6, c: [0.24, 0.13, 0.07], m: 0.3 },
  cable:    { c: [0.018, 0.018, 0.018], r: 0.6 },
  mach:     { t: 'green_metal_rust', s: 1.5, c: [2.7, 2.65, 2.9], sat: 0.34, m: 0, r: 0.85, n: 0.6, chip: {} },
  mach2:    { t: 'blue_metal_plate', s: 1.6, c: [3.6, 3.0, 2.7], sat: 0.30, m: 0, r: 0.85, n: 0.6, chip: {} },
  cab:      { t: 'blue_metal_plate', s: 1.2, c: [1.5, 1.4, 1.3], sat: 0.55, m: 0, r: 0.8, n: 0.6, chip: { k: 0.44 } },
  bright:   { t: 'metal_plate_02', s: 0.7, c: [3.4, 4.6, 5.2], sat: 0.25, m: 0.92, r: 0.62, n: 0.35, chip: { k: 0.16, bare: [0.30, 0.29, 0.27], r: 0.3, m: 1 } },
  plate:    { c: [0.30, 0.255, 0.15], r: 0.42, m: 0.7 },
  dark:     { c: [0.012, 0.012, 0.012], r: 0.9 },
  bake:     { c: [0.012, 0.011, 0.010], r: 0.34 },
  blk:      { c: [0.014, 0.014, 0.014], r: 0.45 },
  red:      { c: [0.28, 0.016, 0.012], r: 0.4 },
  grn:      { c: [0.018, 0.15, 0.04], r: 0.4 },
  yel:      { c: [0.36, 0.20, 0.022], r: 0.6, chip: { k: 0.5 } },
  haz:      { c: [0.42, 0.27, 0.025], r: 0.6, chip: { k: 0.5, stripes: true } },
  radi:     { c: [0.40, 0.385, 0.33], r: 0.55, chip: { k: 0.42 } },
  skirt:    { t: 'rough_wood', s: 1.0, c: [0.42, 0.40, 0.38], n: 0.6 },
  wood:     { t: 'rough_wood', s: 0.9, c: [0.62, 0.62, 0.62], sat: 0.7, n: 1.2 },
  sheet:    { t: 'rusty_painted_metal', s: 1.4, c: [0.70, 0.78, 0.78], sat: 0.6, m: 0.35, chip: { k: 0.3, bare: [0.13, 0.06, 0.03], r: 0.9, m: 0.1 } },
  shutter:  { t: 'rusty_painted_metal', s: 2.2, c: [0.75, 0.95, 1.0], m: 0.4 },
  plinth:   { t: 'rough_concrete', s: 1.4, c: [0.52, 0.50, 0.47], n: 1, chip: { k: 0.5, bare: [0.30, 0.285, 0.26], r: 0.95, m: 0 } },
  chunk:    { t: 'granular_concrete', s: 0.55, c: [1.55, 1.62, 1.95], n: 1.5, chip: { k: 0.30, bare: [0.34, 0.325, 0.30], r: 1, m: 0 } },
  brick:    { t: 'granular_concrete', s: 0.4, c: [1.75, 0.82, 0.70], n: 1.2, chip: { k: 0.30, bare: [0.33, 0.30, 0.26], r: 1, m: 0 } },
  tilechip: { t: 'long_white_tiles', s: 0.6, c: [0.8, 0.8, 0.77] },
  door:     { t: 'green_metal_rust', s: 1.2, c: [2.6, 2.3, 2.4], sat: 0.55, m: 0, r: 0.8, chip: { k: 0.44 } },
  fixture:  { t: 'rough_concrete', s: 1.0, c: [0.75, 0.75, 0.72], n: 0.2 },
  tube_on:  { c: [0.9, 1.0, 0.92], e: 9 },
  tube_off: { c: [0.5, 0.5, 0.48], r: 0.25 },
  paper:    { paper: true, c: [0.85, 0.83, 0.76], r: 0.9 },
  sign:     { atlas: true, c: [0.86, 0.86, 0.86], r: 0.55 },
  stencil:  { atlas: true, c: [0.72, 0.72, 0.72], r: 0.8, over: true },
};
