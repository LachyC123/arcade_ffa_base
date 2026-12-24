// A body going down. Falls start at the knees: each leg has its own strength and
// they rarely quit together, so the hips drop to one side, the weight lands on the
// heels or knees, the torso slumps over after it and the head arrives last.
//   cut      everything lets go at once and the body drops where it stands
//   legs     the legs give way under a torso that is still trying to stay up
//   stagger  a few steps to catch the weight, then the legs go
// The same body also handles hits that do not finish someone (`live`): it is knocked
// off balance, steps, throws an arm out, and either steadies itself or goes down.
//
// 15 verlet particles drive the full Rocketbox skeleton.
import * as THREE from 'three';
import { basis } from './ik.js';
import { clamp, lerp, rand, smooth } from './util.js';

const V = (x = 0, y = 0, z = 0) => new THREE.Vector3(x, y, z), Q = () => new THREE.Quaternion();
const P = ['Pelvis', 'Spine2', 'Head', 'L_UpperArm', 'R_UpperArm', 'L_Forearm', 'R_Forearm', 'L_Hand', 'R_Hand', 'L_Thigh', 'R_Thigh', 'L_Calf', 'R_Calf', 'L_Foot', 'R_Foot'];
const [PEL, CH, HD, SL, SR, EL, ER, WL, WR, HL, HR, KL, KR, AL, AR] = P.map((_, i) => i);
const RAD = [0.12, 0.13, 0.11, 0.075, 0.075, 0.05, 0.05, 0.045, 0.045, 0.10, 0.10, 0.06, 0.06, 0.075, 0.075], MASS = [3, 3.4, 1.3, 1.2, 1.2, 0.7, 0.7, 0.45, 0.45, 2, 2, 1.2, 1.2, 0.8, 0.8];
const BONES = [[PEL, HL, 1], [PEL, HR, 1], [HL, HR, 1], [PEL, CH, 1], [CH, SL, 1], [CH, SR, 1], [SL, SR, 1], [CH, HL, 0.7], [CH, HR, 0.7], [SL, HL, 0.4], [SR, HR, 0.4], [SL, HR, 0.4], [SR, HL, 0.4], [HD, CH, 1], [HD, SL, 0.6], [HD, SR, 0.6], [SL, EL, 1], [EL, WL, 1], [SR, ER, 1], [ER, WR, 1], [HL, KL, 1], [KL, AL, 1], [HR, KR, 1], [KR, AR, 1]];
// Muscle and clothing resist a joint folding quickly, which is what makes a body look heavy.
const SOFT = [[HL, AL, 0.075], [HR, AR, 0.075], [SL, WL, 0.09], [SR, WR, 0.09], [HD, PEL, 0.10], [HD, SL, 0.10], [HD, SR, 0.10], [KL, CH, 0.05], [KR, CH, 0.05], [KL, KR, 0.08], [EL, HL, 0.06], [ER, HR, 0.06]];
const MINS = [[WL, SL, 0.55], [WR, SR, 0.55], [AL, HL, 0.42], [AR, HR, 0.42]];
const a = V(), b = V(), c = V(), d = V(), e = V(), cT = V(), q = Q(), q2 = Q(), up = V(0, 1, 0);

