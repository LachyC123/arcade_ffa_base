// Loads the baked level and answers spatial questions about it.
// Map space is (x, y) with y north; three.js space is (x, up, -y).
import * as THREE from 'three';
import { GLTFLoader } from 'three/addons/loaders/GLTFLoader.js';
import { patch, noiseTexture, SURFACES, DETAILS } from './materials.js';

export const ASSETS = new URL('../assets/', import.meta.url).href;
const HEIGHT = { hall: 8, bay: 5 };
const cubeOrder = [0, 1, 4, 5, 3, 2]; // baked +x,-x,+n,-n,+up,-up -> three +x,-x,+y,-y,+z,-z

export class World {
  constructor(renderer, quality) {
    this.renderer = renderer;
    this.q = quality;
    this.scene = new THREE.Scene();
    this.solids = [];
    this.zones = {};
    this.gltf = new GLTFLoader();
    this.tl = new THREE.TextureLoader();
    this.texCache = new Map();
    this._ray = new THREE.Raycaster();
  }

  tex(name, srgb = false, repeat = true) {
    if (!this.texCache.has(name)) {
      this.texCache.set(name, this.tl.loadAsync(ASSETS + name).then((t) => {
        if (srgb) t.colorSpace = THREE.SRGBColorSpace;
        if (repeat) t.wrapS = t.wrapT = THREE.RepeatWrapping;
        t.anisotropy = this.q.anisotropy;
        return t;
      }));
    }
    return this.texCache.get(name);
  }

  async load(progress) {
    const [meta, bin] = await Promise.all([
      fetch(ASSETS + 'level.json').then((r) => r.json()),
      fetch(ASSETS + 'level.bin').then((r) => r.arrayBuffer()),
    ]);
    this.meta = meta; this.bin = bin;
    progress(0.12, 'STRUCTURE');
    this.setupColliders(meta);
    this.setupNav(meta.nav);
    this.setupProbes(meta.probes);

    const [lmHall, lmRest, sky, mask] = await Promise.all([
      this.tex('lm_hall.webp', false, false), this.tex('lm_rest.webp', false, false),
      this.tex('sky.webp', false, false), this.tex('floormask.webp', false, false),
    ]);
    for (const t of [lmHall, lmRest]) { t.generateMipmaps = false; t.minFilter = THREE.LinearFilter; t.channel = 1; }
    sky.wrapS = THREE.RepeatWrapping;
    this.lm = { hall: lmHall, rest: lmRest };
    this.mask = mask;
    this.noise = noiseTexture();
    progress(0.25, 'LIGHTING');

    this.setupZones(meta.rooms);
    this.setupSun(meta.sun);
    this.setupSky(sky, meta.sky);
    await this.buildMeshes(meta.meshes);
    progress(0.55, 'SURFACES');
    await this.buildProps(meta.props, (k) => progress(0.55 + 0.25 * k, 'PROPS'));
  }

  // ---------------------------------------------------------------- lighting
  setupZones(rooms) {
    for (const [k, [x0, y0, x1, y1]] of Object.entries(rooms)) {
      const h = HEIGHT[k] || 3.2;
      this.zones[k] = {
        name: k, rect: [x0, y0, x1, y1], h, env: null, mats: [],
        boxMin: new THREE.Vector3(x0, 0, -y1), boxMax: new THREE.Vector3(x1, h, -y0),
        pos: new THREE.Vector3((x0 + x1) / 2, Math.min(2.4, h * 0.5), -(y0 + y1) / 2),
      };
    }
  }

  setupSun(dir) {
    const sun = new THREE.DirectionalLight(new THREE.Color(1, 0.92, 0.80), 16);
    const c = new THREE.Vector3(8, 2, -18.5);
    this.sunDir = new THREE.Vector3(...dir);
    sun.position.copy(c).addScaledVector(this.sunDir, 60);
    sun.target.position.copy(c);
    sun.castShadow = true;
    const s = sun.shadow, e = 31;
    s.mapSize.set(this.q.sunShadow, this.q.sunShadow);
    Object.assign(s.camera, { left: -e, right: e, top: e, bottom: -e, near: 8, far: 112 });
    s.bias = -0.0005; s.normalBias = 0.03; s.radius = 1.6;
    s.autoUpdate = false; s.needsUpdate = true;
    this.scene.add(sun, sun.target);
    this.sun = sun;
  }

