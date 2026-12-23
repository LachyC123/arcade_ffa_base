// Bodycam image pipeline.
//
// scene (HDR, MSAA) -> ambient occlusion -> camera motion blur -> bloom
//   -> auto exposure -> lens + sensor + codec
//
// Everything that makes the picture read as "cheap wide-angle camera strapped
// to a chest" lives here, so the rest of the game can render a clean image.
import * as THREE from 'three';

const VERT = /* glsl */`
varying vec2 vUv;
void main() { vUv = uv; gl_Position = vec4(position.xy, 0.0, 1.0); }
`;

const DEPTH_FN = /* glsl */`
uniform sampler2D tDepth;
uniform mat4 uInvProj;
vec3 viewPos(vec2 uv) {
  float d = texture2D(tDepth, uv).x;
  vec4 p = uInvProj * vec4(vec3(uv, d) * 2.0 - 1.0, 1.0);
  return p.xyz / p.w;
}
`;

const AO_FRAG = /* glsl */`
varying vec2 vUv;
${DEPTH_FN}
uniform mat4 uProj;
uniform vec2 uTexel;
uniform float uFrame;
uniform highp sampler2DShadow tSun;
uniform mat4 uSunMatrix;
uniform mat4 uCamWorld;
uniform vec3 uSunView;
uniform float uRays;
const int SAMPLES = 14;
#define RAY_STEPS 20
const float RADIUS = 0.55;
float ign(vec2 p) { return fract(52.9829189 * fract(dot(p, vec2(0.06711056, 0.00583715)))); }
// Dust-lit sunlight: how much of this view ray is inside a sunbeam.
float shafts(vec3 p) {
  float dist = min(length(p), 34.0);
  vec3 dir = normalize(p);
  float j = fract(ign(gl_FragCoord.xy) + uFrame * 0.61803);
  float acc = 0.0, prev = 0.0;
  for (int i = 0; i < RAY_STEPS; i++) {
    // Denser samples near the lens, where shafts are most visible.
    float t = dist * pow((float(i) + j) / float(RAY_STEPS), 1.6);
    vec4 w = uCamWorld * vec4(dir * t, 1.0);
    vec3 c = (uSunMatrix * w).xyz;
    float lit = texture(tSun, vec3(c.xy, c.z - 0.0006));
    float inside = step(-10.0, w.x) * step(w.x, 26.0) * step(-44.0, w.z) * step(w.z, 7.0);
    acc += lit * (t - prev) * mix(0.15, 1.0, inside) * (1.0 + 0.35 * sin(w.x * 1.3 + w.y * 2.1) * sin(w.z * 1.7 - w.y));
    prev = t;
  }
  float mu = dot(dir, uSunView);
  float g = 0.62, phase = (1.0 - g * g) / pow(1.0 + g * g - 2.0 * g * mu, 1.5) * 0.25 + 0.14;
  return acc * phase;
}
void main() {
  vec3 p = viewPos(vUv);
  float ray = uRays > 0.0 ? sqrt(clamp(shafts(p) * uRays, 0.0, 1.0)) : 0.0;
  if (texture2D(tDepth, vUv).x >= 1.0) { gl_FragColor = vec4(1.0, ray, 0.0, 1.0); return; }
  // Rebuild the normal from the nearer neighbour on each axis to keep edges clean.
  vec3 l = p - viewPos(vUv - vec2(uTexel.x, 0.0));
  vec3 r = viewPos(vUv + vec2(uTexel.x, 0.0)) - p;
  vec3 d = p - viewPos(vUv - vec2(0.0, uTexel.y));
  vec3 u = viewPos(vUv + vec2(0.0, uTexel.y)) - p;
  vec3 n = normalize(cross(abs(l.z) < abs(r.z) ? l : r, abs(d.z) < abs(u.z) ? d : u));
  float a0 = ign(gl_FragCoord.xy) * 6.2831853;
  float occ = 0.0;
  vec2 scale = vec2(uProj[0][0], uProj[1][1]) * 0.5 * RADIUS / max(-p.z, 0.2);
  scale = min(scale, vec2(0.22));
  for (int i = 0; i < SAMPLES; i++) {
    float t = (float(i) + 0.5) / float(SAMPLES);
    float a = a0 + float(i) * 2.3999632;
    vec3 s = viewPos(vUv + vec2(cos(a), sin(a)) * scale * sqrt(t));
    vec3 v = s - p;
    float dist2 = dot(v, v);
    float fall = max(0.0, 1.0 - dist2 / (RADIUS * RADIUS));
    occ += fall * max(0.0, dot(n, v) / sqrt(dist2 + 1e-5) - 0.08);
  }
  float ao = clamp(1.0 - 2.1 * occ / float(SAMPLES), 0.0, 1.0);
  gl_FragColor = vec4(ao, ray, 0.0, 1.0);
}
`;