export class Ragdoll {
  /** rig: Rig in its current animated pose. hit: {i particle, dir, power, head}. */
  constructor(rig, world, vel, hit, audio) {
    this.rig = rig; this.w = world; this.audio = audio; this.t = 0; this.acc = 0; this.still = 0; this.done = false;
    this.p = P.map((n, i) => { const v = V().setFromMatrixPosition(rig.bones[n].matrixWorld); if (i === HD) v.add(V(0, 0.10, 0.02).applyQuaternion(rig.bones.Head.getWorldQuaternion(q).multiply(q2.copy(rig.rest.Head.q).invert()))); return v; });
    this.R = P.map((n, i) => { const v = rig.rest[n].p.clone(); if (i === HD) v.add(V(0, 0.10, 0.02)); return v; });
    const h = 1 / 90; this.o = this.p.map((v) => v.clone().addScaledVector(vel, -h));
    this.L = BONES.map(([i, j]) => this.R[i].distanceTo(this.R[j])); this.M = MINS.map(([i, j, k]) => { const leg = i >= AL; const m = leg ? (i === AL ? KL : KR) : (i === WL ? EL : ER); return k * (this.R[i].distanceTo(this.R[m]) + this.R[m].distanceTo(this.R[j])) * 0.8; });
    this.hit = hit; const k = hit.power * h; this.push(hit.i, hit.dir, k * 1.15); this.push(CH, hit.dir, k * 0.34); this.push(PEL, hit.dir, k * 0.12); // a bullet does not throw anyone
    this.fallDir = V(hit.dir.x, 0, hit.dir.z).normalize(); if (this.fallDir.lengthSq() < 0.5) this.fallDir.set(0, 0, 1);
    this.str = 1; this.steps = 0; this.dip = [0, 0]; this.jolted = 0; this.t0 = 0;
    // Which way the torso goes over once nothing holds it, and how the knees splay.
    const s = Math.random(); this.over = s < 0.56 ? [1, rand(-0.5, 0.5)] : s < 0.88 ? [rand(-0.1, 0.5), Math.random() < 0.5 ? -1 : 1] : [-1, rand(-0.5, 0.5)]; this.splay = [rand(-0.35, 0.55), rand(-0.35, 0.55)]; this.leg = [1, 1]; this.sag = rand(0.05, 0.16); this.kneel = Math.random() < 0.45;
    if (hit.live) { this.live = true; this.T = 1e9; this.legT = [1e9, 1e9]; this.fade = 0.4; this.kneel = false; this.hold = 0; this.brace(hit); }
    else { const r = Math.random(); this.fate(hit.kind || (hit.head || r < 0.36 ? 'cut' : r < 0.78 ? 'legs' : 'stagger')); }
    this.foot = [AL, AR].map((i) => ({ i, x: this.p[i].x, z: this.p[i].z, s: null, t: 0, down: true })); this.woundHand = hit.gun ? WL : hit.i === SL || hit.i === EL || Math.random() < 0.35 ? WR : WL;
    this.wound = V().copy(hit.point || this.p[CH]).sub(this.p[CH]); this.grounded = false; this.lastFall = 0; this.gripBlend = 0;
    this.delta0 = {}; this.rb = this.restFrames();
  }
  /** How this one ends, counted from now. */
  fate(kind) {
    const n0 = (this.t0 = this.t); this.kind = kind; this.linger = this.quick || this.hit?.head ? 0 : kind === 'cut' ? (Math.random() < 0.35 ? rand(0.8, 2) : 0) : rand(2.2, 6.5); this.gasp = null; this.live = false; this.str = 1; let a1, a2; this.kneel = Math.random() < 0.45;
    if (kind === 'cut') { const t = rand(0.02, 0.07); a1 = t + rand(0, 0.06); a2 = t + rand(0, 0.06); this.T = t + 0.02; this.fade = 0.10; this.str = 0.7; this.steps = 0; }
    else if (kind === 'legs') { a1 = rand(0.10, 0.38); a2 = a1 + rand(0.05, 0.42); this.T = a2 + rand(0.35, 1.0); this.fade = 0.55; this.steps = Math.random() < 0.4 ? 1 : 0; }
    else { this.T = rand(0.9, 2.0); a1 = this.T - rand(0.15, 0.45); a2 = this.T - rand(0, 0.10); this.fade = 0.45; this.steps = 2 + ((Math.random() * 3) | 0); }
    this.twist = Math.random() < 0.4 ? rand(-0.35, 0.35) : rand(0.55, 1) * (Math.random() < 0.5 ? -1 : 1); this.T += n0; this.legT = (Math.random() < 0.5 ? [a1, a2] : [a2, a1]).map((t) => t + n0); this.still = 0; this.done = false;
  }
  /** Shot but still in it: knocked off balance, half a beat of nothing, then the reflexes arrive. */
  brace(hit) {
    this.tries = 0; this.at = this.p[PEL].clone(); this.jolted = this.t; this.steps = Math.max(this.steps, 5); this.hold = this.t + rand(0.55, 1.15); this.push(CH, hit.dir, rand(0.9, 1.7) / 90); this.push(PEL, hit.dir, rand(0.35, 0.8) / 90); this.push(hit.i, hit.dir, 1.2 / 90);
    const n = hit.i === KL || hit.i === AL ? 0 : hit.i === KR || hit.i === AR ? 1 : -1; if (n >= 0) { this.dip[n] = rand(0.72, 1); this.dipT = this.t; this.dipL = rand(0.30, 0.75); this.hold += 0.4; }
  }
  /** True once he has his feet under him again. */
  get steady() { const p = this.p; return this.live && this.t > this.hold && this.foot.every((f) => f.down) && this.off < 0.13 && p[PEL].y > 0.76 && p[CH].y - p[PEL].y > 0.26; }
  push(i, dir, k) { this.o[i].addScaledVector(dir, -k); }
  /** A body in a plate carrier is not a flat board: an arm or a full pouch is under it, so it stays partly rolled the way it came down. */
  settleOn() {
    const p = this.p; if (this.live || this.wedge || this.held || p[CH].y > 0.34 || p[PEL].y > 0.36) return; const l = p[SL].y > p[SR].y, d = Math.abs(p[SL].y - p[SR].y); this.wedge = { up: l ? SL : SR, hip: l ? HL : HR, h: clamp(d * rand(0.94, 1), 0.02, this.L[6] * 0.985) };
  }
  /** Later bullets still move the body. */
  impulse(point, dir, power) { this.legT = this.legT.map((t) => Math.min(t, this.t + rand(0, 0.12))); let bi = 0, bd = 9; this.p.forEach((v, i) => { const x = v.distanceTo(point); if (x < bd) { bd = x; bi = i; } }); this.push(bi, dir, power / 90 * 1.5); this.still = 0; this.done = false; this.T = Math.min(this.T, this.t + 0.15); this.linger *= 0.35; }