  setupSky(tex, range) {
    const m = new THREE.ShaderMaterial({
      side: THREE.BackSide, depthWrite: false, toneMapped: false,
      uniforms: { t: { value: tex }, uRange: { value: range } },
      vertexShader: 'varying vec3 d; void main(){ d = position; gl_Position = projectionMatrix * vec4(mat3(viewMatrix) * position, 1.0); gl_Position.z = gl_Position.w * 0.99999; }',
      fragmentShader: `varying vec3 d; uniform sampler2D t; uniform float uRange;
        void main(){ vec3 n = normalize(d); vec2 uv = vec2(atan(n.z, n.x) * 0.15915494 + 0.5, asin(clamp(n.y, -1.0, 1.0)) * 0.31830989 + 0.5);
        gl_FragColor = vec4(pow(textureLod(t, uv, 0.0).rgb, vec3(2.4)) * uRange, 1.0); }`,
    });
    const s = new THREE.Mesh(new THREE.SphereGeometry(10, 32, 16), m);
    s.frustumCulled = false; s.renderOrder = -10;
    this.scene.add(s);
    this.sky = s;
  }

  /** Capture one reflection probe per room once everything static is in place. */
  captureProbes() {
    const r = this.renderer, pm = new THREE.PMREMGenerator(r);
    const tm = r.toneMapping; r.toneMapping = THREE.NoToneMapping;
    const opt = (z) => ({ size: this.q.probeSize, position: z.pos });
    this.skyEnv = pm.fromScene(this.scene, 0, 0.1, 900, { size: 128, position: new THREE.Vector3(40, 12, 20) }).texture;
    const envs = Object.values(this.zones).map((z) => [z, pm.fromScene(this.scene, 0, 0.05, 900, opt(z)).texture]);
    for (const [z, e] of envs) { z.env = e; for (const m of z.mats) { m.envMap = e; m.needsUpdate = true; } }
    r.toneMapping = tm;
    pm.dispose();
  }

  setupProbes(p) {
    this.pg = p;
    this.pd = new Float32Array(this.bin, p.off, p.nx * p.ny * 18);
  }

  /** Bilinear ambient cube at a three.js position, written into 6 Vector3. */
  probeAt(pos, out) {
    const p = this.pg;
    const fx = THREE.MathUtils.clamp((pos.x - p.x0) / p.dx, 0, p.nx - 1.001), fy = THREE.MathUtils.clamp((-pos.z - p.y0) / p.dy, 0, p.ny - 1.001);
    const i = fx | 0, j = fy | 0, tx = fx - i, ty = fy - j, d = this.pd;
    const o = [(j * p.nx + i) * 18, (j * p.nx + i + 1) * 18, ((j + 1) * p.nx + i) * 18, ((j + 1) * p.nx + i + 1) * 18];
    const w = [(1 - tx) * (1 - ty), tx * (1 - ty), (1 - tx) * ty, tx * ty];
    for (let f = 0; f < 6; f++) {
      const s = cubeOrder[f] * 3; let r = 0, g = 0, b = 0;
      for (let k = 0; k < 4; k++) { r += d[o[k] + s] * w[k]; g += d[o[k] + s + 1] * w[k]; b += d[o[k] + s + 2] * w[k]; }
      out[f].set(r, g, b);
    }
    return out;
  }

  zoneAt(pos, last) {
    const x = pos.x, y = -pos.z;
    for (const z of Object.values(this.zones)) { const r = z.rect; if (x >= r[0] && x <= r[2] && y >= r[1] && y <= r[3]) return z; }
    return last || this.zones.hall;
  }

  /** Material for something that moves: lit by the probe grid. */
  dynamic(mat, probe) { return patch(mat, 'probe', { probe }); }

  /** Point a moving material's reflections at the room it is in now. */
  setZone(mat, z) { const u = mat.userData.u; u.uBoxMin.value = z.boxMin; u.uBoxMax.value = z.boxMax; u.uBoxPos.value = z.pos; if (!mat.envMap) mat.needsUpdate = true; mat.envMap = z.env; }

