// Bodycam image pipeline.
//
// scene (HDR, MSAA) -> ambient occlusion -> motion blur and rolling shutter -> bloom
//   -> auto exposure -> lens, sensor and image processor -> video compression
//
// Everything that makes the picture read as "cheap wide-angle camera strapped
// to a chest" lives here, so the rest of the game can render a clean image.
import * as THREE from 'three';
import { MIRROR } from './materials.js';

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
uniform vec4 uOcc[OCC]; uniform int uOccN; // people, as spheres in view space, for the soft dark under a boot or a body
const int SAMPLES = 14;
#define RAY_STEPS 20
const float RADIUS = 0.55;
// This pass is half size, so its own points lie on the seam between full-size pixels. Read from pixel centres only.
vec2 px(vec2 uv) { return (floor(uv / uTexel + 0.25) + 0.5) * uTexel; }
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
  vec2 at = px(vUv);
  vec3 p = viewPos(at);
  float ray = uRays > 0.0 ? sqrt(clamp(shafts(p) * uRays, 0.0, 1.0)) : 0.0;
  if (texture2D(tDepth, at).x >= 1.0) { gl_FragColor = vec4(1.0, ray, 0.0, 1.0); return; }
  // Rebuild the normal from the nearer neighbour on each axis to keep edges clean.
  vec3 l = p - viewPos(at - vec2(uTexel.x, 0.0));
  vec3 r = viewPos(at + vec2(uTexel.x, 0.0)) - p;
  vec3 d = p - viewPos(at - vec2(0.0, uTexel.y));
  vec3 u = viewPos(at + vec2(0.0, uTexel.y)) - p;
  vec3 n = normalize(cross(abs(l.z) < abs(r.z) ? l : r, abs(d.z) < abs(u.z) ? d : u));
  float a0 = ign(gl_FragCoord.xy) * 6.2831853;
  float occ = 0.0;
  vec2 scale = vec2(uProj[0][0], uProj[1][1]) * 0.5 * RADIUS / max(-p.z, 0.2);
  scale = min(scale, vec2(0.22));
  for (int i = 0; i < SAMPLES; i++) {
    float t = (float(i) + 0.5) / float(SAMPLES);
    float a = a0 + float(i) * 2.3999632;
    vec3 s = viewPos(px(at + vec2(cos(a), sin(a)) * scale * sqrt(t)));
    vec3 v = s - p;
    float dist2 = dot(v, v);
    float fall = max(0.0, 1.0 - dist2 / (RADIUS * RADIUS));
    occ += fall * max(0.0, dot(n, v) / sqrt(dist2 + 1e-5) - 0.08);
  }
  float ao = clamp(1.0 - 2.1 * occ / float(SAMPLES), 0.0, 1.0);
  float wy = (uCamWorld * vec4(p, 1.0)).y, low = 1.0 - smoothstep(0.03, 0.09, wy);
  if (low > 0.0) for (int i = 0; i < OCC; i++) {
    if (i >= uOccN) break;
    vec3 v = uOcc[i].xyz - p; float l2 = dot(v, v), r = uOcc[i].w; if (l2 > r * r * 90.0) continue;
    ao *= 1.0 - low * 0.92 * max(0.0, dot(n, v) / sqrt(l2 + 1e-5)) * min(1.0, r * r / l2);
  }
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

// How far away everything is, kept for next frame's reflections.
const FAR_FRAG = /* glsl */`
varying vec2 vUv;
${DEPTH_FN}
void main() { gl_FragColor = vec4(min(-viewPos(vUv).z, 400.0), 0.0, 0.0, 1.0); }
`;

