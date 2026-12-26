// Blood, as a small wide lens sees it: a breath of mist, a few heavy drops that land
// where they fly, a wall behind that runs, cloth that soaks and a pool that takes its time.
// A film of blood only lets deep red through, so it is drawn as an absorbing layer over the
// lit surface (it takes on whatever light is there), with a second pass for the wet shine.
import * as THREE from 'three';
import { clamp, gauss, rand } from './util.js';

const V = (x = 0, y = 0, z = 0) => new THREE.Vector3(x, y, z);
const STAINS = 260, DROPS = 120, SPECKS = 12;
const X = V(), Y = V(), Z = V(), p1 = V(), p2 = V(), d1 = V(), M = new THREE.Matrix4(), I = new THREE.Matrix4(), DOWN = V(0, -1, 0), UP = V(0, 1, 0);

/** Thickness of dried and wet marks, drawn once. 4 x 2 cells: four walls' worth of spatter, two of cast-off, sixteen single drops, one light spray. */
function atlas(N) {
  const c = document.createElement('canvas'); c.width = N * 4; c.height = N * 2; const g = c.getContext('2d', { willReadFrequently: true }), u = N / 512; g.fillStyle = '#000'; g.fillRect(0, 0, c.width, c.height); g.globalCompositeOperation = 'lighter';
  const drop = (x, y, r, k = 1, e = 1, a = 0) => { g.save(); g.translate(x, y); g.rotate(a); g.scale(e, 1); const h = (255 * clamp(k, 0, 1)) | 0, q = g.createRadialGradient(0, 0, 0, 0, 0, r); q.addColorStop(0, `rgba(${h},0,0,.92)`); q.addColorStop(0.62, `rgba(${h},0,0,.80)`); q.addColorStop(0.86, `rgba(${h},0,0,.46)`); q.addColorStop(1, `rgba(${h},0,0,0)`); g.fillStyle = q; g.beginPath(); g.arc(0, 0, r, 0, 7); g.fill(); g.restore(); };
  const cell = (i, fn) => { g.save(); g.beginPath(); g.rect((i % 4) * N, (i >> 2) * N, N, N); g.clip(); g.translate(((i % 4) + 0.5) * N, ((i >> 2) + 0.5) * N); fn(); g.restore(); };
  const fan = (n, spread, big, mist) => { // thrown outwards from the middle, finer the further it went
    for (let i = 0; i < n; i++) { const a = rand(6.283), l = Math.min(0.46, Math.abs(gauss()) * spread + rand(0.02)) * N, r = (0.8 + big * Math.random() ** 11 * (1 - 1.3 * l / N)) * u, near = 1 - l / (0.5 * N); drop(Math.cos(a) * l, Math.sin(a) * l * 0.92, r, 0.28 + 0.5 * near * Math.random() + r / (big * u) * 0.5, 1 + rand(0.2, 1.7) * (1 - near), a + rand(-0.15, 0.15)); }
    for (let i = 0; i < mist; i++) { const a = rand(6.283), l = Math.min(0.47, Math.abs(gauss()) * spread * 1.15) * N; drop(Math.cos(a) * l, Math.sin(a) * l, rand(0.55, 1.15) * u, rand(0.10, 0.34)); }
  };
  for (let i = 0; i < 4; i++) cell(i, () => {
    const heavy = i < 2; fan(heavy ? 760 : 380, heavy ? 0.125 : 0.15, heavy ? 12 : 8, heavy ? 2600 : 1400);
    if (heavy) for (let k = 0; k < 11; k++) { const a = rand(6.283), l = Math.abs(gauss()) * 17 * u; drop(Math.cos(a) * l, Math.sin(a) * l, rand(4, 12) * u, rand(0.35, 0.8), rand(1, 1.6), a); }
    for (let k = heavy ? 9 : 5; k > 0; k--) { let a = rand(6.283), l = rand(20, 60) * u; const step = rand(5, 11) * u; for (let j = rand(4, 12) | 0; j > 0; j--) { drop(Math.cos(a) * l, Math.sin(a) * l, rand(1.1, 3.4) * u, rand(0.4, 0.9), rand(1.1, 2.2), a); l += step * rand(0.6, 1.9); a += rand(-0.03, 0.03); } } // strings of drops
  });
  for (const i of [4, 5]) cell(i, () => { for (let k = 0; k < 120; k++) { const l = Math.random() ** 0.8 * 0.92 * N - 0.46 * N, w = (l / N + 0.5) * 0.24 * N; drop(l, gauss() * w * 0.5, (0.9 + 6.5 * Math.random() ** 6) * u, rand(0.35, 0.9), rand(1.3, 2.8), rand(-0.12, 0.12)); } });
  cell(6, () => { for (let k = 0; k < 16; k++) { const s = N / 4, x = ((k % 4) - 1.5) * s, y = ((k >> 2) - 1.5) * s, r = s * rand(0.17, 0.23); if (k < 8) { drop(x, y, r, 0.85, rand(1, 1.12), rand(3)); for (let j = rand(7, 15) | 0; j > 0; j--) { const a = rand(6.283); drop(x + Math.cos(a) * r * 0.93, y + Math.sin(a) * r * 0.93, r * rand(0.08, 0.17), 0.8, rand(1.2, 2.4), a); } for (let j = rand(0, 6) | 0; j > 0; j--) { const a = rand(6.283), l = r * rand(1.25, 1.95); drop(x + Math.cos(a) * l, y + Math.sin(a) * l, r * rand(0.04, 0.12), 0.7); } } else { const x0 = x - s * 0.14; drop(x0, y, r * 0.72, 0.85, 1.6); for (let j = 0; j < 14; j++) { const t = j / 14; drop(x0 + r * (1 + t * 1.55), y + gauss() * 0.4 * u, r * 0.34 * (1 - t) + 0.5 * u, 0.5, 1.6); } drop(x0 + r * rand(2.7, 3.0), y + rand(-1, 1) * u, r * 0.13, 0.7, 1.8); } } });
  cell(7, () => fan(70, 0.2, 6, 420));
  const s = g.getImageData(0, 0, c.width, c.height).data, out = new Uint8Array(c.width * c.height); for (let i = 0; i < out.length; i++) out[i] = s[i * 4];
  const t = new THREE.DataTexture(out, c.width, c.height, THREE.RedFormat); t.magFilter = THREE.LinearFilter; t.minFilter = THREE.LinearMipmapLinearFilter; t.generateMipmaps = true; t.anisotropy = 4; t.unpackAlignment = 1; t.needsUpdate = true; return t;
}