const AO_BLUR_FRAG = /* glsl */`
varying vec2 vUv;
uniform sampler2D tAO;
${DEPTH_FN}
uniform vec2 uDir;
void main() {
  float z = viewPos(vUv).z;
  vec2 sum = vec2(0.0); float w = 0.0;
  for (int i = -4; i <= 4; i++) {
    vec2 uv = vUv + uDir * float(i);
    float k = exp(-abs(viewPos(uv).z - z) * 6.0 / max(1.0, -z * 0.25)) * exp(-float(i * i) * 0.09);
    sum += texture2D(tAO, uv).rg * k; w += k;
  }
  gl_FragColor = vec4(sum / w, 0.0, 1.0);
}
`;

// Applies AO and smears along the screen-space path each pixel travelled since
// the previous frame (camera motion only, which is what dominates a body mount).
const BLUR_FRAG = /* glsl */`
varying vec2 vUv;
uniform sampler2D tScene;
uniform sampler2D tAO;
uniform sampler2D tDepth;
uniform mat4 uInvViewProj;
uniform mat4 uPrevViewProj;
uniform float uShutter;
uniform float uAO;
uniform vec3 uRayColor;
float ign(vec2 p) { return fract(52.9829189 * fract(dot(p, vec2(0.06711056, 0.00583715)))); }
vec3 shade(vec2 uv) {
  // One invalid pixel would spread through the bloom and the exposure, so it stops here.
  vec3 c = texture2D(tScene, uv).rgb;
  if (!(c.r >= 0.0 && c.g >= 0.0 && c.b >= 0.0)) c = vec3(0.0);
  c = min(c, vec3(60.0));
  vec2 ar = texture2D(tAO, uv).rg;
  float ao = mix(1.0, ar.r, uAO);
  // Bright surfaces are mostly direct light, so they should take less occlusion.
  float lum = dot(c, vec3(0.2126, 0.7152, 0.0722));
  return c * mix(ao, 1.0, smoothstep(0.6, 3.0, lum)) + uRayColor * ar.g * ar.g;
}
void main() {
  float d = texture2D(tDepth, vUv).x;
  vec4 w = uInvViewProj * vec4(vec3(vUv, d) * 2.0 - 1.0, 1.0);
  vec4 q = uPrevViewProj * vec4(w.xyz / w.w, 1.0);
  vec2 vel = (vUv - (q.xy / q.w * 0.5 + 0.5)) * uShutter;
  // The held weapon moves with the camera, so do not smear it.
  float near = smoothstep(0.955, 0.975, d);
  vel *= near;
  float len = length(vel);
  if (len > 0.06) vel *= 0.06 / len;
  if (len < 0.0006) { gl_FragColor = vec4(shade(vUv), 1.0); return; }
  float j = ign(gl_FragCoord.xy) - 0.5;
  vec3 c = vec3(0.0);
  for (int i = 0; i < 9; i++) c += shade(vUv + vel * ((float(i) + j) / 8.0 - 0.5));
  gl_FragColor = vec4(c / 9.0, 1.0);
}
`;

const DOWN_FRAG = /* glsl */`
varying vec2 vUv;
uniform sampler2D tSrc;
uniform vec2 uTexel;
uniform float uFirst;
vec3 s(vec2 o) {
  vec3 c = texture2D(tSrc, vUv + o * uTexel).rgb;
  // Karis weight on the first level stops single hot pixels from flickering.
  return uFirst > 0.5 ? c / (1.0 + 0.25 * max(c.r, max(c.g, c.b))) : c;
}
void main() {
  vec3 c = s(vec2(0.0)) * 4.0 + s(vec2(-1.0, -1.0)) + s(vec2(1.0, -1.0)) + s(vec2(-1.0, 1.0)) + s(vec2(1.0));
  gl_FragColor = vec4(c / 8.0, 1.0);
}
`;