  // ---------------------------------------------------------------- geometry
  geo(m) {
    const g = new THREE.BufferGeometry(), b = this.bin;
    g.setAttribute('position', new THREE.BufferAttribute(new Float32Array(b, m.p, m.nv * 3), 3));
    g.setAttribute('normal', new THREE.BufferAttribute(new Int8Array(b, m.n, m.nv * 4), 4, true));
    g.setAttribute('uv', new THREE.BufferAttribute(new Float32Array(b, m.uv, m.nv * 2), 2));
    if (m.u2 !== undefined) g.setAttribute('uv1', new THREE.BufferAttribute(new Float32Array(b, m.u2, m.nv * 2), 2));
    if (m.col !== undefined) g.setAttribute('bl', new THREE.BufferAttribute(new Uint8Array(b, m.col, m.nv * 4), 4, true));
    g.setIndex(new THREE.BufferAttribute(new Uint32Array(b, m.i, m.ni), 1));
    // int8 normals arrive as vec4; three reads xyz.
    return g;
  }

  async surface(name, mode, zone, lm) {
    const s = SURFACES[name] || SURFACES.reveal, c = s.c || s.a;
    const [a, an, ar, b, bn, br, cd] = await Promise.all([
      this.tex(`tex/${s.a}_d.webp`, true), this.tex(`tex/${s.a}_n.webp`), this.tex(`tex/${s.a}_r.webp`),
      this.tex(`tex/${s.b}_d.webp`, true), this.tex(`tex/${s.b}_n.webp`), this.tex(`tex/${s.b}_r.webp`), this.tex(`tex/${c}_d.webp`, true),
    ]);
    const m = new THREE.MeshStandardMaterial({ map: a, normalMap: an, roughnessMap: ar, roughness: 1, metalness: 0, shadowSide: THREE.DoubleSide });
    m.normalScale.setScalar(s.n || 1);
    if (lm) { m.lightMap = lm; m.lightMapIntensity = 1; }
    const [mx, my, mw, mh] = this.meta.mask;
    patch(m, mode, {
      zone, layers: {
        antiTile: !s.tile, uniforms: {
          tB: { value: b }, tBn: { value: bn }, tBr: { value: br }, tC: { value: cd }, tNoise: { value: this.noise }, tMask: { value: this.mask },
          uScale: { value: new THREE.Vector4(1 / s.sA, 1 / s.sB, 1 / (s.sC || 1), 0) },
          uTintA: { value: s.tA }, uTintB: { value: s.tB }, uTintC: { value: s.tC || s.tA },
          uBlend: { value: new THREE.Vector4(...s.blend) },
          uExtra: { value: new THREE.Vector4(s.band || 0, s.puddle || 0, s.hazard || 0, s.grime ?? 0.8) },
          uMaskRect: { value: new THREE.Vector4(mx, my, mw, mh) },
        },
      },
    });
    zone?.mats.push(m);
    return m;
  }

  async detail(name, zone) {
    const d = DETAILS[name];
    const m = new THREE.MeshStandardMaterial({ color: new THREE.Color(...d.c), roughness: d.r ?? 1, metalness: d.m ?? 0, shadowSide: THREE.DoubleSide });
    if (d.t) {
      [m.map, m.normalMap, m.roughnessMap] = await Promise.all([this.tex(`tex/${d.t}_d.webp`, true), this.tex(`tex/${d.t}_n.webp`), this.tex(`tex/${d.t}_r.webp`)]);
      m.normalScale.setScalar(d.n || 0.8);
      m.userData.uvScale = 1 / d.s;
    }
    if (d.paper) { m.map = this.paper ||= paperTexture(); m.side = THREE.DoubleSide; }
    if (d.e) { m.emissive = new THREE.Color(...d.c); m.emissiveIntensity = d.e; }
    patch(m, 'vertex', { zone });
    if (d.sat !== undefined) {
      const base = m.onBeforeCompile;
      m.onBeforeCompile = (s) => { base(s); s.fragmentShader = s.fragmentShader.replace('#include <map_fragment>', `#include <map_fragment>\n{ float g0 = dot(diffuseColor.rgb, vec3(0.3, 0.59, 0.11)); diffuseColor.rgb = mix(vec3(g0), diffuseColor.rgb, ${d.sat.toFixed(2)}); }`); };
      m.customProgramCacheKey = () => 'vertex|sat' + d.sat;
    }
    zone.mats.push(m);
    return m;
  }

