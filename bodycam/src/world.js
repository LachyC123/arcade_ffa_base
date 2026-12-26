// Loads the baked level and answers spatial questions about it.
// Map space is (x, y) with y north; three.js space is (x, up, -y).
import * as THREE from 'three';
import { LOOSE } from './loose.js';
import { unhinge } from './doors.js';
import { Rays } from './rays.js';
import { GLTFLoader } from 'three/addons/loaders/GLTFLoader.js';
import { patch, noiseTexture, softShadows, SURFACES, DETAILS } from './materials.js';
import { again, read } from './util.js';

const swing = new THREE.Matrix4(), hang = new THREE.Matrix4(), tilt = new THREE.Euler();
export const ASSETS = new URL('../assets/', import.meta.url).href;
const HEIGHT = { hall: 8, bay: 5 };
// Largest surface error, in metres, of each lighter index list written by the asset step.
// Door and shutter openings: x0, y0, x1, y1 of the strip of floor under the wall.
const SILLS = [[-2.25, -0.27, -0.8, 0.02], [2.6, -0.27, 4.3, 0.02], [-7.45, 15.98, -5.8, 16.27], [-5.2, 24.98, -4, 25.27], [-2.05, 33.98, -0.85, 34.27], [4.3, 33.98, 5.65, 34.27], [15.85, 33.98, 20.1, 34.27], [-3.02, 3.4, -2.73, 4.55], [-3.02, 11.45, -2.73, 12.6], [-3.02, 19.9, -2.73, 21.1], [-3.02, 28.4, -2.73, 29.55], [-0.27, 5.35, 0.02, 6.7], [-0.27, 18.4, 0.02, 19.65], [-0.27, 28.25, 0.02, 30.25], [9.98, 38.2, 10.27, 39.55]];
const PROP_ERR = [0, 0.0024, 0.010, 0.035], BODY_ERR = [0, 0.0028, 0.012];
const cubeOrder = [0, 1, 4, 5, 3, 2]; // baked +x,-x,+n,-n,+up,-up -> three +x,-x,+y,-y,+z,-z

export class World {
  constructor(renderer, quality) {
    this.renderer = renderer;
    this.q = quality;
    if (quality.shadowTaps > 5 && !softShadows(quality.shadowTaps)) console.warn('shadow filter unchanged');
    this.scene = new THREE.Scene();
    this.solids = [];
    this.zones = {};
    this.gltf = new GLTFLoader();
    this.tl = new THREE.TextureLoader();
    this.texCache = new Map();
  }

