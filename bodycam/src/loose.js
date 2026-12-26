// Everything in the building that is not nailed down: cans, chairs, boxes, signs, dropped
// pistols and magazines, and the glass in the windows. A thing lies still, costing nothing,
// until a bullet, a boot or a falling body touches it. Then it is a real rigid body with the
// weight and the shape of the model, and it stays where it ends up until the next round.
import * as THREE from 'three';
import { clamp, rand } from './util.js';

const V = (x = 0, y = 0, z = 0) => new THREE.Vector3(x, y, z), Q = () => new THREE.Quaternion(), ONE = V(1, 1, 1);
const a = V(), b = V(), c = V(), d = V(), e = V(), n = V(), r = V(), t = V(), u = V(), lo = V(), ld = V(), q = Q(), M = new THREE.Matrix4(), M2 = new THREE.Matrix4(), ray = new THREE.Ray(), hitP = V(), tri = [V(), V(), V()];

/** Weight in kilos, what it is made of, how much it bounces and grips. `thin`: a bullet goes straight through. */
export const LOOSE = {
  can_rusted: { m: 0.07, k: 'can', e: 0.42, mu: 0.35, thin: 1 }, oil_tin: { m: 0.3, k: 'can', e: 0.3, mu: 0.4, thin: 1 }, small_oil_can_01: { m: 0.3, k: 'can', e: 0.3, mu: 0.4, thin: 1 }, spray_paint_bottles: { m: 0.5, k: 'can', e: 0.3, mu: 0.4, thin: 1 },
  cardboard_box_01: { m: 0.7, k: 'card', e: 0.1, mu: 0.55, thin: 1 }, plastic_monobloc_chair_01: { m: 2.6, k: 'plastic', e: 0.25, mu: 0.42, thin: 1 }, SchoolChair_01: { m: 4.8, k: 'steel', e: 0.18, mu: 0.45 }, metal_stool_01: { m: 4.4, k: 'steel', e: 0.18, mu: 0.45 },
  plastic_crate_02: { m: 1.3, k: 'plastic', e: 0.24, mu: 0.42, thin: 1 }, industrial_pastic_container: { m: 2.2, k: 'plastic', e: 0.2, mu: 0.45, thin: 1 }, WetFloorSign_01: { m: 0.9, k: 'plastic', e: 0.22, mu: 0.4, thin: 1 }, multi_cleaner_5_litre: { m: 0.5, k: 'plastic', e: 0.28, mu: 0.4, thin: 1 }, plastic_jerrycan: { m: 1.1, k: 'plastic', e: 0.28, mu: 0.42, thin: 1 },
  metal_jerrycan_green: { m: 4, k: 'steel', e: 0.2, mu: 0.45 }, korean_fire_extinguisher_01: { m: 6, k: 'steel', e: 0.2, mu: 0.4 }, propane_tank: { m: 7, k: 'steel', e: 0.2, mu: 0.42 }, wooden_bucket_02: { m: 1.8, k: 'wood', e: 0.22, mu: 0.45 }, metal_toolbox: { m: 5, k: 'steel', e: 0.14, mu: 0.45 }, ammo_box: { m: 2, k: 'steel', e: 0.16, mu: 0.45 },
  old_tyre: { m: 8, k: 'rubber', e: 0.38, mu: 0.8 }, rusted_wheel_rim_01: { m: 6.5, k: 'steel', e: 0.25, mu: 0.42 }, trashbag: { m: 3, k: 'bag', e: 0.03, mu: 0.75, thin: 1 }, plastic_broom: { m: 0.7, k: 'wood', e: 0.25, mu: 0.4 }, pipe_wrench: { m: 1.3, k: 'steel', e: 0.2, mu: 0.45 }, binder_notebook: { m: 0.6, k: 'paper', e: 0.05, mu: 0.55, thin: 1 },
};
const GUN = { m: 0.8, k: 'steel', e: 0.16, mu: 0.42 }, MAG = { m: 0.12, k: 'mag', e: 0.18, mu: 0.45 };
const NOISE = { can: ['can', 0.55, 1], card: ['card', 0.55, 1], plastic: ['hollow', 0.6, 1], steel: ['metal', 0.34, 0.9], wood: ['knock', 0.6, 1], rubber: ['card', 0.7, 0.7], bag: ['cloth', 0.6, 0.7], paper: ['cloth', 0.4, 1.2], mag: ['magIn', 0.5, 0.85] };
/** What the marks and dust of a bullet strike should look like. */
const SKIN = { can: 'steel', steel: 'steel', card: 'cardboard', plastic: 'plastic', wood: 'wood', rubber: 'rubber', bag: 'plastic', paper: 'cardboard', mag: 'steel' };
const DIRS = []; for (const y of [-1, -0.45, 0, 0.45, 1]) for (let i = 0; i < 10; i++) DIRS.push(V(Math.cos(i * 0.6283) * Math.sqrt(1 - y * y * 0.62), y, Math.sin(i * 0.6283) * Math.sqrt(1 - y * y * 0.62)).normalize());