  async buildMeshes(list) {
    await Promise.all(list.map(async (m) => {
      const zone = this.zones[m.zone], g = this.geo(m);
      let mat;
      if (m.k === 'lm') mat = await this.surface(m.mat, 'lightmap', zone, this.lm[m.lm]);
      else if (m.k === 'vl' && !DETAILS[m.mat]) mat = await this.surface(m.mat, 'vertex', zone);
      else if (m.k === 'vl') {
        mat = await this.detail(m.mat, zone);
        const s = mat.userData.uvScale;
        if (s) { const uv = g.attributes.uv.array; for (let i = 0; i < uv.length; i++) uv[i] *= s; }
      } else if (m.k === 'glass') mat = this.glass();
      else { mat = await this.surface(m.mat, 'env', null); (this.extMats ||= []).push(mat); }
      const mesh = new THREE.Mesh(g, mat);
      mesh.name = `${m.zone}/${m.mat}`;
      mesh.userData.surface = m.mat;
      const small = ['paper', 'cable', 'tilechip', 'tube_on', 'tube_off'].includes(m.mat);
      mesh.castShadow = m.k !== 'glass' && !small && m.mat !== 'ground';
      mesh.receiveShadow = m.k !== 'glass';
      mesh.matrixAutoUpdate = false;
      this.scene.add(mesh);
      if (m.k === 'glass') { mesh.renderOrder = 5; this.glassMesh = mesh; } else if (!small) this.solids.push(mesh);
    }));
  }

  glass() {
    return new THREE.ShaderMaterial({
      transparent: true, depthWrite: false, side: THREE.DoubleSide, toneMapped: false,
      uniforms: { tNoise: { value: this.noise }, uSun: { value: this.sunDir } },
      vertexShader: 'varying vec3 w; varying vec3 vN; void main(){ vec4 p = modelMatrix * vec4(position, 1.0); w = p.xyz; vN = normal; gl_Position = projectionMatrix * viewMatrix * p; }',
      fragmentShader: `varying vec3 w; varying vec3 vN; uniform sampler2D tNoise; uniform vec3 uSun;
        void main(){ vec2 p = vec2(w.x + w.z, w.y); vec4 a = texture2D(tNoise, p * 0.45), b = texture2D(tNoise, vec2(p.x * 2.3, p.y * 0.21));
        float pane = texture2D(tNoise, floor(p * vec2(1.39, 1.35)) * 0.173).b;
        float dirt = clamp(a.r * 0.75 + b.g * 0.45 - 0.38 + pane * 0.35, 0.06, 0.92);
        vec3 v = normalize(w - cameraPosition); float fwd = pow(max(dot(v, uSun), 0.0), 6.0);
        gl_FragColor = vec4(mix(vec3(0.62, 0.68, 0.66), vec3(1.0, 0.94, 0.82), fwd) * (0.75 + 3.2 * fwd), dirt * 0.82); }`,
    });
  }

