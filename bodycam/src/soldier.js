// A soldier in a team match. Same body, balance and ragdoll as the people in the
// solo job, but it fights whoever is on the other side, shares what it sees over
// the radio, and has work to do when nobody is in front of it.
import * as THREE from 'three';
import { Hostile, raySeg } from './hostile.js';
import { angDiff, clamp, damp, lerp, noise1, pick, rand } from './util.js';

const V = (x = 0, y = 0, z = 0) => new THREE.Vector3(x, y, z), a = V(), b = V(), c = V();

/** How quickly they notice, react and settle their sights. */
export const LEVELS = {
  easy: { see: 0.62, react: 1.7, aim: 1.75, turn: 0.75 },
  normal: { see: 1, react: 1.08, aim: 1.12, turn: 0.95 },
  hard: { see: 1.5, react: 0.7, aim: 0.72, turn: 1.15 },
};

export class Soldier extends Hostile {
  /** o: { team, name, level, n } */
  constructor(game, match, gltf, clips, gun, pos, yaw, skin, o) {
    super(game, gltf, clips, gun, pos, yaw, skin); this.m = match; this.team = o.team; this.name = o.name; this.id = o.n; this.lv = LEVELS[o.level] || LEVELS.normal;
    Object.assign(this, { state: 'guard', target: null, fake: null, aw: new Map(), senseT: rand(0.12), skill: rand(0.78, 1.12) / this.lv.aim, nerve: rand(0.25, 1), fear: 0, armour: 0.72, turnK: this.lv.turn, job: null, holdT: 0, chase: null, chaseT: 0, scan: rand(100), work: 0, alertT: 0, pauseT: 0 }); this.fingerPose();
  }
  get foe() { return this.target || this.fake || this.g.player; }
  fingerPose() { super.fingerPose(); }
  /** Everyone who is not on this side and still up. */
  sense(dt) {
    this.lost += dt; this.alertT = Math.max(0, this.alertT - dt); if ((this.senseT -= dt) > 0) return; const step = rand(0.09, 0.13), w = this.world; this.senseT = step; let best = null, bs = 1e9, bd = 0;
    for (const e of this.m.foes(this.team)) {
      a.copy(e.eye).sub(this.eye); const d = a.length(), off = Math.abs(angDiff(Math.atan2(a.x, a.z), this.lookYaw)); let vis = d < 48 && (off < 1.25 || d < 1.5), k = this.aw.get(e) || 0; if (vis) { b.copy(e.eye); b.y -= 0.35; vis = w.clear(this.eye, e.eye) || w.clear(this.eye, b); }
      // Peripheral vision is slow, distance is slow, stillness and darkness hide people.
      if (vis) k += step * this.lv.see * (this.alertT > 0 ? 2.1 : 1) * lerp(1, 0.28, clamp(off / 1.25, 0, 1)) * (e.speed > 1.5 ? 1.35 : e.speed < 0.2 ? 0.8 : 1) * lerp(1, 0.75, e.crouch || 0) * (e.torchState?.on ? 1.7 : 1) * lerp(0.6, 1, e.lit ?? 1) / (0.11 + d * 0.028); else k -= step * 0.4;
      k = clamp(k, 0, 1); this.aw.set(e, k); if (!vis || k < 1) continue; this.m.report(this, e); const s = d + off * 4 - (e === this.target ? 5 : 0) - (e === this.hurtBy ? 6 : 0); if (s < bs) { bs = s; best = e; bd = d; }
    }
    if (best) { if (best !== this.target || this.lost > 1.5) this.engage(best); this.seen = true; this.lost = 0; this.dist = bd; this.seenT += step; this.last.copy(best.pos); this.alertT = 9; } else { this.seen = false; if (this.lost > 0.6) this.seenT = 0; }
  }
  engage(e) { const fresh = !this.target; this.target = e; this.state = 'engage'; this.react = (rand(0.2, 0.5) + (this.alertT > 0 ? 0 : rand(0.12, 0.4))) * this.lv.react; this.think = rand(0.3, 1.1); this.job = this.job?.work ? this.job : null; this.chase = null; this.behind = false; this.fingerPose(); if (fresh) this.m.contact(this, e); }

