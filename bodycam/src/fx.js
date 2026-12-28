// Everything short-lived: muzzle flash, smoke, impact dust, bullet holes,
// casings, dropped magazines and the dust that hangs in the sunbeams.
import * as THREE from 'three';
import { Blood } from './blood.js';
import { MIRROR } from './materials.js';
import { clamp, rand } from './util.js';

const V = (x = 0, y = 0, z = 0) => new THREE.Vector3(x, y, z);
const PUFFS = 140, HOLES = 72, BITS = 90, SHELLS = 28, MOTES = 2200, FAR = 620;
const tm = new THREE.Matrix4(), tq = new THREE.Quaternion(), tv = V(), ts = V(1, 1, 1), up = V(0, 1, 0), zz = V(0, 0, 1);

function canvasTex(size, draw) {
  const c = document.createElement('canvas'); c.width = c.height = size; draw(c.getContext('2d'), size);
  const t = new THREE.CanvasTexture(c); t.anisotropy = 4; return t;
}

const holeTex = () => canvasTex(256, (g, n) => {
  // 2x2 atlas, white = untouched surface (multiply blended).
  g.fillStyle = '#fff'; g.fillRect(0, 0, n, n); const h = n / 2;
  for (let k = 0; k < 4; k++) {
    g.save(); g.translate((k % 2 + 0.5) * h, ((k >> 1) + 0.5) * h);
    let r = g.createRadialGradient(0, 0, 4, 0, 0, h * 0.46); r.addColorStop(0, 'rgba(40,36,32,.55)'); r.addColorStop(0.35, 'rgba(90,85,78,.26)'); r.addColorStop(1, 'rgba(120,115,110,0)'); g.fillStyle = r; g.fillRect(-h / 2, -h / 2, h, h);
    for (let i = 0; i < 26; i++) { const a = rand(6.283), l = rand(12, 34); g.fillStyle = `rgba(${rand(150, 205) | 0},${rand(150, 200) | 0},${rand(140, 190) | 0},.5)`; g.beginPath(); g.moveTo(Math.cos(a) * 5, Math.sin(a) * 5); g.lineTo(Math.cos(a + 0.2) * l, Math.sin(a + 0.2) * l); g.lineTo(Math.cos(a - 0.15) * l * 0.8, Math.sin(a - 0.15) * l * 0.8); g.fill(); }
    g.strokeStyle = 'rgba(30,28,26,.55)'; g.lineWidth = 0.9; for (let i = 0; i < 6; i++) { let a = rand(6.283), x = 0, y = 0; g.beginPath(); g.moveTo(0, 0); for (let j = 0; j < 4; j++) { x += Math.cos(a) * rand(5, 12); y += Math.sin(a) * rand(5, 12); a += rand(-0.5, 0.5); g.lineTo(x, y); } g.stroke(); }
    r = g.createRadialGradient(0, 0, 0, 0, 0, 10); r.addColorStop(0, '#040404'); r.addColorStop(0.6, '#0b0a09'); r.addColorStop(1, 'rgba(20,18,16,0)'); g.fillStyle = r; g.beginPath(); g.arc(0, 0, 11, 0, 7); g.fill(); g.restore();
  }
});

// Burning powder gas: no two are alike, white-hot in the middle, ragged at the rim.
const FLASH_VERT = 'uniform vec3 uP, uD; uniform vec2 uS; uniform float uAxial; varying vec2 q; void main(){ q = position.xy * 2.0; vec3 c = (viewMatrix * vec4(uP, 1.0)).xyz, d = normalize((viewMatrix * vec4(uD, 0.0)).xyz); vec3 p; if (uAxial > 0.5) { vec3 s = normalize(cross(d, normalize(-c)) + vec3(1e-4)); p = c + d * (position.x + 0.42) * uS.x + s * position.y * uS.y; } else p = c + d * uS.x * 0.30 + vec3(position.xy * uS.y, 0.0); gl_Position = projectionMatrix * vec4(p, 1.0); }';
const FLASH_FRAG = `uniform sampler2D tNoise; uniform float uSeed, uAxial, uHeat; varying vec2 q;
void main(){ float r, n; vec2 o = vec2(uSeed, uSeed * 1.7);
  if (uAxial > 0.5) { float x = q.x * 0.5 + 0.5; n = texture2D(tNoise, vec2(x * 0.55 - uSeed, q.y * 0.35) + o).r * 0.7 + texture2D(tNoise, vec2(x * 1.7, q.y * 1.1) + o).g * 0.5; float w = 0.16 + 0.62 * smoothstep(0.0, 0.45, x) * (1.0 - 0.55 * x); r = abs(q.y) / w + max(0.0, x - 0.55) * 1.5 + max(0.0, 0.06 - x) * 12.0; }
  else { float a = atan(q.y, q.x); n = texture2D(tNoise, vec2(cos(a), sin(a)) * 0.16 + o).r * 0.95 + texture2D(tNoise, q * 0.75 + o).g * 0.42; vec2 k = vec2(cos(uSeed * 9.0), sin(uSeed * 9.0)), u = q / max(length(q), 1e-4); r = length(q + k * 0.16) * (1.42 + 0.75 * abs(dot(u, k))); }
  float d = 1.28 * n + 0.42 - r; if (d < 0.0) discard;
  float core = smoothstep(0.55, 1.35, d); vec3 c = mix(vec3(1.0, 0.30, 0.06) * 2.6, vec3(1.0, 0.62, 0.26) * 9.0, smoothstep(0.02, 0.60, d)); c = mix(c, vec3(1.0, 0.90, 0.70) * 34.0, core); gl_FragColor = vec4(c * uHeat * pow(smoothstep(0.0, 0.85, d), 1.6), 1.0); }`;