class Thing {
  constructor(name, spec, parts, pos, rot) { Object.assign(this, { name, spec, parts, on: false, moved: false, still: 0, said: 0, slid: 0, box: null }); this.m = spec.m; this.p = pos.clone(); this.q = rot.clone(); this.p0 = pos.clone(); this.q0 = rot.clone(); this.v = V(); this.w = V(); this.pp = V(); this.rp = V(); this.rq = Q(); this.same = this.held = 0; }
  /** `pts` are model points seen from the thing's own centre. */
  shape(pts) {
    const B = new THREE.Box3().setFromPoints(pts); B.getSize(this.h = V()).multiplyScalar(0.5); this.h.max(a.setScalar(0.004)); this.rad = 0; const set = new Set(); for (const D of DIRS) { let k = -1, m = -1e9; for (let i = 0; i < pts.length; i++) { const x = pts[i].dot(D); if (x > m + 1e-6) { m = x; k = i; } } set.add(k); }
    this.pts = []; for (const i of set) { const x = pts[i]; if (!this.pts.some((y) => y.distanceToSquared(x) < 4e-5)) this.pts.push(x.clone()); this.rad = Math.max(this.rad, x.length()); } const { x, y, z } = this.h, k = 3 / this.m; this.inv = V(k / (y * y + z * z + 1e-5), k / (x * x + z * z + 1e-5), k / (x * x + y * y + 1e-5)); this.at = this.pts.map(() => V());
  }
  /** World-space inverse inertia times a vector. */
  spin(x, out) { return out.copy(x).applyQuaternion(q.copy(this.q).invert()).multiply(this.inv).applyQuaternion(this.q); }
  speedAt(x, out) { return out.crossVectors(this.w, d.copy(x).sub(this.p)).add(this.v); }
  impulse(j, at) { this.v.addScaledVector(j, 1 / this.m); this.w.add(this.spin(e.copy(at).sub(this.p).cross(j), d)); const w = this.w.length(); if (w > 34) this.w.multiplyScalar(34 / w); }
  /** Impulse needed along x at a point for one metre per second of change. */
  give(x, at) { e.copy(at).sub(this.p); this.spin(c.crossVectors(e, x), d); return 1 / this.m + d.cross(e).dot(x); }
}

export class Loose {
  constructor(world, fx, audio) {
    this.w = world; this.fx = fx; this.audio = audio; this.all = []; this.awake = []; this.dropped = [];
    for (const g of world.movable || []) this.add(g); this.panes = new Panes(world, fx, audio); fx.things = this;
  }
  /** One prop as the level has it. */
  add({ name, meshes, rot }) {
    const pts = [], iq = q.copy(rot).invert().clone(); for (const m of meshes) { const P = m.geometry.attributes.position, step = Math.max(1, Math.floor(P.count / 1800)); for (let i = 0; i < P.count; i += step) pts.push(V().fromBufferAttribute(P, i).applyMatrix4(m.matrix).applyQuaternion(iq)); }
    const mid = new THREE.Box3().setFromPoints(pts).getCenter(V()); for (const x of pts) x.sub(mid); const o = new Thing(name, LOOSE[name], null, mid.applyQuaternion(rot), rot); o.shape(pts);
    M.compose(o.p, o.q, ONE).invert(); o.parts = meshes.map((m) => ({ m, rel: M.clone().multiply(m.matrix), home: m.matrix.clone() })); for (const m of meshes) m.userData.surface = SKIN[o.spec.k];
    o.box = this.w.boxes.find((B) => Math.hypot(B.x - o.p.x, B.y + o.p.z) < 0.09 && B.z1 > o.p.y - o.h.y * 0.5 && B.z0 < o.p.y && B.z1 < o.p.y + o.h.y + o.h.z + 0.1 && Math.max(B.hx, B.hy) < o.rad * 1.15) || null; this.all.push(o);
  }
  /** A real object let go of: a pistol, a magazine. */
  drop(obj, vel, gun) {
    this.w.scene.attach(obj); obj.matrixAutoUpdate = true; obj.updateMatrixWorld(true); const iq = Q().copy(obj.quaternion).invert(), pts = []; obj.traverse((m) => { if (!m.isMesh || !m.visible) return; const P = m.geometry.attributes.position, s = Math.max(1, Math.floor(P.count / 500)); for (let i = 0; i < P.count; i += s) pts.push(V().fromBufferAttribute(P, i).applyMatrix4(m.matrixWorld).sub(obj.position).applyQuaternion(iq)); }); if (!pts.length) return null;
    const mid = new THREE.Box3().setFromPoints(pts).getCenter(V()); for (const x of pts) x.sub(mid); const o = new Thing(gun ? 'gun' : 'mag', gun ? GUN : MAG, null, mid.clone().applyQuaternion(obj.quaternion).add(obj.position), obj.quaternion); o.obj = obj; o.mid = mid; o.shape(pts); o.v.copy(vel); o.w.set(rand(-7, 7), rand(-4, 4), rand(-7, 7)); this.all.push(o); this.dropped.push(o); this.wake(o);
    if (this.dropped.length > 26) { const x = this.dropped.shift(); x.obj.removeFromParent(); this.all.splice(this.all.indexOf(x), 1); this.awake = this.awake.filter((y) => y !== x); } return o;
  }
  wake(o) {
    o.still = o.same = o.held = 0; if (o.on) return; o.on = true; o.age = 0; o.pp.copy(o.p); this.awake.push(o);
    if (!o.moved) {
      o.moved = true; if (o.box) { this.w.unbox(o.box); } for (const x of o.parts || []) this.w.castAlone(x.m, true);
      for (const x of this.all) if (!x.on && x !== o && x.p.y > o.p.y + 0.02 && Math.hypot(x.p.x - o.p.x, x.p.z - o.p.z) < o.rad + x.rad * 0.6 && x.p.y - x.h.y < o.p.y + o.rad + 0.06) this.wake(x); // whatever stood on it comes too
    }
  }
  /** Everything back on its shelf, every pane back in its frame. */
  reset() {
    for (const o of this.dropped) { o.obj.removeFromParent(); this.all.splice(this.all.indexOf(o), 1); } this.dropped = []; this.awake = [];
    for (const o of this.all) { o.on = false; o.v.set(0, 0, 0); o.w.set(0, 0, 0); if (!o.moved) continue; o.moved = false; o.p.copy(o.p0); o.q.copy(o.q0); if (o.box) this.w.rebox(o.box); for (const x of o.parts) { x.m.matrix.copy(x.home); x.m.matrixWorldNeedsUpdate = true; this.w.castAlone(x.m, false); } this.place(o, true); }
    this.panes.reset();
  }