  // ------------------------------------------------------------------ every frame
  brain(dt) {
    const g = this.g, M = this.m; this.stateT += dt; this.fear = clamp(this.fear - dt * 0.03, 0, 1); this.low = damp(this.low, 0, 3, dt); this.hurtSlow = Math.max(0, this.hurtSlow - dt * 0.5); this.shotT -= dt; this.react -= dt; this.pauseT = Math.max(0, this.pauseT - dt);
    this.waiting = M.phase === 'prep'; if (this.waiting) { this.scanFrom ??= this.yaw; this.getReady(dt); this.steer(dt, 0); this.homeYaw = this.scanFrom; this.orient(dt, null, false, false); return; } this.nod = 0;
    this.sense(dt); if (this.target && (this.target.dead || M.phase === 'post')) { this.target = null; this.state = 'guard'; this.goal = null; this.pauseT = rand(0.4, 1.0); this.stateT = 0; }
    let want = 0, look = null, aim = false; if (this.target) [want, look, aim] = this.fight(dt); else if (M.phase === 'live') [want, look, aim] = this.duty(dt); else aim = this.alertT > 0;
    if (this.hurtSlow > 0) want *= 1 - this.hurtSlow * 0.6; if (this.pauseT > 0) want = 0;
    this.steer(dt, want); if (!look && this.speed < 0.35) look = this.sweep(); this.orient(dt, look, aim, !!this.target);
  }

  /** Someone is, or was just, in front of us. */
  fight(dt) {
    const T = this.target; if (this.rl > 0) { if (!this.behind) this.cover(T); this.low = damp(this.low, this.goal ? 0 : 1, 6, dt); }
    if (this.seen) {
      const off = Math.abs(angDiff(Math.atan2(T.pos.x - this.pos.x, T.pos.z - this.pos.z), this.aimYaw)); if (this.react <= 0 && this.shotT <= 0 && this.raise > 0.86 && !(this.rl > 0) && off < 0.10 + 0.5 / Math.max(1, this.dist)) { if (this.lane(T)) this.shoot(); else if (!this.goal) { this.strafe(); this.shotT = 0.2; } }
    } else if (this.lost > lerp(4.2, 1.5, this.nerve)) { this.chase = { p: this.last.clone(), t: this.g.time }; this.chaseT = 0; this.target = null; this.state = 'guard'; this.goal = null; if (this.mag < 4) this.reload(); return [0, this.last, true]; }
    if ((this.think -= dt) < 0) {
      this.think = rand(0.9, 2.3); const r = Math.random(); this.behind = false; this.running = false;
      if ((this.health < 55 || this.fear > 0.5) && r < 0.5 && this.cover(T)) { /* gone to cover */ } else if (r < 0.34) this.strafe(); else if (r < 0.46 + this.nerve * 0.12 && this.dist > 8) this.press(T); else if (r < 0.7 && this.dist > 7) this.dropT = rand(1.2, 2.6);
    }
    this.dropT = Math.max(0, (this.dropT || 0) - dt); if (this.dropT > 0 && !this.goal) this.low = damp(this.low, 0.9, 7, dt);
    let want = 0, aim = true; if (this.goal) { want = this.running ? 2.9 : 1.25; if (this.running) aim = this.seen && this.stateT % 1.4 < 0.8; if (this.follow()) { this.goal = null; this.running = false; } } else if (this.behind) this.low = damp(this.low, this.seen ? 0.2 : 1, 5, dt);
    return [want, this.seen ? T.pos : this.last, aim];
  }