export class FX {
  constructor(world, audio, quality) {
    this.world = world; this.audio = audio; const s = (this.group = new THREE.Group()); world.scene.add(s);
    this.probe = Array.from({ length: 6 }, () => V());
    // --- soft particles
    const quad = new THREE.PlaneGeometry(1, 1), pg = new THREE.InstancedBufferGeometry(); pg.index = quad.index; pg.setAttribute('position', quad.attributes.position); pg.setAttribute('uv', quad.attributes.uv);
    this.pPos = new THREE.InstancedBufferAttribute(new Float32Array(PUFFS * 4), 4); this.pCol = new THREE.InstancedBufferAttribute(new Float32Array(PUFFS * 4), 4); this.pRot = new THREE.InstancedBufferAttribute(new Float32Array(PUFFS * 2), 2);
    for (const [n, a] of [['iPos', this.pPos], ['iCol', this.pCol], ['iRot', this.pRot]]) { a.setUsage(THREE.DynamicDrawUsage); pg.setAttribute(n, a); }
    this.puffMat = new THREE.ShaderMaterial({
      transparent: true, depthWrite: false, toneMapped: false, uniforms: { tNoise: { value: world.noise }, uBurst: { value: new THREE.Vector4() } }, // smoke and dust are lit by the shot that is going off
      vertexShader: 'attribute vec4 iPos; attribute vec4 iCol; attribute vec2 iRot; varying vec2 vUv; varying vec4 vC; varying float vS, vL, vA; uniform vec4 uBurst; void main(){ vUv = uv; vC = iCol; vec3 bd = iPos.xyz - uBurst.xyz; vL = uBurst.w / (0.10 + dot(bd, bd)); vS = fract(iRot.y); vA = floor(iRot.y) / 255.0; float c = cos(iRot.x), s = sin(iRot.x); vec4 p = viewMatrix * vec4(iPos.xyz, 1.0); p.xy += mat2(c, s, -s, c) * position.xy * iPos.w; gl_Position = projectionMatrix * p; }',
      fragmentShader: 'varying vec2 vUv; varying vec4 vC; varying float vS, vL, vA; uniform sampler2D tNoise; void main(){ vec2 q = vUv - 0.5; float r = length(q) * 2.0; float n = texture2D(tNoise, q * 0.55 + vS).r * 0.65 + texture2D(tNoise, q * 1.7 + vS * 3.0).g * 0.5; float f = texture2D(tNoise, q * 3.1 + vS * 7.0 + vA * 0.12).b * 0.6 + texture2D(tNoise, q * 6.3 - vS * 5.0).r * 0.4; float a = vC.a * smoothstep(1.0, 0.1, r + (n - 0.55) * 1.7) * mix(1.0, smoothstep(0.22 + vA * 0.25, 0.62 + vA * 0.25, f + (1.0 - r) * 0.12) * 1.35, 0.35 + 0.6 * vA); /* it tears open as it spreads */ if (a < 0.003) discard; gl_FragColor = vec4(vC.rgb * (0.75 + n * 0.45) + vL * vec3(1.0, 0.66, 0.36), a); }',
    });
    const pm = new THREE.Mesh(pg, this.puffMat); pm.frustumCulled = false; pm.renderOrder = 8; pg.instanceCount = PUFFS; s.add(pm);
    this.puffs = Array.from({ length: PUFFS }, () => ({ life: 0 })); this.pi = 0;
    // --- bullet holes
    const hg = new THREE.PlaneGeometry(1, 1), cell = new THREE.InstancedBufferAttribute(new Float32Array(HOLES), 1); hg.setAttribute('iCell', cell); for (let i = 0; i < HOLES; i++) cell.array[i] = i % 4;
    const hm = new THREE.MeshBasicMaterial({ map: holeTex(), blending: THREE.CustomBlending, blendSrc: THREE.ZeroFactor, blendDst: THREE.SrcColorFactor, transparent: true, depthWrite: false, polygonOffset: true, polygonOffsetFactor: -4, polygonOffsetUnits: -4, toneMapped: false, fog: false });
    hm.onBeforeCompile = (sh) => { sh.vertexShader = 'attribute float iCell;\n' + sh.vertexShader.replace('#include <uv_vertex>', '#include <uv_vertex>\nvMapUv = (uv + vec2(mod(iCell, 2.0), floor(iCell * 0.5))) * 0.5;'); };
    this.holes = new THREE.InstancedMesh(hg, hm, HOLES); this.holes.frustumCulled = false; this.holes.renderOrder = 3; this.hi = 0; for (let i = 0; i < HOLES; i++) this.holes.setMatrixAt(i, tm.makeScale(0, 0, 0)); s.add(this.holes);
    // --- rubble chips and casings: tiny bouncing bodies
    const bitMat = world.dynamic(new THREE.MeshStandardMaterial({ color: 0x8d867b, roughness: 0.95 }), this.probe), brass = world.dynamic(new THREE.MeshStandardMaterial({ color: 0xc89b4a, roughness: 0.28, metalness: 1 }), this.probe);
    this.solidMats = [bitMat, brass];
    this.bits = this.pool(new THREE.TetrahedronGeometry(0.009, 0), bitMat, BITS); this.shells = this.pool(new THREE.CylinderGeometry(0.0058, 0.0058, 0.0225, 10).rotateZ(Math.PI / 2), brass, SHELLS);
    // --- muzzle flash: a plume, a ragged ball at the muzzle, and the gas that catches fire again further out
    this.flashes = [];
    for (let i = 0; i < 3; i++) {
      const mk = (axial) => { const m = new THREE.ShaderMaterial({ vertexShader: FLASH_VERT, fragmentShader: FLASH_FRAG, transparent: true, depthWrite: false, blending: THREE.AdditiveBlending, side: THREE.DoubleSide, toneMapped: false, uniforms: { tNoise: { value: world.noise }, uP: { value: V() }, uD: { value: V(0, 0, -1) }, uS: { value: new THREE.Vector2(0.2, 0.1) }, uSeed: { value: 0 }, uAxial: { value: axial }, uHeat: { value: 1 } } }), o = new THREE.Mesh(quad, m); o.frustumCulled = false; o.renderOrder = 9; o.visible = false; s.add(o); return o; };
      this.flashes.push({ m: [mk(1), mk(0), mk(0)], t: 0 });
    }
    this.light = new THREE.PointLight(0xffb878, 0, 38, 2); this.burst = this.puffMat.uniforms.uBurst.value; this.soft = false; s.add(this.light); this.lt = 0;
    // --- airborne dust, lit by whatever sun reaches it
    const mg = new THREE.BufferGeometry(), mp = new Float32Array(MOTES * 3), mr = new Float32Array(MOTES), mn = new Float32Array(MOTES); for (let i = 0; i < MOTES; i++) { mp[i * 3] = Math.random(); mp[i * 3 + 1] = Math.random(); mp[i * 3 + 2] = Math.random(); mr[i] = Math.random(); mn[i] = i < FAR ? 0 : 1; }
    mg.setAttribute('position', new THREE.BufferAttribute(mp, 3)); mg.setAttribute('r', new THREE.BufferAttribute(mr, 1)); mg.setAttribute('n', new THREE.BufferAttribute(mn, 1)); // most of it close by, where a shot can be seen to stir it
    this.moteMat = new THREE.ShaderMaterial({
      transparent: true, depthWrite: false, blending: THREE.AdditiveBlending, toneMapped: false,
      uniforms: { tSun: { value: null }, uSunM: { value: new THREE.Matrix4() }, uT: { value: 0 }, uC: { value: V() }, uPx: { value: 1 }, uTorch: { value: V() }, uTorchD: { value: V(0, 0, -1) }, uTorchK: { value: 0 }, uSunDir: { value: world.sunDir }, uBurst: { value: this.burst }, uBlast: { value: Array.from({ length: 4 }, () => new THREE.Vector4(0, 0, 0, 99)) }, uBlastD: { value: Array.from({ length: 4 }, () => new THREE.Vector4(1, 0, 0, 0)) } },
      vertexShader: `attribute float r; attribute float n; uniform vec4 uBurst, uBlast[4], uBlastD[4]; uniform highp sampler2DShadow tSun; uniform mat4 uSunM; uniform float uT, uPx, uTorchK; uniform vec3 uC, uTorch, uTorchD, uSunDir; varying vec3 vL;
        void main(){ vec3 box = mix(vec3(9.0, 4.2, 9.0), vec3(3.0, 2.3, 3.0), n), mid = uC - (uC - cameraPosition) * n * 0.5; vec3 d = vec3(sin(uT * 0.13 + r * 40.0), -0.35 + 0.5 * sin(uT * 0.21 + r * 90.0), cos(uT * 0.11 + r * 60.0)) * 0.12;
        vec3 w = position * box + d + vec3(uT * 0.03, uT * -0.012, uT * 0.017) * (0.5 + r); w = mid + mod(w - mid + box * 0.5, box) - box * 0.5; w.y = max(w.y, 0.03); vec3 rim = abs(w - mid) / box; float soft = mix(1.0, smoothstep(0.5, 0.36, max(rim.x, max(rim.y, rim.z))) * 0.6, n);
        for (int i = 0; i < 4; i++) { // the gas of a shot: a shove outward, a jet ahead, and a ring that rolls away and turns the dust over
          float t = uBlast[i].w; if (t > 4.5) continue; vec3 D = uBlastD[i].xyz, q = w - uBlast[i].xyz; float k = uBlastD[i].w * exp(-t * 0.8) * smoothstep(4.5, 3.4, t), gone = 1.0 - exp(-t * 11.0), l = length(q), ax = dot(q, D); vec3 side = q - D * ax; float rad = length(side); side /= max(rad, 0.01);
          vec3 go = q / max(l, 0.03) * 0.13 * exp(-l * 1.6) + D * 0.5 * step(0.0, ax) * exp(-rad * rad * 16.0 / (1.0 + ax * ax * 3.0) - ax * 0.9);
          float c0 = 0.3 + 0.95 * (1.0 - exp(-t * 1.5)), u = rad - 0.15 - 0.15 * c0, v = ax - c0, th = 4.6 * k * (1.0 - exp(-t * 3.0)) * exp(-(u * u + v * v) * 20.0), cs = cos(th), sn = sin(th);
          w += go * k * gone + side * (u * cs + v * sn - u) + D * (v * cs - u * sn - v); }
        vec3 c = (uSunM * vec4(w, 1.0)).xyz; float lit = c.x > 0.0 && c.x < 1.0 && c.y > 0.0 && c.y < 1.0 ? texture(tSun, vec3(c.xy, c.z - 0.0006)) : 0.0;
        vec3 v = normalize(w - cameraPosition); float dist = length(w - cameraPosition); float ph = 0.35 + 2.6 * pow(max(dot(v, uSunDir), 0.0), 3.0);
        vec3 t = w - uTorch; float tl = length(t); float cone = smoothstep(0.90, 0.985, dot(t / max(tl, 0.01), uTorchD)) * uTorchK / (0.6 + tl * tl);
        vL = vec3(1.0, 0.9, 0.74) * lit * ph * 2.6 + vec3(0.92, 0.96, 1.0) * cone * 1.6; vec3 fl = w - uBurst.xyz; vL += vec3(1.0, 0.6, 0.3) * uBurst.w * 0.5 / (0.12 + dot(fl, fl)); vL *= soft * smoothstep(0.12, 0.5, dist) * (0.35 + r) * (0.6 + 0.4 * sin(uT * (1.0 + r * 3.0) + r * 60.0));
        vec4 p = projectionMatrix * viewMatrix * vec4(w, 1.0); gl_Position = p; float sz = (0.0022 + 0.0035 * r * r) * mix(1.0, 0.62, n) * uPx / max(p.w, 0.1); gl_PointSize = clamp(sz, 1.0, 9.0); vL *= min(1.0, sz * sz); if (dot(vL, vec3(1.0)) < 0.004) gl_Position = vec4(2.0, 2.0, 2.0, 1.0); }`,
      fragmentShader: 'varying vec3 vL; void main(){ float d = length(gl_PointCoord - 0.5) * 2.0; gl_FragColor = vec4(vL * smoothstep(1.0, 0.2, d), 1.0); }',
    });
    this.motes = new THREE.Points(mg, this.moteMat); this.motes.frustumCulled = false; this.motes.renderOrder = 7; this.motes.visible = false; if (quality.name === 'low') mg.setDrawRange(0, 450); s.add(this.motes);
    this.leaks = [[1.4, 3.6, 7.6, 2.3], [15.0, 1.4, 7.6, 1.6], [5.6, 16.7, 7.6, 3.1], [12.2, 15.8, 7.6, 1.1], [17.5, 3.6, 7.6, 4.0], [17.3, 40.5, 4.6, 2.0], [7.0, 37.5, 3.0, 1.4]].map(([x, n, top, every]) => ({ x, z: -n, top, every, t: rand(0, every), tone: rand(0.8, 1.25) }));
    this.loose = []; this.swept = []; this.blood = new Blood(this, quality);
  }

