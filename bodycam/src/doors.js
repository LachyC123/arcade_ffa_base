// Doors. Sheet steel leaves on tired hinges, latches long broken, so they swing both ways.
// Nobody presses a key for them: whoever walks at one puts a hand on it, whoever runs at one
// goes through it shoulder first, and it goes on swinging, creaking and banging behind them.
// What is behind a closed one cannot be seen, is heard dully, and can be shot through.
//
// Angles are in the map plane (x east, y north), anticlockwise. On the leaf itself `u` runs from
// the hinge to the edge with the handle and `v` is across it.
import * as THREE from 'three';
import { angDiff, clamp, lerp, rand } from './util.js';

const V = (x = 0, y = 0, z = 0) => new THREE.Vector3(x, y, z), D2R = Math.PI / 180, T = 0.0235, HOLES = 40;
const a = V(), b = V(), c = V(), n = V(), X = V(), q = new THREE.Quaternion(), roll = new THREE.Quaternion(), M = new THREE.Matrix4(), I = new THREE.Matrix4(), ONE = V(1, 1, 1), ZZ = V(0, 0, 1);

/**
 * Hinge, the angle each leaf has in the level file, the angle at which it is shut, width and height. `to` moves the hinge into its
 * frame and `fit` makes the leaf fill it. `frame`: the opening, for the two that never had a frame: both sides along the leaf, and the top.
 */
const LEAVES = [
  { zone: 'offA', x: -3.02, y: 4.55, as: 175, shut: 270, w: 1.05, h: 2.09, to: [-3.02, 4.54], fit: [1.078, 2.108] },
  { zone: 'offB', x: -3.04, y: 11.45, as: 200, shut: 90, w: 1.05, h: 2.09, to: [-3.022, 11.452], fit: [1.076, 2.108] },
  { zone: 'offD', x: -3.03, y: 29.55, as: 130, shut: 270, w: 1.05, h: 2.09, to: [-3.022, 29.548], fit: [1.076, 2.108] },
  { zone: 'hall', x: 0.03, y: 18.40, as: -20, shut: 90, w: 1.20, h: 2.09, to: [0.012, 18.40], frame: [-0.05, 1.25, 2.25] },
  { zone: 'lobby', x: 4.31, y: -0.30, as: -75, shut: -180, w: 1.55, h: 2.31, to: [4.31, -0.285], fit: [1.622, 2.352] },
  { zone: 'corr', x: -2.12, y: 33.90, as: -80, shut: 0, w: 1.20, h: 2.09, to: [-2.12, 33.988], frame: [-0.03, 1.27, 2.25] },
];

const PA = Array.from({ length: 6 }, () => V()), PB = Array.from({ length: 6 }, () => V());
/** Each side is lit by its own room: the light for a face is looked up in front of that face. */
function light(w, L, out) {
  n.set(-L.s, 0, -L.c); a.set(L.x + L.c * L.w * 0.55, 1.1, -(L.y + L.s * L.w * 0.55)); w.probeAt(b.copy(a).addScaledVector(n, 0.42), PA); w.probeAt(b.copy(a).addScaledVector(n, -0.42), PB);
  out[0].copy(n.x > 0 ? PA[0] : PB[0]); out[1].copy(n.x > 0 ? PB[1] : PA[1]); out[4].copy(n.z > 0 ? PA[4] : PB[4]); out[5].copy(n.z > 0 ? PB[5] : PA[5]); out[2].copy(PA[2]).lerp(PB[2], 0.5); out[3].copy(PA[3]).lerp(PB[3], 0.5);
}