const VERT = 'attribute vec4 iA, iB; varying vec4 vA, vB; varying vec2 vQ, vS;';
const VERT_MAIN = 'vA = iA; vB = iB; vQ = position.xy * 2.0; vS = vec2(length(instanceMatrix[0].xyz), length(instanceMatrix[1].xyz));';
// vA: kind (0 drawn, 1 pool, 2 run, 3 wiped), cell origin, cell size.  vB: seed, time it landed, speed, amount.
const FILM = /* glsl */`
uniform sampler2D tBlood, tGrain; uniform float uNow; varying vec4 vA, vB; varying vec2 vQ, vS;
float film(vec2 q) {
  if (vA.x < 0.5) return texture2D(tBlood, vA.yz + clamp(q * 0.5 + 0.5, 0.004, 0.996) * vA.w * vec2(1.0, 2.0)).r * vB.w;
  if (vA.x > 2.5) { // wiped along the floor under somebody's back: threads that run the way they went, broken where the concrete is low. vB.x: metres from where it began
    vec2 m = q * vS * 0.5; float s = vB.x + m.x, t = texture2D(tGrain, vec2(s * 0.10, m.y * 2.3 + 0.37)).r * 0.5 + texture2D(tGrain, vec2(s * 0.22, m.y * 7.0 + 0.11)).g * 0.5, n = texture2D(tGrain, vec2(s, m.y) * 2.3).b, v = t * 0.72 + n * 0.28, lo = 0.60 - vB.w * 0.15;
    return smoothstep(1.0, 0.55, abs(q.x)) * smoothstep(1.0, 0.35, abs(q.y) + (0.5 - t) * 1.6) * (smoothstep(lo, lo + 0.13, v) * (0.10 + 0.34 * vB.w) + smoothstep(lo - 0.16, lo, v) * 0.045);
  }
  float age = max(uNow - vB.y, 0.0), k = 1.0 - exp(-age * vB.z);
  if (vA.x < 1.5) { // spreads in lobes, held at the edge by surface tension
    float n = texture2D(tGrain, q * 0.13 + vB.x).r * 0.62 + texture2D(tGrain, q * 0.37 + vB.x * 1.7).g * 0.30 + texture2D(tGrain, q * 1.5 + vB.x * 2.3).b * 0.08;
    float d = (pow(k, 0.6) * (0.66 + (n - 0.5) * 1.15) - length(q)) * vS.x * 0.5;
    return smoothstep(0.0, 0.0075, d) * mix(0.50, 1.0, smoothstep(0.0, 0.055, d)) * vB.w;
  }
  float y = (0.5 - q.y * 0.5) * vS.y, L = vS.y * 0.95 * k, x = q.x * vS.x * 0.5 - (texture2D(tGrain, vec2(vB.x, y * 1.9 + vB.x)).r - 0.5) * 0.011 - (texture2D(tGrain, vec2(vB.x * 3.0, y * 9.0)).g - 0.5) * 0.0025;
  float w = 0.0019 + 0.0012 * vB.w, body = smoothstep(w, w * 0.35, abs(x)) * step(y, L) * mix(0.34, 0.60, smoothstep(L - 0.06, L, y)), bead = smoothstep(w * 1.75, w * 0.6, length(vec2(x, (y - L) * 0.62)));
  return max(body, bead * 0.95) * smoothstep(0.0, 0.006, y);
}
float dried() { return vA.x > 2.5 ? 0.86 : clamp((uNow - vB.y) / 110.0, 0.0, 1.0) * (vA.x > 0.5 && vA.x < 1.5 ? 0.25 : 1.0); }
`;