  // ------------------------------------------------------------------ what touches it
  /** Nearest thing along a line of fire. */
  shot(o, dir, far) {
    let best = null; for (const x of this.all) {
      a.copy(x.p).sub(o); const s = a.dot(dir); if (s < -x.rad || s > far + x.rad || a.lengthSq() - s * s > x.rad * x.rad) continue; q.copy(x.q).invert(); lo.copy(o).sub(x.p).applyQuaternion(q); ld.copy(dir).applyQuaternion(q); let t0 = 0, t1 = best ? best.t : far; for (const k of ['x', 'y', 'z']) { const i = 1 / (ld[k] || 1e-9), h = x.h[k] + 0.003, p = (-h - lo[k]) * i, s2 = (h - lo[k]) * i; t0 = Math.max(t0, Math.min(p, s2)); t1 = Math.min(t1, Math.max(p, s2)); } if (t0 > t1) continue;
      const list = x.parts ? x.parts.map((y) => y.m) : []; if (!list.length) x.obj.traverse((m) => m.isMesh && m.visible && list.push(m));
      for (const m of list) {
        M.copy(x.parts ? m.matrix : m.matrixWorld).invert(); ray.origin.copy(o).applyMatrix4(M); ray.direction.copy(dir).transformDirection(M); const sc = a.copy(dir).applyMatrix4(M2.copy(M).setPosition(0, 0, 0)).length(), g = m.geometry, P = g.attributes.position, I = g.index, L = m.userData.lod?.[Math.min(1, m.userData.lod.length - 1)], s0 = L ? L[0] : 0, cnt = L ? L[1] : (I || P).count;
        for (let i = s0; i < s0 + cnt; i += 3) { for (let k = 0; k < 3; k++) tri[k].fromBufferAttribute(P, I ? I.getX(i + k) : i + k); if (!ray.intersectTriangle(tri[0], tri[1], tri[2], false, hitP)) continue; const T = hitP.distanceTo(ray.origin) / sc; if (T < (best ? best.t : far)) { const N = V().crossVectors(b.copy(tri[1]).sub(tri[0]), c.copy(tri[2]).sub(tri[0])).applyMatrix4(M2.copy(M).invert().setPosition(0, 0, 0)).normalize(); if (N.dot(dir) > 0) N.negate(); best = { t: T, thing: x, normal: N }; } }
      }
    }
    if (best) { best.point = V().copy(o).addScaledVector(dir, best.t); best.skin = SKIN[best.thing.spec.k]; } return best;
  }
  /** A bullet through or into it. A light tin takes little of the bullet with it, a steel bottle takes all. */
  strike(h, dir) { const x = h.thing, j = Math.min(x.spec.thin ? 0.16 + x.m * 0.5 : 2.4, x.m * 5.5) * rand(0.75, 1.15); this.wake(x); x.impulse(t.copy(dir).multiplyScalar(j).addScaledVector(h.normal, -j * 0.12).add(u.set(0, j * 0.16, 0)), h.point); this.say(x, 2.4, 1.3); }
  blast(p, k = 1) { for (const x of this.all) { a.copy(x.p).sub(p); const l = a.length(); if (l > 11 || (l > 2 && !this.w.clear(p, x.p))) continue; this.wake(x); a.divideScalar(l || 1); a.y = Math.abs(a.y) + 0.35; const j = k * Math.min(x.m * 9, 26 / (0.6 + l * l * 0.25)) * clamp(x.rad * 2.2, 0.3, 1.2); x.impulse(a.normalize().multiplyScalar(j), b.copy(x.p).add(c.set(rand(-1, 1), rand(-1, 0.3), rand(-1, 1)).multiply(x.h))); } this.panes.blast(p); }
  /** Boots and shins. Returns how much it holds the walker up. */
  walk(pos, vel, dt, rp = 0.23) {
    const sp = Math.hypot(vel.x, vel.z); if (sp < 0.25) return 0; let drag = 0;
    for (const x of this.all) {
      const dx = x.p.x - pos.x, dz = x.p.z - pos.z, R = x.rad + rp + 0.08; if (dx * dx + dz * dz > R * R || x.p.y - x.rad > 1.1) continue; q.copy(x.q).invert(); const y = clamp(x.p.y, 0.08, 0.42); a.set(pos.x, y, pos.z).sub(x.p).applyQuaternion(q); b.copy(a).clamp(c.copy(x.h).negate(), x.h); b.applyQuaternion(x.q).add(x.p); if (b.y > 0.9) continue; // the nearest part of it to the shin
      n.set(b.x - pos.x, 0, b.z - pos.z); let l = n.length(); if (l > rp + (x.on || !x.box ? 0 : 0.075)) continue; if (l < 0.02) n.set(vel.x, 0, vel.z).normalize(); else n.divideScalar(l); const into = vel.x * n.x + vel.z * n.z; if (into < 0.3) continue; if (!x.on && x.box && x.m > 3 && into < 0.6) continue; this.wake(x);
      x.speedAt(b, t); const need = into * (x.m < 1.5 ? rand(1.05, 1.5) : 1) - t.dot(n); if (need > 0) { const j = Math.min(need / x.give(n, b), x.m * 0.9 + 0.5); u.copy(n).multiplyScalar(j); if (x.m < 1.5) u.y += j * rand(0.1, 0.45); x.impulse(u, b); if (need > 0.8) this.say(x, need * 0.8, 1); if (x.m > 2) drag = Math.max(drag, clamp(x.m * 0.09, 0, 0.6)); } if (l < rp) { x.p.x += n.x * (rp - l) * 0.35; x.p.z += n.z * (rp - l) * 0.35; }
    } return drag;
  }
  /** A body coming down on furniture. */
  fall(rag, dt) { if (!rag || rag.done) return; for (const x of this.all) { const P = rag.p; if (Math.abs(x.p.x - P[0].x) > 1.8 || Math.abs(x.p.z - P[0].z) > 1.8) continue; for (let i = 0; i < P.length; i++) { a.copy(P[i]).sub(rag.o[i]).multiplyScalar(90); const v = a.length(); if (v < 0.9) continue; q.copy(x.q).invert(); b.copy(P[i]).sub(x.p).applyQuaternion(q); c.copy(b).clamp(d.copy(x.h).negate(), x.h); if (b.distanceTo(c) > 0.13) continue; b.copy(c).applyQuaternion(x.q).add(x.p); this.wake(x); const j = Math.min(x.m * 1.6, 1.4) * Math.min(1, v * 0.5); x.impulse(t.copy(a).multiplyScalar(j / v), b); } } }
  say(x, v, k = 1) { const now = this.fx.now || 0; if (now - x.said < 0.07) return; x.said = now; const S = NOISE[x.spec.k]; this.audio.play(S[0], { gain: clamp(v * 0.42, 0.06, 1.1) * S[1] * k, pos: x.p.clone(), wet: 0.7, rate: S[2] * clamp(1.25 - Math.log10(1 + x.m) * 0.45, 0.6, 1.3) }); }