/** A welded steel frame in a bare opening: two posts, a head, and a plate above it. Part of the building like any wall. */
function frame(w, L, like, [lo, hi, top]) {
  const co = Math.cos(L.C), si = Math.sin(L.C), S = Math.sign(L.was), P = [], N = [], U = [], B = [], I = [], H = L.h + 0.008, bar = (u0, u1, h0, h1, v0, v1) => {
    const g = new THREE.BoxGeometry(u1 - u0, h1 - h0, v1 - v0), p = g.attributes.position, m = g.attributes.normal, k = P.length / 3; for (let i = 0; i < p.count; i++) { const u = p.getX(i) + (u0 + u1) / 2, h = p.getY(i) + (h0 + h1) / 2, v = (p.getZ(i) + (v0 + v1) / 2) * S, nu = m.getX(i), nv = m.getZ(i) * S; P.push(L.x + co * u - si * v, h, -(L.y + si * u + co * v)); N.push(co * nu - si * nv, m.getY(i), -(si * nu + co * nv)); U.push((Math.abs(nu) > 0.5 ? v : u) / 1.2, (Math.abs(m.getY(i)) > 0.5 ? v : h) / 1.2); B.push(1, 1, 1, 0.40); }
    for (let i = 0; i < g.index.count; i += 3) { const [x, y, z] = [0, 1, 2].map((e) => g.index.array[i + e] + k); S > 0 ? I.push(x, z, y) : I.push(x, y, z); }
  };
  bar(lo - 0.02, -0.004, 0, H + 0.055, -0.115, 0.014); bar(L.w + 0.004, hi + 0.02, 0, H + 0.055, -0.115, 0.014); bar(-0.004, L.w + 0.004, H, H + 0.055, -0.115, 0.014); if (top - H > 0.06) bar(lo - 0.02, hi + 0.02, H + 0.05, top + 0.02, -0.075, -0.045);
  const g = new THREE.BufferGeometry(); for (const [k, x, s] of [['position', P, 3], ['normal', N, 3], ['uv', U, 2], ['bl', B, 4]]) g.setAttribute(k, new THREE.Float32BufferAttribute(x, s)); g.setIndex(I); g.computeBoundingSphere();
  L.post = Array.from({ length: 6 }, () => V()); const m = new THREE.Mesh(g, w.moving(like, L.post)); m.name = `${L.zone}/doorframe`; m.userData.surface = 'steel'; m.userData.zone = L.zone; m.castShadow = m.receiveShadow = true; m.matrixAutoUpdate = false; L.mats.push(m.material); w.scene.add(m); w.solids.push(m);
}