export class Blood {
  constructor(fx, quality) {
    this.fx = fx; this.w = fx.world; this.on = true; this.now = 0; const s = fx.group, low = quality.name === 'low';
    this.u = { tBlood: { value: atlas(low ? 256 : 512) }, tGrain: { value: this.w.noise }, uNow: { value: 0 } };
    const g = new THREE.PlaneGeometry(1, 1), A = (this.a = new THREE.InstancedBufferAttribute(new Float32Array(STAINS * 4), 4)), B = (this.b = new THREE.InstancedBufferAttribute(new Float32Array(STAINS * 4), 4)); g.setAttribute('iA', A); g.setAttribute('iB', B);
    const flat = { transparent: true, depthWrite: false, polygonOffset: true, polygonOffsetFactor: -3, polygonOffsetUnits: -3 };
    const soak = new THREE.ShaderMaterial({ ...flat, uniforms: this.u, toneMapped: false, blending: THREE.CustomBlending, blendSrc: THREE.ZeroFactor, blendDst: THREE.SrcColorFactor, vertexShader: `${VERT} void main(){ ${VERT_MAIN} gl_Position = projectionMatrix * modelViewMatrix * instanceMatrix * vec4(position, 1.0); }`, fragmentShader: `${FILM} void main(){ float h = film(vQ); if (h < 0.012) discard; float dry = dried(); gl_FragColor = vec4(exp(-mix(vec3(3.3, 13.0, 14.5), vec3(4.1, 9.5, 10.0), dry) * h), 1.0); }` });
    const wet = (this.wet = this.w.dynamic(new THREE.MeshStandardMaterial({ color: 0xffffff, roughness: 0.08, ...flat, blending: THREE.AdditiveBlending }), fx.probe)), base = wet.onBeforeCompile, key = wet.customProgramCacheKey;
    wet.onBeforeCompile = (sh) => {
      base(sh); Object.assign(sh.uniforms, this.u);
      sh.vertexShader = sh.vertexShader.replace('#include <common>', `#include <common>\n${VERT} varying vec3 vTx, vTy;`).replace('#include <project_vertex>', `#include <project_vertex>\n${VERT_MAIN} vTx = normalize(normalMatrix * mat3(instanceMatrix) * vec3(1.0, 0.0, 0.0)); vTy = normalize(normalMatrix * mat3(instanceMatrix) * vec3(0.0, 1.0, 0.0));`);
      sh.fragmentShader = sh.fragmentShader.replace('#include <common>', `#include <common>\n${FILM} varying vec3 vTx, vTy;`)
        .replace('#include <map_fragment>', '#include <map_fragment>\nfloat bH = film(vQ); if (bH < 0.012) discard; float bDry = dried(); diffuseColor = vec4(mix(vec3(0.050, 0.0022, 0.0019), vec3(0.026, 0.0036, 0.0026), bDry) * smoothstep(0.05, 0.7, bH), smoothstep(0.02, 0.22, bH));')
        .replace('#include <roughnessmap_fragment>', '#include <roughnessmap_fragment>\nroughnessFactor = mix(mix(0.24, 0.07, smoothstep(0.1, 0.6, bH)), 0.52, bDry * bDry);')
        .replace('#include <normal_fragment_maps>', '#include <normal_fragment_maps>\n{ vec2 m = vQ * vS * 0.5; float e = max(0.0013, max(length(dFdx(m)), length(dFdy(m)))), H = vA.x > 0.5 && vA.x < 1.5 ? 0.0052 : 0.0010; vec2 dq = 2.0 * e / vS; vec2 gr = vec2(film(vQ + vec2(dq.x, 0.0)), film(vQ + vec2(0.0, dq.y))) - bH; gr *= H / e; normal = normalize(normal - normalize(vTx) * gr.x - normalize(vTy) * gr.y); }');
    };
    wet.customProgramCacheKey = () => key() + '|blood'; fx.solidMats.push(wet);
    this.m = [soak, wet].map((m, i) => { const o = new THREE.InstancedMesh(g, m, STAINS); o.frustumCulled = false; o.renderOrder = 2 + i * 0.1; o.receiveShadow = i === 1; s.add(o); return o; }); this.m[1].instanceMatrix = this.m[0].instanceMatrix; this.im = this.m[0].instanceMatrix;
    // --- drops in the air, stretched by the shutter
    const dg = new THREE.InstancedBufferGeometry(), q = new THREE.PlaneGeometry(1, 1); dg.index = q.index; dg.setAttribute('position', q.attributes.position); this.dp = new THREE.InstancedBufferAttribute(new Float32Array(DROPS * 4), 4); this.dv = new THREE.InstancedBufferAttribute(new Float32Array(DROPS * 3), 3); this.dc = new THREE.InstancedBufferAttribute(new Float32Array(DROPS * 3), 3); dg.setAttribute('iP', this.dp); dg.setAttribute('iV', this.dv); dg.setAttribute('iC', this.dc); dg.instanceCount = DROPS;
    const dm = new THREE.ShaderMaterial({ transparent: true, depthWrite: false, toneMapped: false, vertexShader: 'attribute vec4 iP; attribute vec3 iV, iC; varying vec2 q; varying vec3 vC; varying float vK; void main(){ q = position.xy * 2.0; vC = iC; vec4 c = viewMatrix * vec4(iP.xyz, 1.0); vec3 v = (viewMatrix * vec4(iV, 0.0)).xyz * 0.011; float l = length(v.xy); vec2 a = l > 1e-4 ? v.xy / l : vec2(1.0, 0.0); c.xy += a * position.x * (l + iP.w) + vec2(-a.y, a.x) * position.y * max(iP.w, -c.z * 0.0016); c.z += v.z * position.x; vK = pow(iP.w / (l + iP.w), 0.45); gl_Position = projectionMatrix * c; }', fragmentShader: 'varying vec2 q; varying vec3 vC; varying float vK; void main(){ float r = dot(q, q); if (r > 1.0) discard; gl_FragColor = vec4(vC * (0.7 + 0.9 * smoothstep(0.5, 0.0, length(q - vec2(-0.2, 0.35)))), vK * smoothstep(1.0, 0.45, r)); }' });
    const fly = new THREE.Mesh(dg, dm); fly.frustumCulled = false; fly.renderOrder = 7; s.add(fly);
    this.drops = Array.from({ length: DROPS }, () => ({ t: 0, p: V(), v: V(), r: 0 })); this.specks = Array.from({ length: SPECKS }, () => new THREE.Vector4()); this.later = []; this.clear();
  }