  update(dt) {
    if (this.done) return; this.acc = Math.min(this.acc + dt, 0.08); const h = 1 / 90; while (this.acc >= h) { this.step(h); this.acc -= h; } this.pose();
  }

  step(h) {
    const p = this.p, o = this.o, HE = this.held; this.t += h; this.settleOn(); if (HE) { if (this.wedge) this.wedge.h = Math.max(0.01, this.wedge.h - h * 0.3); HE.at.lerp(HE.to, Math.min(1, h * 26)); if (this.linger > 0 && this.t - this.T > 1.3) this.T += h * 0.85; } const live = clamp((this.T - this.t) / this.fade + 1, 0, 1), S = this.str * smooth(live), F = P.map(() => V(0, -9.8, 0));
    if (this.live) { this.str = lerp(0.42, 1, clamp((this.t - this.jolted - 0.06) / 0.20, 0, 1)); this.sag = Math.max(0.03, this.sag - h * 0.16); if (this.t - this.jolted > 3.2) { this.lost = true; this.fate('legs'); } }
    const du = clamp((this.t - (this.dipT || 0)) / (this.dipL || 1), 0, 2), buck = this.live ? smooth(clamp(du * 7, 0, 1)) * (1 - smooth(clamp((du - 0.6) / 0.6, 0, 1))) : 0;
    for (const k of [0, 1]) this.leg[k] = this.live ? 1 - this.dip[k] * buck : Math.min(live, clamp(1 - (this.t - this.legT[k]) / 0.15, 0, 1)); // a leg does not fade, it goes
    if (S > 0.01) this.fight(h, S, F); this.buckle(F); if (this.linger > 0 && !this.live) this.last(h, F);
    // Hardly anyone comes down square: one shoulder leads, and the body turns about its own length on the way.
    if (!this.live && !this.wedge && this.t > this.T - 0.1 && p[CH].y < 1.12) { const w = this.L[6], cur = (p[SL].y - p[SR].y) / w, vr = ((p[SL].y - o[SL].y) - (p[SR].y - o[SR].y)) / h / w, k = clamp((this.twist - cur) * 62 - vr * 7, -30, 30) * clamp((1.12 - p[CH].y) * 2.4, 0, 1); F[SL].y += k; F[SR].y -= k; F[HL].y += k * 0.4; F[HR].y -= k * 0.4; }
    const limp = Math.max(...this.leg) < 0.4; // nothing left that could lift the body again
    let mv = 0; for (const [i, j, k] of SOFT) { a.copy(p[j]).sub(p[i]); const l = a.length() || 1e-5; a.divideScalar(l); const v = (b.copy(p[j]).sub(o[j]).dot(a) - c.copy(p[i]).sub(o[i]).dot(a)) * (limp && j >= AL ? 0.13 : k) * 0.5; o[j].addScaledVector(a, v); o[i].addScaledVector(a, -v); }
    for (let i = 0; i < p.length; i++) { // integrate
      a.copy(p[i]).sub(o[i]); mv = Math.max(mv, a.lengthSq()); if (limp && a.y > 0.45 * h && i !== EL && i !== ER && i !== WL && i !== WR) a.y = lerp(a.y, 0.45 * h, 0.5); const m = a.length(), cap = 7.5 * h; if (m > cap) a.multiplyScalar(cap / m); o[i].copy(p[i]); p[i].addScaledVector(a, 0.992).addScaledVector(F[i], h * h);
    }
    for (let it = 0; it < 9; it++) {
      for (const f of this.foot) if (f.down && this.leg[f.i === AL ? 0 : 1] > 0.3) { p[f.i].x = f.x; p[f.i].z = f.z; if (p[f.i].y > 0.10) p[f.i].y = lerp(p[f.i].y, 0.085, 0.5); }
      for (let k = 0; k < BONES.length; k++) { const [i, j, s] = BONES[k]; this.dist(i, j, this.L[k], s); }
      for (let k = 0; k < MINS.length; k++) { const [i, j] = MINS[k]; if (p[i].distanceToSquared(p[j]) < this.M[k] ** 2) this.dist(i, j, this.M[k], 0.6); }
      this.apart(KL, KR, 0.13); this.apart(AL, AR, 0.13); this.apart(WL, WR, 0.10); this.apart(EL, CH, 0.17); this.apart(ER, CH, 0.17); this.apart(WL, PEL, 0.16); this.apart(WR, PEL, 0.16); this.apart(WL, CH, 0.16); this.apart(WR, CH, 0.16); this.apart(HD, PEL, 0.50); this.apart(KL, CH, 0.36); this.apart(KR, CH, 0.36);
      if (HE) this.tow(HE);
      this.hinges();
      for (let i = 0; i < p.length; i++) { const W = this.wedge, f = RAD[i] + (W ? (W.up === i ? W.h : W.hip === i ? W.h * 0.42 : 0) : 0); if (p[i].y < f) p[i].y = f; }
      if (it % 3 === 2) for (let i = 0; i < p.length; i++) { e.copy(p[i]); this.w.resolve(p[i], RAD[i] * 0.8, Math.max(0.02, p[i].y - RAD[i] * 0.6), p[i].y + RAD[i] * 0.6); e.subVectors(p[i], e); o[i].x += e.x * 0.96; o[i].z += e.z * 0.96; } // walls stop a body, they do not throw it
    }
    for (let i = 0; i < p.length; i++) if (p[i].y <= RAD[i] + 0.002) { // ground friction and impact sound
      const vy = (o[i].y - p[i].y) / h; if ((i === PEL || i === CH || i === HD) && vy > 0.9 && this.t - this.lastFall > 0.25) { this.lastFall = this.t; this.audio.play(i === HD ? 'step' : 'fall', { gain: clamp(vy * 0.42, 0.2, 1.3), pos: p[i], wet: 0.6 }); if (i !== HD) { this.audio.play('thud', { gain: clamp(vy * 0.3, 0.15, 0.9), pos: p[i], wet: 0.5 }); this.audio.play('gear', { gain: clamp(vy * 0.3, 0.1, 0.7), pos: p[i], wet: 0.5 }); } this.onLand?.(p[i], vy); }
      const k = 0.42; o[i].x += (p[i].x - o[i].x) * k; o[i].z += (p[i].z - o[i].z) * k; o[i].y = lerp(o[i].y, p[i].y, 0.7);
    }
    if (this.t > this.T + 0.8 + (this.linger ? this.linger + 0.7 : 0) && mv < 3.2e-6) { if (++this.still > 45) this.done = true; } else this.still = 0; if (this.t > (this.cap || 11)) this.done = true; if (HE) { this.done = false; this.still = 0; }
  }