  pool(geo, mat, n) { const m = new THREE.InstancedMesh(geo, mat, n); m.frustumCulled = false; m.castShadow = false; m.receiveShadow = true; for (let i = 0; i < n; i++) m.setMatrixAt(i, tm.makeScale(0, 0, 0)); this.group.add(m); return { m, i: 0, items: Array.from({ length: n }, () => ({ on: false, p: V(), v: V(), q: new THREE.Quaternion(), w: V(), rest: 0, s: 1 })) }; }
  spawn(pool, p, v, spin, s = 1) { const o = pool.items[pool.i++ % pool.items.length]; o.on = true; o.p.copy(p); o.v.copy(v); o.q.set(rand(-1, 1), rand(-1, 1), rand(-1, 1), rand(-1, 1)).normalize(); o.w.set(rand(-spin, spin), rand(-spin, spin), rand(-spin, spin)); o.rest = 0; o.s = s; o.hits = 0; return o; }

  lightAt(p, out) { this.world.probeAt(p, this._pb ||= Array.from({ length: 6 }, () => V())); out.set(0, 0, 0); for (const f of this._pb) out.addScaledVector(f, 1 / 6); return out; }

  puff(p, v, { size = 0.1, grow = 1, life = 1, a = 0.5, c = [0.6, 0.57, 0.52], drag = 3, lift = 0, glow = 0 } = {}) {
    const o = this.puffs[this.pi++ % PUFFS]; Object.assign(o, { life, max: life, size, grow, a, drag, lift, rot: rand(6.28), rv: rand(-0.7, 0.7), seed: Math.random() }); (o.p ||= V()).copy(p); (o.v ||= V()).copy(v);
    this.lightAt(p, (o.c ||= V())); o.c.multiplyScalar(1.15).addScalar(glow); o.c.set(o.c.x * c[0], o.c.y * c[1], o.c.z * c[2]); return o;
  }