const UP_FRAG = /* glsl */`
varying vec2 vUv;
uniform sampler2D tSrc;
uniform vec2 uTexel;
void main() {
  vec3 c = texture2D(tSrc, vUv).rgb * 4.0;
  c += (texture2D(tSrc, vUv + vec2(-1.0, 0.0) * uTexel).rgb + texture2D(tSrc, vUv + vec2(1.0, 0.0) * uTexel).rgb
      + texture2D(tSrc, vUv + vec2(0.0, -1.0) * uTexel).rgb + texture2D(tSrc, vUv + vec2(0.0, 1.0) * uTexel).rgb) * 2.0;
  c += texture2D(tSrc, vUv + vec2(-1.0, -1.0) * uTexel).rgb + texture2D(tSrc, vUv + vec2(1.0, -1.0) * uTexel).rgb
     + texture2D(tSrc, vUv + vec2(-1.0, 1.0) * uTexel).rgb + texture2D(tSrc, vUv + vec2(1.0) * uTexel).rgb;
  gl_FragColor = vec4(c / 16.0, 1.0);
}
`;

const LUM_FRAG = /* glsl */`
varying vec2 vUv;
uniform sampler2D tSrc;
void main() {
  vec3 c = texture2D(tSrc, vUv).rgb;
  float l = log2(max(dot(c, vec3(0.2126, 0.7152, 0.0722)), 1e-4));
  // Centre-weighted metering, like a real camera.
  float w = mix(0.25, 1.0, smoothstep(0.75, 0.1, length(vUv - 0.5)));
  gl_FragColor = vec4(l * w, w, 0.0, 1.0);
}
`;

const ADAPT_FRAG = /* glsl */`
uniform sampler2D tLum;
uniform sampler2D tPrev;
uniform float uDt;
uniform float uReset;
void main() {
  vec2 m = textureLod(tLum, vec2(0.5), 6.0).rg;
  float target = clamp(m.x / max(m.y, 1e-3), -7.0, 3.5);
  float prev = texture2D(tPrev, vec2(0.5)).r;
  // Stopping down for a bright doorway is quicker than recovering in the dark.
  float speed = target > prev ? 3.2 : 1.3;
  float v = uReset > 0.5 ? target : prev + (target - prev) * (1.0 - exp(-uDt * speed));
  gl_FragColor = vec4(v, 0.0, 0.0, 1.0);
}
`;