  tex(name, srgb = false, repeat = true) {
    if (!this.texCache.has(name)) {
      this.texCache.set(name, again(() => this.tl.loadAsync(ASSETS + name), name).then((t) => {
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
      read(ASSETS + 'level.json', 'json'),
      read(ASSETS + 'level.bin', 'arrayBuffer'),
    ]);
    this.meta = meta; this.bin = bin;
    progress(0.12, 'STRUCTURE');
    this.setupColliders(meta);
    this.setupNav(meta.nav);
    this.setupProbes(meta.probes);

    const [lmHall, lmRest, sky, mask, paint] = await Promise.all([
      this.tex('lm_hall.webp', false, false), this.tex('lm_rest.webp', false, false),
      this.tex('sky.webp', false, false), this.tex('floormask.webp', false, false), this.tex('floorpaint.webp', false, false),
    ]);
    for (const t of [lmHall, lmRest]) { t.generateMipmaps = false; t.minFilter = THREE.LinearFilter; t.channel = 1; }
    sky.wrapS = THREE.RepeatWrapping;
    this.lm = { hall: lmHall, rest: lmRest };
    this.mask = mask; this.paint = paint;
    { const i = mask.image, c = document.createElement('canvas'); c.width = i.width; c.height = i.height; const g = c.getContext('2d', { willReadFrequently: true }); g.drawImage(i, 0, 0); const d = g.getImageData(0, 0, i.width, i.height).data; this.wet = { w: i.width, h: i.height, d: new Uint8Array(i.width * i.height).map((_, k) => d[k * 4 + 1]) }; }
    this.noise = noiseTexture();
    progress(0.25, 'LIGHTING');

    this.setupZones(meta.rooms);
    this.setupSun(meta.sun);
    this.setupSky(sky, meta.sky);
    await this.buildMeshes(meta.meshes);
    progress(0.55, 'SURFACES');
    await this.buildProps(meta.props, (k) => progress(0.55 + 0.25 * k, 'PROPS'));
    this.leaves = unhinge(this); this.shadowCasters(); this.sills(); this.rays = new Rays(this.solids.filter((m) => !m.userData.loose)); // what can move is asked separately
  }

  // ---------------------------------------------------------------- detail levels
  /** Reads the lighter index lists made for a folder of models: name -> unit -> [Uint16Array]. */
  async lods(dir) {
    const [head, bin] = await Promise.all([read(`${ASSETS}${dir}/lod.json`, 'json'), read(`${ASSETS}${dir}/lod.bin`, 'arrayBuffer')]); let off = 0;
    return Object.fromEntries(Object.entries(head).map(([n, units]) => [n, units.map((l) => l.map((c) => { const a = new Uint16Array(bin, off, c); off += c * 2; return a; }))]));
  }
  /** Puts every detail level behind the full one in a single index buffer. Returns [[start, count], ...]. */
  stack(geometry, levels) {
    const full = geometry.index.array, all = [full, ...levels], total = all.reduce((n, a) => n + a.length, 0), big = geometry.attributes.position.count > 65535 ? new Uint32Array(total) : new Uint16Array(total), out = []; let off = 0;
    for (const a of all) { big.set(a, off); out.push([off, a.length]); off += a.length; }
    for (let i = 1; i < out.length; i++) if (!out[i][1]) out[i] = out[i - 1]; geometry.setIndex(new THREE.BufferAttribute(big, 1)); geometry.setDrawRange(...out[0]); return out;
  }
  /** Coarsest level whose error stays under about a pixel from here. */
  level(ranges, errs, camera, centre, radius, scale = 1) {
    const e = camera.matrixWorld.elements, d = Math.max(0.2, Math.hypot(e[12] - centre.x, e[13] - centre.y, e[14] - centre.z) - radius), ok = d / ((this.pxHeight || 720) * 0.5 * camera.projectionMatrix.elements[5]) * (this.q.lod || 1); let k = ranges.length - 1;
    while (k > 0 && errs[k] * scale > ok) k--; return ranges[k];
  }
  /** One plain caster per room replaces hundreds of separate shadow draws. */
  shadowCasters() {
    const by = new Map(), v = new THREE.Vector3();
    for (const m of this.solids) {
      if (!m.castShadow || m.material.alphaTest > 0) continue; m.castShadow = false; const z = m.userData.zone || 'ext', g = m.geometry, P = g.attributes.position, L = m.userData.lod, [s, n] = L ? L[Math.min(2, L.length - 1)] : [0, g.index.count]; if (!by.has(z)) by.set(z, { p: [], i: [], n: 0 });
      const o = by.get(z), map = new Map(), idx = g.index.array; if (m.userData.loose) m.userData.cast = { o, s: o.i.length, n }; m.updateMatrix && m.matrixAutoUpdate && m.updateMatrix();
      for (let k = s; k < s + n; k++) { let t = map.get(idx[k]); if (t === undefined) { t = o.n++; map.set(idx[k], t); v.fromBufferAttribute(P, idx[k]).applyMatrix4(m.matrix); o.p.push(v.x, v.y, v.z); } o.i.push(t); }
    }
    const mat = new THREE.MeshBasicMaterial({ shadowSide: THREE.DoubleSide, colorWrite: false, depthWrite: false }); this.casters = [];
    for (const [z, o] of by) {
      const g = (o.g = new THREE.BufferGeometry()); g.setAttribute('position', new THREE.Float32BufferAttribute(o.p, 3)); g.setIndex(new THREE.BufferAttribute(new Uint32Array(o.i), 1)); g.computeBoundingSphere(); g.setDrawRange(0, 0);
      const c = new THREE.Mesh(g, mat); c.name = 'shadow/' + z; c.matrixAutoUpdate = false; c.castShadow = true; c.onBeforeShadow = () => g.setDrawRange(0, Infinity); c.onAfterShadow = () => g.setDrawRange(0, 0); this.scene.add(c); this.casters.push(c);
    }
  }

  /** A prop on the move throws its own shadow and is taken out of the room's. `on` false puts it back. */
  castAlone(m, on) {
    const C = m.userData.cast; if (!C || !!C.kept === on) return; const I = C.o.g.index, A = I.array; if (on) { C.kept = A.slice(C.s, C.s + C.n); A.fill(0, C.s, C.s + C.n); } else { A.set(C.kept, C.s); C.kept = null; } I.addUpdateRange(C.s, C.n); I.needsUpdate = true; m.castShadow = on;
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

  /** Detail levels for a skinned character. Clones share geometry, so the level is set right before each draw. */
  bodyLod(mesh, ranges, at) { const g = mesh.geometry, lo = ranges[ranges.length - 1]; mesh.onBeforeRender = (r, s, cam) => g.setDrawRange(...this.level(ranges, BODY_ERR, cam, at, 1.1)); mesh.onBeforeShadow = () => g.setDrawRange(...lo); }

  /** Material for something that moves: lit by the probe grid. */
  dynamic(mat, probe, wear = null) { return patch(mat, 'probe', { probe, wear, noise: this.noise }); }

  /** Worn steel plates in the doorways, where the floors of two rooms meet under the wall. */
  sills() {
    // Under the floors it is dark, so no daylight comes up through the joints.
    const R = Object.values(this.zones).filter((z) => z.name !== 'ext' && z.boxMin.x > -100), under = new THREE.InstancedMesh(new THREE.PlaneGeometry(1, 1).rotateX(-Math.PI / 2), new THREE.MeshBasicMaterial({ color: 0x040404 }), R.length), M4 = new THREE.Matrix4(); R.forEach((z, i) => under.setMatrixAt(i, M4.makeScale(z.boxMax.x - z.boxMin.x + 0.36, 1, z.boxMax.z - z.boxMin.z + 0.36).setPosition((z.boxMin.x + z.boxMax.x) / 2, -0.05, (z.boxMin.z + z.boxMax.z) / 2))); under.frustumCulled = false; this.scene.add(under);
    const c = document.createElement('canvas'); c.width = 256; c.height = 64; const g = c.getContext('2d'); g.fillStyle = '#5a554d'; g.fillRect(0, 0, 256, 64); for (let i = 0; i < 1400; i++) { const v = 40 + Math.random() * 90; g.fillStyle = `rgba(${v},${v * 0.93},${v * 0.84},${Math.random() * 0.32})`; g.fillRect(Math.random() * 256, Math.random() * 64, 1 + Math.random() * 16, 1 + Math.random() * 1.6); } g.fillStyle = 'rgba(20,18,16,.75)'; g.fillRect(0, 0, 256, 3); g.fillRect(0, 61, 256, 3);
    const map = new THREE.CanvasTexture(c); map.colorSpace = THREE.SRGBColorSpace; map.anisotropy = 8; map.wrapS = THREE.RepeatWrapping;
    for (let [x0, y0, x1, y1] of SILLS) {
      if (x1 - x0 > y1 - y0) { x0 -= 0.5; x1 += 0.5; } else { y0 -= 0.5; y1 += 0.5; } // on under the wall, so no light gets through beside the frame
      const w = x1 - x0, d = y1 - y0, along = w > d, L = Math.max(w, d), geo = new THREE.PlaneGeometry(L, Math.min(w, d)).rotateX(-Math.PI / 2), uv = geo.attributes.uv; for (let i = 0; i < 4; i++) uv.setX(i, uv.getX(i) * L * 0.9); if (!along) geo.rotateY(Math.PI / 2); const p = new THREE.Vector3((x0 + x1) / 2, 0.003, -(y0 + y1) / 2), probe = Array.from({ length: 6 }, () => new THREE.Vector3()), m = this.dynamic(new THREE.MeshStandardMaterial({ map, roughness: 0.62, metalness: 0.35 }), probe, 'DUSTY'); this.probeAt(p.clone().setY(0.35), probe); this.setZone(m, this.zoneAt(p));
      const o = new THREE.Mesh(geo, m); o.position.copy(p); o.receiveShadow = true; this.scene.add(o);
    }
  }

  /** Point a moving material's reflections at the room it is in now. */
  setZone(mat, z) { const u = mat.userData.u; u.uBoxMin.value = z.boxMin; u.uBoxMax.value = z.boxMax; u.uBoxPos.value = z.pos; if (!mat.envMap) mat.needsUpdate = true; mat.envMap = z.env; }

  // ---------------------------------------------------------------- geometry
  geo(m) {
    const g = new THREE.BufferGeometry(), b = this.bin, n = m.nv, put = (k, a, s, norm) => g.setAttribute(k, new THREE.BufferAttribute(a, s, norm));
    // Small parts are stored as whole numbers between the ends of their own box.
    const open = (off, s, q) => { const a = new Uint16Array(b, off, n * s), o = new Float32Array(n * s), k = q[s]; for (let i = 0; i < a.length; i++) o[i] = a[i] * k + q[i % s]; return o; };
    put('position', m.ps ? open(m.p, 3, m.ps) : new Float32Array(b, m.p, n * 3), 3);
    if (m.ps) { const a = new Int8Array(b, m.n, n * 3), o = new Int8Array(n * 4); for (let i = 0; i < n; i++) { o[i * 4] = a[i * 3]; o[i * 4 + 1] = a[i * 3 + 1]; o[i * 4 + 2] = a[i * 3 + 2]; } put('normal', o, 4, true); } else put('normal', new Int8Array(b, m.n, n * 4), 4, true); // three reads xyz
    put('uv', m.us ? open(m.uv, 2, m.us) : new Float32Array(b, m.uv, n * 2), 2);
    if (m.u2 !== undefined) put('uv1', new Float32Array(b, m.u2, n * 2), 2);
    if (m.col !== undefined) put('bl', new Uint8Array(b, m.col, n * 4), 4, true);
    g.setIndex(new THREE.BufferAttribute(m.w === 2 ? new Uint16Array(b, m.i, m.ni) : new Uint32Array(b, m.i, m.ni), 1));
    return g;
  }

  /** One picture that holds a surface's bumps (red, green) and its roughness (blue). Graphics cards only promise 16 pictures per surface. */
  packed(bump, rough) {
    const key = `${bump.uuid}|${rough.uuid}`, done = (this.packs ||= new Map()); if (done.has(key)) return done.get(key);
    const { width: w, height: h } = bump.image, r = this.renderer, rt = new THREE.WebGLRenderTarget(w, h, { depthBuffer: false, generateMipmaps: true, minFilter: THREE.LinearMipmapLinearFilter, magFilter: THREE.LinearFilter, wrapS: THREE.RepeatWrapping, wrapT: THREE.RepeatWrapping, anisotropy: this.q.anisotropy });
    const m = new THREE.ShaderMaterial({ depthTest: false, depthWrite: false, uniforms: { a: { value: bump }, b: { value: rough } }, vertexShader: 'varying vec2 u; void main() { u = uv; gl_Position = vec4(position.xy, 0.0, 1.0); }', fragmentShader: 'uniform sampler2D a, b; varying vec2 u; void main() { gl_FragColor = vec4(textureLod(a, u, 0.0).xy, textureLod(b, u, 0.0).g, 1.0); }' });
    const quad = new THREE.Mesh(new THREE.PlaneGeometry(2, 2), m), was = r.getRenderTarget(); quad.frustumCulled = false; r.setRenderTarget(rt); r.render(quad, new THREE.Camera()); r.setRenderTarget(was);
    m.dispose(); quad.geometry.dispose(); bump.dispose(); rough.dispose(); done.set(key, rt.texture); return rt.texture;
  }

  async surface(name, mode, zone, lm) {
    const s = SURFACES[name] || SURFACES.reveal, c = s.c || s.a;
    const [a, an, ar, b, bn, br, cd] = await Promise.all([
      this.tex(`tex/${s.a}_d.webp`, true), this.tex(`tex/${s.a}_n.webp`), this.tex(`tex/${s.a}_r.webp`),
      this.tex(`tex/${s.b}_d.webp`, true), this.tex(`tex/${s.b}_n.webp`), this.tex(`tex/${s.b}_r.webp`), this.tex(`tex/${c}_d.webp`, true),
    ]);
    const m = new THREE.MeshStandardMaterial({ map: a, normalMap: this.packed(an, ar), roughness: 1, metalness: 0, shadowSide: THREE.DoubleSide });
    m.normalScale.setScalar(s.n || 1);
    if (lm) { m.lightMap = lm; m.lightMapIntensity = 1; }
    const [mx, my, mw, mh] = this.meta.mask;
    patch(m, mode, {
      zone, layers: {
        antiTile: !s.tile, joints: s.joints, uniforms: {
          tB: { value: b }, tBn: { value: this.packed(bn, br) }, tC: { value: cd }, tNoise: { value: this.noise }, tMask: { value: this.mask }, tPaint: { value: this.paint },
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
    if (d.atlas) { m.map = await this.tex('signs.webp', true, false); if (d.over) { m.transparent = true; m.depthWrite = false; m.polygonOffset = true; m.polygonOffsetFactor = m.polygonOffsetUnits = -2; } else m.alphaTest = 0.5; }
    if (d.e) { m.emissive = new THREE.Color(...d.c); m.emissiveIntensity = d.e; }
    patch(m, 'vertex', { zone, noise: this.noise, chip: d.chip, wear: d.chip || d.atlas ? 'DUSTY' : null });
    tone(m, d, 'vertex');
    zone.mats.push(m);
    return m;
  }

  /** The same painted metal on a piece that has come off the wall: lit by the probe grid instead of by what was baked into it. */
  moving(mesh, probe) {
    const o = mesh.material, d = DETAILS[mesh.userData.surface], m = new THREE.MeshStandardMaterial({ color: o.color, roughness: o.roughness, metalness: o.metalness, map: o.map, normalMap: o.normalMap, roughnessMap: o.roughnessMap, shadowSide: THREE.DoubleSide });
    m.normalScale.copy(o.normalScale); patch(m, 'probe', { probe, noise: this.noise, chip: d.chip, wear: 'DUSTY' }); m.defines.MOVES = ''; return tone(m, d, 'probe');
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
      mesh.userData.surface = m.mat; mesh.userData.zone = m.zone;
      const small = ['paper', 'cable', 'tilechip', 'tube_on', 'tube_off', 'sign', 'stencil', 'bake', 'plate', 'red', 'grn', 'blk'].includes(m.mat);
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
    const names = [...new Set(list.map((p) => p.n))], lods = this.lods('props');
    let done = 0;
    const lib = Object.fromEntries(await Promise.all(names.map(async (n) => {
      const g = await again(() => this.gltf.loadAsync(`${ASSETS}props/${n}.glb`), `${n}.glb`);
      progress(++done / names.length);
      g.scene.updateMatrixWorld(true);
      // Blender lists objects by name; reproduce that order so baked colours line up.
      const units = [];
      g.scene.traverse((o) => { if (o.isMesh) units.push(o); else if (o !== g.scene && o.children.length && o.children.every((c) => c.isMesh)) o.userData.unit = true; }); // a group of meshes is one object with several materials
      const key = (o) => (o.parent?.userData.unit ? o.parent.name : o.name);
      units.sort((a, b) => (key(a) < key(b) ? -1 : key(a) > key(b) ? 1 : 0));
      return [n, units];
    })));
    this.lib = lib; const light = await lods; for (const n of names) lib[n].forEach((u, i) => { u.userData.lod = this.stack(u.geometry, light[n][i]); });
    const mats = new Map(), M = new THREE.Matrix4(), chk = new THREE.Vector3();
    let bad = 0, odd = "";
    this.props = []; this.hung = []; this.movable = [];
    for (const p of list) {
      const units = lib[p.n], zone = this.zones[p.zone];
      const q = new THREE.Quaternion().setFromAxisAngle(new THREE.Vector3(0, 1, 0), p.r * Math.PI / 180).multiply(new THREE.Quaternion().setFromAxisAngle(new THREE.Vector3(1, 0, 0), p.t * Math.PI / 180));
      M.compose(new THREE.Vector3(...p.p), q, new THREE.Vector3(p.s, p.s, p.s));
      const total = units.reduce((s, u) => s + u.geometry.attributes.position.count, 0);
      let off = 0; const own = LOOSE[p.n] ? { name: p.n, meshes: [], rot: q } : null; if (own) this.movable.push(own);
      for (const u of units) {
        const n = u.geometry.attributes.position.count, g = new THREE.BufferGeometry();
        for (const [k, a] of Object.entries(u.geometry.attributes)) if (k !== 'tangent' && !k.startsWith('color')) g.setAttribute(k, a);
        g.setIndex(u.geometry.index);
        if (total === p.nv) { const c = new Uint8Array(this.bin, p.col + off * 3, n * 3), o = new Uint8Array(n * 4); for (let i = 0; i < n; i++) { o[i * 4] = c[i * 3]; o[i * 4 + 1] = c[i * 3 + 1]; o[i * 4 + 2] = c[i * 3 + 2]; } g.setAttribute('bl', new THREE.BufferAttribute(o, 4, true)); }
        const key = u.material.uuid + p.zone;
        if (!mats.has(key)) {
          const m = u.material.clone(); m.shadowSide = THREE.DoubleSide;
          if (m.emissiveIntensity > 0) m.emissive.setHex(0); // the power has been off for years
          if (m.transmission > 0) m.transmission = 0; // real refraction would draw the whole room a second time
          if (/glass/.test(m.name)) { m.transparent = true; m.opacity = 0.28; m.roughness = 0.12; m.color.setHex(0x8f948c); m.depthWrite = false; } else if (m.transparent) { m.transparent = false; m.alphaTest = 0.45; m.side = THREE.DoubleSide; }
          patch(m, 'vertex', { zone, noise: this.noise, wear: 'DUSTY' }); zone.mats.push(m); mats.set(key, m);
        }
        const mesh = new THREE.Mesh(g, mats.get(key));
        mesh.matrixAutoUpdate = false; mesh.matrix.multiplyMatrices(M, u.matrixWorld); mesh.matrixWorldNeedsUpdate = true;
        mesh.castShadow = mesh.receiveShadow = true;
        mesh.userData.surface = 'prop'; mesh.userData.prop = p.n; mesh.userData.zone = p.zone; if (own) { mesh.userData.loose = true; own.meshes.push(mesh); }
        const L = (mesh.userData.lod = u.userData.lod), sc = mesh.matrix.getMaxScaleOnAxis(); g.computeBoundingSphere(); const at = g.boundingSphere.center.clone().applyMatrix4(mesh.matrix), rad = g.boundingSphere.radius * sc; g.setDrawRange(...L[Math.min(2, L.length - 1)]); mesh.userData.at = at;
        mesh.onBeforeRender = (r, s, cam) => { g.setDrawRange(...this.level(L, PROP_ERR, cam, at, rad, p.s)); };
        if (p.n === 'hanging_industrial_lamp') { mesh.frustumCulled = false; this.hung.push({ m: mesh, base: mesh.matrix.clone(), at: new THREE.Vector3(p.p[0], 8.05, p.p[2]), k: p.p[0] + p.p[2] * 1.3, w: 1.95 }); }
        off += n;
        if (off === total) { chk.fromBufferAttribute(g.attributes.position, n - 1).applyMatrix4(mesh.matrix); if (total !== p.nv || chk.distanceTo(new THREE.Vector3(...p.chk)) > 0.02) { bad++; odd = `${p.n} ${total}/${p.nv}`; } }
        this.scene.add(mesh); this.solids.push(mesh);
      }
      this.props.push(p);
    }
    if (bad) console.warn(`baked prop lighting mismatch on ${bad}/${list.length} props, last ${odd}`);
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

  /** A piece of furniture that has moved no longer stands in the way where it was. */
  unbox(b) { if (b.off) return; b.off = true; this.boxes.splice(this.boxes.indexOf(b), 1); for (const l of this.grid.values()) { const i = l.indexOf(b); if (i >= 0) { l.splice(i, 1); (b.cells ||= []).push(l); } } }
  rebox(b) { if (!b.off) return; b.off = false; this.boxes.push(b); for (const l of b.cells) l.push(b); b.cells = []; }
  /** Whether anything solid stands within r of a point. */
  nearSolid(p, r) { const x = p.x, y = -p.z; for (const b of this.boxes) { if (b.z0 > p.y + r || b.z1 < p.y - r) continue; const dx = x - b.x, dy = y - b.y, u = Math.abs(dx * b.c + dy * b.s) - b.hx, v = Math.abs(-dx * b.s + dy * b.c) - b.hy; if (u < r && v < r) return true; } return false; }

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

  /** How much water stands on the floor here, 0 to 1. */
  wetAt(pos) { const m = this.meta.mask, W = this.wet, i = Math.floor((pos.x - m[0]) / m[2] * W.w), j = Math.floor((1 - (-pos.z - m[1]) / m[3]) * W.h); return i < 0 || j < 0 || i >= W.w || j >= W.h ? 0 : W.d[j * W.w + i] / 255; }

  /** Air moves through the broken windows, so nothing that hangs is ever quite still. */
  breeze(t) {
    for (const s of this.hung) { const g = 0.55 + 0.45 * Math.sin(t * 0.11 + s.k * 2.1), a = 0.016 * g * Math.sin(t * s.w + s.k), b = 0.011 * g * Math.sin(t * s.w * 0.93 + s.k * 1.7); swing.makeRotationFromEuler(tilt.set(a, 0, b)).setPosition(s.at); swing.multiply(hang.makeTranslation(-s.at.x, -s.at.y, -s.at.z)); s.m.matrix.multiplyMatrices(swing, s.base); s.m.matrixWorldNeedsUpdate = true; }
  }

  /** True if nothing solid lies between two points. */
  clear(a, b, pad = 0) {
    const ax = a.x, ay = -a.z, az = a.y, dx = b.x - a.x, dy = -b.z - ay, dz = b.y - az, L2 = dx * dx + dy * dy || 1e-9, B = this.boxes, lowZ = Math.min(az, b.y), topZ = Math.max(az, b.y);
    for (let n = 0; n < B.length; n++) {
      const o = B[n]; if (o.z0 > topZ || o.z1 < lowZ) continue; const px = ax - o.x, py = ay - o.y; let k = -(px * dx + py * dy) / L2; k = k < 0 ? 0 : k > 1 ? 1 : k; const cx = px + dx * k, cy = py + dy * k, r = (o.r ??= Math.hypot(o.hx, o.hy)) + pad * 1.5; if (cx * cx + cy * cy > r * r) continue;
      let t0 = 0, t1 = 1, p, d, lo, hi, q0, q1;
      p = px * o.c + py * o.s; d = dx * o.c + dy * o.s; hi = o.hx + pad; if (Math.abs(d) < 1e-9) { if (p < -hi || p > hi) continue; } else { q0 = (-hi - p) / d; q1 = (hi - p) / d; if (q0 > q1) { lo = q0; q0 = q1; q1 = lo; } if (q0 > t0) t0 = q0; if (q1 < t1) t1 = q1; if (t0 > t1) continue; }
      p = -px * o.s + py * o.c; d = -dx * o.s + dy * o.c; hi = o.hy + pad; if (Math.abs(d) < 1e-9) { if (p < -hi || p > hi) continue; } else { q0 = (-hi - p) / d; q1 = (hi - p) / d; if (q0 > q1) { lo = q0; q0 = q1; q1 = lo; } if (q0 > t0) t0 = q0; if (q1 < t1) t1 = q1; if (t0 > t1) continue; }
      if (Math.abs(dz) < 1e-9) { if (az < o.z0 || az > o.z1) continue; } else { q0 = (o.z0 - az) / dz; q1 = (o.z1 - az) / dz; if (q0 > q1) { lo = q0; q0 = q1; q1 = lo; } if (q0 > t0) t0 = q0; if (q1 < t1) t1 = q1; if (t0 > t1) continue; }
      return false;
    }
    return true;
  }

  raycast(origin, dir, far = 80) {
    return this.rays.cast(origin, dir, far);
  }

  // ---------------------------------------------------------------- navigation
  setupNav(n) {
    const raw = atob(n.b), N = n.nx * n.ny, g = new Uint8Array(N);
    for (let i = 0; i < N; i++) g[i] = (raw.charCodeAt(i >> 3) >> (7 - (i & 7))) & 1;
    this.nav = { ...n, g, cost: new Float32Array(N), from: new Int32Array(N), stamp: new Uint32Array(N), closed: new Uint32Array(N), id: 0 };
    this.nearWalls();
  }
  /** Keeps paths off the walls a little. */
  nearWalls() {
    const n = this.nav, g = n.g, near = (n.near = new Uint8Array(g.length));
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
  /** `cost(x, z)` makes some floor less attractive than other floor. Shortcuts then stay off it too. */
  path(from, to, cost = null) {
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
        const c = n.cost[k] + (i && j ? 1.414 : 1) * ((n.near[q] ? 1.7 : 1) + (cost ? cost(n.x0 + (q % n.nx + 0.5) * n.c, -(n.y0 + (((q / n.nx) | 0) + 0.5) * n.c)) : 0));
        if (n.stamp[q] !== id || c < n.cost[q]) { n.cost[q] = c; n.stamp[q] = id; n.from[q] = k; push(c + h(q), q); }
      }
    }
    if (!found) return null;
    const pts = [];
    for (let k = e; k >= 0; k = n.from[k]) pts.push(new THREE.Vector3(n.x0 + (k % n.nx + 0.5) * n.c, 0, -(n.y0 + (((k / n.nx) | 0) + 0.5) * n.c)));
    pts.reverse();
    const at = (i) => cost(pts[i].x, pts[i].z), cheap = (a, b) => { const top = Math.max(at(a), at(b)); for (let k = 1; k < 6; k++) { const u = k / 6; if (cost(pts[a].x + (pts[b].x - pts[a].x) * u, pts[a].z + (pts[b].z - pts[a].z) * u) > top) return false; } return true; };
    const out = [pts[0]]; let a = 0;
    while (a < pts.length - 1) { let b = Math.min(pts.length - 1, a + 40); while (b > a + 1 && !(this.lineWalkable(pts[a], pts[b]) && (!cost || cheap(a, b)))) b--; out.push(pts[b]); a = b; }
    return out;
  }
}

/** Takes some of the colour out of a surface before it is lit. */
function tone(m, d, mode) {
  if (d.sat === undefined) return m; const base = m.onBeforeCompile; m.customProgramCacheKey = () => `${mode}|sat${d.sat}${d.chip ? 'W' : ''}`;
  m.onBeforeCompile = (s) => { base(s); s.fragmentShader = s.fragmentShader.replace('#include <map_fragment>', `#include <map_fragment>\n{ float g0 = dot(diffuseColor.rgb, vec3(0.3, 0.59, 0.11)); diffuseColor.rgb = mix(vec3(g0), diffuseColor.rgb, ${d.sat.toFixed(2)}); }`); }; return m;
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
