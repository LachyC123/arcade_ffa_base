// A soldier in a team match. Same body, balance and ragdoll as the people in the
// solo job, but it fights whoever is on the other side, shares what it sees over
// the radio, and has work to do when nobody is in front of it.
import * as THREE from 'three';
import { Hostile, raySeg } from './hostile.js';
import { coverSpot } from './tactics.js';
import { consider, letGo, rescue, smother } from './deeds.js';
import { around } from './mind.js';
import { angDiff, clamp, damp, lerp, noise1, pick, rand } from './util.js';

const V = (x = 0, y = 0, z = 0) => new THREE.Vector3(x, y, z), a = V(), b = V(), c = V();

/** How quickly they notice, react and settle their sights, and how much they think (`tac`). */
export const LEVELS = {
  easy: { see: 0.62, react: 1.7, aim: 1.75, turn: 0.75, tac: 0.35 },
  normal: { see: 1, react: 1.08, aim: 1.12, turn: 0.95, tac: 0.8 },
  hard: { see: 1.5, react: 0.7, aim: 0.72, turn: 1.15, tac: 1 },
};

export class Soldier extends Hostile {
  /** o: { team, name, level, n } */
  constructor(game, match, gltf, clips, gun, pos, yaw, skin, o) {
    super(game, gltf, clips, gun, pos, yaw, skin); this.m = match; this.team = o.team; this.name = o.name; this.id = o.n; this.lv = LEVELS[o.level] || LEVELS.normal;
    Object.assign(this, { state: 'guard', target: null, fake: null, aw: new Map(), senseT: rand(0.12), skill: rand(0.78, 1.12) / this.lv.aim, nerve: rand(0.25, 1), fear: 0, armour: 0.72, turnK: this.lv.turn, job: null, holdT: 0, chase: null, chaseT: 0, scan: rand(100), work: 0, alertT: 0, pauseT: 0, shock: null, block: 0, blockT: rand(0.2), backT: rand(2, 6), wallT: rand(1, 4), friend: null, nest: null, oldNest: null, hold: null, sup: 0, supT: 0, breakT: 0, callT: 0 }); this.fingerPose();
  }
  /** The person inside. What they are like decides how brave they are, how well they shoot and how they go about it. */
  settleIn(mind) { this.mind = mind; this.man = mind.man || this.man; this.nerve = clamp(0.22 + mind.push * 0.62 + rand(-0.08, 0.16), 0.2, 1); this.skill *= 1 + mind.hand; }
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
    if (best && this.breakT > 0 && bd > 6 && best !== this.hurtBy) best = null; // slipping away on purpose
    if (best) { if (best !== this.target || this.lost > 1.5) this.engage(best); this.seen = true; this.lost = 0; this.dist = bd; this.seenT += step; this.last.copy(best.pos); this.alertT = 9; } else { this.seen = false; if (this.lost > 0.6) this.seenT = 0; }
  }
  engage(e) { const fresh = !this.target; if (e !== this.target) { if (this.nest && this.world.clear(b.copy(this.nest.p).setY(1), e.eye)) this.nest = null; this.sup = 0; } this.hold = null; this.target = e; this.state = 'engage'; this.react = (rand(0.2, 0.5) + (this.alertT > 0 ? 0 : rand(0.12, 0.4))) * this.lv.react; this.think = rand(0.3, 1.1); this.fought = this.g.time; { const m = this.mind, d = e.pos.distanceTo(this.pos); // they have not seen me: some shoot at once, some let them come
      if (d > 5 && this.g.time - (this.shotAt || -9) > 4 && Math.abs(angDiff(Math.atan2(this.pos.x - e.pos.x, this.pos.z - e.pos.z), e === this.g.player ? e.yaw + Math.PI : e.aimYaw)) > 0.8 && Math.random() < m.care * 0.5 + m.sly * 0.25 - m.trig * 0.3) { this.react += rand(0.4, 1.5); this.m.count('ambush'); } }
    this.job = this.job?.work ? this.job : null; this.chase = null; this.behind = false; this.fingerPose(); if (fresh) this.m.contact(this, e); if (this.haul) this.react = Math.max(this.react, 0.35); }

  // ------------------------------------------------------------------ every frame
  brain(dt) {
    // Being shot at makes everybody a little shorter, for a while.
    const g = this.g, M = this.m; this.stateT += dt; this.fear = clamp(this.fear - dt * 0.03, 0, 1); if (!this.goal) this.creep = false; this.squat = Math.max(0, (this.squat || 0) - dt); this.low = damp(this.low, this.creep || this.squat > 0 ? 0.95 : this.speed < 2 ? this.fl.heat * 0.42 * (1.15 - this.nerve * 0.5) : 0, this.squat > 0 ? 10 : this.creep ? 7 : 3, dt); this.hurtSlow = Math.max(0, this.hurtSlow - dt * 0.5); this.shotT -= dt; this.react -= dt; this.pauseT = Math.max(0, this.pauseT - dt); this.supT -= dt; this.breakT -= dt; this.wantLean = 0;
    this.waiting = M.phase === 'prep'; if (this.waiting) { this.scanFrom ??= this.yaw; this.getReady(dt); this.steer(dt, 0); this.homeYaw = this.scanFrom; this.orient(dt, null, false, false); return; } this.nod = 0;
    this.sense(dt); if (this.target && (this.target.dead || M.phase === 'post')) { this.target = null; this.state = 'guard'; this.goal = null; this.nest = null; this.pauseT = rand(0.4, 1.0); this.stateT = 0; }
    let want = 0, look = null, aim = false; const R = this.haul ? rescue(this, dt) : this.shut ? smother(this, dt) : null; const C = !R && this.scram ? this.dive(dt) : null; if (R) [want, look, aim] = R; else if (C) [want, look, aim] = C; else if (this.target) [want, look, aim] = this.fight(dt); else if (M.phase === 'live') [want, look, aim] = this.duty(dt); else aim = this.alertT > 0;
    if (this.hurtSlow > 0) want *= 1 - this.hurtSlow * 0.6; if (this.pauseT > 0) want = 0;
    this.steer(dt, want); if (!look && this.speed < 0.35) look = this.sweep();
    this.nurse(dt, !this.target && this.alertT <= 0); aim = this.manners(dt, aim); this.orient(dt, look, aim, !!this.target);
  }

  /** What people do around each other: the muzzle goes down when a friend walks through it, eyes go to whoever has just been hit, and back to the one behind. */
  manners(dt, aim) {
    if ((this.blockT -= dt) < 0) { this.blockT = 0.09; const near = this.target ? 2.4 : 5; for (const f of this.m.mates(this)) { a.copy(f.pos).sub(this.pos).setY(0); const d = a.length(); if (d > 0.3 && d < near && !(this.seen && this.dist < d) && Math.abs(angDiff(Math.atan2(a.x, a.z), this.aimYaw)) < 0.10 + 0.34 / d) { this.block = 0.4; break; } } }
    if ((this.block -= dt) > 0) aim = false;
    const S = this.shock, G = this.glance; if (S && (S.t -= dt) > 0) { if (!this.seen) { const y = Math.atan2(S.who.mid.x - this.pos.x, S.who.mid.z - this.pos.z); G.yaw = clamp(angDiff(y, this.aimYaw), -1.25, 1.25); G.pitch = clamp(1.1 / Math.max(1, this.pos.distanceTo(S.who.pos)), 0.1, 0.6); G.t = 0.1; } } else this.shock = null;
    if (!this.target && this.speed > 0.5 && (this.backT -= dt) < 0) { // still behind me?
      this.backT = rand(4, 9); let best = null, bd = 9; for (const f of this.m.mates(this)) { const d = f.pos.distanceTo(this.pos), y = Math.abs(angDiff(Math.atan2(f.pos.x - this.pos.x, f.pos.z - this.pos.z), this.aimYaw)); if (d < bd && y > 0.7) { bd = d; best = f; } } if (best) { const y = angDiff(Math.atan2(best.pos.x - this.pos.x, best.pos.z - this.pos.z), this.aimYaw); G.yaw = clamp(y, -1.25, 1.25); G.pitch = 0; G.t = rand(0.45, 0.8); }
    }
    return aim;
  }
  /** Someone on this side has just gone down. The closer, the harder it lands. */
  lost1(x) {
    const d = x.pos.distanceTo(this.pos), k = clamp(1.25 - d / 8, 0.15, 1); this.startle(0.3 + 0.55 * k); this.fear = clamp(this.fear + 0.32 * k * (1.25 - this.nerve * 0.6), 0, 1); const body = x === this.g.player ? x.body : x; this.shock = body && { who: body, t: rand(0.5, 1.1) * (0.5 + k * 0.7) }; this.react = Math.max(this.react, rand(0.1, 0.4) * k); if (body) { this.friend = body; this.friendT = rand(0.7, 1.9); this.tries = 0; }
    if (d < 3.4 && !this.goal && !this.nest) { a.copy(this.pos).sub(x.pos).setY(0); if (a.lengthSq() < 0.01) a.set(rand(-1, 1), 0, rand(-1, 1)); a.normalize().multiplyScalar(rand(0.7, 1.3)).add(this.pos); if (this.world.walkable(a.x, a.z)) { this.go(a.clone()); this.creep = true; } } // a step away from it, low
  }
  /** A hand on the shoulder from behind: ready when you are. */
  tapped(by) { this.g.later(rand(0.35, 0.7), () => { if (!this.dead) this.g.voices.say(this, 'ready'); }); this.sp.p.kick(0.9); this.sp.r.kick(rand(-0.8, 0.8)); this.eyeOn = by; this.eyeT = 0.55; this.nodT = 0.8; this.fid = null; this.fuss = 1.6; }
  /** The wall within reach on the free side, if there is one. */
  wall() {
    const y = this.yaw, o = V(this.pos.x, 1.22 - this.low * 0.42, this.pos.z); for (const t of [1.2, 0.75, 1.65]) { const H = this.world.raycast(o, a.set(Math.sin(y + t), 0, Math.cos(y + t)), 0.68); if (H && Math.abs(H.normal.y) < 0.3 && H.distance > 0.24) return { p: H.point.clone(), n: H.normal.clone().setY(0).normalize() }; } return null;
  }
  /** Eyes that could be on us, as far as anybody on this side knows. The first pair belongs to the one we are fighting. */
  eyes() { const T = this.target, L = [this.seen && T ? T.eye.clone() : this.last.clone().setY(1.5)], now = this.g.time; for (const [e, i] of this.m.intel[this.team]) if (e !== T && !e.dead && now - i.t < 5 && L.length < 4) L.push(i.p.clone().setY(1.5)); return L; }
  /** Get behind something, and fight from there. */
  dig(r) {
    const n = coverSpot(this.world, this.pos, this.eyes(), { r, mates: this.m.mates(this), old: this.oldNest }); if (!n) return false; this.go(n.p.clone()); if (!this.goal) return false;
    const d = n.p.distanceTo(this.pos); this.running = d > 2.6; this.creep = !this.running && Math.random() < 0.75; this.nest = { ...n, ph: 'go', t: 0, n: 0, wait: 0, max: 1 + ((Math.random() * (1.6 + this.mind.care * 3)) | 0) }; this.dropT = 0; this.m.count('cover'); if (d > 3) this.call('move'); return true;
  }
  /** Hide, come up or lean out for a second or two, shoot, hide again. Never from the same place for long. */
  peek(dt, N) {
    const T = this.target; N.t += dt; let want = 0, aim = true;
    if (N.ph === 'go') { want = this.running ? 2.9 : this.creep ? 1.2 : 1.6; if (this.running) aim = this.seen && this.stateT % 1.4 < 0.8; if (!this.goal || this.follow()) { this.goal = null; this.running = false; N.ph = 'hide'; N.t = 0; N.wait = rand(0.35, 1.2) * (1 + this.fear); } else if (N.t > 6) this.nest = null; }
    else if (N.ph === 'hide') {
      this.low = damp(this.low, 1, 7, dt); if (this.goal) { want = 1.5; if (this.follow()) this.goal = null; } if (this.rl > 0) N.t = Math.min(N.t, N.wait - rand(0.05, 0.3)); else if (this.mag < 4) this.reload();
      if (this.seen && !this.goal && (N.bad = (N.bad || 0) + dt) > 0.5) { this.leave(); return [0, T.pos, true]; } // they came round
      if (!this.seen && !this.goal && N.wait - N.t > 0.42) { aim = false; if (N.wait - N.t > 0.9 && !this.gest && !N.touch) { N.touch = true; const W = Math.random() < 0.75 && this.wall(); if (W) this.touch('wall', N.wait - N.t - 0.75, W); } }
      if (N.t > N.wait) { N.touch = false; if (N.n >= N.max) this.leave(); else { N.ph = 'out'; N.t = 0; N.n++; N.wait = rand(0.9, 2.1) * (1.15 - this.fear * 0.5) * lerp(0.75, 1.3, this.mind.trig); N.down = Math.random() < 0.45; this.react = Math.max(this.react, rand(0.05, 0.22) * this.lv.react); if (N.q) this.go(N.q.clone()); this.m.count('peek'); } }
    } else {
      if (N.q) { this.wantLean = N.side; if (N.down) this.low = damp(this.low, 1, 9, dt); if (this.goal) { want = 1.4; if (this.follow()) this.goal = null; } } else this.low = damp(this.low, 0, 9, dt);
      if (N.t > N.wait || (this.ducked && N.t > 0.12)) { N.ph = 'hide'; N.t = 0; N.wait = rand(0.6, 1.7) * (1 + this.fear * 0.8) * (this.ducked ? 1.3 : 1); if (N.q) this.go(N.p.clone()); }
    }
    this.ducked = false; return [want, this.seen ? T.pos : this.last, aim];
  }
  /** Shot at from somewhere: into the nearest shadow first, low and fast, a breath there, and only then a look. */
  bolt(from) {
    const n = coverSpot(this.world, this.pos, [from.eye.clone()], { r: rand(4, 7.5), mates: this.m.mates(this), old: this.oldNest }); if (!n) return false; this.go(n.p.clone()); if (!this.goal) return false;
    this.hold = this.chase = this.nest = null; this.creep = false; this.running = n.p.distanceTo(this.pos) > 1.8; this.spurt = 1.5; this.scram = { look: from.pos.clone(), t: 0, at: 0, wait: rand(0.5, 2.4) * (1.35 - this.nerve * 0.6), run: this.running }; this.m.count('bolt'); return true;
  }
  dive(dt) {
    const S = this.scram; S.t += dt; if (this.target) { this.scram = null; return null; }
    if (this.goal) { if (this.follow() || S.t > 4.5) { this.goal = null; this.running = false; S.at = S.t; } else return [S.run ? 2.9 : 1.7, null, false]; }
    this.low = damp(this.low, 1, 9, dt); this.kneel = damp(this.kneel, 0, 5, dt); if (S.t - S.at < S.wait) return [0, S.look, S.t - S.at > S.wait * 0.4]; this.scram = null; this.chase = { p: S.look, t: this.g.time }; this.chaseT = 0; return [0, S.look, true];
  }
  leave() { this.oldNest = this.nest?.p || null; this.nest = null; this.goal = null; this.think = 0; }
  /** Rounds through the place they were last seen, so that nobody looks out of it. */
  pin() {
    if (this.sup <= 0 || this.supT > 0 || this.lost > 4.5 || this.mag <= 2 || this.rl > 0 || this.raise < 0.86) return; const y = Math.atan2(this.last.x - this.pos.x, this.last.z - this.pos.z), d = this.last.distanceTo(this.pos); if (Math.abs(angDiff(y, this.aimYaw)) > 0.10 || d < 3) return;
    const at = b.copy(this.last).setY(rand(0.9, 1.5)).clone(), l = Math.min(2.4, d * 0.5); a.copy(this.eye); a.y -= 0.1; if (!this.world.clear(a, V().lerpVectors(a, at, l / d)) || !this.lane({ aimAt: (o) => o.copy(at) })) { this.sup = 0; return; } this.sup--; this.supT = rand(0.28, 0.85); this.m.count('pin'); this.shoot(at);
  }
  /** Close: as fast as it will go. Across the hall: one, look, another. */
  rhythm(at) {
    const d = this.dist || 10, f = this.fear, k = this.mind.trig; if (at) { this.shotT = rand(0.3, 0.7); this.burst = 0; return; } if (this.burst <= 0) this.burst = Math.max(1, Math.round((d < 6 ? rand(3, 7) : d < 14 ? rand(2, 4.4 + f * 2) : rand(1, 2.5 + f * 2)) * lerp(0.55, 1.45, k))); this.burst--;
    this.shotT = this.burst > 0 ? (d < 6 ? rand(0.14, 0.24) : d < 14 ? rand(0.19, 0.36) : rand(0.32, 0.6)) : (d < 6 ? rand(0.3, 0.7) : rand(0.6, 1.6)) * lerp(1.45, 0.65, k);
  }
  /** A word to the others. Ours is on the radio, theirs is shouted across the building. */
  call(what) {
    const g = this.g, M = this.m, now = g.time; if (now < this.callT || now < (M.talk[this.team + 'Call'] || 0) || M.phase !== 'live') return; this.callT = now + rand(7, 12); M.talk[this.team + 'Call'] = now + rand(2.6, 4.5);
    if (now < M.talk[this.team]) return; M.talk[this.team] = now + 2.2; g.voices.say(this, what);
  }
  reload() { if (this.rl > 0) return; super.reload(); if (this.target || this.alertT > 4) this.call('load'); }

  /** Someone is, or was just, in front of us. */
  fight(dt) {
    const T = this.target, N = this.nest, tac = this.lv.tac;
    if (this.seen) {
      const off = Math.abs(angDiff(Math.atan2(T.pos.x - this.pos.x, T.pos.z - this.pos.z), this.aimYaw)); this.sup = Math.random() < tac * lerp(0.45, 1.3, this.mind.trig) ? rand(1, 3 + this.mind.trig * 5) | 0 : 0; this.supT = rand(0.35, 0.9);
      if (this.react <= 0 && this.shotT <= 0 && this.raise > 0.86 && !(this.rl > 0) && off < 0.10 + 0.5 / Math.max(1, this.dist)) { if (this.lane(T)) this.shoot(); else if (!this.goal && !N) { this.strafe(); this.shotT = 0.2; } }
    } else if (this.lost > (N ? 7.5 : lerp(4.2, 1.8, this.nerve))) return this.lose(); else if (!N || N.ph === 'out') this.pin();
    if (N) return this.peek(dt, N);
    if (this.rl > 0) { if (!this.goal && !this.tried) { this.tried = true; if (this.dig(6)) return this.peek(dt, this.nest); } this.low = damp(this.low, this.goal ? 0 : 1, 6, dt); } else this.tried = false;
    if ((this.think -= dt) < 0) {
      this.think = rand(0.8, 1.9); this.running = false; const m = this.mind, r = Math.random(), scared = this.health < 55 || this.fear > 0.5, far = this.dist > 5;
      if (far && Math.random() < (scared ? 0.10 + m.care * 0.35 : m.sly * 0.10) && this.away()) return [2.9, null, false];
      if (r < (scared ? 0.9 : far ? 0.12 + tac * (0.18 + m.care * 0.62) : 0.1) && this.dig(scared ? 9 : 6.5)) return this.peek(dt, this.nest);
      if (far && Math.random() < (0.12 + m.sly * 0.5) * tac && this.m.others(this, T).length && this.m.flank(this, T, this.last)) { this.breakT = 1.6; this.target = null; this.state = 'guard'; return [2.6, null, false]; }
      const q = Math.random(); if (q < 0.45 - m.push * 0.1) { this.strafe(); this.creep = this.fear > 0.3 && Math.random() < 0.6; } else if (q < 0.45 + m.push * 0.42 && this.dist > (m.push > 0.7 ? 4 : 8)) { this.press(T); this.running = m.push > 0.75 && Math.random() < 0.35; } else if (far) this.dropT = rand(1.2, 2.6);
    }
    this.dropT = Math.max(0, (this.dropT || 0) - dt); if (this.dropT > 0 && !this.goal) this.low = damp(this.low, 0.9, 7, dt);
    let want = 0, aim = true; if (this.goal) { want = this.running ? 2.9 : this.creep ? 1.05 : 1.25; if (this.running) aim = this.seen && this.stateT % 1.4 < 0.8; if (this.follow()) { this.goal = null; this.running = false; } }
    return [want, this.seen ? T.pos : this.last, aim];
  }
  /** Not today: out of sight, well back, and they turn up again from somewhere else. */
  away() {
    const T = this.target, eyes = this.eyes(), w = this.world, d0 = this.pos.distanceTo(T.pos); let best = null, bs = 1e9; for (let i = 0; i < 14; i++) { const p = around(w, this.pos, [6, 15], 3); if (!p || p.distanceTo(T.pos) < d0 + 2) continue; a.copy(p).setY(1.4); if (eyes.some((e) => w.clear(a, e))) continue; const s = p.distanceTo(this.pos) + rand(0, 5); if (s < bs) { bs = s; best = p; } }
    if (!best) return false; this.breakT = rand(1.8, 3.2); this.target = null; this.state = 'guard'; this.nest = null; this.chase = null; this.hold = null; this.running = true; this.job = { p: best, look: T.pos.clone(), hold: rand(1.5, 6), near: 0.8, run: true, flee: true, crouch: true }; this.arrived = false; this.mind.been.push(this.pos.clone()); this.go(best); this.m.count('away'); return !!this.goal;
  }
  /** They are gone from sight. Go round, wait for them to come back out, or go and look. */
  lose() {
    const M = this.m, T = this.target, p = this.last.clone(), tac = this.lv.tac, busy = M.others(this, T).length, r = Math.random(); this.target = null; this.state = 'guard'; this.goal = null; this.oldNest = this.nest?.p || this.oldNest; this.nest = null; if (this.mag < 5) this.reload();
    const m = this.mind; if (r < tac * (busy ? 0.2 + m.sly * 0.65 : 0.06 + m.sly * 0.5) && M.flank(this, T, p)) return [0, p, true];
    if (r > 1 - tac * (0.14 + m.care * 0.55)) { this.hold = { p, t: rand(2, 5) * (0.6 + this.mind.care) }; this.call('hold'); M.count('hold'); } else { this.chase = { p, t: this.g.time }; this.chaseT = 0; } return [0, p, true];
  }
  /** Coming up to a bend: the gun looks round it first, and the feet slow down until it has. */
  bend() {
    const L = this.path; if (!L || !this.goal) return null; const i = Math.min(this.pi, L.length - 1), n = L[i], d = Math.hypot(n.x - this.pos.x, n.z - this.pos.z); let k = i + 1; while (k < L.length - 1 && Math.hypot(L[k].x - n.x, L[k].z - n.z) < 1.4) k++; if (k >= L.length || d > 3.4) return null;
    const m2 = L[k], blind = !this.world.clear(this.eye, a.copy(m2).setY(1.45)); return { look: m2, slow: blind ? (d < 1.5 ? 0.5 : 0.72) : 1 };
  }

  /** Nobody in sight: follow up what we know, otherwise carry on with the job. */
  duty(dt) {
    const m = this.mind; if (this.mag <= 1 + m.care * 4 && !(this.rl > 0) && this.lost > 0.9 + m.push) this.reload(); const M = this.m, rush = M.dev?.state === 'set' && this.team !== M.attack, hot = rush ? null : M.hot(this), J = this.job;
    if (this.hold) { // the gun stays on the place they have to come out of
      if ((this.hold.t -= dt) < 0 || rush) { this.chase = rush ? null : { p: this.hold.p, t: this.g.time }; this.chaseT = 0; this.hold = null; } else { this.low = damp(this.low, 0.85, 5, dt); if (this.lost < 4.5) { this.last.copy(this.hold.p); this.pin(); } return [0, this.hold.p, true]; }
    }
    if (rush && this.chase && this.chaseT > 2.5) { this.chase = null; this.goal = null; } // no time to hunt with the device ticking
    if (hot && !J?.work && !J?.flank && (!this.chase || hot.t > this.chase.t + 0.5)) { const reach = (J?.stay ? 7 : 11) + m.push * 17, say = hot.d < reach + 6 ? m.answer(hot) : 'no'; if (say === 'round' && !this.chase && M.flank(this, hot.e, hot.p)) return [2.6, null, false]; if (say === 'wait' && hot.d < 22 && !this.chase && this.lay !== hot.first) { this.lay = hot.first; this.hold = { p: hot.p.clone(), t: rand(2, 6) * (0.5 + m.care) }; this.goal = null; return [0, hot.p, true]; } if (hot.d < reach && (say === 'go' || hot.d < 5)) { this.chase = { p: hot.p.clone(), t: hot.t }; this.chaseT = 0; this.goal = null; this.alertT = 8; } }
    if (this.chase) { // go and look, weapon up
      this.chaseT += dt; const near = Math.hypot(this.chase.p.x - this.pos.x, this.chase.p.z - this.pos.z) < 1.6; if (this.chaseT > 11 || (near && this.chaseT > 0.5 && !this.goal && (this.wait -= dt) < 0)) { this.chase = null; this.goal = null; return [0, null, true]; }
      if (!this.goal && !near) { a.copy(this.chase.p); a.x += rand(-0.8, 0.8); a.z += rand(-0.8, 0.8); this.go(this.world.walkable(a.x, a.z) ? a.clone() : this.chase.p.clone()); this.wait = rand(0.8, 2.2); if (!this.goal) { this.chase = null; return [0, null, true]; } }
      if (this.goal && this.follow()) this.goal = null; const d = Math.hypot(this.chase.p.x - this.pos.x, this.chase.p.z - this.pos.z), B = d < 14 ? this.bend() : null; return [this.goal ? (d > 14 ? 2.6 : 1.45 * (B ? B.slow : 1)) : 0, B ? B.look : d < 9 ? this.chase.p : null, true];
    }
    if (this.friend && !rush && !J?.work && this.lost > 1.2 && this.tries < 3 && (this.friendT -= dt) < 0) { this.friendT = rand(1.4, 2.6); this.tries++; const f = this.friend; if (f.down && Math.random() < (f.rag?.linger ? 1 : 0.62) * lerp(0.7, 1.25, m.pack) * lerp(0.75, 1.15, this.nerve) && consider(this, f)) return rescue(this, dt) || [0, null, true]; }
    if (this.friend && this.alertT <= 0 && this.lost > 4 && !rush && !J?.work && !J?.check) { const f = this.friend; this.friend = null; if (f.pos.distanceTo(this.pos) < 9 && f.down && Math.random() < 0.55) { a.copy(this.pos).sub(f.mid).setY(0).normalize().multiplyScalar(0.62).add(f.mid).setY(0); if (this.world.walkable(a.x, a.z)) { this.job = { p: a.clone(), look: f.mid, near: 0.3, hold: rand(2.8, 4), slow: true, check: f }; this.goal = null; this.arrived = false; M.count('check'); return [0, null, false]; } } }
    // Second thoughts, for no particular reason.
    if (this.ears > 0) { this.ears -= dt; this.low = damp(this.low, 0.55, 5, dt); return [0, null, this.alertT > 0 || m.care > 0.65]; }
    const why = J && this.goal && !rush ? m.doubt(dt, J) : null; if (why === 'listen') { this.ears = rand(0.8, 2.4); M.count('listen'); this.glance.yaw = rand(-0.9, 0.9); this.glance.pitch = 0.05; this.glance.t = this.ears * 0.8; return [0, null, true]; } if (why === 'back') { this.backT = 0; this.pauseT = rand(0.2, 0.8); } if (why === 'other') { this.job = null; M.count('other'); return [0, null, this.alertT > 0]; }
    if (J?.tail && m.tailing(dt, J)) { this.job = M.job(this); this.goal = null; this.arrived = false; return [this.speed > 1 ? 1.7 : 0, null, false]; }
    if (!J || J.done?.(this)) { this.job = M.job(this); this.goal = null; this.gaze = null; this.holdT = 0; this.arrived = false; return [0, null, this.alertT > 0]; }
    if (!this.arrived) {
      if (!this.goal) { if (Math.hypot(J.p.x - this.pos.x, J.p.z - this.pos.z) < (J.near || 0.7)) { this.arrived = true; this.holdT = J.hold ?? rand(1, 4); return [0, J.look || null, this.alertT > 0]; } this.go(J.p.clone(), J.work || J.flee || J.tail || rush ? null : m.cost); if (!this.goal) { this.job = null; return [0, null, false]; } }
      if (this.follow()) { this.goal = null; this.arrived = true; this.holdT = J.hold ?? rand(1, 4); } if (J.flank) { const left = Math.hypot(J.p.x - this.pos.x, J.p.z - this.pos.z); this.creep = left < 5; const B = left < 7 ? this.bend() : null; return [left > 7 ? 2.8 : (this.creep ? 1.1 : 1.5) * (B ? B.slow : 1), left > 7 ? null : B ? B.look : J.look, left < 7]; }
      const careful = (this.alertT > 0 && !J.flee && m.push < 0.85) || J.slow || J.sneak, B = careful && this.goal ? this.bend() : null, stay = J.wait > this.m.t, corner = !J.run && !J.flee ? m.scan(dt) : null; if (J.sneak && !stay) this.creep = true; const pace = J.sneak ? 1.1 : careful ? lerp(1.75, 1.25, m.care) : J.run ? 2.9 : lerp(1.45, 2.1, m.push);
      if (B) return [stay ? 0 : pace * B.slow, B.look, true]; return [stay ? 0 : pace, corner, careful || !!corner];
    }
    if (J.check) { // down beside him, two fingers on the neck, and up again
      this.holdT -= dt; const up1 = this.holdT < 0.5; this.low = damp(this.low, up1 ? 0 : 1, up1 ? 3 : 14, dt); this.kneel = damp(this.kneel, up1 ? 0 : 0.4, 5, dt); if (!J.did && this.low > 0.6) { J.did = true; this.g.voices.say(this, 'wake'); this.touch('check', 1.5, { who: J.check }); this.nodT = 0; } if (J.did && !this.gest && !J.said) { J.said = true; this.shakeT = 0.9; this.g.voices.say(this, 'gone'); } if (this.shakeT > 0) { this.shakeT -= dt; this.glance.yaw = Math.sin(this.shakeT / 0.9 * Math.PI * 3) * 0.22; this.glance.pitch = 0.3; this.glance.t = 0.1; } if (this.holdT < 0 || (this.alertT > 0 && !J.safe)) { this.kneel = 0; this.job = null; } return [0, J.look, false];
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
    if (G.low && (this.wallT -= dt) < 0) { this.wallT = rand(5, 11); const W = this.wall(); if (W) this.touch('wall', rand(1.5, 4), W); }
    if (G.low && (G.hand -= dt) < 0) { G.hand = rand(6, 14); if (Math.random() < 0.55 || J.crouch) this.touch(Math.random() < 0.5 ? 'radio' : 'cam', rand(0.7, 1.4)); else this.fidget(pick(['roll', 'scan', 'shakeleg'])); }
    const base = J.look ? Math.atan2(J.look.x - this.pos.x, J.look.z - this.pos.z) : (G.base ??= this.homeYaw ?? this.yaw), y = base + G.to;
    return [this.goal ? 0.85 : 0, c.set(this.pos.x + Math.sin(y) * 6, 0, this.pos.z + Math.cos(y) * 6), !G.low];
  }
  /** The last seconds before it starts: loosen up, check the kit, catch a friend's eye. Returns where to look. */
  getReady(dt) {
    if (this.tapFor && this.m.left < this.tapAt) { const o = this.tapFor; this.tapFor = null; if (!o.dead && o.pos.distanceTo(this.pos) < 1.15) { this.fid = null; this.fuss = 2; this.eyeOn = o; this.eyeT = 1; if (this.touch('tap', 0.62, { who: o })) { this.m.count('tap'); this.g.later(this.m.left + 0.05, () => { if (!this.dead) this.g.voices.say(this, 'go'); }); } } }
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
    if (kind === 'shot' && src?.team !== this.team && !this.target) { this.startle((this.alertT > 0 ? 0.28 : 0.6) * clamp(1.25 - dist / 34, 0.2, 1)); if (!this.peer && !this.down && dist < 34 && Math.random() < 0.7) this.peer = { t: rand(0.14, 0.5), dur: rand(0.35, 1.2), p: p.clone() }; }
    if (this.down || !src || src.team === this.team || src.team === undefined) return; if (kind === 'voice') return; const err = kind === 'shot' ? 0.07 : 0.14; this.alertT = Math.max(this.alertT, kind === 'shot' ? 7 : 4); this.m.heard(this, src, a.copy(p).add(b.set(rand(-1, 1) * dist * err, 0, rand(-1, 1) * dist * err)), kind);
    if (!this.target && dist < 12) this.homeYaw = Math.atan2(p.x - this.pos.x, p.z - this.pos.z); if (kind === 'step' && dist < 11 && !this.target && this.g.time > (this.listenT || 0)) { this.listenT = this.g.time + rand(9, 20); if (Math.random() < 0.35 && this.m.mates(this).some((f) => f.pos.distanceTo(this.pos) < 6)) this.g.voices.say(this, 'hear'); }
  }
  command() { /* orders mean nothing to the other team */ }
  /** A bullet close by, or into the wall beside them. The body has ducked before the head knows; what comes next depends on who it is. */
  suppress(d, from, at = null) {
    if (this.down) return; if (from?.team === this.team) { if (d < 0.7) this.flinch(0.30 - d * 0.25, at); return; }
    const n = this.nerve, k = this.flinch((at?.wall ? 1.0 - d * 0.42 : 1.1 - d * 0.5) - n * 0.15, at), now = this.g.time; this.alertT = 9; if (d > 1.2) { this.fear = clamp(this.fear + 0.05, 0, 1); if (this.target || this.goal || this.scram) return; }
    if (now > (this.swearT || 0) && Math.random() < 0.16) { this.swearT = now + rand(6, 14); this.g.voices.say(this, pick(['near', 'near', 'curse'])); }
    this.fear = clamp(this.fear + 0.2 * (1.2 - n * 0.6), 0, 1); this.fireErr = Math.min(0.06, this.fireErr + 0.022); if (!at?.wall || Math.random() < 0.35) this.ducked = true; this.react = Math.max(this.react, k * rand(0.05, 0.28) * (1.25 - n * 0.6)); if (this.haul && Math.random() < 0.30 * (1.3 - n)) letGo(this);
    if (this.target) { if (!this.nest) { if (Math.random() < 0.4 + 0.4 * this.lv.tac) { this.think = 0; this.fear = Math.max(this.fear, 0.52); } else if (!this.goal) this.dropT = Math.max(this.dropT || 0, rand(0.5, 1.9)); } return; } // cover, or down on one knee and shoot back
    if (!from || this.scram || this.haul || this.shut) return; this.homeYaw = Math.atan2(from.pos.x - this.pos.x, from.pos.z - this.pos.z); this.last.copy(from.pos); if (now - (this.mindedAt ?? -9) < 1.1) return; this.mindedAt = now;
    if (this.speed > 2 && this.goal && Math.random() < 0.55 + 0.3 * n) return; // already running: head down and keep going
    const cool = n - this.fear * 0.5 + rand(-0.3, 0.3), rush = this.m.dev?.state === 'set' && this.team !== this.m.attack; this.kneel = 0; if (cool < 0.42 && !rush && Math.random() < 0.35 + 0.6 * this.lv.tac && this.bolt(from)) return;
    this.goal = null; this.chase = { p: from.pos.clone(), t: now }; this.chaseT = 0; if (cool < 0.55) { this.squat = rand(0.4, 1.5) * (1.3 - n * 0.5); this.pauseT = Math.max(this.pauseT, this.squat * rand(0.5, 1)); } else this.pauseT = Math.max(this.pauseT, rand(0.08, 0.35)); // flat against the floor for a moment, or straight at them
  }
  fallDown(hit) { letGo(this); super.fallDown(hit); }
  afterHit(h, d, from) { letGo(this); this.alertT = 10; this.think = 0; this.ducked = true; this.hold = null; if (from && from.team !== this.team) { this.hurtBy = from; if (!this.target) { this.last.copy(from.pos); this.chase = { p: from.pos.clone(), t: this.g.time }; this.chaseT = 0; this.homeYaw = Math.atan2(from.pos.x - this.pos.x, from.pos.z - this.pos.z); } } if (this.job?.work) this.job = null; }
}