// A lens spreads every point of light over a few pixels, so no single pixel can outshine all
// that surrounds it. Without this, tiny edges in the sun show up as white specks.
const CLEAN_FRAG = /* glsl */`
uniform sampler2D tScene;
float lum(vec3 c) { return dot(c, vec3(0.2126, 0.7152, 0.0722)); }
vec3 px(ivec2 p) { vec3 c = texelFetch(tScene, p, 0).rgb; return any(isnan(c)) || any(isinf(c)) ? vec3(0.0) : clamp(c, 0.0, 60.0); }
void main() {
  ivec2 p = ivec2(gl_FragCoord.xy); vec3 c = px(p); float l = lum(c);
  float m = max(max(max(lum(px(p + ivec2(3, 0))), lum(px(p + ivec2(-3, 0)))), max(lum(px(p + ivec2(0, 3))), lum(px(p + ivec2(0, -3))))),
    max(max(lum(px(p + ivec2(2, 2))), lum(px(p + ivec2(-2, 2)))), max(lum(px(p + ivec2(2, -2))), lum(px(p + ivec2(-2, -2))))));
  float top = m * 1.35 + 0.004;
  gl_FragColor = vec4(l > top ? c * (top / l) : c, 1.0);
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
uniform float uRoll; // share of a frame between reading the top row and the bottom one
uniform float uAO;
uniform vec3 uRayColor;
float ign(vec2 p) { return fract(52.9829189 * fract(dot(p, vec2(0.06711056, 0.00583715)))); }
vec3 shade(vec2 uv) {
  // One invalid pixel would spread through the bloom and the exposure, so it stops here.
  vec3 c = texture2D(tScene, uv).rgb;
  c = any(isnan(c)) || any(isinf(c)) ? vec3(0.0) : clamp(c, 0.0, 60.0);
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
  vec2 vel = vUv - (q.xy / q.w * 0.5 + 0.5);
  // The held weapon moves with the camera, so do not smear it.
  float near = smoothstep(0.955, 0.975, d);
  vel *= near;
  // Rows are read one after another, so a picture that moves leans, and one that shakes wobbles.
  float lag = length(vel); vec2 at = vUv + vel * (lag > 0.12 ? 0.12 / lag : 1.0) * (vUv.y - 0.5) * uRoll;
  vel *= uShutter;
  float len = length(vel);
  if (len > 0.06) vel *= 0.06 / len;
  if (len < 0.0006) { gl_FragColor = vec4(shade(at), 1.0); return; }
  float j = ign(gl_FragCoord.xy) - 0.5;
  vec3 c = vec3(0.0);
  for (int i = 0; i < 9; i++) c += shade(at + vel * ((float(i) + j) / 8.0 - 0.5));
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
  // It works in steps, runs a little past the mark, and comes back, like every cheap camera does.
  float rate = target > prev ? 5.4 : 2.7, was = texture2D(tPrev, vec2(0.5)).g, d = min(uDt, 0.05);
  float speed = was + ((target - prev) * rate * rate - 1.35 * rate * was) * d;
  gl_FragColor = uReset > 0.5 ? vec4(target, 0.0, 0.0, 1.0) : vec4(prev + speed * d, speed, 0.0, 1.0);
}
`;

// Barrel distortion normalised so the frame corners stay inside the source.
const LENS_FN = /* glsl */`
uniform vec2 uRes;
uniform float uFisheye;
vec2 lens(vec2 uv, float k) {
  float asp = uRes.x / uRes.y;
  vec2 p = (uv - 0.5) * vec2(asp, 1.0);
  float r2 = dot(p, p);
  float rc = 0.25 * (asp * asp + 1.0);
  p *= (1.0 + k * r2 + 0.35 * k * r2 * r2) / (1.0 + k * rc + 0.35 * k * rc * rc);
  return p / vec2(asp, 1.0) + 0.5;
}
`;