  /** The part of the body still trying to stay up. Writes accelerations into F. */
  fight(h, S, F) {
    const p = this.p, o = this.o, v = (i, out) => out.copy(p[i]).sub(o[i]).divideScalar(h), cx = (p[PEL].x + p[CH].x) / 2, cz = (p[PEL].z + p[CH].z) / 2; v(PEL, a); const vx = a.x, vz = a.z, vyP = a.y;
    const [A, B] = this.foot, sx = (A.x + B.x) / 2, sz = (A.z + B.z) / 2, k = 0.27, ex = cx + vx * k - sx, ez = cz + vz * k - sz, err = Math.hypot(ex, ez);
    const moving = this.foot.find((f) => !f.down);
    if (moving) { moving.t += h / moving.T; const u = Math.min(1, moving.t), s = smooth(u); const x = lerp(moving.s.x, moving.x, s), z = lerp(moving.s.z, moving.z, s), y = 0.085 + Math.sin(u * Math.PI) * 0.10; F[moving.i].set((x - p[moving.i].x) * 900 - (p[moving.i].x - o[moving.i].x) / h * 45, (y - p[moving.i].y) * 900 - (p[moving.i].y - o[moving.i].y) / h * 45, (z - p[moving.i].z) * 900 - (p[moving.i].z - o[moving.i].z) / h * 45); if (u >= 1) { moving.down = true; moving.x = p[moving.i].x; moving.z = p[moving.i].z; /* it lands where it got to, which may be short of a pillar */ this.audio.play('step', { gain: 0.6, pos: p[moving.i], wet: 0.5, rate: 0.85 }); } } else if (err > 0.15 && this.steps > 0 && S > 0.4 && this.leg[0] > 0.6 && this.leg[1] > 0.6) {
      // Step with whichever foot trails the direction of travel.
      const dx = ex / err, dz = ez / err, f = (A.x * dx + A.z * dz) < (B.x * dx + B.z * dz) ? A : B, side = f === A ? 1 : -1; a.copy(p[HL]).sub(p[HR]).setY(0).normalize();
      const past = this.live ? 0.14 + Math.min(0.18, this.tries++ * 0.05) : 0.13; // each try plants the foot a little further out to brake
      e.set(cx + vx * 0.30 + dx * past + a.x * side * 0.11 + rand(-0.04, 0.04), 0.1, cz + vz * 0.30 + dz * past + a.z * side * 0.11 + rand(-0.04, 0.04)); this.w.resolve(e, 0.09, 0.05, 0.4); f.s = { x: p[f.i].x, z: p[f.i].z }; const reach = Math.hypot(e.x - f.s.x, e.z - f.s.z), kk = Math.min(1, 0.80 / Math.max(reach, 1e-3)); f.x = f.s.x + (e.x - f.s.x) * kk; f.z = f.s.z + (e.z - f.s.z) * kk; f.t = 0; f.T = Math.max(rand(0.17, 0.27), reach * kk / 2.7); f.down = false; if (this.live) { this.steps = Math.max(1, this.steps - 1); this.sag += rand(0.01, 0.045); } else { this.steps--; this.sag += rand(0.03, 0.09); } // whoever is still in it keeps shuffling until it holds
    }
    this.off = err; if (this.live && (err > 0.62 || p[PEL].y < 0.42 || Math.hypot(p[PEL].x - this.at.x, p[PEL].z - this.at.z) > 1.9)) { this.lost = true; this.fate('legs'); } else if (!this.live && err > 0.52) { this.T = Math.min(this.T, this.t); this.legT = this.legT.map((t) => Math.min(t, this.t)); } // past saving
    const tired = this.live ? 0 : clamp((this.t - this.t0) / Math.max(0.2, this.T - this.t0), 0, 1), hip = 0.895 * (1 - this.sag - tired * tired * (this.kneel ? 0.46 : 0.20)), G = (this.leg[0] + this.leg[1]) / 2, sup = Math.min(1, S * 1.2) * G;
    S *= lerp(0.55, 1, G); const hold = this.live ? 38 : 26, damp = this.live ? 5.4 : 3.4; F[PEL].set((sx - cx) * hold * S * G - vx * damp * S, -9.8 + sup * (9.8 * 1.0 + (hip - p[PEL].y) * 210 - vyP * 17), (sz - cz) * hold * S * G - vz * damp * S * G); F[HL].copy(F[PEL]); F[HR].copy(F[PEL]); const tip = (this.leg[0] - this.leg[1]) * 9 * S; F[HL].y += tip; F[HR].y -= tip; // the hip drops on the side that failed
    // Torso upright, folding towards the wound as strength goes.
    c.copy(p[HL]).sub(p[HR]).cross(up).setY(0).normalize(); this.fwd = (this.fwd || V()).copy(c); const fold = 0.10 + tired * 0.34, tx = p[PEL].x + c.x * fold * 0.5 - vx * 0.02, tz = p[PEL].z + c.z * fold * 0.5 - vz * 0.02, th = this.L[3] * (1 - fold * 0.28); v(CH, b);
    F[CH].set((tx - p[CH].x) * 150 * S - b.x * 11 * S, -9.8 + S * (9.8 + (p[PEL].y + th - p[CH].y) * 170 - b.y * 12), (tz - p[CH].z) * 150 * S - b.z * 11 * S); F[SL].y += S * 9.8 * G; F[SR].y += S * 9.8 * G;
    v(HD, b); F[HD].set((p[CH].x + c.x * 0.10 - p[HD].x) * 90 * S - b.x * 9 * S, -9.8 + S * (9.8 + (p[CH].y + 0.36 - tired * 0.1 - p[HD].y) * 120 - b.y * 9), (p[CH].z + c.z * 0.10 - p[HD].z) * 90 * S - b.z * 9 * S);
    // Arms: one clutches, one flails out ahead of the fall and then braces.
    const wh = this.woundHand, ot = wh === WL ? WR : WL, os = ot === WL ? SL : SR; this.gripBlend = Math.min(1, this.gripBlend + h * 5); a.copy(p[CH]).addScaledVector(this.fwd, 0.16); a.y += clamp(this.wound.y, -0.35, 0.05) - 0.04; this.reach(F, wh, a, 190 * S * this.gripBlend, 13);
    const falling = clamp((0.86 - p[PEL].y) * 3 + err * 1.2, 0, 1); d.set(ex, 0, ez).normalize(); a.copy(p[os]).addScaledVector(d, 0.42); a.y = lerp(p[os].y - 0.05 + Math.sin(this.t * 9) * 0.10, 0.05, falling); const lat = ot === WL ? 1 : -1; b.copy(p[HL]).sub(p[HR]).normalize(); a.addScaledVector(b, lat * 0.24 * (1 - falling)); this.reach(F, ot, a, 150 * S, 12); F[EL].y += 5 * S; F[ER].y += 5 * S;
    // With no legs on the floor every pull on the torso or an arm has to come out of the hips, never out of the air.
    let rx = 0, ry = 0, rz = 0; for (const i of [CH, HD, SL, SR, EL, ER, WL, WR]) { rx += F[i].x * MASS[i]; ry += (F[i].y + 9.8) * MASS[i]; rz += F[i].z * MASS[i]; } const back = (1 - G) / (MASS[PEL] + 2 * MASS[HL]); for (const i of [PEL, HL, HR]) { F[i].x -= rx * back; F[i].y -= ry * back; F[i].z -= rz * back; }
  }
  /** On the ground and not gone yet: breath that gets slower, a hand that finds the wound, a knee drawn up, the head lifted and let go. Some try to pull themselves along. */
  last(h, F) {
    const p = this.p, late = this.t - this.T - 0.75; if (late < 0 || late > this.linger || p[PEL].y > 0.42) return; const u = late / this.linger, w = (1 - u) ** 0.7 * Math.min(1, late * 2);
    let G = this.gasp; if (!G) { c.copy(p[CH]).sub(p[PEL]).setY(0).normalize(); a.copy(p[HL]).sub(p[HR]); b.copy(p[CH]).sub(p[PEL]); const prone = cT.crossVectors(a, b).normalize().y < -0.35; G = this.gasp = { br: rand(1), leg: Math.random() < 0.5 ? 0 : 1, kt: rand(1.5, 2.6), k0: rand(1), ht: rand(1.8, 3.2), h0: rand(1), prone, dir: c.clone(), crawl: prone && !this.held && this.linger > 2.6 && Math.random() < 0.6, side: Math.random() < 0.5 ? 0 : 1, ct: 0, at: null }; }
    if (this.held) G.crawl = false; const swell = (t) => { const x = ((t % 1) + 1) % 1; return x < 0.55 ? Math.sin(x / 0.55 * Math.PI) ** 2 : 0; };
    G.br += h * lerp(1.15, 0.42, u); const br = Math.max(0, Math.sin(G.br * 6.283)) * (0.35 + 0.65 * w); F[CH].y += br * 13; F[SL].y += br * 9; F[SR].y += br * 9; // the chest still works
    const head = swell(late / G.ht + G.h0) * w; F[HD].y += head * 21;
    const n = G.leg, [H, K, A] = n ? [HR, KR, AR] : [HL, KL, AL], kn = swell(late / G.kt + G.k0) * w; a.copy(p[H]).sub(p[A]).setY(0).normalize(); F[A].addScaledVector(a, kn * 20); F[A].y += kn * 5; F[K].y += kn * (G.prone ? 8 : 25); if (G.prone) F[K].addScaledVector(this.sideOf(n), kn * 14);
    if (G.crawl) { // one arm out, the weight dragged after it, then the other
      const W = G.side ? WR : WL, E = G.side ? ER : EL, sh = G.side ? SR : SL, lat = this.sideOf(G.side), ahead = a.copy(p[W]).sub(p[sh]).dot(G.dir); G.ct += G.ct >= 0.42 && !G.at && ahead < 0.16 && (G.late = (G.late || 0) + h) < 0.7 ? 0 : h / lerp(1.3, 2, u);
      if (G.ct >= 1) { G.ct = 0; G.side ^= 1; G.at = null; G.late = 0; } else if (G.ct <= 0.42 && !G.at) { // round the outside, elbow wide, and flat on the floor ahead
        const out = ahead < -0.02; a.copy(p[sh]).addScaledVector(G.dir, out ? 0.12 : 0.47).addScaledVector(lat, out ? 0.44 : 0.10); a.y = 0.09; this.reach(F, W, a, 210 * Math.max(0.35, w), 10); F[E].addScaledVector(lat, 26 * w).addScaledVector(G.dir, 22 * w); F[E].y += 11; F[sh].y += 5; }
      else { G.at ||= p[W].clone().setY(0.045); this.reach(F, W, G.at, 260, 16); const pull = (ahead > -0.12 ? 1 : 0) * Math.sin((G.ct - 0.42) / 0.58 * Math.PI) * 25 * w; for (const i of [CH, SL, SR, PEL, HL, HR, KL, KR]) F[i].addScaledVector(G.dir, pull * (i >= KL ? 0.7 : 1)); }
    } else { a.copy(p[CH]).addScaledVector(up, G.prone ? -0.02 : RAD[CH] + 0.03); a.lerp(p[PEL], clamp(-this.wound.y * 1.6, 0.1, 0.8)); this.reach(F, this.woundHand, a, 62 * w, 11); }
  }
  /** Hanging from somebody's hand by a strap: the place on the vest goes where the hand goes, and the rest comes after it. */
  tow(H) {
    a.set(0, 0, 0); let s = 0; for (const [i, w] of H.w) { a.addScaledVector(this.p[i], w); s += w * w / MASS[i]; } a.subVectors(H.at, a); H.off = a.length(); if (H.off > 0.05) a.multiplyScalar(0.05 / H.off); for (const [i, w] of H.w) this.p[i].addScaledVector(a, w / MASS[i] / s * 0.55 * H.k);
  }
  /** Sideways, away from the middle, on the left (0) or the right (1). */
  sideOf(n) { return (this.lat ||= V()).copy(this.p[HL]).sub(this.p[HR]).setY(0).normalize().multiplyScalar(n ? -1 : 1); }
  /** Legs without strength fold at the knee instead of standing as columns. */
  buckle(F) {
    const p = this.p, late = this.t - this.T; if (late > 2.2) return; c.copy(p[HL]).sub(p[HR]); b.copy(c).normalize(); c.cross(up).setY(0).normalize();
    [[HL, KL, AL, 1], [HR, KR, AR, -1]].forEach(([h, k, f, lat], n) => { const g = 1 - this.leg[n]; if (g <= 0) return; const L = this.R[h].distanceTo(this.R[k]) + this.R[k].distanceTo(this.R[f]), ext = clamp((p[h].distanceTo(p[f]) / L - 0.62) / 0.34, 0, 1), upright = clamp((p[h].y - p[f].y) / L * 1.6 - 0.3, 0, 1), m = 34 * g * ext * upright; F[k].addScaledVector(c, m).addScaledVector(b, m * this.splay[n] * lat); F[h].addScaledVector(c, -m * 0.22); });
    // Slump: a torso balanced on folded legs always goes over, slowly at first.
    const down = 1 - Math.max(...this.leg), high = clamp((p[CH].y - 0.30) / 0.35, 0, 1), m = (1.1 + 2.6 * clamp(late * 1.4, 0, 1)) * down * high; const tip = (i, k) => F[i].addScaledVector(c, m * k * this.over[0]).addScaledVector(b, m * k * this.over[1]); tip(CH, 1); tip(HD, 1.5); tip(SL, 1); tip(SR, 1); for (const i of [PEL, HL, HR]) tip(i, -(MASS[CH] + MASS[HD] * 1.5 + MASS[SL] * 2) / (MASS[PEL] + 2 * MASS[HL])); // it turns about the hips, it is not dragged
  }
  reach(F, i, target, k, cc) { a.copy(target); e.copy(this.p[i]).sub(this.o[i]).multiplyScalar(90); F[i].set((a.x - this.p[i].x) * k - e.x * cc, -9.8 + (a.y - this.p[i].y) * k - e.y * cc + Math.min(9.8, k * 0.06), (a.z - this.p[i].z) * k - e.z * cc); }