  async buildProps(list, progress) {
    const names = [...new Set(list.map((p) => p.n))];
    let done = 0;
    const lib = Object.fromEntries(await Promise.all(names.map(async (n) => {
      const g = await this.gltf.loadAsync(`${ASSETS}props/${n}.glb`);
      progress(++done / names.length);
      g.scene.updateMatrixWorld(true);
      // Blender lists objects by name; reproduce that order so baked colours line up.
      const units = [];
      g.scene.traverse((o) => { if (o.isMesh && !(o.parent && o.parent.userData.unit)) units.push(o); if (o.isGroup && o.children.length && o.children.every((c) => c.isMesh)) o.userData.unit = true; });
      const key = (o) => (o.parent?.userData.unit ? o.parent.name : o.name);
      units.sort((a, b) => (key(a) < key(b) ? -1 : key(a) > key(b) ? 1 : 0));
      return [n, units];
    })));
    const mats = new Map(), M = new THREE.Matrix4(), chk = new THREE.Vector3();
    let bad = 0;
    this.props = [];
    for (const p of list) {
      const units = lib[p.n], zone = this.zones[p.zone];
      const q = new THREE.Quaternion().setFromAxisAngle(new THREE.Vector3(0, 1, 0), p.r * Math.PI / 180).multiply(new THREE.Quaternion().setFromAxisAngle(new THREE.Vector3(1, 0, 0), p.t * Math.PI / 180));
      M.compose(new THREE.Vector3(...p.p), q, new THREE.Vector3(p.s, p.s, p.s));
      const total = units.reduce((s, u) => s + u.geometry.attributes.position.count, 0);
      let off = 0;
      for (const u of units) {
        const n = u.geometry.attributes.position.count, g = new THREE.BufferGeometry();
        for (const [k, a] of Object.entries(u.geometry.attributes)) if (k !== 'tangent' && !k.startsWith('color')) g.setAttribute(k, a);
        g.setIndex(u.geometry.index);
        if (total === p.nv) g.setAttribute('bl', new THREE.BufferAttribute(new Uint8Array(this.bin, p.col + off * 4, n * 4), 4, true));
        const key = u.material.uuid + p.zone;
        if (!mats.has(key)) {
          const m = u.material.clone(); m.shadowSide = THREE.DoubleSide;
          if (m.transparent) { m.transparent = false; m.alphaTest = 0.45; m.side = THREE.DoubleSide; }
          patch(m, 'vertex', { zone }); zone.mats.push(m); mats.set(key, m);
        }
        const mesh = new THREE.Mesh(g, mats.get(key));
        mesh.matrixAutoUpdate = false; mesh.matrix.multiplyMatrices(M, u.matrixWorld); mesh.matrixWorldNeedsUpdate = true;
        mesh.castShadow = mesh.receiveShadow = true;
        mesh.userData.surface = 'prop'; mesh.userData.prop = p.n;
        off += n;
        if (off === total) { chk.fromBufferAttribute(g.attributes.position, n - 1).applyMatrix4(mesh.matrix); if (total !== p.nv || chk.distanceTo(new THREE.Vector3(...p.chk)) > 0.02) bad++; }
        this.scene.add(mesh); this.solids.push(mesh);
      }
      this.props.push(p);
    }
    if (bad) console.warn(`baked prop lighting mismatch on ${bad}/${list.length} props`);
    this.propMismatch = bad;
  }

  // ---------------------------------------------------------------- collision
  setupColliders(meta) {
    this.boxes = meta.colliders.map((c) => (c[c.length - 1] === 0
      ? { x: (c[0] + c[3]) / 2, y: (c[1] + c[4]) / 2, hx: (c[3] - c[0]) / 2, hy: (c[4] - c[1]) / 2, c: 1, s: 0, z0: c[2], z1: c[5] }
      : { x: c[0], y: c[1], hx: c[2], hy: c[3], c: Math.cos(c[4]), s: Math.sin(c[4]), z0: c[5], z1: c[6] }));
    this.grid = new Map();
    this.boxes.forEach((b) => {
      const r = Math.hypot(b.hx, b.hy) + 0.8;
      const ex = Math.min(r, Math.abs(b.c) * b.hx + Math.abs(b.s) * b.hy + 0.8), ey = Math.min(r, Math.abs(b.s) * b.hx + Math.abs(b.c) * b.hy + 0.8);
      for (let i = Math.floor((b.x - ex) / 2); i <= Math.floor((b.x + ex) / 2); i++)
        for (let j = Math.floor((b.y - ey) / 2); j <= Math.floor((b.y + ey) / 2); j++) {
          const k = i * 1000 + j; if (!this.grid.has(k)) this.grid.set(k, []); this.grid.get(k).push(b);
        }
    });
  }

  /** Push a vertical capsule out of the level. Mutates pos (three.js space). */
  resolve(pos, r, low = 0.3, high = 1.6) {
    let hit = false;
    for (let it = 0; it < 3; it++) {
      const x = pos.x, y = -pos.z, list = this.grid.get(Math.floor(x / 2) * 1000 + Math.floor(y / 2));
      if (!list) return hit;
      let moved = false;
      for (const b of list) {
        if (b.z1 < low || b.z0 > high) continue;
        const dx = pos.x - b.x, dy = -pos.z - b.y, u = dx * b.c + dy * b.s, v = -dx * b.s + dy * b.c;
        const cu = Math.max(-b.hx, Math.min(b.hx, u)), cv = Math.max(-b.hy, Math.min(b.hy, v));
        let nu = u - cu, nv = v - cv, d = Math.hypot(nu, nv);
        if (d >= r) continue;
        let push;
        if (d > 1e-6) { nu /= d; nv /= d; push = r - d; } else {
          const px = b.hx - Math.abs(u), py = b.hy - Math.abs(v);
          if (px < py) { nu = Math.sign(u) || 1; nv = 0; push = px + r; } else { nu = 0; nv = Math.sign(v) || 1; push = py + r; }
        }
        pos.x += (nu * b.c - nv * b.s) * push; pos.z -= (nu * b.s + nv * b.c) * push;
        moved = hit = true;
      }
      if (!moved) break;
    }
    return hit;
  }