const LENS_FRAG = /* glsl */`
varying vec2 vUv;
uniform sampler2D tSrc;
uniform sampler2D tBloom;
uniform sampler2D tExposure;
uniform vec2 uRes;
uniform float uTime;
uniform float uFisheye;
uniform float uHurt;
uniform float uGlitch;
uniform float uFlash;
uniform float uSmudge; // dust and grease on the glass
uniform vec4 uDrops[12]; uniform float uWetLens; // blood on the glass, far too close to be in focus
uniform vec3 uCover; // which edge still lets light in, and how much the floor covers the lens
uniform sampler2D tPrev;
uniform vec3 uBand; // rows lit by a muzzle flash while the sensor was reading out
float gBand = 1.0;
uniform vec4 uFaces[11]; // xy = centre uv, z = radius (fraction of height), w = active

float hash(vec2 p) { vec3 q = fract(vec3(p.xyx) * 0.1031); q += dot(q, q.yzx + 33.33); return fract((q.x + q.y) * q.z); }

// Barrel distortion normalised so the frame corners stay inside the source.
vec2 lens(vec2 uv, float k) {
  float asp = uRes.x / uRes.y;
  vec2 p = (uv - 0.5) * vec2(asp, 1.0);
  float r2 = dot(p, p);
  float rc = 0.25 * (asp * asp + 1.0);
  p *= (1.0 + k * r2 + 0.35 * k * r2 * r2) / (1.0 + k * rc + 0.35 * k * rc * rc);
  return p / vec2(asp, 1.0) + 0.5;
}

vec3 src(vec2 uv) {
  float asp = uRes.x / uRes.y;
  for (int i = 0; i < 11; i++) {
    vec4 f = uFaces[i];
    if (f.w < 0.5) continue;
    vec2 d = (uv - f.xy) * vec2(asp, 1.0);
    if (length(d * vec2(1.0, 0.82)) < f.z) {
      float cell = max(f.z * 0.36, 5.0 / uRes.y);
      d = (floor(d / cell) + 0.5) * cell;
      uv = f.xy + d / vec2(asp, 1.0);
    }
  }
  vec3 now = texture2D(tSrc, uv).rgb;
  return gBand < 0.999 ? mix(texture2D(tPrev, uv).rgb, now, gBand) : now;
}

// Soft value noise, for what sits on the lens.
float blot(vec2 p) { vec2 i = floor(p), f = fract(p); f = f * f * (3.0 - 2.0 * f); return mix(mix(hash(i), hash(i + vec2(1.0, 0.0)), f.x), mix(hash(i + vec2(0.0, 1.0)), hash(i + vec2(1.0, 1.0)), f.x), f.y); }

// Filmic curve with a hard-ish shoulder: small sensors clip highlights early.
vec3 tone(vec3 x) {
  x *= 0.78;
  return clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0);
}

void main() {
  vec2 uv = vUv;
  if (uBand.z > 0.5) gBand = smoothstep(uBand.x - 0.03, uBand.x + 0.03, vUv.y) * smoothstep(uBand.y + 0.03, uBand.y - 0.03, vUv.y);

  // Dropped macroblock rows when the unit takes a hit.
  if (uGlitch > 0.001) {
    float row = floor(uv.y * uRes.y / 16.0);
    float h = hash(vec2(row, floor(uTime * 18.0)));
    if (h < uGlitch * 0.35) uv.x += (hash(vec2(row, floor(uTime * 30.0) + 7.0)) - 0.5) * 0.12 * uGlitch;
  }

  vec2 c = uv - 0.5;
  float r2 = dot(c, c);
  float ca = 0.010 + 0.02 * uGlitch;
  vec2 uvR = lens(uv, uFisheye * (1.0 - ca));
  vec2 uvG = lens(uv, uFisheye);
  vec2 uvB = lens(uv, uFisheye * (1.0 + ca));
  vec3 col = vec3(src(uvR).r, src(uvG).g, src(uvB).b);

  // Over-sharpening halo from the in-camera processing.
  vec2 px = 1.25 / uRes;
  vec3 n = (src(uvG + vec2(px.x, 0.0)) + src(uvG - vec2(px.x, 0.0)) + src(uvG + vec2(0.0, px.y)) + src(uvG - vec2(0.0, px.y))) * 0.25;
  vec3 sharp = clamp((col - n) / (n + 0.05), -0.6, 0.6);
  col = max(col * (1.0 + sharp * 0.42), 0.0);

  vec3 bloom = texture2D(tBloom, uvG).rgb;
  float haze = 0.075;
  if (uSmudge > 0.01) {
    vec2 sp = (vUv - 0.5) * vec2(uRes.x / uRes.y, 1.0);
    float a1 = blot(sp * 3.1 + 4.0), a2 = blot(sp * vec2(5.0, 9.0) + sp.yx * 3.0), a3 = blot(sp * 26.0);
    float film = smoothstep(0.38, 0.86, a1 * 0.62 + a2 * 0.38) * (0.75 + 0.25 * a3) + smoothstep(0.80, 0.93, a3) * 0.35;
    haze += uSmudge * film * 0.42;
  }
  col = mix(col, bloom, haze);

  if (uWetLens > 0.5) {
    vec2 sp = (vUv - 0.5) * vec2(uRes.x / uRes.y, 1.0); float soak = 0.0;
    for (int i = 0; i < 12; i++) { vec4 d = uDrops[i]; if (d.w < 0.02) continue; vec2 e = sp - d.xy; if (dot(e, e) > d.z * d.z * 4.0) continue; if (e.y > 0.0) e.y *= 0.72; float r = length(e) * (0.78 + 0.44 * blot(sp * 24.0 + d.xy * 40.0)); soak = max(soak, d.w * smoothstep(d.z * 1.3, d.z * 0.5, r) * (0.72 + 0.28 * smoothstep(0.0, d.z, r))); }
    col = mix(col, mix(col, bloom, 0.88) * vec3(0.30, 0.030, 0.024), soak * 0.94);
  }

  // Face down on the floor: out of focus, and dark apart from the lifted edge.
  if (uCover.z > 0.001) {
    float open = smoothstep(0.12, 0.62, dot(c * vec2(uRes.x / uRes.y, 1.0), uCover.xy));
    float shut = uCover.z * (1.0 - 0.72 * open);
    col = mix(col, bloom, uCover.z * 0.9) * mix(1.0, 0.02, shut);
  }

  float ev = texture2D(tExposure, vec2(0.5)).r;
  // Under-correct in the dark so unlit rooms still feel dark.
  float exposure = 0.27 / exp2(ev * mix(0.80, 0.92, smoothstep(-4.0, 1.0, ev)));
  col *= exposure * (1.0 - uFlash * 0.18);

  // Lens falloff.
  col *= mix(1.0, 0.34, smoothstep(0.08, 0.62, r2 * 1.35));
  col = tone(col);

  // Cool, slightly desaturated grade with lifted blacks.
  float l = dot(col, vec3(0.2126, 0.7152, 0.0722));
  col = mix(vec3(l), col, 0.80);
  col *= mix(vec3(0.95, 1.01, 1.05), vec3(1.03, 1.0, 0.95), smoothstep(0.15, 0.85, l));
  col = col * 0.975 + 0.012;

  // Damage: colour drains and the edges close in.
  col = mix(col, vec3(l) * vec3(1.05, 0.82, 0.80), uHurt * 0.65);
  col *= 1.0 - uHurt * smoothstep(0.10, 0.45, r2) * 0.75;

  col = mix(12.92 * col, 1.055 * pow(max(col, 0.0), vec3(1.0 / 2.4)) - 0.055, step(0.0031308, col));

  // Sensor noise rises with gain; it is blotchy in chroma and strongest in shadow.
  float gain = clamp(0.35 + -ev * 0.17, 0.25, 1.35);
  float seed = floor(uTime * 30.0);
  vec2 g = floor(vUv * uRes);
  float nl = hash(g + seed * 17.13) + hash(g + seed * 3.71 + 91.0) - 1.0;
  vec2 gc = floor(vUv * uRes / 3.0);
  vec3 nc = vec3(hash(gc + seed * 5.1), hash(gc + seed * 9.7 + 11.0), hash(gc + seed * 2.3 + 47.0)) - 0.5;
  float shadow = 1.0 - smoothstep(0.0, 0.75, l);
  col += (nl * 0.043 + nc * 0.040) * gain * mix(0.35, 1.0, shadow);

  // Codec: faint per-macroblock level error in flat dark areas.
  vec2 mb = floor(vUv * uRes / 16.0);
  float be = hash(mb + floor(uTime * 7.5) * 13.7) - 0.5;
  col += be * 0.013 * shadow * gain;

  gl_FragColor = vec4(col, 1.0);
}
`;