  /** One shot. Returns how much of its light the camera caught, 0 to about 1.3. */
  muzzle(pos, quat, own) {
    const dir = V(1, 0, 0).applyQuaternion(quat), W = this.world; if (pos.y < 1.1) this.papers?.push(tv.copy(pos).addScaledVector(dir, 0.5), 1.1, 1.2);
    // The burn lasts a millisecond or two, but a small sensor soaks it up for as long as its shutter is open.
    // Mostly it catches a short ragged burst, once in a while the whole ball of gas, and now and then it falls between two pictures.
    const seen = Math.random() < 0.90, gentle = this.soft ? 0.12 : 1, luck = Math.random(), big = luck < 0.6 ? rand(0.30, 0.46) : luck < 0.9 ? rand(0.50, 0.72) : rand(0.95, 1.25), power = (seen ? rand(0.75, 1.1) * (0.72 + 0.42 * big) : rand(0.05, 0.2)) * gentle;
    if (seen) {
      const f = this.flashes.find((x) => x.t <= 0) || this.flashes[0], size = big * (this.soft ? 0.6 : 1), L = rand(0.46, 0.80) * size, B = rand(0.34, 0.56) * size, again = Math.random() < 0.15 + big * 0.55, out = L * rand(0.55, 0.95); f.t = 0.031; f.k = 1; f.fresh = true;
      f.m.forEach((o, i) => { const u = o.material.uniforms, far = i === 2; o.visible = !far || again; u.uP.value.copy(pos).addScaledVector(dir, far ? out : 0.012); u.uD.value.copy(dir); u.uS.value.set(far ? 0 : L, far ? B * rand(0.8, 1.5) : i ? B : B * 0.7); u.uSeed.value = Math.random() * 7; u.uHeat.value = power * (far ? 0.28 : 0.5); });
      for (let i = rand(4, 12) | 0; i > 0; i--) this.puff(pos, V().copy(dir).multiplyScalar(rand(5, 19)).add(V(rand(-2.6, 2.6), rand(-1.6, 3), rand(-2.6, 2.6))), { size: rand(0.0025, 0.006), grow: 0, life: rand(0.02, 0.075), a: 0.85 * gentle, drag: 5, lift: -4 }).c.set(9, 3.6, 0.9);
      if (own && !this.soft && Math.random() < 0.3) { const y = Math.random(), h = rand(0.45, 0.8); this.band?.(y - h / 2, y + h / 2); }
    }
    let ahead = own ? 0.75 : 0.55; while (ahead > 0.1 && !W.clear(pos, tv.copy(pos).addScaledVector(dir, ahead + 0.15))) ahead -= 0.2; this.light.position.copy(pos).addScaledVector(dir, Math.max(0.03, ahead)); this.light.intensity = (own ? 19 : 15) * power; this.lt = 0.031; this.lit = true; this.burst.set(this.light.position.x, this.light.position.y, this.light.position.z, 0.32 * power);
    // Gas: a fast jet, then a slow haze that hangs in the light.
    for (let i = 0; i < 6; i++) this.puff(pos, V().copy(dir).multiplyScalar(rand(1.2, 6.5)).add(V(rand(-0.45, 0.45), rand(-0.1, 0.5), rand(-0.45, 0.45))).add(this.wind ||= V()), { size: rand(0.03, 0.08), grow: rand(0.34, 0.9), life: rand(0.5, 1.6), a: rand(0.05, 0.13), c: [0.66, 0.65, 0.64], drag: 6, lift: 0.16, glow: 0.004 });
    this.puff(tv.copy(pos).addScaledVector(dir, 0.25), V(rand(-0.1, 0.1), 0.1, rand(-0.1, 0.1)), { size: 0.12, grow: rand(0.9, 1.5), life: rand(2.2, 3.8), a: rand(0.018, 0.042), c: [0.7, 0.69, 0.68], drag: 1.5, lift: 0.05, glow: 0.003 });
    { const u = this.moteMat.uniforms, i = this.bl = ((this.bl ?? -1) + 1) % 4; u.uBlast.value[i].set(pos.x, pos.y, pos.z, 0); u.uBlastD.value[i].set(dir.x, dir.y, dir.z, rand(0.8, 1.15)); }
    this.kickUp(pos, dir); if (own) this.shaken(pos);
    return power * (0.55 + 0.5 * big);
  }
  /** Whatever lies within about a metre of the muzzle gives up its loose dust. The next shot over the same spot finds less of it. */
  kickUp(pos, dir) {
    const W = this.world, s = V(-dir.z, 0, dir.x).normalize(), L = [V(0, -1, 0), dir, V(0, -0.8, 0).add(dir).normalize(), s.clone().addScaledVector(dir, 0.5).normalize(), s.clone().negate().addScaledVector(dir, 0.5).normalize()];
    for (const v of L) {
      const H = W.raycast(pos, v, 1.1); if (!H) continue; const n = H.normal, floor = n.y > 0.7 && H.point.y < 0.06, near = (1 - H.distance / 1.15) ** 1.3; if (floor && W.wetAt(H.point) > 0.3) { this.ripple(H.point.x, H.point.z, 0.7 * near); continue; }
      let spot = this.swept.find((x) => x.p.distanceToSquared(H.point) < 0.2); const k = near * (spot ? spot.k : 1); if (spot) spot.k = Math.max(0.12, spot.k * 0.72); else { this.swept.push({ p: H.point.clone(), k: 0.72 }); if (this.swept.length > 40) this.swept.shift(); } if (k < 0.08) continue;
      const along = V().copy(dir).addScaledVector(n, -dir.dot(n)), o = V(-n.z, 0, n.x); if (o.lengthSq() < 0.01) o.set(1, 0, 0); o.normalize(); const o2 = V().crossVectors(n, o), c = n.y > 0.7 ? [0.44, 0.42, 0.38] : [0.52, 0.49, 0.44];
      for (let i = 2 + k * 6 | 0; i > 0; i--) { const an = rand(6.283), out = V().copy(o).multiplyScalar(Math.cos(an)).addScaledVector(o2, Math.sin(an)); this.puff(tv.copy(H.point).addScaledVector(n, 0.025).addScaledVector(out, rand(0.04, 0.2)), out.multiplyScalar(rand(0.8, 3.2)).addScaledVector(along, rand(0.2, 2.4)).addScaledVector(n, rand(0.03, 0.35)).multiplyScalar(0.45 + k), { size: rand(0.025, 0.06), grow: rand(0.22, 0.6), life: rand(0.7, 2.1), a: rand(0.05, 0.13) * (0.35 + k), c, drag: 3.4, lift: n.y > 0.7 ? 0.02 : -0.05 }); }
      for (let i = k * 4 | 0; i > 0; i--) this.spawn(this.bits, tv.copy(H.point).addScaledVector(n, 0.012), V(rand(-1, 1), rand(0.1, 0.9), rand(-1, 1)).multiplyScalar(0.5 + k).addScaledVector(n, 0.3), 14, rand(0.12, 0.35));
    }
  }
  /** The blast loosens what an empty building has been collecting: dust off the floor, grit from overhead. */
  shaken(pos) {
    if (Math.random() > 0.45) return; const an = rand(6.283), d = rand(0.4, 2.6), up1 = this.world.raycast(tv.set(pos.x + Math.cos(an) * d, pos.y, pos.z + Math.sin(an) * d), up, 7); if (!up1) return; const p = up1.point; p.y -= 0.04;
    for (let i = 0; i < 3; i++) this.puff(tv.copy(p).add(V(rand(-0.12, 0.12), -rand(0, 0.1), rand(-0.12, 0.12))), V(rand(-0.05, 0.05), rand(-0.7, -0.2), rand(-0.05, 0.05)), { size: rand(0.03, 0.06), grow: rand(0.16, 0.34), life: rand(1.2, 2.4), a: rand(0.08, 0.17), drag: 1.1, lift: -0.8 }); for (let i = rand(1, 4) | 0; i > 0; i--) this.spawn(this.bits, p, V(rand(-0.2, 0.2), -0.2, rand(-0.2, 0.2)), 12, rand(0.2, 0.7));
  }
  /** Thin smoke curling off a hot barrel. */
  wisp(p, k) { this.puff(p, V(rand(-0.03, 0.03), rand(0.10, 0.22), rand(-0.03, 0.03)), { size: 0.012, grow: rand(0.06, 0.14), life: rand(0.6, 1.3), a: 0.10 + 0.12 * k, c: [0.85, 0.85, 0.88], drag: 0.8, lift: 0.12, glow: 0.01 }); }