  /** A clean building: the start of a round. */
  clear() { this.n = this.dn = this.sn = 0; I.makeScale(0, 0, 0); for (let i = 0; i < STAINS; i++) this.m[0].setMatrixAt(i, I); this.im.needsUpdate = true; for (const d of this.drops) d.t = 0; for (const s of this.specks) s.set(0, 0, 0, 0); this.later = []; }

  // ---------------------------------------------------------------- marks that stay
  put(p, x, n, w, h, kind, amount = 1, rate = 0, birth = this.now) {
    const i = this.n++ % STAINS; Z.copy(n); X.copy(x).addScaledVector(Z, -x.dot(Z)); if (X.lengthSq() < 1e-6) X.set(Z.y, Z.z, Z.x).addScaledVector(Z, -(Z.y * Z.x + Z.z * Z.y + Z.x * Z.z)); X.normalize(); Y.crossVectors(Z, X); M.makeBasis(X.multiplyScalar(w), Y.multiplyScalar(h), Z).setPosition(p1.copy(p).addScaledVector(n, 0.0022 + (i % 7) * 0.00012)); this.m[0].setMatrixAt(i, M);
    this.a.setXYZW(i, kind, 0, 0, 0.25); this.b.setXYZW(i, Math.random() * 9, birth, rate, amount); this.im.needsUpdate = this.a.needsUpdate = this.b.needsUpdate = true; return i;
  }
  /** One drop, where it lands: round from above, a tail when it came in low. */
  mark(p, n, v, r) { const s = clamp(-d1.copy(v).normalize().dot(n), 0.12, 1), k = (Math.random() * 8 | 0) + (s < 0.62 ? 8 : 0), q = r * 5; this.put(p, d1, n, q * (s < 0.62 ? clamp(0.75 / s, 1, 2.1) : 1), q, 0, rand(0.75, 1)); this.cell(6, k % 4, k >> 2); }
  /** Points the last mark at its part of the drawing. */
  cell(i, cx = 0, cy = 0) { const k = (this.n - 1) % STAINS, one = i === 6; this.a.setXYZW(k, 0, (i % 4) / 4 + (one ? cx / 16 : 0), (i >> 2) / 2 + (one ? cy / 8 : 0), one ? 1 / 16 : 1 / 4); }
  /** How far a mark of this size can spread before it runs off an edge. */
  fit(p, n, x, r) { Z.copy(n); X.copy(x).addScaledVector(Z, -x.dot(Z)).normalize(); Y.crossVectors(Z, X); for (let k = 0; k < 4; k++) { let ok = true; for (let i = 0; i < 6 && ok; i++) { const a = i * 1.0472; p1.copy(p).addScaledVector(n, 0.05).addScaledVector(X, Math.cos(a) * r * 0.8).addScaledVector(Y, Math.sin(a) * r * 0.8); const h = this.w.raycast(p1, p2.copy(n).negate(), 0.075); ok = !!h && h.distance > 0.03; } if (ok) return r; r *= 0.62; } return 0; }
  /** The wall behind: spray in the direction the bullet was going, and what is heavy enough runs down. */
  splash(h, d, r, heavy) {
    const wall = Math.abs(h.normal.y) < 0.4, side = p2.copy(d).addScaledVector(h.normal, -d.dot(h.normal)), slant = clamp(1 / Math.max(0.35, -d.dot(h.normal)), 1, 1.9), x = side.lengthSq() > 0.02 ? side.clone().normalize() : V(rand(-1, 1), rand(-1, 1), rand(-1, 1)); r = this.fit(h.point, h.normal, x, r); if (r < 0.05) return;
    this.put(h.point, x, h.normal, r * 2 * slant, r * 2, 0, heavy ? rand(0.8, 1) : rand(0.55, 0.85)); this.cell(heavy ? Math.random() * 2 | 0 : 2 + (Math.random() * 2 | 0)); if (!wall) return;
    const across = V().crossVectors(UP, h.normal).normalize(); for (let i = heavy ? rand(3, 7) | 0 : rand(0, 3) | 0; i > 0; i--) { const at = h.point.clone().addScaledVector(across, gauss() * r * 0.24); at.y += rand(-0.12, 0.1) * r; let L = Math.min(rand(0.10, heavy ? 0.62 : 0.26), at.y - 0.01); if (L < 0.05) continue; p1.copy(at).addScaledVector(h.normal, 0.04).y -= L; if (!this.w.raycast(p1, p2.copy(h.normal).negate(), 0.06)) L *= 0.4; at.y -= L / 2; this.put(at, across, h.normal, 0.034, L, 2, rand(0.3, 1), rand(0.10, 0.4), this.now + rand(0.1, 1.4)); }
  }
  /** Spreads slowly from under a body, away from whatever wall is next to it. */
  pool(x, z, r, rate) {
    const o = V(x, 0.07, z); for (let k = 0; k < 2; k++) for (let i = 0; i < 8; i++) { const a = i * 0.7854, h = this.w.raycast(o, d1.set(Math.cos(a), 0, Math.sin(a)), r * 0.8); if (h && h.normal.y < 0.5) o.addScaledVector(d1, -(r * 0.8 - h.distance) * 0.5); }
    for (let i = 0; i < 8; i++) { const a = i * 0.7854, h = this.w.raycast(o, d1.set(Math.cos(a), 0, Math.sin(a)), r); if (h) r = Math.min(r, h.distance + 0.17); } if (r < 0.1) return; const f = this.w.raycast(o, DOWN, 0.2); this.put(V(o.x, f ? f.point.y : 0.001, o.z), d1.set(1, 0, 0), UP, r * 2, r * 2, 1, 1, rate);
  }