  // ------------------------------------------------------------------ physics
  update(dt) {
    this.panes.update(dt); if (!this.awake.length) return; const N = clamp(Math.ceil(dt * 110), 1, 5), h = dt / N; for (const x of this.awake) x.felt = 0; for (let k = 0; k < N; k++) for (const x of this.awake) { this.step(x, h); x.felt += x.touch; }
    for (const x of this.awake) {
      this.place(x); x.age = (x.age || 0) + dt; const lazy = 1 + Math.min(3, x.age * 0.6), quiet = x.v.lengthSq() < 0.006 * lazy && x.w.lengthSq() < 0.09 * lazy; x.still = quiet && x.felt ? x.still + dt : 0;
      // Something flat rattles on its corners without going anywhere. What stays in one place that long has come to rest.
      if (x.rp.distanceTo(x.p) > 0.004 * lazy || x.rq.angleTo(x.q) > 0.07 * lazy) { x.rp.copy(x.p); x.rq.copy(x.q); x.same = x.held = 0; } else { x.same += dt; if (x.felt) x.held += dt; if (x.same > 0.4 && x.held > 0.1) x.still = 9; }
      if (x.p.y < -3) { x.still = 9; x.p.y = -3; }
      if (x.slip > 0.35 && x.m > 2 && x.felt && (x.slid -= dt) < 0) { x.slid = 0.16; this.audio.play('scrape', { gain: clamp(x.slip * 0.22, 0.05, 0.4), pos: x.p.clone(), wet: 0.7, rate: rand(0.85, 1.15) * (x.spec.k === 'steel' ? 1.3 : 0.9) }); }
    }
    this.awake = this.awake.filter((x) => { if (x.still < 0.35) return true; x.on = false; x.v.set(0, 0, 0); x.w.set(0, 0, 0); return false; });
  }
  step(x, h) {
    x.v.y -= 9.8 * h; const air = Math.exp(-h * (x.m < 0.15 ? 0.5 : 0.12)); x.v.multiplyScalar(air); x.w.multiplyScalar(Math.exp(-h * 0.7)); const v = x.v.length(); if (v > 14) x.v.multiplyScalar(14 / v); x.pp.copy(x.p); x.p.addScaledVector(x.v, h); const w = x.w.length(); if (w > 1e-4) x.q.premultiply(q.setFromAxisAngle(a.copy(x.w).divideScalar(w), w * h)).normalize(); x.touch = 0; x.slip = 0;
    // The middle may not pass through anything, then no corner may stick into anything.
    a.copy(x.p).sub(x.pp); const l = a.length(); if (l > 1e-4) { const H = this.w.raycast(x.pp, a.divideScalar(l), l + 0.01); if (H) { x.p.copy(H.point).addScaledVector(H.normal, 0.012); this.contact(x, H.point.clone(), H.normal, 0, null, h); } }
    let push = 0; const pn = V(), out = x.at; for (let i = 0; i < x.pts.length; i++) {
      const p = out[i].copy(x.pts[i]).applyQuaternion(x.q).add(x.p); let N = null, deep = 0; if (p.y < 0.001) { N = r.set(0, 1, 0); deep = 0.001 - p.y; }
      if (x.near) { t.copy(p).sub(x.p); const L = t.length(), H = this.w.raycast(x.p, t.divideScalar(L), L); if (H && H.normal.dot(t) < -0.05) { const D = (L - H.distance) * -H.normal.dot(t); if (D > deep) { deep = D; N = r.copy(H.normal); } } }
      if (N) { this.contact(x, p, N, deep, null, h); if (deep > push) { push = deep; pn.copy(N); } }
    }
    if (push > 0) x.p.addScaledVector(pn, Math.max(0, push - 0.001) * 0.5);
    if (x.touch && x.w.lengthSq() < 16 && x.v.lengthSq() < 0.0625) { x.w.multiplyScalar(Math.exp(-h * 14)); x.v.multiplyScalar(Math.exp(-h * 5)); } // the last bit of wobble goes into the floor
    // Only look for walls and tables when there are some within reach. The boxes know, roughly.
    if (!x.look || x.look.distanceToSquared(x.p) > 0.04) { (x.look ||= V()).copy(x.p); x.near = this.w.nearSolid(x.p, x.rad + 0.32); }
    for (const y of this.all) if (y !== x && y.rad + x.rad > Math.abs(y.p.x - x.p.x) && y.p.distanceToSquared(x.p) < (y.rad + x.rad) ** 2) this.meet(x, y, h);
  }
  /** One corner against one surface, `y` when that surface is another loose thing. */
  contact(x, p, N, deep, y, h) {
    x.touch++; x.speedAt(p, u); if (y) u.sub(y.speedAt(p, t)); const vn = u.dot(N), rest = vn < -0.7 ? x.spec.e : 0, bias = Math.min(1.2, Math.max(0, deep - 0.002) * 12); if (vn < -0.45) this.say(x, -vn); if (vn >= bias) return; const kn = x.give(N, p) + (y?.on ? y.give(N, p) : 0), jn = Math.max(0, (-(1 + rest) * vn + bias) / kn / (x.touch > 2 ? 1.5 : 1)), tang = V().copy(u).addScaledVector(N, -vn), vt = tang.length(), J = V().copy(N).multiplyScalar(jn); x.slip = Math.max(x.slip, vt);
    if (vt > 1e-4) { tang.divideScalar(vt); const jt = Math.min(vt / (x.give(tang, p) + (y?.on ? y.give(tang, p) : 0)), x.spec.mu * jn); J.addScaledVector(tang, -jt); } x.impulse(J, p); if (y) { if (!y.on && jn > y.m * 0.14) this.wake(y); if (y.on) y.impulse(J.negate(), p); }
  }
  meet(x, y, h) {
    const iq = Q().copy(y.q).invert(); for (const P of x.at) { b.copy(P).sub(y.p).applyQuaternion(iq); const ex = y.h.x - Math.abs(b.x), ey = y.h.y - Math.abs(b.y), ez = y.h.z - Math.abs(b.z); if (ex < 0 || ey < 0 || ez < 0) continue; const m = Math.min(ex, ey, ez), N = m === ex ? V(Math.sign(b.x) || 1, 0, 0) : m === ey ? V(0, Math.sign(b.y) || 1, 0) : V(0, 0, Math.sign(b.z) || 1); N.applyQuaternion(y.q); this.contact(x, P, N, Math.min(m, 0.05), y, h); x.p.addScaledVector(N, Math.min(m, 0.03) * 0.25); }
  }
  place(x) {
    if (x.obj) { x.obj.quaternion.copy(x.q); x.obj.position.copy(x.mid).negate().applyQuaternion(x.q).add(x.p); return; } M.compose(x.p, x.q, ONE); for (const y of x.parts) { y.m.matrix.multiplyMatrices(M, y.rel); y.m.matrixWorldNeedsUpdate = true; y.m.userData.at?.copy(y.m.geometry.boundingSphere.center).applyMatrix4(y.m.matrix); }
  }
  /** Something is on the move close enough for its shadow to matter. */
  busy(p) { return this.awake.some((x) => x.p.distanceToSquared(p) < 400); }
}