function mat(frag, uniforms) {
  return new THREE.ShaderMaterial({
    vertexShader: VERT, fragmentShader: frag, uniforms,
    depthTest: false, depthWrite: false, toneMapped: false,
  });
}
const U = (v) => ({ value: v });

function target(w, h, opts = {}) {
  return new THREE.WebGLRenderTarget(Math.max(1, w | 0), Math.max(1, h | 0), {
    type: THREE.HalfFloatType, minFilter: THREE.LinearFilter, magFilter: THREE.LinearFilter,
    depthBuffer: false, ...opts,
  });
}

export class BodycamPipeline {
  constructor(renderer, { bloomLevels = 6, samples = 4 } = {}) {
    this.renderer = renderer;
    this.levels = bloomLevels;
    this.samples = samples;
    this.fisheye = 0.42;
    this.hurt = 0;
    this.glitch = 0;
    this.flash = 0;
    this.band = new THREE.Vector3();
    this.aoEnabled = true;
    this.sun = null;      // DirectionalLight whose shadow map lights the dust
    this.haze = 0.05;
    this.frame = 0;
    this.cover = new THREE.Vector3(); this.smudge = 0.22; this.drops = Array.from({ length: 12 }, () => new THREE.Vector4()); this.faces = Array.from({ length: 11 }, () => new THREE.Vector4());
    this._reset = true;
    this._prevViewProj = new THREE.Matrix4();
    this._viewProj = new THREE.Matrix4();

    this._cam = new THREE.OrthographicCamera(-1, 1, 1, -1, 0, 1);
    this._quad = new THREE.Mesh(new THREE.PlaneGeometry(2, 2));
    this._quad.frustumCulled = false;
    this._scene = new THREE.Scene();
    this._scene.add(this._quad);

    this.mAO = mat(AO_FRAG, { tDepth: U(null), uInvProj: U(new THREE.Matrix4()), uProj: U(new THREE.Matrix4()), uTexel: U(new THREE.Vector2()), uFrame: U(0), tSun: U(null), uSunMatrix: U(new THREE.Matrix4()), uCamWorld: U(new THREE.Matrix4()), uSunView: U(new THREE.Vector3()), uRays: U(0) });
    this.mAOBlur = mat(AO_BLUR_FRAG, { tAO: U(null), tDepth: U(null), uInvProj: U(new THREE.Matrix4()), uDir: U(new THREE.Vector2()) });
    this.mBlur = mat(BLUR_FRAG, { tScene: U(null), tAO: U(null), tDepth: U(null), uInvViewProj: U(new THREE.Matrix4()), uPrevViewProj: U(new THREE.Matrix4()), uShutter: U(0.5), uAO: U(1), uRayColor: U(new THREE.Color(0.95, 0.86, 0.72)) });
    this.mDown = mat(DOWN_FRAG, { tSrc: U(null), uTexel: U(new THREE.Vector2()), uFirst: U(0) });
    this.mUp = mat(UP_FRAG, { tSrc: U(null), uTexel: U(new THREE.Vector2()) });
    this.mUp.blending = THREE.AdditiveBlending;
    this.mUp.transparent = true;
    this.mLum = mat(LUM_FRAG, { tSrc: U(null) });
    this.mAdapt = mat(ADAPT_FRAG, { tLum: U(null), tPrev: U(null), uDt: U(0), uReset: U(1) });
    this.mLens = mat(LENS_FRAG, {
      tSrc: U(null), tBloom: U(null), tExposure: U(null), uRes: U(new THREE.Vector2()), uTime: U(0),
      uFisheye: U(0), uHurt: U(0), uGlitch: U(0), uFlash: U(0), uFaces: U(this.faces), uCover: U(this.cover), uSmudge: U(0), uDrops: U(null), uWetLens: U(0), tPrev: U(null), uBand: U(new THREE.Vector3()),
    });

    this.rtLum = target(64, 64, { generateMipmaps: true, minFilter: THREE.LinearMipmapLinearFilter });
    this.rtExp = [0, 1].map(() => target(1, 1, { type: THREE.FloatType, minFilter: THREE.NearestFilter, magFilter: THREE.NearestFilter }));
    this.setSize(2, 2);
  }