/** Takes the leaves out of the level's welded meshes, with their handles and kick plates, and hangs each on its own hinge. */
export function unhinge(w) {
  const list = LEAVES.map((D) => {
    const an = D.as * D2R, co = Math.cos(an), si = Math.sin(an), [fw, fh] = D.fit || [D.w, D.h], ku = fw / D.w, kh = fh / D.h, g = new THREE.Group(), probe = Array.from({ length: 6 }, () => V()), mats = []; g.matrixAutoUpdate = false; let v0 = 9, v1 = -9, like = null;
    for (const part of ['door', 'steel', 'bright']) {
      const m = w.solids.find((x) => x.name === `${D.zone}/${part}`); if (!m) continue; const G = m.geometry, { position: P, normal: N, uv: U, bl: B } = G.attributes, ix = G.index.array, map = new Map(), idx = [], keep = [], pos = [], nrm = [], uv = [], bl = [];
      const at = (i) => { const dx = P.getX(i) - D.x, dy = -P.getZ(i) - D.y; return [dx * co + dy * si, -dx * si + dy * co, P.getY(i)]; }, mine = (i) => { const [u, v, h] = at(i); return u > -0.03 && u < D.w + 0.03 && Math.abs(v) < 0.12 && h < D.h + 0.03; };
      for (let k = 0; k < ix.length; k += 3) {
        if (!(mine(ix[k]) && mine(ix[k + 1]) && mine(ix[k + 2]))) { keep.push(ix[k], ix[k + 1], ix[k + 2]); continue; }
        for (let e = 0; e < 3; e++) { const i = ix[k + e]; let t = map.get(i); if (t === undefined) { t = map.size; map.set(i, t); const [u, v, h] = at(i), nx = N.getX(i), ny = -N.getZ(i); pos.push(u * ku, h * kh, -v); nrm.push(nx * co + ny * si, N.getY(i), nx * si - ny * co); uv.push(U.getX(i), U.getY(i)); bl.push(B.getX(i), B.getY(i), B.getZ(i), B.getW(i)); if (part === 'door') { v0 = Math.min(v0, v); v1 = Math.max(v1, v); } } idx.push(t); }
      }
      if (!idx.length) continue; if (keep.length) G.setIndex(new THREE.BufferAttribute(new ix.constructor(keep), 1)); else { m.removeFromParent(); w.solids.splice(w.solids.indexOf(m), 1); }
      const L = new THREE.BufferGeometry(); for (const [k, x, s] of [['position', pos, 3], ['normal', nrm, 3], ['uv', uv, 2], ['bl', bl, 4]]) L.setAttribute(k, new THREE.Float32BufferAttribute(x, s)); L.setIndex(idx); L.computeBoundingSphere();
      like ||= m; const mat = w.moving(m, probe), o = new THREE.Mesh(L, mat); mats.push(mat); o.name = `leaf/${D.zone}/${part}`; o.castShadow = part === 'door'; o.receiveShadow = true; o.userData.surface = 'steel'; g.add(o);
    }
    // The level still counts it as a wall where it stood.
    const mx = D.x + co * D.w / 2, my = D.y + si * D.w / 2, old = w.boxes.find((o) => Math.min(o.hx, o.hy) < 0.06 && o.z1 > 1.9 && o.z1 < 2.6 && Math.hypot(o.x - mx, o.y - my) < 0.16); if (old) { w.boxes.splice(w.boxes.indexOf(old), 1); for (const l of w.grid.values()) { const i = l.indexOf(old); if (i >= 0) l.splice(i, 1); } }
    const [x, y] = D.to || [D.x, D.y]; w.scene.add(g); const L = { zone: D.zone, x, y, w: fw, h: fh, vc: (v0 + v1) / 2, C: D.shut * D2R, was: angDiff(an, D.shut * D2R), g, probe, mats, old }; if (D.frame) { L.c = Math.cos(L.C); L.s = Math.sin(L.C); frame(w, L, like, D.frame); light(w, L, L.post); } return L;
  });
  // People can walk where a leaf used to stand for good.
  const N = w.nav; for (const L of list) { const o = L.old; if (!o) continue; for (let j = 0; j < N.ny; j++) for (let i = 0; i < N.nx; i++) { const x = N.x0 + (i + 0.5) * N.c, y = N.y0 + (j + 0.5) * N.c, dx = x - o.x, dy = y - o.y; if (N.g[j * N.nx + i] || Math.abs(dx * o.c + dy * o.s) > o.hx + 0.5 || Math.abs(-dx * o.s + dy * o.c) > o.hy + 0.5) continue; if (!w.nearSolid(a.set(x, 0.9, -y), 0.31)) N.g[j * N.nx + i] = 1; } }
  w.nearWalls(); return list;
}

export class Doors {
  constructor(g, fx) {
    this.g = g; this.w = g.world; this.fx = fx; this.audio = g.audio; fx.doors = this;
    this.all = this.w.leaves.map((L) => {
      const S = Math.sign(L.was), box = { x: 0, y: 0, hx: L.w / 2, hy: T + 0.004, c: 1, s: 0, z0: 0.01, z1: L.h }; this.w.boxes.push(box);
      // Nobody sees through the frame either: two posts and a head.
      const C = Math.cos(L.C), Q = Math.sin(L.C), post = (u0, u1, z0, z1) => this.w.boxes.push({ x: L.x + C * (u0 + u1) / 2, y: L.y + Q * (u0 + u1) / 2, hx: (u1 - u0) / 2, hy: 0.03, c: C, s: Q, z0, z1 }); post(-0.09, 0.004, 0, L.h + 0.1); post(L.w - 0.004, L.w + 0.09, 0, L.h + 0.1); post(-0.09, L.w + 0.09, L.h - 0.01, L.h + 0.17);
      Object.assign(L, { S, box, f: 0, om: 0, shut: false, moved: 9, by: null, creak: 0, voice: rand(0.35, 1), pitch: rand(0.88, 1.1), said: -9, push: 0, nh: 0, wedge: 0 }); L.hi = Math.max(Math.abs(L.was), this.sweep(L, 1, 140)); L.lo = -this.sweep(L, -1, 84);
      L.hi *= D2R; L.lo *= D2R; const H = (L.holes = new THREE.InstancedMesh(fx.holes.geometry, fx.holes.material, HOLES)); H.count = 0; H.frustumCulled = false; H.renderOrder = 3; L.g.add(H); return L;
    });
    this.reset();
  }
  /** How many degrees a leaf can turn before it meets a wall or furniture. */
  sweep(L, way, max) {
    for (let g = 14; g <= max; g += 2) { const th = L.C + L.S * way * g * D2R, co = Math.cos(th), si = Math.sin(th); for (let u = 0.40; u < L.w; u += 0.12) { const x = L.x + co * u, y = L.y + si * u; for (const o of this.w.boxes) { if (o.z0 > 1.9 || o.z1 < 0.06 || o.hx === L.box.hx && o === L.box) continue; const dx = x - o.x, dy = y - o.y; if (Math.abs(dx * o.c + dy * o.s) < o.hx + 0.03 && Math.abs(-dx * o.s + dy * o.c) < o.hy + 0.03) return g - 3; } } } return max;
  }
  /** Nobody remembers how they left them: some shut, some ajar, some wide open. */
  reset() { for (const L of this.all) { const r = Math.random(); L.om = 0; L.by = null; L.wedge = 0; L.shut = r < 0.38; L.f = L.shut ? 0 : r < 0.72 ? rand(9, 42) * D2R : L.hi * rand(0.72, 0.98); this.place(L, true); } }
  /** Stands a leaf at an angle: for pictures and tests. */
  set(i, deg) { const L = this.all[i]; L.f = deg * D2R; L.om = 0; L.shut = Math.abs(deg) < 0.5; this.place(L, true); return L; }