/** Broken glass: next to nothing seen square on, a bright line along the edges, a mirror at a slant. */
const SHARD = (world) => new THREE.ShaderMaterial({
  transparent: true, depthWrite: false, side: THREE.DoubleSide, toneMapped: false, uniforms: { uSun: { value: world.sunDir } },
  vertexShader: 'attribute vec3 lit; attribute vec3 edge; varying vec3 vL, vE, w; void main(){ vL = lit; vE = edge; w = position; gl_Position = projectionMatrix * viewMatrix * vec4(position, 1.0); }',
  fragmentShader: `varying vec3 vL, vE, w; uniform vec3 uSun; void main(){ vec3 n = normalize(cross(dFdx(w), dFdy(w)) + 1e-9), v = normalize(w - cameraPosition); float s = abs(dot(n, v)), f = 0.05 + 0.95 * pow(1.0 - s, 4.0); vec3 fe = max(fwidth(vE), vec3(1e-4)), q = smoothstep(vec3(0.0), fe * 1.4 + 0.012, vE); float rim = 1.0 - min(q.x, min(q.y, q.z));
    float g = pow(max(dot(reflect(v, dot(n, v) > 0.0 ? -n : n), uSun), 0.0), 90.0) * smoothstep(0.12, 0.5, max(vL.r, vL.g)); gl_FragColor = vec4(vL * (1.0 + 0.9 * rim) + vec3(1.0, 0.93, 0.8) * g * 5.0, clamp(0.10 + 0.42 * rim + 0.6 * f + g, 0.0, 0.95)); }`,
});
const FLY = 220, HANG = 260, MARKS = 24;
/** The windows. A pane takes a clean hole and a web of cracks, or it goes. What is left stays in the frame. */
class Panes {
  constructor(world, fx, audio) {
    this.w = world; this.fx = fx; this.audio = audio; const g = world.glassMesh?.geometry; this.list = []; if (!g) return; this.g = g; this.I0 = g.index.array.slice(); const P = g.attributes.position, I = this.I0, up = new Int32Array(P.count).map((_, i) => i), top = (i) => { while (up[i] !== i) i = up[i] = up[up[i]]; return i; }, same = new Map();
    for (let i = 0; i < P.count; i++) { const k = `${P.getX(i).toFixed(3)},${P.getY(i).toFixed(3)},${P.getZ(i).toFixed(3)}`; if (same.has(k)) up[top(i)] = top(same.get(k)); else same.set(k, i); } for (let i = 0; i < I.length; i += 3) { up[top(I[i])] = top(I[i + 1]); up[top(I[i + 1])] = top(I[i + 2]); }
    const by = new Map(); for (let i = 0; i < I.length; i += 3) { const k = top(I[i]); if (!by.has(k)) by.set(k, []); by.get(k).push(i); }
    for (const T of by.values()) { const B = new THREE.Box3(); for (const i of T) for (let k = 0; k < 3; k++) B.expandByPoint(a.fromBufferAttribute(P, I[i + k])); const s = B.getSize(V()), ax = s.x < s.z ? 'x' : 'z'; this.list.push({ T, B, ax, at: B.min[ax], o: ax === 'x' ? 'z' : 'x', whole: T.length === 2, gone: false, holes: 0 }); }
    const soup = (cap) => { const q2 = new THREE.BufferGeometry(); q2.setAttribute('position', new THREE.BufferAttribute(new Float32Array(cap * 9), 3).setUsage(THREE.DynamicDrawUsage)); q2.setAttribute('normal', new THREE.BufferAttribute(new Float32Array(cap * 9), 3)); q2.setDrawRange(0, 0); q2.setAttribute('lit', new THREE.BufferAttribute(new Float32Array(cap * 9), 3)); q2.setAttribute('edge', new THREE.BufferAttribute(new Float32Array(cap * 9).map((_, i) => (i % 9 % 4 === 0 ? 1 : 0)), 3)); const m = new THREE.Mesh(q2, SHARD(world)); m.frustumCulled = false; m.renderOrder = 5; world.scene.add(m); return m; };
    this.stay = soup(HANG); this.stayN = 0; this.fly = soup(FLY); this.bits = []; this.bi = 0;
    // Cracks: a white web round a small dark hole.
    const cv = document.createElement('canvas'); cv.width = cv.height = 256; const x = cv.getContext('2d'); x.translate(128, 128); x.lineCap = 'round'; const R = []; for (let i = 0; i < 13; i++) { let an = i / 13 * 6.283 + rand(-0.2, 0.2), px = 0, py = 0; const pts = [[0, 0]], len = rand(38, 122); for (let l = 0; l < len; l += 13) { an += rand(-0.14, 0.14); px += Math.cos(an) * 13; py += Math.sin(an) * 13; pts.push([px, py]); } R.push(pts); }
    for (const pts of R) for (let i = 1; i < pts.length; i++) { x.strokeStyle = `rgba(235,242,240,${0.85 * (1 - i / 11)})`; x.lineWidth = 2.1 * (1 - i / 14); x.beginPath(); x.moveTo(...pts[i - 1]); x.lineTo(...pts[i]); x.stroke(); } for (const k of [1, 2, 4]) for (let i = 0; i < R.length; i++) { const p0 = R[i][k], p1 = R[(i + 1) % R.length][k]; if (!p0 || !p1 || Math.random() < 0.25 * k) continue; x.strokeStyle = `rgba(230,238,236,${0.5 - k * 0.07})`; x.lineWidth = 1; x.beginPath(); x.moveTo(...p0); x.lineTo(...p1); x.stroke(); }
    const gr = x.createRadialGradient(0, 0, 3, 0, 0, 17); gr.addColorStop(0, 'rgba(12,14,14,.95)'); gr.addColorStop(0.32, 'rgba(12,14,14,.9)'); gr.addColorStop(0.42, 'rgba(240,246,244,.95)'); gr.addColorStop(1, 'rgba(235,240,238,0)'); x.fillStyle = gr; x.fillRect(-20, -20, 40, 40); const map = new THREE.CanvasTexture(cv); map.colorSpace = THREE.SRGBColorSpace;
    this.web = new THREE.InstancedMesh(new THREE.PlaneGeometry(1, 1), new THREE.MeshBasicMaterial({ map, transparent: true, depthWrite: false, side: THREE.DoubleSide, toneMapped: false, color: 0x565c59 }), MARKS); this.web.frustumCulled = false; this.web.renderOrder = 6; this.wi = 0; world.scene.add(this.web); this.reset();
  }
  reset() { if (!this.g) return; this.g.index.array.set(this.I0); this.g.index.needsUpdate = true; for (const p of this.list) { p.gone = false; p.holes = 0; } this.stayN = 0; this.stay.geometry.setDrawRange(0, 0); this.fly.geometry.setDrawRange(0, 0); this.bits.length = 0; this.bi = 0; for (let i = 0; i < MARKS; i++) this.web.setMatrixAt(i, M.makeScale(0, 0, 0)); this.web.instanceMatrix.needsUpdate = true; }
  /** Panes on the way of a bullet, up to whatever stops it. */
  cross(o, dir, far) {
    if (!this.g) return; const P = this.g.attributes.position; for (const p of this.list) {
      if (p.gone || Math.abs(dir[p.ax]) < 1e-4) continue; const s = (p.at - o[p.ax]) / dir[p.ax]; if (s < 0.02 || s > far) continue; const y = o.y + dir.y * s, w = o[p.o] + dir[p.o] * s; if (y < p.B.min.y || y > p.B.max.y || w < p.B.min[p.o] || w > p.B.max[p.o]) continue; const at = V(); at[p.ax] = p.at; at[p.o] = w; at.y = y;
      if (!p.whole && !p.T.some((i) => new THREE.Triangle(V().fromBufferAttribute(P, this.I0[i]), V().fromBufferAttribute(P, this.I0[i + 1]), V().fromBufferAttribute(P, this.I0[i + 2])).containsPoint(at))) continue; this.hit(p, at, dir);
    }
  }
  hit(p, at, dir, force = false) {
    if (p.whole && !force && !p.holes && Math.random() < 0.42) { // a clean hole
      p.holes++; const s = rand(0.34, 0.62), k = this.wi++ % MARKS; M.makeRotationY(p.ax === 'x' ? Math.PI / 2 : 0).multiply(M2.makeRotationZ(rand(6.28))).scale(a.set(s, s, 1)).setPosition(at.x - (p.ax === 'x' ? Math.sign(dir.x) * 0.004 : 0), at.y, at.z - (p.ax === 'z' ? Math.sign(dir.z) * 0.004 : 0)); this.web.setMatrixAt(k, M); this.web.instanceMatrix.needsUpdate = true; p.mark = k; this.audio.play('smash', { gain: 0.35, pos: at, wet: 0.9, rate: 1.5 }); this.audio.play('glass', { gain: 0.4, pos: at, wet: 0.8 });
      for (let i = 0; i < 5; i++) this.fx.puff(at, V(rand(-1, 1), rand(-0.6, 1), rand(-1, 1)).addScaledVector(dir, -1.2), { size: rand(0.006, 0.012), grow: 0, life: rand(0.2, 0.5), a: 0.8, drag: 1, lift: -9 }); return;
    }
    p.gone = true; const I = this.g.index.array; for (const i of p.T) I[i] = I[i + 1] = I[i + 2] = 0; this.g.index.needsUpdate = true; if (p.mark !== undefined) { this.web.setMatrixAt(p.mark, M.makeScale(0, 0, 0)); this.web.instanceMatrix.needsUpdate = true; p.mark = undefined; }
    this.audio.play('smash', { gain: p.whole ? 1 : 0.5, pos: at, wet: 1.1, carry: 1.6, rate: rand(0.9, 1.15) }); const pt = (w, y) => { const v = V(); v[p.ax] = p.at; v[p.o] = w; v.y = y; return v; };
    if (!p.whole) { const P = this.g.attributes.position; for (const i of p.T) this.send([0, 1, 2].map((k) => V().fromBufferAttribute(P, this.I0[i + k])), at, dir); return; }
    // Long cracks run from the hole to the frame, and one ring round it. The middle falls out, some of the rim holds on.
    const x0 = p.B.min[p.o], x1 = p.B.max[p.o], y0 = p.B.min.y, y1 = p.B.max.y, cx = at[p.o], cy = at.y, n0 = 13, rim = [], ring = []; for (let i = 0; i < n0; i++) { const an = (i + rand(-0.32, 0.32)) / n0 * 6.283, dx = Math.cos(an), dy = Math.sin(an), k = Math.min(dx > 0 ? (x1 - cx) / dx : dx < 0 ? (x0 - cx) / dx : 9, dy > 0 ? (y1 - cy) / dy : dy < 0 ? (y0 - cy) / dy : 9); rim.push([cx + dx * k, cy + dy * k]); const m = rand(0.3, 0.82); ring.push([cx + dx * k * m, cy + dy * k * m]); }
    for (let i = 0; i < n0; i++) { const j = (i + 1) % n0, A = pt(...ring[i]), B = pt(...ring[j]), C = pt(...rim[j]), D = pt(...rim[i]), corner = [[x0, y0], [x1, y0], [x1, y1], [x0, y1]].find(([X, Y]) => (Math.abs(rim[i][0] - X) < 1e-4 && Math.abs(rim[j][1] - Y) < 1e-4) || (Math.abs(rim[j][0] - X) < 1e-4 && Math.abs(rim[i][1] - Y) < 1e-4)); this.send([pt(cx, cy), A, B], at, dir); const keep = Math.random() < 0.52; for (const T of [[A, B, C], [A, C, D], ...(corner ? [[D, C, pt(...corner)]] : [])]) if (keep) this.hang(T); else this.send(T, at, dir); }
  }
  hang(T) { if (this.stayN >= HANG) return; const g = this.stay.geometry; this.fx.lightAt(T[0], t); t.multiplyScalar(1.6); T.forEach((v, k) => t.toArray(g.attributes.lit.array, (this.stayN * 3 + k) * 3)); g.attributes.lit.needsUpdate = true; T.forEach((v, k) => v.toArray(g.attributes.position.array, (this.stayN * 3 + k) * 3)); g.attributes.position.needsUpdate = true; g.setDrawRange(0, ++this.stayN * 3); }
  send(T, at, dir) {
    const p = V().add(T[0]).add(T[1]).add(T[2]).divideScalar(3), near = Math.exp(-p.distanceTo(at) * 5), side = Math.random() < 0.7 ? 1 : -1, v = V(rand(-0.3, 0.3), rand(-0.4, 0.5), rand(-0.3, 0.3)).addScaledVector(dir, side * rand(0.2, 1.1) + side * near * rand(0.5, 2.4)), o = { p, v, q: Q(), ax: V(rand(-1, 1), rand(-1, 1), rand(-1, 1)).normalize(), w: rand(2, 11), T: T.map((x) => x.clone().sub(p)), wait: Math.random() < 0.35 ? rand(0.02, 0.5) * (1 - near) : 0, on: true };
    this.bits[this.bi++ % FLY] = o; this.draw((this.bi - 1) % FLY, o); this.fly.geometry.setDrawRange(0, Math.min(FLY, this.bits.length) * 3); this.live = true;
  }
  draw(i, o) { const A = this.fly.geometry.attributes.position; if (!((o.f = (o.f || 0) + 1) % 6 - 1) || !o.on) { const L = this.fly.geometry.attributes.lit; this.fx.lightAt(o.p, t); t.multiplyScalar(1.6); for (let k = 0; k < 3; k++) t.toArray(L.array, (i * 3 + k) * 3); L.needsUpdate = true; } for (let k = 0; k < 3; k++) a.copy(o.T[k]).applyQuaternion(o.q).add(o.p).toArray(A.array, (i * 3 + k) * 3); A.needsUpdate = true; }
  blast(p) { for (const x of this.list) { if (x.gone) continue; x.B.getCenter(a); const l = a.distanceTo(p); if (l > 14 || Math.random() < l / 18) continue; const at = a.clone(); if (!this.w.clear(p, b.copy(at).lerp(p, 0.3 / Math.max(l, 0.4)))) continue; this.hit(x, at, V().copy(at).sub(p).normalize(), true); } }
  update(dt) {
    if (!this.live) return; let any = false; this.bits.forEach((o, i) => {
      if (!o.on) return; any = true; if (o.wait > 0) { o.wait -= dt; return; } o.v.y -= 9.8 * dt; o.v.multiplyScalar(Math.exp(-dt * 0.35)); const l = o.v.length() * dt; let H = l > 1e-4 ? this.w.raycast(o.p, a.copy(o.v).normalize(), l + 0.004) : null; if (!H && o.p.y + o.v.y * dt < 0.004) H = { point: b.copy(o.p).setY(0.004), normal: c.set(0, 1, 0) };
      if (H) { const N = H.normal, hard = -o.v.dot(N); o.p.copy(H.point).addScaledVector(N, 0.004); if (hard > 1.2 && Math.random() < 0.3) this.audio.play('glass', { gain: clamp(hard * 0.07, 0.05, 0.4), pos: o.p.clone(), wet: 0.8, rate: rand(0.85, 1.3) }); o.v.addScaledVector(N, hard * 1.18).multiplyScalar(0.45); o.w *= 0.4; o.n = (o.n || 0) + 1; if (N.y > 0.6) { const f = t.copy(o.T[1]).sub(o.T[0]).cross(u.copy(o.T[2]).sub(o.T[0])).normalize().applyQuaternion(o.q); o.q.premultiply(q.setFromUnitVectors(f, r.set(0, f.y < 0 ? -1 : 1, 0))); if (hard < 0.9 || o.n > 4) o.on = false; } } else { o.p.addScaledVector(o.v, dt); o.q.premultiply(q.setFromAxisAngle(o.ax, o.w * dt)); }
      if (o.p.y < -4) o.on = false; this.draw(i, o);
    }); this.live = any;
  }
}