  /** Nobody in sight: follow up what we know, otherwise carry on with the job. */
  duty(dt) {
    if (this.mag <= 3 && !(this.rl > 0) && this.lost > 1.2) this.reload(); const M = this.m, rush = M.dev?.state === 'set' && this.team !== M.attack, hot = rush ? null : M.hot(this), J = this.job;
    if (rush && this.chase && this.chaseT > 2.5) { this.chase = null; this.goal = null; } // no time to hunt with the device ticking
    if (hot && !J?.work && (!this.chase || hot.t > this.chase.t + 0.5)) { const reach = (J?.stay ? 9 : 15) + this.nerve * 9; if (hot.d < reach) { this.chase = { p: hot.p.clone(), t: hot.t }; this.chaseT = 0; this.goal = null; this.alertT = 8; } }
    if (this.chase) { // go and look, weapon up
      this.chaseT += dt; const near = Math.hypot(this.chase.p.x - this.pos.x, this.chase.p.z - this.pos.z) < 1.6; if (this.chaseT > 11 || (near && this.chaseT > 0.5 && !this.goal && (this.wait -= dt) < 0)) { this.chase = null; this.goal = null; return [0, null, true]; }
      if (!this.goal && !near) { a.copy(this.chase.p); a.x += rand(-0.8, 0.8); a.z += rand(-0.8, 0.8); this.go(this.world.walkable(a.x, a.z) ? a.clone() : this.chase.p.clone()); this.wait = rand(0.8, 2.2); if (!this.goal) { this.chase = null; return [0, null, true]; } }
      if (this.goal && this.follow()) this.goal = null; const d = Math.hypot(this.chase.p.x - this.pos.x, this.chase.p.z - this.pos.z); return [this.goal ? (d > 14 ? 2.6 : 1.45) : 0, d < 9 ? this.chase.p : null, true];
    }
    if (!J || J.done?.(this)) { this.job = M.job(this); this.goal = null; this.gaze = null; this.holdT = 0; this.arrived = false; return [0, null, this.alertT > 0]; }
    if (!this.arrived) {
      if (!this.goal) { if (Math.hypot(J.p.x - this.pos.x, J.p.z - this.pos.z) < (J.near || 0.7)) { this.arrived = true; this.holdT = J.hold ?? rand(1, 4); return [0, J.look || null, this.alertT > 0]; } this.go(J.p.clone()); if (!this.goal) { this.job = null; return [0, null, false]; } }
      if (this.follow()) { this.goal = null; this.arrived = true; this.holdT = J.hold ?? rand(1, 4); } const careful = this.alertT > 0 || J.slow; return [J.wait > this.m.t ? 0 : careful ? 1.5 : J.run ? 2.9 : 1.75, null, careful];
    }
    if (J.work) { this.low = damp(this.low, 1, 7, dt); this.kneel = damp(this.kneel, 0.4, 5, dt); if (!M.working(this, J.work, dt)) { this.job = null; this.kneel = 0; } return [0, J.look, false]; }
    this.kneel = 0; if ((this.holdT -= dt) < 0) { this.job = null; this.goal = null; } if (J.crouch && !this.goal) this.low = damp(this.low, 0.8, 4, dt);
    return this.keepWatch(dt, J);
  }
  /** Holding a spot the way a tense person does: looks from one thing to the next, lowers the gun, shuffles, fidgets. */
  keepWatch(dt, J) {
    const calm = this.alertT <= 0, G = (this.gaze ||= { t: 0, to: 0, low: false, step: rand(1.5, 5), hand: rand(2, 9) });
    if ((G.t -= dt) < 0) { // most looks are only the head; a long one takes the shoulders and the gun with it
      const r = Math.random(); G.t = r < 0.55 ? rand(0.6, 1.6) : rand(1.6, 3.2); const to = r < 0.55 ? rand(-0.45, 0.45) : r < 0.88 ? rand(-1.0, 1.0) : rand(-2.1, 2.1); G.to = Math.abs(to) > 0.6 ? to * 0.8 : to * 0.25; this.glance.yaw = to - G.to; this.glance.pitch = rand(-0.08, 0.12); this.glance.t = G.t; G.low = calm && Math.random() < 0.45;
    }
    if (!calm) G.low = false;
    if (this.goal) { if (this.follow()) this.goal = null; } else if ((G.step -= dt) < 0) { G.step = J.crouch ? rand(5, 9) : rand(2.8, 6.5); const an = rand(6.283), d = rand(0.5, 1.15); a.set(this.pos.x + Math.cos(an) * d, 0, this.pos.z + Math.sin(an) * d); if (this.world.walkable(a.x, a.z) && this.world.clear(this.eye, b.set(a.x, 1.4, a.z))) this.go(a.clone()); }
    if (G.low && (G.hand -= dt) < 0) { G.hand = rand(6, 14); if (Math.random() < 0.55 || J.crouch) this.touch(Math.random() < 0.5 ? 'radio' : 'cam', rand(0.7, 1.4)); else this.fidget(pick(['roll', 'scan', 'shakeleg'])); }
    const base = J.look ? Math.atan2(J.look.x - this.pos.x, J.look.z - this.pos.z) : (G.base ??= this.homeYaw ?? this.yaw), y = base + G.to;
    return [this.goal ? 0.85 : 0, c.set(this.pos.x + Math.sin(y) * 6, 0, this.pos.z + Math.cos(y) * 6), !G.low];
  }
  /** The last seconds before it starts: loosen up, check the kit, catch a friend's eye. Returns where to look. */
  getReady(dt) {
    if ((this.fuss = (this.fuss ?? rand(0.1, 1.3)) - dt) < 0 && !this.gest && !this.fid) {
      this.fuss = rand(0.5, 1.8); const r = Math.random(); if (r < 0.26) this.touch(Math.random() < 0.5 ? 'cam' : 'radio', rand(0.7, 1.4)); else if (r < 0.72) this.fidget(pick(['roll', 'shakearms', 'shakeleg', 'fret', 'scan'].filter((n) => n !== this.lastFid))); else { const m = this.m.mates(this).filter((x) => x.pos.distanceTo(this.pos) < 7); if (m.length) { this.eyeOn = pick(m); this.eyeT = rand(0.9, 1.7); this.nodT = Math.random() < 0.6 ? 0.8 : 0; } } if (this.fid) this.lastFid = this.fid.n;
    }
    if (this.nodT > 0) { this.nodT -= dt; const u = 1 - this.nodT / 0.8; this.nod = Math.sin(u * Math.PI * 3) * 0.13 * Math.sin(u * Math.PI); } else this.nod = 0;
    this.glance.t = 1; this.glance.yaw = 0; if ((this.eyeT = (this.eyeT || 0) - dt) > 0) { const y = Math.atan2(this.eyeOn.pos.x - this.pos.x, this.eyeOn.pos.z - this.pos.z); this.glance.yaw = clamp(angDiff(y, this.aimYaw), -1.2, 1.2); }
  }
  /** Standing still: eyes and muzzle wander over the likely directions, never frozen. */
  sweep() { const t = this.g.time * 0.35 + this.scan, base = this.homeYaw ?? this.yaw, y = base + noise1(t, this.seed) * 0.9; return c.set(this.pos.x + Math.sin(y) * 6, 0, this.pos.z + Math.cos(y) * 6); }
  /** No friend between the muzzle and the target. */
  lane(T) { a.copy(this.eye); a.y -= 0.2; const d = T.aimAt(V()).sub(a), l = d.length(); d.divideScalar(l); const o = a.clone(); for (const f of this.m.mates(this)) { const [dist, t] = raySeg(o, d, b.set(f.pos.x, 0.3, f.pos.z), c.set(f.pos.x, 1.75, f.pos.z)); if (t > 0.1 && t < l && dist < 0.42 + t * 0.012) return false; } return true; }