  /** Puts everything that follows the leaf where the leaf is now. */
  place(L, now = false) {
    const th = L.C + L.S * L.f, co = (L.c = Math.cos(th)), si = (L.s = Math.sin(th)), B = L.box; L.g.matrix.makeRotationY(th).setPosition(L.x, 0, -L.y); L.g.matrixWorldNeedsUpdate = true; B.c = co; B.s = si; B.x = L.x + co * L.w / 2 - si * L.vc; B.y = L.y + si * L.w / 2 + co * L.vc;
    L.turned = (L.turned || 0) + Math.abs(L.f - (L.f0 ?? L.f)); L.f0 = L.f; if (now || L.turned > 0.03) { L.turned = 0; L.moved = 0; light(this.w, L, L.probe); this.audio.known?.clear?.(); }
  }
  /** World point and outward normal at (u, height) on one side of the leaf. */
  point(L, u, h, side, p, nm) { const v = L.vc + side * T; nm?.set(-L.s * side, 0, -L.c * side); return p.set(L.x + L.c * u - L.s * v, h, -(L.y + L.s * u + L.c * v)); }
  /** Anything turning close enough for its shadow to matter. */
  busy(p) { return this.all.some((L) => L.moved < 0.12 && Math.hypot(L.x - p.x, L.y + p.z) < 20); }