  /** Brass caught in the slide of a jammed pistol. */
  stuckCase() { const m = new THREE.Mesh(this.shells.m.geometry, this.shells.m.material); m.visible = false; return m; }
  casing(pos, dir, vel) { this.spawn(this.shells, pos, V().copy(dir).multiplyScalar(rand(1.7, 2.7)).add(V(0, rand(0.9, 1.7), 0)).add(vel), 34).shell = true; }

  /** `cam` is given when it was meant for the wearer: what comes off the wall then reaches the lens. */
  impact(hit, dir, cam = null) {
    const n = hit.normal;
    const kind = hit.object.userData.surface, soft = hit.loose && /card|plastic|rubber/.test(kind), metal = /metal|steel|pipe|rust|beam|iron|cable|prop/.test(kind || ''), p = hit.point;
    if (kind !== 'prop' && !hit.loose) { tq.setFromUnitVectors(zz, n).multiply(new THREE.Quaternion().setFromAxisAngle(zz, rand(6.28))); this.holes.setMatrixAt(this.hi++ % HOLES, tm.compose(tv.copy(p).addScaledVector(n, 0.002), tq, ts.setScalar(rand(0.09, 0.15)))); this.holes.instanceMatrix.needsUpdate = true; ts.set(1, 1, 1); }
    const red = !metal && /brick/.test(kind || ''), wood = /wood|skirt/.test(kind || ''), c = metal ? [0.5, 0.46, 0.42] : soft ? (/card/.test(kind) ? [0.60, 0.50, 0.38] : [0.62, 0.62, 0.62]) : wood ? [0.62, 0.50, 0.36] : red ? [0.74, 0.56, 0.47] : [0.72, 0.68, 0.61];
    if (metal) for (let i = rand(5, 15) | 0; i > 0; i--) { const s = rand(1.5, 8), o = this.puff(tv.copy(p).addScaledVector(n, 0.01), V().copy(n).multiplyScalar(s * 0.7).addScaledVector(dir, -s * 0.15).add(V(rand(-0.6, 0.6), rand(-0.3, 0.8), rand(-0.6, 0.6)).multiplyScalar(s)), { size: rand(0.004, 0.008), grow: 0, life: rand(0.06, 0.34), a: 0.9, drag: 1.2, lift: -9.8 }); o.c.set(11, 5.2, 1.5); }
    if (soft) { for (let i = 0; i < 3; i++) this.puff(tv.copy(p).addScaledVector(n, 0.02), V().copy(n).multiplyScalar(rand(0.4, 1.6)).add(V(rand(-0.4, 0.4), rand(-0.2, 0.5), rand(-0.4, 0.4))), { size: rand(0.02, 0.05), grow: rand(0.2, 0.5), life: rand(0.4, 1.1), a: rand(0.15, 0.35), c, drag: 4 }); for (let i = 0; i < 4; i++) this.spawn(this.bits, tv.copy(p).addScaledVector(n, 0.02), V().copy(n).multiplyScalar(rand(0.5, 2)).add(V(rand(-1, 1), rand(0, 1.4), rand(-1, 1))), 24, rand(0.3, 0.8)); return; }
    if (p.y > 1.2 && !metal && !wood && Math.abs(n.y) < 0.5) for (let i = 0; i < 5; i++) this.puff(tv.copy(p).addScaledVector(n, 0.04), V(rand(-0.1, 0.1), rand(-0.3, 0), rand(-0.1, 0.1)).addScaledVector(n, 0.1), { size: rand(0.02, 0.05), grow: rand(0.15, 0.4), life: rand(0.9, 1.9), a: rand(0.12, 0.28), c, drag: 1.2, lift: -1.6 }); // loosened plaster runs down the wall
    for (let i = 0; i < (metal ? 3 : 8); i++) this.puff(tv.copy(p).addScaledVector(n, 0.03), V().copy(n).multiplyScalar(rand(0.5, 6.5)).addScaledVector(dir, rand(0, 1.6) * (1 + dir.dot(n))).add(V(rand(-1, 1), rand(-0.6, 1), rand(-1, 1))), { size: rand(0.03, 0.10), grow: rand(0.35, 1.3), life: rand(0.5, 2.4), a: rand(0.22, 0.52), c, drag: 6, lift: -0.10 });
    for (let i = 0; i < (metal ? 3 : 9); i++) this.spawn(this.bits, tv.copy(p).addScaledVector(n, 0.02), V().copy(n).multiplyScalar(rand(0.8, 4)).add(V(rand(-1.6, 1.6), rand(-0.4, 2.2), rand(-1.6, 1.6))), 24, rand(0.4, 1.7));
    this.audio.play(metal ? 'metalhit' : 'concrete', { gain: metal ? 0.62 : 0.78, pos: p, wet: 0.8 }); if (!metal && !wood && Math.random() < 0.5) this.audio.play('settle', { gain: rand(0.12, 0.3), pos: V().copy(p).setY(0.1), wet: 0.4, delay: rand(0.12, 0.3), rate: rand(0.9, 1.15) }); if (metal && Math.random() < 0.3) this.audio.play('rico', { gain: 0.5, pos: p, wet: 0.9, carry: 1.3 });
    if (!cam) return; const near = clamp(1 - cam.distanceTo(p) / 4.5, 0, 1); if (near <= 0) return;
    // Close by: a slap of dust that rolls over the camera, chips that rattle down, grit on the glass.
    const to = V().copy(cam).sub(p).normalize(); if (to.dot(n) < 0) return;
    for (let i = 0; i < 4 + near * 9; i++) this.puff(tv.copy(p).addScaledVector(n, 0.05), V().copy(n).multiplyScalar(rand(0.6, 2.6)).addScaledVector(to, rand(0.3, 3.4)).add(V(rand(-1.5, 1.5), rand(-0.4, 0.8), rand(-1.5, 1.5))), { size: rand(0.04, 0.12), grow: rand(0.4, 1.4), life: rand(0.7, 2.4), a: rand(0.10, 0.27) * (metal ? 0.4 : 1), c, drag: 3.2, lift: -0.08 });
    for (let i = 0; i < 3 + near * 9; i++) this.spawn(this.bits, tv.copy(p).addScaledVector(n, 0.03), V().copy(to).multiplyScalar(rand(1.5, 6)).add(V(rand(-1.4, 1.4), rand(-0.2, 2.2), rand(-1.4, 1.4))), 26, rand(0.3, 1.3));
    if (!metal) this.audio.play('chips', { gain: 0.35 + near * 0.5, pos: p, wet: 0.5, delay: 0.05 });
  }