  // ------------------------------------------------------------------ events
  hear(p, kind, dist, src) {
    if (kind === 'shot' && src?.team !== this.team && !this.target) this.startle((this.alertT > 0 ? 0.28 : 0.6) * clamp(1.25 - dist / 34, 0.2, 1));
    if (this.down || !src || src.team === this.team || src.team === undefined) return; if (kind === 'voice') return; const err = kind === 'shot' ? 0.07 : 0.14; this.alertT = Math.max(this.alertT, kind === 'shot' ? 7 : 4); this.m.heard(this, src, a.copy(p).add(b.set(rand(-1, 1) * dist * err, 0, rand(-1, 1) * dist * err)), kind);
    if (!this.target && dist < 12) this.homeYaw = Math.atan2(p.x - this.pos.x, p.z - this.pos.z);
  }
  command() { /* orders mean nothing to the other team */ }
  suppress(d, from) { if (this.down || from?.team === this.team) return; this.startle(1.05 - d * 0.55 - this.nerve * 0.15); this.fear = clamp(this.fear + 0.2 * (1.2 - this.nerve * 0.6), 0, 1); this.sp.p.kick(2.4); this.fireErr = Math.min(0.06, this.fireErr + 0.022); this.alertT = 9; if (from && !this.target) { this.chase = { p: from.pos.clone(), t: this.g.time }; this.chaseT = 0; this.homeYaw = Math.atan2(from.pos.x - this.pos.x, from.pos.z - this.pos.z); this.goal = null; } if (Math.random() < 0.4) this.think = 0; }
  afterHit(h, d, from) { this.alertT = 10; this.think = Math.min(this.think, 0.4); if (from && from.team !== this.team) { this.hurtBy = from; if (!this.target) { this.last.copy(from.pos); this.chase = { p: from.pos.clone(), t: this.g.time }; this.chaseT = 0; this.homeYaw = Math.atan2(from.pos.x - this.pos.x, from.pos.z - this.pos.z); } } if (this.job?.work) this.job = null; }
  shout() { /* the radio does the talking */ }
}