const LENS_FRAG = /* glsl */`
varying vec2 vUv;
uniform sampler2D tSrc;
uniform sampler2D tBloom;
uniform sampler2D tLocal;
uniform sampler2D tExposure;
${LENS_FN}
uniform float uTime;
uniform float uDazed; // stops the camera has closed down after a flash
uniform float uGlitch;
uniform float uFlash;
uniform float uSmudge; // dust and grease on the glass
uniform float uLevels, uAround;
uniform vec4 uDrops[12]; uniform float uWetLens; // blood on the glass, far too close to be in focus
uniform vec3 uCover; // which edge still lets light in, and how much the floor covers the lens
uniform sampler2D tPrev;
uniform vec3 uBand; // rows lit by a muzzle flash while the sensor was reading out
uniform sampler2D tStamp; uniform vec4 uStamp; // date and unit, written into the picture by the camera
float gBand = 1.0;
uniform vec4 uFaces[11]; uniform int uFaceN; // xy = centre uv, z = radius (fraction of height), w = active

float hash(vec2 p) { vec3 q = fract(vec3(p.xyx) * 0.1031); q += dot(q, q.yzx + 33.33); return fract((q.x + q.y) * q.z); }

vec3 src(vec2 uv) {
  float asp = uRes.x / uRes.y;
  for (int i = 0; i < 11; i++) {
    if (i >= uFaceN) break;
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

// Steep in the middle, crushed at the bottom, and a short shoulder: small sensors clip early.
vec3 tone(vec3 x) {
  x = max(x * 0.90 - 0.0012, 0.0);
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
  float ca = 0.007 + 0.02 * uGlitch;
  vec2 uvG = lens(uv, uFisheye);
  vec3 col = vec3(src(lens(uv, uFisheye * (1.0 - ca))).r, src(uvG).g, src(lens(uv, uFisheye * (1.0 + ca))).b);

  // The processor smooths noise away and then sharpens what is left, which leaves thin halos on
  // hard edges and a soft look everywhere else. A cheap wide lens is also softer in the corners.
  vec2 px = 1.3 / uRes;
  vec3 e = src(uvG + vec2(px.x, 0.0)), w = src(uvG - vec2(px.x, 0.0)), n = src(uvG + vec2(0.0, px.y)), s = src(uvG - vec2(0.0, px.y));
  vec3 mean = (e + w + n + s) * 0.25;
  float corner = smoothstep(0.10, 0.42, r2);
  vec3 edge = (col - mean) / (mean + 0.03);
  float hard = smoothstep(0.04, 0.30, max(abs(edge.r), max(abs(edge.g), abs(edge.b))));
  col = max(mix(mix(col, mean, 0.30 + 0.45 * corner), col * (1.0 + clamp(edge, -0.5, 0.65) * 0.62 * (1.0 - corner)), hard), 0.0);

  vec3 bloom = texture2D(tBloom, uvG).rgb / uLevels;
  float haze = 0.075 + uFlash * 0.20; // a flash floods the glass
  if (uSmudge > 0.01) {
    vec2 sp = (vUv - 0.5) * vec2(uRes.x / uRes.y, 1.0);
    float a1 = blot(sp * 3.1 + 4.0), a2 = blot(sp * vec2(5.0, 9.0) + sp.yx * 3.0), a3 = blot(sp * 26.0);
    float film = smoothstep(0.38, 0.86, a1 * 0.62 + a2 * 0.38) * (0.75 + 0.25 * a3) + smoothstep(0.80, 0.93, a3) * 0.35;
    haze += uSmudge * film * 0.8;
  }
  col = mix(col, bloom, min(haze, 0.9));

  if (uWetLens > 0.5) {
    vec2 sp = (vUv - 0.5) * vec2(uRes.x / uRes.y, 1.0); float soak = 0.0;
    for (int i = 0; i < 12; i++) { vec4 d = uDrops[i]; if (d.w < 0.02) continue; vec2 e = sp - d.xy; if (dot(e, e) > d.z * d.z * 4.0) continue; if (e.y > 0.0) e.y *= 0.72; float r = length(e) * (0.78 + 0.44 * blot(sp * 24.0 + d.xy * 40.0)); soak = max(soak, d.w * smoothstep(d.z * 1.3, d.z * 0.5, r) * (0.72 + 0.28 * smoothstep(0.0, d.z, r))); }
    col = mix(col, mix(col, bloom * 4.0, 0.88) * vec3(0.30, 0.030, 0.024), soak * 0.94);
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
  // Wide dynamic range: each part of the picture is pulled towards the middle by what is around it.
  float around = log2(max(dot(texture2D(tLocal, uvG).rgb, vec3(0.2126, 0.7152, 0.0722)) / uAround, 1e-4));
  exposure *= exp2(clamp((ev - around) * 0.50, -1.2, 2.0));
  // Cheap wide glass bounces the brightest things back across the middle of the picture.
  vec2 back = 1.0 - uvG; vec3 g1 = texture2D(tLocal, mix(vec2(0.5), back, 0.62)).rgb / uAround, g2 = texture2D(tLocal, mix(vec2(0.5), back, 1.35)).rgb / uAround;
  float lift = 3.0 * exp2(ev); col += max(g1 - lift, 0.0) * vec3(0.0030, 0.0042, 0.0040) + max(g2 - lift, 0.0) * vec3(0.0034, 0.0026, 0.0030);
  col *= exposure * exp2(-uDazed);

  // Lens falloff.
  col *= mix(1.0, 0.42, smoothstep(0.10, 0.62, r2 * 1.35));
  col = tone(col);

  // Small-sensor colour: a little green in the shadows, warm where it clips.
  float l = dot(col, vec3(0.2126, 0.7152, 0.0722));
  col = mix(vec3(l), col, 0.93);
  col *= mix(vec3(0.965, 1.012, 1.02), vec3(1.02, 1.0, 0.965), smoothstep(0.10, 0.85, l));

  col = mix(12.92 * col, 1.055 * pow(max(col, 0.0), vec3(1.0 / 2.4)) - 0.055, step(0.0031308, col));

  // What the noise reduction leaves behind is soft: clumps two pixels wide, larger in colour, worst in the dark.
  float gain = clamp(0.30 + -ev * 0.17, 0.18, 1.3), seed = floor(uTime * 30.0), dark = 1.0 - smoothstep(0.0, 0.70, l);
  vec2 g = vUv * uRes;
  float fine = hash(floor(g) + seed * 17.13) - 0.5, soft = blot(g * 0.52 + seed * 3.71) - 0.5;
  vec3 tint = vec3(blot(g * 0.17 + seed * 5.1), blot(g * 0.17 + seed * 9.7 + 11.0), blot(g * 0.17 + seed * 2.3 + 47.0)) - 0.5;
  col += (fine * 0.030 + soft * 0.050 + tint * 0.013) * gain * mix(0.22, 1.0, dark);

  if (uStamp.z > 0.0) { vec2 q = (vUv - uStamp.xy) / uStamp.zw; if (q.x > 0.0 && q.x < 1.0 && q.y > 0.0 && q.y < 1.0) { vec2 t = texture2D(tStamp, q).ra; col = mix(col, vec3(t.x), t.y); } }
  gl_FragColor = vec4(clamp(col, 0.0, 1.0), 1.0);
}
`;