  /** A ring runs out over standing water. The oldest of eight makes room for it. */
  ripple(x, z, k = 0.5) { const R = MIRROR.uRing.value; let o = R[0]; for (const r of R) { if (r.z < 0) { o = r; break; } if (r.z * 4 - r.w > o.z * 4 - o.w) o = r; } o.set(x, -z, 0, k); }
  /** Rain is still finding its way through the roof. A drop hangs, falls, and lands in the same puddle every time. */
  water(dt, camera) {
    for (const r of MIRROR.uRing.value) if (r.z >= 0 && (r.z += dt) > 3.2) r.z = -1;
    for (const d of this.leaks) {
      if ((d.t -= dt) > 0) continue; const h = d.top, far = Math.hypot(d.x - camera.position.x, d.z - camera.position.z);
      if (!d.fall) { d.fall = true; d.t = Math.sqrt(2 * h / 9.8); if (far < 13) { const o = this.puff(tv.set(d.x, h, d.z), V(0, 0, 0), { size: 0.007, grow: 0, life: d.t, a: 0.85, drag: 0, lift: -9.8, c: [1.5, 1.5, 1.5] }); o.c.addScalar(0.03); } continue; }
      d.fall = false; d.t = d.every * rand(0.75, 1.3); if (far > 18) continue; this.ripple(d.x, d.z, 0.42);
      if (far < 9) for (let i = 0; i < 4; i++) this.puff(tv.set(d.x, 0.02, d.z), V(rand(-0.35, 0.35), rand(0.5, 1.2), rand(-0.35, 0.35)), { size: 0.006, grow: 0, life: rand(0.10, 0.2), a: 0.7, drag: 0.4, lift: -9.8, c: [1.4, 1.4, 1.4] });
      this.audio.play('drip', { gain: 0.42, wet: 1.2, pos: { x: d.x, y: 0.05, z: d.z }, rate: d.tone * rand(0.96, 1.05) });
    }
  }