  setSize(w, h) {
    w = Math.max(2, w | 0); h = Math.max(2, h | 0);
    if (w === this.w && h === this.h) return;
    this.w = w; this.h = h;
    for (const t of [this.rtScene, this.rtBlur, this.rtOld, this.rtAO, this.rtAO2, ...(this.rtBloom || [])]) t?.dispose();
    this.rtScene = target(w, h, { depthBuffer: true, samples: this.samples });
    this.rtScene.depthTexture = new THREE.DepthTexture(w, h, THREE.UnsignedIntType);
    this.rtBlur = target(w, h);
    this.rtOld = target(w, h);
    this.rtAO = target(w / 2, h / 2, { type: THREE.UnsignedByteType });
    this.rtAO2 = target(w / 2, h / 2, { type: THREE.UnsignedByteType });
    this.rtBloom = [];
    for (let i = 0; i < this.levels; i++) this.rtBloom.push(target(w >> (i + 1), h >> (i + 1)));
    this._reset = true;
  }

  _pass(material, dst, clear = true) {
    this._quad.material = material;
    this.renderer.setRenderTarget(dst);
    this.renderer.autoClear = clear;
    this.renderer.render(this._scene, this._cam);
  }

  render(scene, camera, dt, time) {
    const r = this.renderer;
    const prevAuto = r.autoClear;
    const depth = this.rtScene.depthTexture;

    r.autoClear = true;
    r.setRenderTarget(this.rtScene);
    r.render(scene, camera);

    this._viewProj.multiplyMatrices(camera.projectionMatrix, camera.matrixWorldInverse);
    if (this._reset) this._prevViewProj.copy(this._viewProj);

    if (this.aoEnabled) {
      let u = this.mAO.uniforms;
      u.tDepth.value = depth;
      u.uInvProj.value.copy(camera.projectionMatrixInverse);
      u.uProj.value.copy(camera.projectionMatrix);
      u.uTexel.value.set(1 / this.w, 1 / this.h);
      const sm = this.sun?.shadow.map;
      u.uRays.value = sm ? this.haze : 0;
      u.uFrame.value = this.frame++ % 64;
      if (sm) {
        u.tSun.value = sm.depthTexture;
        u.uSunMatrix.value.copy(this.sun.shadow.matrix);
        u.uCamWorld.value.copy(camera.matrixWorld);
        u.uSunView.value.copy(this.sun.position).sub(this.sun.target.position).transformDirection(camera.matrixWorldInverse);
      }
      this._pass(this.mAO, this.rtAO);
      u = this.mAOBlur.uniforms;
      u.tDepth.value = depth;
      u.uInvProj.value.copy(camera.projectionMatrixInverse);
      u.tAO.value = this.rtAO.texture;
      u.uDir.value.set(2 / this.w, 0);
      this._pass(this.mAOBlur, this.rtAO2);
      u.tAO.value = this.rtAO2.texture;
      u.uDir.value.set(0, 2 / this.h);
      this._pass(this.mAOBlur, this.rtAO);
    }

    let u = this.mBlur.uniforms;
    u.tScene.value = this.rtScene.texture;
    u.tAO.value = this.rtAO.texture;
    u.tDepth.value = depth;
    u.uAO.value = this.aoEnabled ? 1 : 0;
    u.uInvViewProj.value.copy(this._viewProj).invert();
    u.uPrevViewProj.value.copy(this._prevViewProj);
    // Constant 1/60 s shutter, whatever the display rate is.
    u.uShutter.value = Math.min(1.5, (1 / 60) / Math.max(dt, 1 / 240));
    [this.rtBlur, this.rtOld] = [this.rtOld, this.rtBlur];
    this._pass(this.mBlur, this.rtBlur);
    this._prevViewProj.copy(this._viewProj);

    let src = this.rtBlur;
    u = this.mDown.uniforms;
    for (let i = 0; i < this.levels; i++) {
      u.tSrc.value = src.texture;
      u.uTexel.value.set(1 / src.width, 1 / src.height);
      u.uFirst.value = i === 0 ? 1 : 0;
      this._pass(this.mDown, this.rtBloom[i]);
      src = this.rtBloom[i];
    }
    u = this.mUp.uniforms;
    for (let i = this.levels - 1; i > 0; i--) {
      u.tSrc.value = this.rtBloom[i].texture;
      u.uTexel.value.set(1 / this.rtBloom[i].width, 1 / this.rtBloom[i].height);
      this._pass(this.mUp, this.rtBloom[i - 1], false);
    }

    this.mLum.uniforms.tSrc.value = this.rtBlur.texture;
    this._pass(this.mLum, this.rtLum);
    u = this.mAdapt.uniforms;
    u.tLum.value = this.rtLum.texture;
    u.tPrev.value = this.rtExp[0].texture;
    u.uDt.value = dt;
    u.uReset.value = this._reset ? 1 : 0;
    this._pass(this.mAdapt, this.rtExp[1]);
    this.rtExp.reverse();
    this._reset = false;

    u = this.mLens.uniforms;
    u.tSrc.value = this.rtBlur.texture;
    u.tBloom.value = this.rtBloom[0].texture;
    u.tExposure.value = this.rtExp[0].texture;
    u.uRes.value.set(this.w, this.h);
    u.uTime.value = time % 1000;
    u.uFisheye.value = this.fisheye;
    u.uHurt.value = this.hurt;
    u.uGlitch.value = this.glitch;
    u.uFlash.value = this.flash; u.uSmudge.value = this.smudge; u.uDrops.value = this.drops; u.uWetLens.value = this.drops.some((d) => d.w > 0.02) ? 1 : 0;
    u.tPrev.value = this.rtOld.texture;
    u.uBand.value.copy(this.band); this.band.z = 0;
    this._pass(this.mLens, null);

    r.autoClear = prevAuto;
  }
}