// ---- Video compression, the way H.264 does it. Each 16 px block is guessed from the last frame it
// sent, moved to where the camera has turned to. Only the difference is transformed (8x8 cosine),
// rounded, and added back. Weak texture is rounded away while the camera moves and creeps back when
// it holds still; every couple of seconds a whole new picture is sent.
const YCC = /* glsl */`
vec3 toY(vec3 c) { float y = dot(c, vec3(0.2126, 0.7152, 0.0722)); return vec3(y, (c.b - y) * 0.539, (c.r - y) * 0.635); }
vec3 toRGB(vec3 c) { float r = c.x + c.z * 1.5748, b = c.x + c.y * 1.8556; return vec3(r, (c.x - 0.2126 * r - 0.0722 * b) / 0.7152, b); }
float dct(float u, float x) { return cos((2.0 * x + 1.0) * u * 0.19634954) * (u < 0.5 ? 0.35355339 : 0.5); }
`;
const MOVE_FRAG = /* glsl */`
varying vec2 vUv;
uniform sampler2D tDepth;
uniform mat4 uInvViewProj, uPrevViewProj;
${LENS_FN}
void main() {
  vec2 a = lens(vUv, uFisheye); float d = texture2D(tDepth, a).x;
  if (d < 0.965) { gl_FragColor = vec4(0.0, 0.0, 0.0, 1.0); return; }
  vec4 w = uInvViewProj * vec4(vec3(a, d) * 2.0 - 1.0, 1.0), q = uPrevViewProj * vec4(w.xyz / w.w, 1.0);
  vec2 to = q.xy / q.w * 0.5 + 0.5, u = vUv + (to - a);
  for (int i = 0; i < 3; i++) u -= lens(u, uFisheye) - to; // undo the lens
  vec2 mv = u - vUv;
  gl_FragColor = vec4(q.w > 0.0 && length(mv) < 0.25 ? floor(mv * uRes * 4.0 + 0.5) / 4.0 / uRes : vec2(0.0), 0.0, 1.0);
}
`;
const CODE_FRAG = /* glsl */`
varying vec2 vUv;
uniform sampler2D tSrc, tLast, tMove;
uniform vec2 uRes, uDir; // uDir: along rows or along columns
uniform float uStage, uKey, uQ;
${YCC}
vec2 bend(vec2 at) { return texture2D(tMove, (floor(at / 16.0) * 16.0 + 8.0) / uRes).xy; }
vec3 guess(vec2 at, vec2 mv) { return uKey > 0.5 ? vec3(0.45, 0.0, 0.0) : toY(texture2D(tLast, at / uRes + mv).rgb); }
void main() {
  vec2 at = floor(vUv * uRes) + 0.5, cell = floor(at / 8.0) * 8.0, in8 = at - cell - 0.5;
  float k = dot(in8, uDir); vec2 start = cell + 0.5 + in8 * (1.0 - uDir);
  vec3 sum = vec3(0.0);
  if (uStage < 0.5) { vec2 mv = bend(at); for (int i = 0; i < 8; i++) { vec2 p = start + uDir * float(i); sum += (toY(texture2D(tSrc, p / uRes).rgb) - guess(p, mv)) * dct(k, float(i)); } }
  else if (uStage < 1.5) {
    for (int i = 0; i < 8; i++) sum += texture2D(tSrc, (start + uDir * float(i)) / uRes).rgb * dct(k, float(i));
    float f = in8.x + in8.y, turn = length(bend(at) * uRes);
    // Fast movement costs bits, so everything is rounded harder; colour is kept at a quarter of the detail.
    float q = uQ * (1.0 + 0.16 * f) * (1.0 + min(turn * 0.045, 1.5)); vec3 step3 = vec3(q, vec2(q * 1.5 + (f > 4.5 ? 9.0 : 0.0)));
    if (f < 0.5) step3 *= 0.45;
    vec3 m = abs(sum) / step3; sum = sign(sum) * floor(m + (uKey > 0.5 ? 0.42 : 0.33)) * step3;
  } else { for (int i = 0; i < 8; i++) sum += texture2D(tSrc, (start + uDir * float(i)) / uRes).rgb * dct(float(i), k); if (uStage > 2.5) { gl_FragColor = vec4(clamp(toRGB(guess(at, bend(at)) + sum), 0.0, 1.0), 1.0); return; } }
  gl_FragColor = vec4(sum, 1.0);
}
`;
// The decoder softens block borders, then the picture goes to the screen.
const SHOW_FRAG = /* glsl */`
varying vec2 vUv;
uniform sampler2D tSrc;
uniform vec2 uRes;
void main() {
  vec2 at = vUv * uRes, in8 = mod(floor(at), 8.0), t = 1.0 / uRes; vec3 c = texture2D(tSrc, vUv).rgb;
  vec2 o = vec2(in8.x < 0.5 ? -1.0 : in8.x > 6.5 ? 1.0 : 0.0, in8.y < 0.5 ? -1.0 : in8.y > 6.5 ? 1.0 : 0.0);
  if (o.x != 0.0) { vec3 b = texture2D(tSrc, vUv + vec2(o.x * t.x, 0.0)).rgb; c = mix(c, b, 0.38 * smoothstep(0.10, 0.02, length(b - c))); }
  if (o.y != 0.0) { vec3 b = texture2D(tSrc, vUv + vec2(0.0, o.y * t.y)).rgb; c = mix(c, b, 0.38 * smoothstep(0.10, 0.02, length(b - c))); }
  gl_FragColor = vec4(c, 1.0);
}
`;