  /** Between rounds: dropped guns, magazines and blood go, bullet holes and brass stay. */
  tidy() { this.things?.reset(); this.doors?.reset(); for (const l of this.loose) l.o.removeFromParent(); this.loose = []; for (const p of this.puffs) p.life = 0; this.blood.clear(); }

  /** A device going off: one white frame, then a room full of dust. */
  blast(p) { this.papers?.push(tv.copy(p), 9, 6); this.things?.blast(p); this.doors?.blast(p);
    this.light.position.copy(p).setY(1.1); this.light.intensity = 900; this.lt = 0.05; const f = this.flashes[0]; f.t = 0.05; f.k = 0; f.m.forEach((o, i) => { const u = o.material.uniforms; o.visible = i === 1; u.uP.value.copy(p); u.uD.value.set(0, 1, 0); u.uS.value.set(1.5, 4.5); u.uSeed.value = Math.random() * 7; u.uHeat.value = 1.6; });
    for (let i = 0; i < 46; i++) { const an = rand(6.283), e = rand(0.05, 1), v = rand(3, 15); this.puff(tv.copy(p).add(V(rand(-0.2, 0.2), rand(0, 0.3), rand(-0.2, 0.2))), V(Math.cos(an) * v * (1 - e * 0.4), e * v * 0.6, Math.sin(an) * v * (1 - e * 0.4)), { size: rand(0.4, 1.0), grow: rand(1.4, 3.4), life: rand(2.6, 6), a: rand(0.3, 0.6), c: i % 3 ? [0.62, 0.58, 0.52] : [0.16, 0.15, 0.14], drag: 2.8, lift: 0.18 }); }
    for (let i = 0; i < 70; i++) this.spawn(this.bits, p, V(rand(-9, 9), rand(1, 10), rand(-9, 9)), 30, rand(0.8, 2.6));
  }

  hitPuff(p, dir) { for (let i = 0; i < 4; i++) this.puff(p, V().copy(dir).multiplyScalar(rand(-0.6, 1.4)).add(V(rand(-0.4, 0.4), rand(-0.1, 0.4), rand(-0.4, 0.4))), { size: rand(0.03, 0.07), grow: rand(0.25, 0.6), life: rand(0.3, 0.8), a: 0.4, c: [0.45, 0.4, 0.38], drag: 5 }); }

  scuff(p) { for (let i = 0; i < 2; i++) this.puff(tv.copy(p).add(V(rand(-0.05, 0.05), 0.03, rand(-0.05, 0.05))), V(rand(-0.3, 0.3), rand(0.05, 0.25), rand(-0.3, 0.3)), { size: 0.08, grow: 0.5, life: rand(0.6, 1.3), a: 0.12, drag: 3 }); }

  /** Let go of a real object (magazine, pistol): falls, bounces, settles flat. */
  drop(obj, vel, halfH = 0.012, flat = null) { if (this.things?.drop(obj, vel, flat === 'gun')) return; this.world.scene.attach(obj); this.loose.push({ o: obj, v: V().copy(vel), w: V(rand(-7, 7), rand(-4, 4), rand(-7, 7)), h: halfH, t: 0, flat }); if (this.loose.length > 24) { const x = this.loose.shift(); x.o.removeFromParent(); } }