  // ---------------------------------------------------------------- in the air
  fling(p, v, r) { const o = this.drops[this.dn++ % DROPS]; o.t = 2.2; o.p.copy(p); o.v.copy(v); o.r = r; this.fx.lightAt(p, o.c ||= V()); o.c.multiplyScalar(1.1); o.c.set(o.c.x * 0.19, o.c.y * 0.011, o.c.z * 0.009); return o; }
  mist(p, v, n, big, a) { for (let i = 0; i < n; i++) this.fx.puff(p1.copy(p).add(p2.set(gauss(), gauss(), gauss()).multiplyScalar(0.012)), d1.copy(v).multiplyScalar(rand(0.25, 1)).add(p2.set(gauss(), gauss() + 0.15, gauss()).multiplyScalar(0.55)), { size: rand(0.03, 0.075) * big, grow: rand(0.12, 0.34) * big, life: rand(0.18, 0.62), a: rand(0.5, 1) * a, c: [0.24, 0.014, 0.011], drag: 8, lift: -0.35 }); }

  /** A bullet through somebody: a little comes back out of the hole it made, most leaves on the far side. */
  hit(p, d, { head = false, limb = false, down = false, own = false } = {}) {
    if (!this.on) return; const deep = head ? 0.17 : limb ? 0.10 : 0.25, through = head || limb || Math.random() < 0.62, out = p.clone().addScaledVector(d, deep), k = down ? 0.45 : 1, back = d.clone().multiplyScalar(-1);
    if (!own) this.mist(p, back.clone().multiplyScalar(1.3), head ? 3 : 2, 0.75, 0.42 * k); for (let i = (head ? 5 : 3) * k; i > 0; i--) this.fling(p, this.cone(back, 0.55).multiplyScalar(rand(0.8, 3.2)), rand(0.0010, 0.0026));
    if (through) {
      this.mist(out, d.clone().multiplyScalar(head ? 4.6 : 3.2), head ? 13 : 6, head ? 1.6 : 1.05, (head ? 0.72 : 0.5) * k); for (let i = (head ? 24 : 11) * k; i > 0; i--) this.fling(out, this.cone(d, head ? 0.42 : 0.30).multiplyScalar(rand(1.2, head ? 7.5 : 5.5)), rand(0.0010, 0.0022) + 0.0028 * Math.random() ** 5);
      const h = this.w.raycast(out, this.cone(d, 0.06), head ? 3.6 : 2.6); if (h) { const l = h.distance; this.later.push({ t: this.now + l / 11, f: () => this.splash(h, d, clamp((head ? 0.24 : 0.15) + l * (head ? 0.17 : 0.13), 0.12, 0.62) * rand(0.85, 1.15), (head || l < 0.9) && !down) }); }
    }
    if (own) return; // our own lens faces the other way: none of it is ours
    this.onLens(p, back, 0.9, head ? 1.3 : 0.9); if (through) this.onLens(out, d, 0.75, head ? 2.1 : 1.5);
  }
  cone(d, s) { return V(d.x + gauss() * s, d.y + gauss() * s, d.z + gauss() * s).normalize(); }
  /** Close enough, and in the way: it gets on the glass. */
  onLens(p, d, tight, far) { const c = this.cam; if (!c) return; p1.copy(c.position).sub(p); const l = p1.length(); if (l > far || l < 0.02 || p1.divideScalar(l).dot(d) < tight || c.getWorldDirection(p2).dot(p1) > -0.2) return; for (let i = rand(1, 5 * (1 - l / far) + 1.6) | 0; i > 0; i--) this.speck(); }
  speck(r = 0.011 + 0.045 * Math.random() ** 3) { this.specks[this.sn++ % SPECKS].set(rand(-0.8, 0.8), rand(-0.42, 0.45), r, rand(0.55, 1)); }
  /** A thumb across the glass: thins and drags what is there, and the second pass takes the rest. */
  wipe() { for (const s of this.specks) { if (s.w > 0.45) { s.w *= 0.30; s.z *= 1.9; s.x += 0.05; } else s.w = 0; } }
  get dirty() { let n = 0; for (const s of this.specks) if (s.w > 0.1) n++; return n; }