  // ------------------------------------------------------------------ people
  /** Turns a leaf by d radians in map direction, as far as it goes. Returns how much of it was possible. */
  /** Already as far as it goes in the direction somebody on this side would push it. */
  stopped(L, side) { return -side * L.S > 0 ? L.f > L.hi - 0.02 : L.f < L.lo + 0.02; }
  turn(L, d) { const f = clamp(L.f + d * L.S, L.lo, L.hi), k = Math.abs(d) < 1e-7 ? 1 : (f - L.f) * L.S / d; if (Math.abs(f - L.f) > 1e-5 && L.shut) this.unlatch(L); L.f = f; if (k > 0) this.place(L); return clamp(k, 0, 1); }
  unlatch(L, hard = false) { L.shut = false; L.free = 0.25; const p = this.point(L, L.w - 0.08, 1.02, 1, V()); this.audio.play('doorshut', { gain: hard ? 1 : 0.55, pos: p, wet: 0.7, rate: rand(1.12, 1.28) }); }
  /**
   * Somebody moves: hand first, then the body. Changes where they stand, and returns how much the door holds them up.
   * `me.atDoor(L, what, palm)` is told when a hand goes on it and when a shoulder hits it.
   */
  walk(me, dt, r) {
    const p = me.pos, v = me.vel, sp = Math.hypot(v.x, v.z); let slow = 0, held = false; const pm = (me.palm ||= { L: null, u: 0, side: 1, h: 1.2, on: false });
    for (const L of this.all) {
      const dx = p.x - L.x, dy = -p.z - L.y; if (dx * dx + dy * dy > (L.w + 1.1) ** 2) continue; if (me.past === L) { if (this.g.time < me.pastT) continue; me.past = null; }
      const u = dx * L.c + dy * L.s, w = -dx * L.s + dy * L.c - L.vc, vu = v.x * L.c - v.z * L.s, vw = -v.x * L.s - v.z * L.c, side = w >= 0 ? 1 : -1, gap = Math.abs(w), into = -vw * side;
      // --- the hand: goes on when the way ahead meets the leaf within reach, and keeps the leaf at arm's length
      const uh = u + vu / Math.max(into, 0.05) * Math.max(0, gap - 0.25), ahead = into > 0.22 && into > sp * 0.42 && uh > 0.20 && uh < L.w + 0.02 && u > -0.25 && gap < 0.74, rush = sp > 2.55 && into > 2.1, end = this.stopped(L, side); if (into > 0.3 && gap < 1.05 && uh > 0.05 && uh < L.w + 0.05) me.tuckT = this.g.time; // arms in, before the muzzle meets it
      if (rush && ahead && !end && gap < r + T + 0.07 && !(L.hit > this.g.time) && (L.shut || L.om * L.S * -side < 2)) { // no hands: a shoulder, and all the weight behind it
        L.hit = this.g.time + 0.7; const was = L.shut || Math.abs(L.f) < 0.12; if (L.shut) this.unlatch(L, true); L.om = -side * L.S * rand(5.6, 7.6) * clamp(into / 3.4, 0.7, 1.25) / Math.max(0.75, uh); L.by = me; const k = clamp(into / 4, 0.55, 1.1), at = this.point(L, clamp(uh, 0.2, L.w - 0.1), 1.3, side, V());
        this.audio.play('doorbash', { gain: 1.5 * k, pos: at, wet: 0.9, carry: 1.3 }); this.dust(L, was ? k : k * 0.4); this.g.noise(at, 20, 'step', me); me.atDoor?.(L, 'bash', null, k); v.x *= 0.46; v.z *= 0.46; slow = Math.max(slow, 0.5);
      } else if (ahead && !rush && !end && !(L.hit > this.g.time)) {
        held = true; const want = clamp(uh + 0.13 * side, 0.30, L.w - 0.10); if (pm.L !== L || !pm.on) { if (gap < 0.70) { const fresh = pm.L !== L || !(this.g.time - pm.t < 0.6); pm.L = L; pm.on = true; pm.u = want; pm.side = side; pm.t = this.g.time; me.atDoor?.(L, 'hand', pm, clamp(into / 2, 0.3, 1)); if (fresh && gap < 0.66) { this.audio.play('doorpush', { gain: clamp(0.35 + into * 0.35, 0.4, 1), pos: this.point(L, want, 1.2, side, V()), wet: 0.5 }); this.g.noise(p, 4, 'step', me); } } } else { pm.u += (want - pm.u) * (1 - Math.exp(-dt * 2.2)); pm.t = this.g.time; }
        const near = 0.53 - gap; if (near > -0.06) { L.by = me; const goal = -side * L.S * clamp(into * (1.05 + clamp(near, 0, 0.3) * 4) / Math.max(0.42, uh), 0.4, 4.2); if (L.shut) { L.press = (L.press || 0) + dt; if (L.press > 0.10) { L.press = 0; this.unlatch(L); } } else if (goal > 0 ? L.om < goal : L.om > goal) L.om += clamp(goal - L.om, -26 * dt, 26 * dt); slow = Math.max(slow, L.shut ? 0.8 : 0.20 + 0.14 * clamp(near * 5, 0, 1)); }
      }
      // --- the body: a leaf cannot stand inside anybody
      const cu = clamp(u, 0, L.w), eu = u - cu, d = Math.hypot(eu, w), pen = r + T - d; if (pen <= 0) continue; const nu = d > 1e-4 ? eu / d : 0, nw = d > 1e-4 ? w / d : 1, lever = Math.max(cu, 0.05) * Math.abs(nw), towards = -(vu * nu + vw * nw); let left = pen;
      if (lever > 0.12 && (towards > 0.05 || Math.abs(L.om) < 0.3) && !this.body(L, -Math.sign(nw))) { const d1 = -Math.sign(nw) * Math.min(pen / lever, 5 * dt), k = this.turn(L, d1), done = Math.abs(d1) * k * lever; left = pen - done; if (done > 1e-4 && !this.stopped(L, side)) { L.by = me; const om = -Math.sign(nw) * L.S * clamp(towards / lever, 0, 3.4); if (Math.abs(om) > Math.abs(L.om) || om * L.om < 0) L.om = om; slow = Math.max(slow, 0.25); } }
      else if (L.om * L.S * nw > 0.4) { me.atDoor?.(L, 'struck', null, clamp(Math.abs(L.om) * cu / 4, 0, 1)); L.om *= -0.22; } // it swings into somebody
      if (left > 1e-4) { const k = left / 1; p.x += (nu * L.c - nw * L.s) * k; p.z -= (nu * L.s + nw * L.c) * k; }
      // Wedged between a door and something else for too long: let them out rather than trap them.
      if (sp > 0.5 && (me.speed ?? 1) < 0.16) { if ((me.wedged = (me.wedged || 0) + dt) > 0.9) { me.wedged = 0; me.past = L; me.pastT = this.g.time + 1.3; } } else me.wedged = 0;
    }
    if (pm.on && !held) { pm.on = false; pm.off = this.g.time; } return slow;
  }
  /** Something heavy on the floor behind it: it takes a good shove before the leaf goes past. */
  body(L, way) {
    for (const h of this.lying()) { for (const i of [0, 1, 2]) { const x = h.rag.p[i], dx = x.x - L.x, dy = -x.z - L.y, u = dx * L.c + dy * L.s, w = (-dx * L.s + dy * L.c - L.vc) * way; if (u > 0.1 && u < L.w + 0.05 && w > 0 && w < 0.17 + T) { L.wedge += 1 / 60; if (L.wedge < 0.8) return true; } } } if (L.wedge > 0) L.wedge = Math.max(0, L.wedge - 1 / 400); return false;
  }
  lying() { const l = this.g.hostiles.filter((h) => h.down && h.rag); if (this.g.player?.body?.rag && this.g.player.dead) l.push(this.g.player.body); return l; }