  update(dt, camera, sun, torch) {
    this.world.probeAt(camera.position, this.probe); const zn = this.world.zoneAt(camera.position, this.zone); if (zn !== this.zone) { this.zone = zn; for (const m of this.solidMats) this.world.setZone(m, zn); }
    this.now = (this.now || 0) + dt; this.things?.update(dt); this.blood.update(dt, camera); this.water(dt, camera); let q = 0;
    for (const o of this.puffs) {
      const i = q++;
      if (o.life > 0) { o.life -= dt; const k = Math.min(1, 1 - o.life / o.max); o.v.multiplyScalar(Math.exp(-o.drag * dt)); o.v.y += o.lift * dt; o.p.addScaledVector(o.v, dt); if (o.p.y < 0.03) o.p.y = 0.03; o.rot += o.rv * dt; this.pPos.setXYZW(i, o.p.x, o.p.y, o.p.z, o.size + o.grow * (1 - (1 - k) ** 3)); this.pCol.setXYZW(i, o.c.x, o.c.y, o.c.z, o.a * (1 - k) ** 1.6 * Math.min(1, k * 14)); this.pRot.setXY(i, o.rot, Math.floor(k * 255) + o.seed * 0.99); } else this.pPos.setW(i, 0);
    }
    this.pPos.needsUpdate = this.pCol.needsUpdate = this.pRot.needsUpdate = true;
    for (const pool of [this.bits, this.shells]) {
      let dirty = false;
      pool.items.forEach((o, i) => {
        if (!o.on) return; dirty = true; o.v.y -= 9.8 * dt; const go = o.v.length() * dt, H = go > 0.004 && o.p.y > 0.02 ? this.world.raycast(o.p, tv.copy(o.v).divideScalar(go / dt), go + 0.006) : null;
        if (H && H.point.y > 0.02) { // a wall, a table, the side of a machine
          const N = H.normal, hard = -o.v.dot(N); o.p.copy(H.point).addScaledVector(N, 0.007); if (o.shell && hard > 0.35 && o.hits++ < 5) this.audio.play('casing', { gain: clamp(hard * 0.2, 0.05, 0.6), pos: o.p, wet: 0.5 }); o.v.addScaledVector(N, hard * (hard > 0.35 ? rand(1.3, 1.46) : 1)).multiplyScalar(0.75); o.w.multiplyScalar(0.6); if (N.y > 0.7 && o.v.lengthSq() < 0.05 && ++o.rest > 3) o.on = false;
        } else o.p.addScaledVector(o.v, dt);
        const a = o.w.length(); if (a > 0.01) o.q.premultiply(tq.setFromAxisAngle(tv.copy(o.w).divideScalar(a), a * dt));
        if (o.p.y < 0.007) { o.p.y = 0.007; const hard = -o.v.y; if (o.shell && hard > 1.2 && this.world.wetAt(o.p) > 0.3) { this.ripple(o.p.x, o.p.z, 0.22); o.v.set(0, 0, 0); } if (o.shell && hard > 0.35 && o.hits++ < 5) this.audio.play('casing', { gain: clamp(hard * 0.22, 0.05, 0.6), pos: o.p, wet: 0.5 }); o.v.y = hard > 0.35 ? hard * rand(0.28, 0.45) : 0; o.v.x *= 0.62; o.v.z *= 0.62; o.w.multiplyScalar(0.55); if (o.v.lengthSq() < 0.01 && ++o.rest > 4) { o.on = false; tv.set(1, 0, 0).applyQuaternion(o.q); o.q.setFromAxisAngle(up, Math.atan2(-tv.z, tv.x)); } }
        pool.m.setMatrixAt(i, tm.compose(o.p, o.q, ts.setScalar(o.s)));
      }); if (dirty) pool.m.instanceMatrix.needsUpdate = true;
    }
    ts.set(1, 1, 1);
    for (const l of this.loose) {
      if (l.done) continue; l.v.y -= 9.8 * dt; l.o.position.addScaledVector(l.v, dt); const a = l.w.length(); if (a > 0.01) l.o.quaternion.premultiply(tq.setFromAxisAngle(tv.copy(l.w).divideScalar(a), a * dt));
      if (l.o.position.y < l.h) { l.o.position.y = l.h; if (-l.v.y > 0.6) this.audio.play(l.flat === 'gun' ? 'metal' : 'magIn', { gain: 0.5, pos: l.o.position, wet: 0.5, rate: 0.8 }); l.v.y *= -0.24; l.v.x *= 0.5; l.v.z *= 0.5; l.w.multiplyScalar(0.4); l.t++; const f = tv.set(0, 0, 1).applyQuaternion(l.o.quaternion).clone(); tq.setFromUnitVectors(f, V(0, f.y >= 0 ? 1 : -1, 0)); l.o.quaternion.slerp(tq.multiply(l.o.quaternion), l.t > 5 ? 1 : 0.45); if (l.t > 6) l.done = true; }
    }
    // The second picture catches the last of it: wider, redder, and mostly gone.
    for (const f of this.flashes) if (f.fresh) f.fresh = false; else if (f.t > 0) { if ((f.t -= dt) <= 0) for (const o of f.m) o.visible = false; else if (f.k) { f.k = 0; for (const o of f.m) { const u = o.material.uniforms; u.uHeat.value *= 0.3; u.uS.value.multiplyScalar(1.22); u.uSeed.value += 0.31; } } }
    if (this.lit) this.lit = false; else if (this.lt > 0) { this.lt -= dt; if (this.lt <= 0) { this.light.intensity = 0; this.burst.w = 0; } else if (this.lt < 0.02) { this.light.intensity *= 0.28; this.burst.w *= 0.28; } }
    const u = this.moteMat.uniforms, map = sun.shadow.map;
    if (map) { this.motes.visible = true; u.tSun.value = map.depthTexture; u.uSunM.value.copy(sun.shadow.matrix); }
    u.uT.value += dt; for (const b of u.uBlast.value) b.w += dt; u.uC.value.copy(camera.position).addScaledVector(camera.getWorldDirection(tv), 2.4); u.uPx.value = this.pxHeight * camera.projectionMatrix.elements[5] * 0.5;
    u.uTorchK.value = torch.on ? 1 : 0; u.uTorch.value.copy(torch.pos); u.uTorchD.value.copy(torch.dir);
  }
}