  // ---------------------------------------------------------------- the wounded
  /** Remembers where somebody was hit, on the body itself, so it keeps bleeding from there. */
  wound(h, p, d, { head = false, limb = false } = {}) {
    if (!this.on) return; const L = (h.wounds ||= []); for (const [q, r] of [[p, 0.045], [p.clone().addScaledVector(d, limb ? 0.09 : 0.22), 0.075]]) {
      let b = null, bd = 1e9; const B = h.rig.bones; for (const n in B) { if (/Finger|Thumb|Toe|Eye|Jaw|Nub/i.test(n)) continue; const e = B[n].matrixWorld.elements, l = (e[12] - q.x) ** 2 + (e[13] - q.y) ** 2 + (e[14] - q.z) ** 2; if (l < bd) { bd = l; b = B[n]; } }
      const w = { b, at: b.worldToLocal(q.clone()), r: 0.012, to: r * (head ? 1.0 : limb ? 0.8 : 1.25) * rand(0.75, 1.3), head, limb, k: rand(0.7, 1.3), drip: rand(0.05, 0.4) }; L.push(w); if (L.length > 6) L.shift();
      for (const o of h.skins) { const i = o.skeleton.bones.indexOf(b); if (i < 0) continue; M.multiplyMatrices(b.matrixWorld, o.skeleton.boneInverses[i]).multiply(o.bindMatrix).invert(); w.bind = q.clone().applyMatrix4(M); w.scale = Math.hypot(M.elements[0], M.elements[1], M.elements[2]); w.fall = V(0, -1, 0).transformDirection(M); }
    } this.dress(h);
  }
  /** Pulled along the floor on a back that has a hole in it: thick to begin with, then only threads. */
  smear(h) {
    const L = h.wounds, p = h.rag?.p; if (!this.on || !L?.length || !p) return; const w = L.reduce((a, b) => (!b.limb && (a.limb || b.to > a.to) ? b : a)); w.b.localToWorld(p1.copy(w.at)); if (p1.y > 0.42) return; const T = (h.trail ||= { x: p1.x, z: p1.z, s: 0 }), dx = p1.x - T.x, dz = p1.z - T.z, l = Math.hypot(dx, dz); if (l < 0.17) return; T.x = p1.x; T.z = p1.z; if (l > 0.6) return; T.s += l;
    const f = this.w.raycast(p2.set(p1.x, 0.25, p1.z), DOWN, 0.4); if (!f || f.normal.y < 0.8) return; const n = this.put(V(p1.x - dx / 2, f.point.y, p1.z - dz / 2), d1.set(dx / l, 0, dz / l), UP, 0.40, (w.limb ? 0.13 : 0.21) * rand(0.85, 1.15), 3, clamp((h.pooled ? 1 : 0.75) * Math.exp(-T.s / 2.6) + 0.10, 0, 1)); this.b.setX(n, T.s - l / 2);
  }
  /** Somebody new, or patched up: no wounds. */
  heal(h) { h.wounds = null; h.trail = null; h.pooled = false; h.fell = h.bled = h.poolAt = 0; this.dress(h); }
  dress(h) { const u = h.soak; if (!u) return; const L = h.wounds || []; u.uWounds.value = L.length; L.forEach((w, i) => { if (!w.bind) return; u.uWound.value[i].set(w.bind.x, w.bind.y, w.bind.z, w.r * w.scale); u.uFall.value[i].set(w.fall.x, w.fall.y, w.fall.z, w.scale); }); }
  /** Cloth soaks, drops follow whoever is still walking, and a pool starts once a body lies still. */
  tend(h, dt) {
    const L = h.wounds; if (!L?.length) return; h.bled = (h.bled || 0) + dt; for (const w of L) {
      w.r += (w.to * (h.down ? 1.3 : 0.9) - w.r) * (1 - Math.exp(-dt * 0.10 * w.k)); if ((w.drip -= dt) > 0) continue; const quick = h.down && h.fell < 1.3; const drag = h.down && h.rag?.gasp?.crawl && !h.rag.done; w.drip = quick ? rand(0.05, 0.16) : drag ? rand(0.12, 0.4) : h.down ? (h.rag?.linger ? 0.5 : 1e9) : rand(0.5, 1.7) * (1 + h.bled * 0.05); if (h.down && !quick && !drag) continue;
      w.b.localToWorld(p1.copy(w.at)); this.fling(p1.clone(), p2.copy(h.vel).multiplyScalar(h.down ? 0.2 : 0.7).add(d1.set(gauss(), rand(-0.4, 0.5), gauss()).multiplyScalar(quick ? 0.8 : 0.18)), rand(0.0016, 0.0032)); }
    if (h.down) { h.fell = (h.fell || 0) + dt; if (!h.pooled && h.fell > (h.poolAt ||= rand(2.4, 4.2))) { h.pooled = true; const w = L.reduce((a, b) => (b.head || (!a.head && b.to > a.to) ? b : a)); w.b.localToWorld(p1.copy(w.at)); this.pool(p1.x + rand(-0.05, 0.05), p1.z + rand(-0.05, 0.05), (w.head ? 0.50 : w.limb ? 0.27 : 0.42) * rand(0.8, 1.2), rand(0.022, 0.045)); } }
    if ((h.dressT = (h.dressT || 0) - dt) < 0) { h.dressT = 0.12; this.dress(h); }
  }