  /** True if nothing solid lies between two points. */
  clear(a, b, pad = 0) {
    const ax = a.x, ay = -a.z, az = a.y, dx = b.x - a.x, dy = -b.z - ay, dz = b.y - a.y;
    for (const o of this.boxes) {
      const px = ax - o.x, py = ay - o.y;
      const u = px * o.c + py * o.s, v = -px * o.s + py * o.c, du = dx * o.c + dy * o.s, dv = -dx * o.s + dy * o.c;
      let t0 = 0, t1 = 1, ok = true;
      for (const [p, d, lo, hi] of [[u, du, -o.hx - pad, o.hx + pad], [v, dv, -o.hy - pad, o.hy + pad], [az, dz, o.z0, o.z1]]) {
        if (Math.abs(d) < 1e-9) { if (p < lo || p > hi) { ok = false; break; } continue; }
        let a0 = (lo - p) / d, a1 = (hi - p) / d; if (a0 > a1) [a0, a1] = [a1, a0];
        t0 = Math.max(t0, a0); t1 = Math.min(t1, a1);
        if (t0 > t1) { ok = false; break; }
      }
      if (ok) return false;
    }
    return true;
  }

  raycast(origin, dir, far = 80) {
    this._ray.set(origin, dir); this._ray.far = far;
    return this._ray.intersectObjects(this.solids, false)[0] || null;
  }