  // ------------------------------------------------------------------ bullets
  /** Every leaf a line of fire goes through, nearest first. */
  shot(o, d, far) {
    const out = []; for (const L of this.all) {
      const x = o.x - L.x, y = -o.z - L.y, u0 = x * L.c + y * L.s, w0 = -x * L.s + y * L.c - L.vc, du = d.x * L.c - d.z * L.s, dw = -d.x * L.s - d.z * L.c; if (Math.abs(dw) < 1e-3) continue; const side = dw < 0 ? 1 : -1, t = (side * T - w0) / dw, t2 = (-side * T - w0) / dw; if (t < 0.02 || t > far) continue; const u = u0 + du * t, h = o.y + d.y * t; if (u < 0.01 || u > L.w - 0.005 || h < 0.02 || h > L.h) continue; out.push({ L, t, side, u, h, u2: u0 + du * t2, h2: o.y + d.y * t2 });
    } return out.sort((p, r) => p.t - r.t);
  }
  /** In through one sheet, out through the other, and the leaf shivers. */
  strike(s, d, cam) {
    const L = s.L, nm = V(), p = this.point(L, s.u, s.h, s.side, V(), nm), e = this.point(L, s.u2, s.h2, -s.side, V()); this.hole(L, s.u, s.h, s.side, rand(0.050, 0.066)); this.hole(L, s.u2, s.h2, -s.side, rand(0.064, 0.092));
    this.fx.impact({ point: p, normal: nm, loose: true, object: { userData: { surface: 'steel' } } }, d, cam); this.audio.play('hollow', { gain: 1.1, pos: p, wet: 0.9, rate: rand(0.55, 0.68), carry: 1.2 }); if (!L.shut) this.audio.play('doorcreak', { gain: 0.25 * L.voice, pos: p, wet: 0.5, rate: 1.2, delay: 0.05 });
    for (let i = 0; i < 7; i++) this.fx.puff(a.copy(e).addScaledVector(nm, -0.015), b.copy(d).multiplyScalar(rand(0.8, 5)).add(c.set(rand(-0.9, 0.9), rand(-0.7, 0.9), rand(-0.9, 0.9))), { size: rand(0.02, 0.05), grow: rand(0.2, 0.6), life: rand(0.35, 1.1), a: rand(0.12, 0.3), c: [0.42, 0.44, 0.40], drag: 5 });
    for (let i = 0; i < 4; i++) this.fx.spawn(this.fx.bits, a.copy(e).addScaledVector(nm, -0.02), b.copy(d).multiplyScalar(rand(1, 5)).add(c.set(rand(-1.2, 1.2), rand(-0.4, 1.4), rand(-1.2, 1.2))), 24, rand(0.25, 0.6));
    if (!L.shut) L.om += -s.side * L.S * rand(0.28, 0.42) * s.u;
  }
  hole(L, u, h, side, size) { const H = L.holes, i = L.nh++ % HOLES; q.setFromUnitVectors(ZZ, n.set(0, 0, -side)).multiply(roll.setFromAxisAngle(ZZ, rand(6.28))); H.setMatrixAt(i, I.compose(a.set(u, h, -(L.vc + side * (T + 0.0012))), q, b.setScalar(size))); H.count = Math.min(L.nh, HOLES); H.instanceMatrix.needsUpdate = true; }
  /** An explosion throws them open, away from it. */
  blast(p) { for (const L of this.all) { this.point(L, L.w / 2, 1.1, 1, a, n); b.copy(a).sub(p); const l = b.length(); if (l > 12) continue; if (L.shut) this.unlatch(L, true); L.om += Math.sign(b.dot(n) || 1) * L.S * Math.min(9, 26 / (0.8 + l)); L.by = null; this.dust(L, 1); } }
  /** What years have left on top of a frame comes down. */
  dust(L, k) { const co = Math.cos(L.C), si = Math.sin(L.C); for (let i = 0; i < 10 * k; i++) { const u = rand(0, L.w); this.fx.puff(a.set(L.x + co * u, L.h + 0.02, -(L.y + si * u)), b.set(rand(-0.25, 0.25), rand(-0.5, 0), rand(-0.25, 0.25)), { size: rand(0.02, 0.06), grow: rand(0.2, 0.6), life: rand(0.9, 2.2), a: rand(0.10, 0.24), c: [0.66, 0.62, 0.55], drag: 1.6, lift: -1.1 }); } if (k > 0.5) this.audio.play('settle', { gain: 0.3 * k, pos: V(L.x, 0.1, -L.y), wet: 0.5, delay: rand(0.2, 0.4) }); }