  update(dt, cam) {
    this.cam = cam; this.now += dt; this.u.uNow.value = this.now; for (let i = this.later.length - 1; i >= 0; i--) if (this.later[i].t <= this.now) this.later.splice(i, 1)[0].f();
    let live = false; for (let i = 0; i < DROPS; i++) {
      const o = this.drops[i]; if (o.t <= 0) { if (this.dp.getW(i)) { this.dp.setW(i, 0); live = true; } continue; } live = true; o.t -= dt; o.v.multiplyScalar(Math.exp(-dt * 0.0022 / o.r)); o.v.y -= 9.8 * dt; const l = o.v.length() * dt; d1.copy(o.v).normalize();
      const h = l > 1e-5 ? this.w.raycast(o.p, d1, l + 0.003) : null; if (h) { this.mark(h.point, h.normal, o.v, o.r * rand(1.5, 2.4)); o.t = 0; this.dp.setW(i, 0); continue; } o.p.addScaledVector(o.v, dt); if (o.p.y < -0.3) o.t = 0; this.dp.setXYZW(i, o.p.x, o.p.y, o.p.z, o.r * 2); this.dv.setXYZ(i, o.v.x, o.v.y, o.v.z); this.dc.setXYZ(i, o.c.x, o.c.y, o.c.z);
    } if (live) this.dp.needsUpdate = this.dv.needsUpdate = this.dc.needsUpdate = true;
    for (const s of this.specks) if (s.w > 0) { if (s.z > 0.03) s.y -= dt * 0.006 * s.w; s.w -= dt * 0.004; }
  }
}