  // ---------------------------------------------------------------- navigation
  setupNav(n) {
    const raw = atob(n.b), N = n.nx * n.ny, g = new Uint8Array(N);
    for (let i = 0; i < N; i++) g[i] = (raw.charCodeAt(i >> 3) >> (7 - (i & 7))) & 1;
    this.nav = { ...n, g, cost: new Float32Array(N), from: new Int32Array(N), stamp: new Uint32Array(N), closed: new Uint32Array(N), id: 0 };
    // Keep paths off the walls a little.
    const near = (this.nav.near = new Uint8Array(N));
    for (let j = 1; j < n.ny - 1; j++) for (let i = 1; i < n.nx - 1; i++) { const k = j * n.nx + i; if (g[k] && !(g[k - 1] && g[k + 1] && g[k - n.nx] && g[k + n.nx])) near[k] = 1; }
  }
  cell(x, z) { const n = this.nav; return [Math.floor((x - n.x0) / n.c), Math.floor((-z - n.y0) / n.c)]; }
  walkable(x, z) { const n = this.nav, [i, j] = this.cell(x, z); return i >= 0 && j >= 0 && i < n.nx && j < n.ny && n.g[j * n.nx + i] === 1; }
  nearestCell(x, z) {
    const n = this.nav, [ci, cj] = this.cell(x, z);
    for (let r = 0; r < 14; r++) for (let j = -r; j <= r; j++) for (let i = -r; i <= r; i++) {
      if (Math.max(Math.abs(i), Math.abs(j)) !== r) continue;
      const a = ci + i, b = cj + j; if (a >= 0 && b >= 0 && a < n.nx && b < n.ny && n.g[b * n.nx + a]) return b * n.nx + a;
    }
    return -1;
  }
  randomPoint(rect, rnd = Math.random) {
    for (let k = 0; k < 60; k++) { const x = rect[0] + rnd() * (rect[2] - rect[0]), y = rect[1] + rnd() * (rect[3] - rect[1]); if (this.walkable(x, -y)) return new THREE.Vector3(x, 0, -y); }
    return new THREE.Vector3((rect[0] + rect[2]) / 2, 0, -(rect[1] + rect[3]) / 2);
  }
  lineWalkable(a, b) {
    const d = Math.hypot(b.x - a.x, b.z - a.z), s = Math.ceil(d / 0.12);
    for (let i = 0; i <= s; i++) if (!this.walkable(a.x + (b.x - a.x) * i / s, a.z + (b.z - a.z) * i / s)) return false;
    return true;
  }
  path(from, to) {
    const n = this.nav, s = this.nearestCell(from.x, from.z), e = this.nearestCell(to.x, to.z);
    if (s < 0 || e < 0) return null;
    const id = ++n.id, ex = e % n.nx, ey = (e / n.nx) | 0, heap = [[0, s]];
    const h = (k) => { const dx = Math.abs((k % n.nx) - ex), dy = Math.abs(((k / n.nx) | 0) - ey); return dx + dy - 0.586 * Math.min(dx, dy); };
    n.cost[s] = 0; n.stamp[s] = id; n.from[s] = -1;
    const push = (f, k) => { let i = heap.length; heap.push([f, k]); while (i) { const p = (i - 1) >> 1; if (heap[p][0] <= f) break; heap[i] = heap[p]; i = p; } heap[i] = [f, k]; };
    const pop = () => { const top = heap[0], last = heap.pop(); if (heap.length) { let i = 0; for (;;) { let c = 2 * i + 1; if (c >= heap.length) break; if (c + 1 < heap.length && heap[c + 1][0] < heap[c][0]) c++; if (heap[c][0] >= last[0]) break; heap[i] = heap[c]; i = c; } heap[i] = last; } return top[1]; };
    let found = false, guard = 0;
    while (heap.length && guard++ < 30000) {
      const k = pop(); if (n.closed[k] === id) continue; n.closed[k] = id;
      if (k === e) { found = true; break; }
      for (let j = -1; j <= 1; j++) for (let i = -1; i <= 1; i++) {
        if (!i && !j) continue;
        const q = k + j * n.nx + i; if (!n.g[q] || n.closed[q] === id) continue;
        if (i && j && (!n.g[k + i] || !n.g[k + j * n.nx])) continue;
        const c = n.cost[k] + (i && j ? 1.414 : 1) * (n.near[q] ? 1.7 : 1);
        if (n.stamp[q] !== id || c < n.cost[q]) { n.cost[q] = c; n.stamp[q] = id; n.from[q] = k; push(c + h(q), q); }
      }
    }
    if (!found) return null;
    const pts = [];
    for (let k = e; k >= 0; k = n.from[k]) pts.push(new THREE.Vector3(n.x0 + (k % n.nx + 0.5) * n.c, 0, -(n.y0 + (((k / n.nx) | 0) + 0.5) * n.c)));
    pts.reverse();
    const out = [pts[0]]; let a = 0;
    while (a < pts.length - 1) { let b = Math.min(pts.length - 1, a + 40); while (b > a + 1 && !this.lineWalkable(pts[a], pts[b])) b--; out.push(pts[b]); a = b; }
    return out;
  }
}

function paperTexture() {
  const c = document.createElement('canvas'); c.width = 512; c.height = 720; const g = c.getContext('2d');
  let s = 9; const r = () => ((s = (s * 16807) % 2147483647) / 2147483647);
  g.fillStyle = '#e8e3d4'; g.fillRect(0, 0, 512, 720);
  for (let q = 0; q < 4; q++) {
    const x = (q % 2) * 256, y = (q >> 1) * 360;
    g.fillStyle = `rgba(120,90,50,${0.06 + r() * 0.1})`; g.beginPath(); g.ellipse(x + r() * 256, y + r() * 360, 70, 50, r() * 3, 0, 7); g.fill();
    g.fillStyle = '#3a3a3a'; g.fillRect(x + 26, y + 28, 90 + r() * 60, 9);
    if (q === 2) { g.strokeStyle = '#555'; for (let i = 0; i < 9; i++) g.strokeRect(x + 26, y + 70 + i * 26, 200, 26); for (let i = 1; i < 4; i++) g.strokeRect(x + 26, y + 70, 50 * i, 234); }
    else for (let i = 0; i < 22; i++) { if (r() < 0.14) continue; let u = x + 26; while (u < x + 226) { const w = 5 + r() * 22; g.fillStyle = 'rgba(50,50,55,0.72)'; g.fillRect(u, y + 58 + i * 12, Math.min(w, x + 228 - u), 4); u += w + 5; } }
  }
  const t = new THREE.CanvasTexture(c); t.colorSpace = THREE.SRGBColorSpace; t.anisotropy = 4; return t;
}