  dist(i, j, L, s) { const A = this.p[i], B = this.p[j]; a.copy(B).sub(A); const l = a.length() || 1e-5, w = MASS[i] + MASS[j], f = (l - L) / l * s; A.addScaledVector(a, f * MASS[j] / w); B.addScaledVector(a, -f * MASS[i] / w); }
  apart(i, j, m) { if (this.p[i].distanceToSquared(this.p[j]) < m * m) this.dist(i, j, m, 0.7); }
  /** Knees only bend back, elbows only bend forward. */
  hinges() {
    const p = this.p; a.copy(p[HL]).sub(p[HR]); b.copy(p[CH]).sub(p[PEL]); cT.crossVectors(a, b).normalize(); // torso forward, for the elbows; a knee only knows its own leg
    for (const [h, k, f, s] of [[HL, KL, AL, 1], [HR, KR, AR, 1], [SL, EL, WL, -1], [SR, ER, WR, -1]]) { d.copy(p[f]).sub(p[h]); const l2 = d.lengthSq() || 1e-5; if (s > 0) { c.crossVectors(d, a); if (c.lengthSq() < l2 * 1e-3) continue; c.normalize(); } else c.copy(cT); e.copy(p[k]).sub(p[h]); e.addScaledVector(d, -e.dot(d) / l2); const x = e.dot(c) * s, want = s > 0 ? 0.012 : -0.02; if (x < want) { const m = (want - x) * 0.5 * s; const w = -m * MASS[k] / (MASS[h] + MASS[f]); p[k].addScaledVector(c, m); p[h].addScaledVector(c, w); p[f].addScaledVector(c, w); } } // equal and opposite, or the body crawls
    if (this.t > this.T) for (const [k, h] of [[KL, HL], [KR, HR]]) { a.copy(p[k]).sub(p[h]); const lat = k === KL ? 1 : -1; b.copy(p[HL]).sub(p[HR]).normalize(); const x = a.dot(b) * lat; const m = (x > 0.26 ? -(x - 0.26) : x < -0.12 ? -0.12 - x : 0) * 0.4 * lat; if (m) { p[k].addScaledVector(b, m); p[h].addScaledVector(b, -m * MASS[k] / MASS[h]); } }
  }