  // ------------------------------------------------------------------ on its own
  update(dt) {
    const g = this.g, bodies = this.lying(), step = Math.max(1, Math.ceil(dt * 120)), h = dt / step;
    for (const L of this.all) {
      L.moved += dt; L.free = Math.max(0, (L.free || 0) - dt); if (L.press > 0 && !(L.by?.palm?.on)) L.press = 0; const near = Math.hypot(L.x - g.camera.position.x, L.y + g.camera.position.z) < 24;
      if (near) this.zone(L);
      // Falling bodies take it with them.
      for (const x of bodies) { if (x.rag.done || Math.hypot(x.rag.p[0].x - L.x, -x.rag.p[0].z - L.y) > L.w + 1.2) continue; const { p, o } = x.rag; for (let i = 0; i < p.length; i++) { const P = p[i], dx = P.x - L.x, dy = -P.z - L.y, u = dx * L.c + dy * L.s, w = -dx * L.s + dy * L.c - L.vc, R = 0.075 + T, pen = R - Math.abs(w); if (pen <= 0 || u < 0.04 || u > L.w || P.y > L.h) continue; const s = w >= 0 ? 1 : -1, d = -s * Math.min(pen * 0.7 / Math.max(u, 0.3), 5 * dt), k = this.turn(L, d), rest = pen - Math.abs(d) * k * u; if (k > 0) L.om = lerp(L.om, d * k * L.S / dt, 0.3); const ex = -L.s * s * rest, ez = -L.c * s * rest; P.x += ex; P.z += ez; o[i].x += ex * 0.9; o[i].z += ez * 0.9; } }
      if (Math.abs(L.om) < 1e-3) { L.om = 0; continue; } const was = L.f;
      for (let i = 0; i < step && L.om; i++) {
        L.om *= Math.exp(-h * 0.95); const grit = 0.85 * h * (0.6 + L.voice); L.om = Math.abs(L.om) <= grit ? 0 : L.om - Math.sign(L.om) * grit; const f0 = L.f; L.f += L.om * h;
        if (L.f > L.hi || L.f < L.lo) { L.f = clamp(L.f, L.lo, L.hi); const v = Math.abs(L.om); if (v > 0.5) this.bang(L, v); L.om *= v > 0.9 ? -0.26 : 0; }
        else if (f0 * L.f <= 0 && f0 !== 0 && !L.free) { if (Math.abs(L.om) < 1.15) { const v = Math.abs(L.om); L.f = 0; L.om = 0; L.shut = true; this.audio.play('doorshut', { gain: 0.55 + v * 0.5, pos: this.point(L, L.w - 0.05, 1.02, 1, V()), wet: 0.8 }); } else { L.om *= 0.72; this.audio.play('knock', { gain: 0.5, pos: this.point(L, L.w - 0.05, 1.02, 1, V()), wet: 0.8, rate: 0.8 }); } }
      }
      if (L.f !== was) { this.place(L); this.shove(L, dt); } if (L.shut) this.place(L, true);
      // The hinges complain at the speed they are turned. Some more than others.
      const v = Math.abs(L.f - was) / dt; L.creak -= dt; if (v > 0.22 && L.creak < 0) { L.creak = rand(0.45, 0.8) / clamp(0.6 + v * 0.25, 0.7, 1.5); this.audio.play('doorcreak', { gain: clamp(0.30 + v * 0.30, 0.3, 1.1) * L.voice, pos: V(L.x, 1.4, -L.y), wet: 0.9, rate: L.pitch * clamp(0.80 + v * 0.13, 0.8, 1.35) }); if (L.by) g.noise(V(L.x, 1, -L.y), 5 + v * 1.5, 'step', L.by); }
    }
  }
  bang(L, v) { if (this.g.time - L.said < 0.25) return; L.said = this.g.time; const p = this.point(L, L.w * 0.8, 1.1, 1, V()), k = clamp(v / 5, 0.12, 1.15); this.audio.play(v > 2 ? 'doorslam' : 'knock', { gain: v > 2 ? 1.5 * k : 0.6 + k, pos: p, wet: 1, carry: v > 2 ? 1.4 : 1, rate: v > 2 ? 1 : 0.75 }); if (v > 2.6) this.dust(L, k * 0.7); if (L.by) this.g.noise(p, 6 + 14 * k, 'step', L.by); }
  /** Things on the floor are swept along. */
  shove(L, dt) { const T0 = this.g.things; if (!T0 || Math.abs(L.om) < 0.3) return; for (const x of T0.all) { const dx = x.p.x - L.x, dy = -x.p.z - L.y; if (dx * dx + dy * dy > (L.w + x.rad) ** 2 || x.p.y > 2 || x.m > 9) continue; const u = dx * L.c + dy * L.s, w = -dx * L.s + dy * L.c - L.vc, s = L.om * L.S > 0 ? 1 : -1, R = Math.min(x.rad, 0.16) + T; if (u < 0.05 || u > L.w || w * s < -0.05 || w * s > R) continue; T0.wake(x); const k = Math.abs(L.om) * u * 1.1; a.set(-L.s * s, 0, -L.c * s); const have = x.v.dot(a); if (have < k) x.v.addScaledVector(a, k - have); x.p.addScaledVector(a, Math.min(0.03, R - w * s)); L.om *= 1 - clamp(x.m * 0.02, 0, 0.15); } }
  /** Reflections come from the room the lens looks from. */
  zone(L) { const p = this.g.camera.position, s = -(p.x - L.x) * L.s + (-p.z - L.y) * L.c >= 0 ? 1 : -1; if (L.zs === s && L.zf !== undefined && Math.abs(L.zf - L.f) < 0.5) return; L.zs = s; L.zf = L.f; this.point(L, L.w * 0.5, 1.2, s, a, n); const z = this.w.zoneAt(a.addScaledVector(n, 0.4)); if (z !== L.zn) { L.zn = z; for (const m of L.mats) this.w.setZone(m, z); } }
}