function mat(frag, uniforms, defines = {}) {
  return new THREE.ShaderMaterial({ defines,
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
  constructor(renderer, { bloomLevels = 6, samples = 4, codec = true, bodies = 30 } = {}) {
    this.clean = samples > 0; // phones keep the shorter path
    this.renderer = renderer;
    this.levels = bloomLevels;
    this.samples = samples;
    this.fisheye = 0.42;
    this.glitch = 0;
    this.flash = this.dazed = 0;
    this.band = new THREE.Vector3();
    this.aoEnabled = true;
    this.sun = null;      // DirectionalLight whose shadow map lights the dust
    this.haze = 0.034;
    this.codec = codec; this.sent = 0; this.occ = Array.from({ length: bodies }, () => new THREE.Vector4()); this.occN = 0; this._occ = this.occ.map(() => new THREE.Vector4());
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

    this.mAO = mat(AO_FRAG, { tDepth: U(null), uInvProj: U(new THREE.Matrix4()), uProj: U(new THREE.Matrix4()), uTexel: U(new THREE.Vector2()), uFrame: U(0), tSun: U(null), uSunMatrix: U(new THREE.Matrix4()), uCamWorld: U(new THREE.Matrix4()), uSunView: U(new THREE.Vector3()), uRays: U(0), uOcc: U(this._occ), uOccN: U(0) }, { OCC: bodies });
    this.mFar = mat(FAR_FRAG, { tDepth: U(null), uInvProj: U(new THREE.Matrix4()) });
    this.mAOBlur = mat(AO_BLUR_FRAG, { tAO: U(null), tDepth: U(null), uInvProj: U(new THREE.Matrix4()), uDir: U(new THREE.Vector2()) });
    this.mClean = mat(CLEAN_FRAG, { tScene: U(null) });
    this.mBlur = mat(BLUR_FRAG, { tScene: U(null), tAO: U(null), tDepth: U(null), uInvViewProj: U(new THREE.Matrix4()), uPrevViewProj: U(new THREE.Matrix4()), uShutter: U(0.5), uRoll: U(0), uAO: U(1), uRayColor: U(new THREE.Color(0.95, 0.86, 0.72)) });
    this.mDown = mat(DOWN_FRAG, { tSrc: U(null), uTexel: U(new THREE.Vector2()), uFirst: U(0) });
    this.mUp = mat(UP_FRAG, { tSrc: U(null), uTexel: U(new THREE.Vector2()) });
    this.mUp.blending = THREE.AdditiveBlending;
    this.mUp.transparent = true;
    this.mLum = mat(LUM_FRAG, { tSrc: U(null) });
    this.mAdapt = mat(ADAPT_FRAG, { tLum: U(null), tPrev: U(null), uDt: U(0), uReset: U(1) });
    this.mLens = mat(LENS_FRAG, {
      tSrc: U(null), tBloom: U(null), tExposure: U(null), uRes: U(new THREE.Vector2()), uTime: U(0),
      uFisheye: U(0), uDazed: U(0), uGlitch: U(0), uFlash: U(0), uFaces: U(this.faces), uFaceN: U(0), tLocal: U(null), uLevels: U(bloomLevels), uAround: U(bloomLevels - 3), tStamp: U(null), uStamp: U(new THREE.Vector4()), uCover: U(this.cover), uSmudge: U(0), uDrops: U(null), uWetLens: U(0), tPrev: U(null), uBand: U(new THREE.Vector3()),
    });

    this.mMove = mat(MOVE_FRAG, { tDepth: U(null), uInvViewProj: this.mBlur.uniforms.uInvViewProj, uPrevViewProj: this.mBlur.uniforms.uPrevViewProj, uRes: this.mLens.uniforms.uRes, uFisheye: this.mLens.uniforms.uFisheye });
    this.mCode = mat(CODE_FRAG, { tSrc: U(null), tLast: U(null), tMove: U(null), uRes: this.mLens.uniforms.uRes, uDir: U(new THREE.Vector2()), uStage: U(0), uKey: U(1), uQ: U(0.03) });
    this.mShow = mat(SHOW_FRAG, { tSrc: U(null), uRes: this.mLens.uniforms.uRes });
    this.rtLum = target(64, 64, { generateMipmaps: true, minFilter: THREE.LinearMipmapLinearFilter });
    this.rtExp = [0, 1].map(() => target(1, 1, { type: THREE.FloatType, minFilter: THREE.NearestFilter, magFilter: THREE.NearestFilter }));
    this.setSize(2, 2);
  }

  setSize(w, h) {
    w = Math.max(2, w | 0); h = Math.max(2, h | 0);
    if (w === this.w && h === this.h) return;
    this.w = w; this.h = h;
    for (const t of [this.rtScene, this.rtClean, this.rtBlur, this.rtOld, this.rtAO, this.rtAO2, this.rtFar, this.rtShot, this.rtMove, ...(this.rtC || []), ...(this.rtD || []), ...(this.rtBloom || [])]) t?.dispose();
    this.rtScene = target(w, h, { depthBuffer: true, samples: this.samples });
    this.rtScene.depthTexture = new THREE.DepthTexture(w, h, THREE.UnsignedIntType);
    this.rtClean = this.clean ? target(w, h) : null;
    this.rtBlur = target(w, h);
    this.rtOld = target(w, h);
    this.rtAO = target(w / 2, h / 2, { type: THREE.UnsignedByteType });
    this.rtAO2 = target(w / 2, h / 2, { type: THREE.UnsignedByteType });
    this.rtFar = target(w / 2, h / 2, { format: THREE.RedFormat, minFilter: THREE.NearestFilter, magFilter: THREE.NearestFilter });
    if (this.codec) { const near = { minFilter: THREE.NearestFilter, magFilter: THREE.NearestFilter }; this.rtShot = target(w, h, { type: THREE.UnsignedByteType, ...near }); this.rtMove = target(Math.ceil(w / 16), Math.ceil(h / 16), near); this.rtC = [target(w, h, near), target(w, h, near)]; this.rtD = [target(w, h, { type: THREE.UnsignedByteType }), target(w, h, { type: THREE.UnsignedByteType })]; }
    this.rtBloom = [];
    for (let i = 0; i < this.levels; i++) this.rtBloom.push(target(w >> (i + 1), h >> (i + 1)));
    this._reset = true;
  }

  /** A muzzle flash, k how much of it the lens caught. The picture blows out, then the camera stops down too far and has to find its way back. */
  burn(k, around = 0.05) { this.flash = Math.max(this.flash, k); this.dazed = Math.min(0.85, this.dazed + 0.52 * Math.min(1, k) * 0.045 / (0.045 + around)); } // in a sunny hall a flash is not much, in a dark corridor it is everything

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

    // Wet floors mirror the previous frame, seen from where the camera was then.
    MIRROR.uSeen.value = this._reset || !this.mirror ? 0 : 1; MIRROR.tSeen.value = this.rtBlur.texture; MIRROR.tFar.value = this.rtFar.texture; MIRROR.uSeenFrom.value.copy(this._prevViewProj); MIRROR.uTick.value = this.frame % 64;
    r.autoClear = true;
    r.setRenderTarget(this.rtScene);
    r.render(scene, camera);
    if (this.mirror) { this.mFar.uniforms.tDepth.value = depth; this.mFar.uniforms.uInvProj.value.copy(camera.projectionMatrixInverse); this._pass(this.mFar, this.rtFar); }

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
      u.uOccN.value = this.occN; for (let i = 0; i < this.occN; i++) { const o = this.occ[i], v = this._occ[i]; v.set(o.x, o.y, o.z, 1).applyMatrix4(camera.matrixWorldInverse); v.w = o.w; }
      u.uCamWorld.value.copy(camera.matrixWorld);
      if (sm) {
        u.tSun.value = sm.depthTexture;
        u.uSunMatrix.value.copy(this.sun.shadow.matrix);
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
    u.tScene.value = (this.clean ? this.rtClean : this.rtScene).texture;
    u.tAO.value = this.rtAO.texture;
    u.tDepth.value = depth;
    u.uAO.value = this.aoEnabled ? 1 : 0;
    u.uInvViewProj.value.copy(this._viewProj).invert();
    u.uPrevViewProj.value.copy(this._prevViewProj);
    // Constant 1/60 s shutter, whatever the display rate is.
    u.uShutter.value = Math.min(1.5, (1 / 60) / Math.max(dt, 1 / 240));
    u.uRoll.value = Math.min(2.2, 0.021 / Math.max(dt, 1 / 240)); // 21 ms from the first row to the last
    [this.rtBlur, this.rtOld] = [this.rtOld, this.rtBlur];
    if (this.clean) { this.mClean.uniforms.tScene.value = this.rtScene.texture; this._pass(this.mClean, this.rtClean); }
    this._pass(this.mBlur, this.rtBlur);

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
    const fresh = this._reset; this._reset = false;

    u = this.mLens.uniforms;
    u.tSrc.value = this.rtBlur.texture;
    u.tBloom.value = this.rtBloom[0].texture;
    u.tExposure.value = this.rtExp[0].texture;
    u.uRes.value.set(this.w, this.h);
    u.uTime.value = time % 1000;
    u.uFisheye.value = this.fisheye;
    u.uDazed.value = this.dazed;
    u.uGlitch.value = this.glitch;
    u.uFlash.value = this.flash; u.uSmudge.value = this.smudge; u.uDrops.value = this.drops; u.uWetLens.value = this.drops.some((d) => d.w > 0.02) ? 1 : 0;
    u.tPrev.value = this.rtOld.texture;
    u.uBand.value.copy(this.band); this.band.z = 0;
    u.tLocal.value = this.rtBloom[Math.min(3, this.levels - 1)].texture; this.mLens.uniforms.uFaceN.value = this.faces.findIndex((f) => f.w < 0.5) < 0 ? this.faces.length : this.faces.findIndex((f) => f.w < 0.5);
    this._pass(this.mLens, this.codec ? this.rtShot : null);
    if (this.codec) this.encode(depth, fresh);
    this._prevViewProj.copy(this._viewProj);

    r.autoClear = prevAuto;
  }

  /** Compress this frame against the last one that was sent, and show what the viewer would get. */
  encode(depth, fresh) {
    this.mMove.uniforms.tDepth.value = depth; this._pass(this.mMove, this.rtMove);
    const u = this.mCode.uniforms, [a, b] = this.rtC, [now, last] = this.rtD, go = (stage, x, src, dst) => { u.uStage.value = stage; u.uDir.value.set(x, 1 - x); u.tSrc.value = src.texture; this._pass(this.mCode, dst); };
    u.tMove.value = this.rtMove.texture; u.tLast.value = last.texture; u.uKey.value = fresh || this.sent++ % 120 === 0 ? 1 : 0; u.uQ.value = this.rounding ?? 0.030;
    go(0, 1, this.rtShot, a); go(1, 0, a, b); go(2, 1, b, a); go(3, 0, a, now); this.rtD.reverse();
    this.mShow.uniforms.tSrc.value = now.texture; this._pass(this.mShow, null);
  }
}