  // ---------------------------------------------------------- particles -> bones
  restFrames() {
    const R = this.R, f = (x, z) => basis(x, z, Q()).invert(), mid = (i, j) => R[i].clone().add(R[j]).multiplyScalar(0.5), sub = (x, y) => x.clone().sub(y);
    return { pel: f(sub(mid(SL, SR), mid(HL, HR)), sub(R[HL], R[HR])), ch: f(sub(mid(SL, SR), mid(HL, HR)), sub(R[SL], R[SR])), hd: f(sub(R[HD], mid(SL, SR)), sub(R[SL], R[SR])), limb: Object.fromEntries([['L_UpperArm', SL, EL], ['L_Forearm', EL, WL], ['R_UpperArm', SR, ER], ['R_Forearm', ER, WR], ['L_Thigh', HL, KL], ['L_Calf', KL, AL], ['R_Thigh', HR, KR], ['R_Calf', KR, AR]].map(([n, i, j]) => [n, { i, j, inv: f(sub(R[j], R[i]), sub(R[HL], R[HR])) }])) };
  }
  pose() {
    const p = this.p, rig = this.rig, B = rig.bones, rest = rig.rest, F = this.rb, W = (n, dq) => rig.setWorld(B[n], q2.copy(dq).multiply(rest[n].q)); rig.root.updateMatrixWorld();
    const hx = a.copy(p[HL]).sub(p[HR]).clone(), sx = V().copy(p[SL]).sub(p[SR]), hm = V().copy(p[HL]).add(p[HR]).multiplyScalar(0.5), sm = V().copy(p[SL]).add(p[SR]).multiplyScalar(0.5), spine = sm.clone().sub(hm);
    const dP = basis(spine, hx, Q()).multiply(F.pel), dC = basis(spine, sx, Q()).multiply(F.ch), dH = basis(b.copy(p[HD]).sub(sm), sx, Q()).multiply(F.hd);
    // Place the pelvis, then rotate down the chain; lengths match so the rest follows.
    const pelvisOff = d.copy(rest.Pelvis.p).sub(e.copy(this.R[HL]).add(this.R[HR]).multiplyScalar(0.5)).applyQuaternion(dP); const pb = B.Pelvis; pb.position.copy(hm).add(pelvisOff).applyMatrix4(new THREE.Matrix4().copy(pb.parent.matrixWorld).invert()); W('Pelvis', dP);
    const m = Q(); W('Spine', m.slerpQuaternions(dP, dC, 0.33)); W('Spine1', m.slerpQuaternions(dP, dC, 0.66)); W('Spine2', dC); W('Neck', m.slerpQuaternions(dC, dH, 0.5)); W('Head', m.slerpQuaternions(dC, dH, 0.9)); W('L_Clavicle', dC); W('R_Clavicle', dC);
    // Limb roll comes from the joint's own hinge axis, falling back to the torso.
    const limb = (n, axis) => { const L = F.limb[n]; W(n, basis(b.copy(p[L.j]).sub(p[L.i]), axis, m).multiply(L.inv)); return m.clone(); };
    for (const s of ['L', 'R']) {
      const [h, k, f, sh, el, wr] = s === 'L' ? [HL, KL, AL, SL, EL, WL] : [HR, KR, AR, SR, ER, WR];
      a.copy(p[k]).sub(p[h]); b.copy(p[f]).sub(p[k]); c.crossVectors(b, a); const bend = c.length(); c.addScaledVector(hx, 0.09 - Math.min(0.08, bend * 0.8)).normalize(); limb(s + '_Thigh', c.clone()); const dl = limb(s + '_Calf', c.clone());
      // Feet stay flat while planted, then go slack.
      const planted = p[f].y < 0.13 && p[k].y > 0.3; e.crossVectors(hx, up).normalize(); if (e.lengthSq() < 0.5) e.set(0, 0, 1); const flat = Q().setFromAxisAngle(up, Math.atan2(e.x, e.z)), slack = dl.clone().multiply(q.setFromAxisAngle(V(1, 0, 0), 0.45)); const kf = (this['pf' + s] = lerp(this['pf' + s] ?? 1, planted ? 1 : 0, 0.18)); W(s + '_Foot', slack.slerp(flat, kf)); B[s + '_Toe0'].quaternion.copy(rest[s + '_Toe0'].local); B[s + '_Toe0'].updateMatrixWorld();
      // Arms take the least twist that gets them there, so they never candy-wrap.
      const least = (n, from, i0, j0) => { a.copy(this.R[j0]).sub(this.R[i0]).applyQuaternion(from).normalize(); b.copy(p[j0]).sub(p[i0]).normalize(); const r = Q().setFromUnitVectors(a, b).multiply(from); W(n, r); return r; };
      least(s + '_Forearm', least(s + '_UpperArm', dC, sh, el), el, wr); B[s + '_Hand'].quaternion.slerp(rest[s + '_Hand'].local, 0.12); B[s + '_Hand'].updateMatrixWorld(true);
    }
    B.Pelvis.updateMatrixWorld(true);
  }
}
