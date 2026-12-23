// The people in the building. Mocap legs, procedural upper body, and a head that
// notices things, gets scared, gives up, or shoots back badly.
import * as THREE from 'three';
import * as SkeletonUtils from 'three/addons/utils/SkeletonUtils.js';
import { Rig } from './ik.js';
import { Ragdoll } from './ragdoll.js';
const LIMP = [[16, 24, 14], [22, 30, 16], [26, 34, 18], [30, 38, 20]];
import { makePistol, holdGun, MUZZLE, EJECT, CURL, THUMB, ON_TRIGGER, SPLAY } from './weapon.js';
import { Spring, angDiff, clamp, damp, gauss, lerp, noise1, pick, rand } from './util.js';

const V = (x = 0, y = 0, z = 0) => new THREE.Vector3(x, y, z), Q = () => new THREE.Quaternion(), E = new THREE.Euler(), YUP = V(0, 1, 0), ONE = V(1, 1, 1);
const X2FWD = Q().setFromAxisAngle(YUP, -Math.PI / 2); // gun +X onto a body's +Z
const a = V(), b = V(), c = V(), q = Q(), q2 = Q(), m = new THREE.Matrix4();
const RELAXED = [[18, 24, 14], [24, 30, 16], [28, 34, 18], [32, 38, 20]], TH_R = [[0.6, 0.45, 0.55], [0.85, 0.3, 0.4], [0.95, 0.15, 0.25]], FLAT = [[4, 6, 4], [4, 6, 4], [5, 7, 4], [7, 9, 5]];
// Bullet volumes: bone to bone, radius, damage, particle index for the ragdoll.
const VOL = [['Head', 'Head', 0.118, 220, 2, 0.09], ['Spine2', 'Neck', 0.155, 74, 1, 0], ['Spine', 'Spine2', 0.165, 62, 1, 0], ['Pelvis', 'Spine', 0.155, 54, 0, 0], ['L_UpperArm', 'L_Forearm', 0.062, 30, 5, 0], ['R_UpperArm', 'R_Forearm', 0.062, 34, 6, 0], ['L_Forearm', 'L_Hand', 0.05, 26, 7, 0], ['R_Forearm', 'R_Hand', 0.05, 30, 8, 0], ['L_Thigh', 'L_Calf', 0.088, 40, 11, 0], ['R_Thigh', 'R_Calf', 0.088, 40, 12, 0], ['L_Calf', 'L_Foot', 0.062, 32, 13, 0], ['R_Calf', 'R_Foot', 0.062, 32, 14, 0]];
const GAIT = { walk: 1.0, walkfast: 1.5, run: 2.9 };

/** Closest approach of a ray to a segment: returns [distance, t along the ray]. */
export function raySeg(o, d, p, s) {
  const ux = s.x - p.x, uy = s.y - p.y, uz = s.z - p.z, wx = o.x - p.x, wy = o.y - p.y, wz = o.z - p.z, B = d.x * ux + d.y * uy + d.z * uz, C = ux * ux + uy * uy + uz * uz, D = d.x * wx + d.y * wy + d.z * wz, G = ux * wx + uy * wy + uz * wz, den = C - B * B;
  let u = den > 1e-6 ? clamp((G - B * D) / den, 0, 1) : 0.5; const t = Math.max(0, B * u - D); const x = wx + d.x * t - ux * u, y = wy + d.y * t - uy * u, z = wz + d.z * t - uz * u; return [Math.sqrt(x * x + y * y + z * z), t];
}

export class Hostile {
  constructor(game, gltf, clips, gunGltf, pos, yaw, armed = true) {
    this.g = game; const w = (this.world = game.world); this.probe = Array.from({ length: 6 }, () => V()); this.mats = [];
    const dress = (mt) => { const n = mt.clone(); if (n.transparent) { n.transparent = false; n.alphaTest = 0.42; n.side = THREE.DoubleSide; n.depthWrite = true; } w.dynamic(n, this.probe); this.mats.push(n); return n; };
    this.root = SkeletonUtils.clone(gltf.scene); this.root.position.set(0, 0, 0); this.root.quaternion.identity(); this.rig = new Rig(this.root); const seen = new Map();
    this.root.traverse((o) => { if (o.isMesh) { if (!seen.has(o.material)) seen.set(o.material, dress(o.material)); o.material = seen.get(o.material); o.castShadow = o.receiveShadow = true; o.frustumCulled = false; } });
    this.height = 1; w.scene.add(this.root);
    this.mixer = new THREE.AnimationMixer(this.root); this.act = {}; for (const [n, cl] of Object.entries(clips)) { const x = (this.act[n] = this.mixer.clipAction(cl)); x.play(); x.setEffectiveWeight(0); x.time = rand(cl.duration); }
    this.w = Object.fromEntries(Object.keys(clips).map((n) => [n, 0])); this.w.idle = 1;
    this.gun = makePistol(gunGltf, 'b', dress); this.gunRoot = this.gun.root; this.gunRoot.matrixAutoUpdate = false; w.scene.add(this.gunRoot);
    this.pos = pos.clone(); this.vel = V(); this.yaw = yaw; this.aimYaw = yaw; this.aimPitch = 0; this.lookYaw = yaw; this.home = pos.clone();
    this.sp = { p: new Spring(120, 11), y: new Spring(120, 11), r: new Spring(120, 11), g: new Spring(240, 15) };
    Object.assign(this, { health: 100, down: false, armed: true, state: 'idle', stateT: 0, aware: 0, raise: 0, low: 0, fear: rand(0.05, 0.35), nerve: rand(0.2, 1), skill: rand(0.55, 1), think: rand(1), seen: false, seenT: 99, lost: 99, burst: 0, shotT: 0, react: 0, path: null, goal: null, speed: 0, wait: rand(1, 6), idleClip: pick(['idle', 'look', 'nervous']), hands: 0, cuffed: false, kneel: 0, fired: 0, mag: 7, seed: rand(100), hurtSlow: 0, zone: null, id: 0 });
    this.last = V(); this.eye = V(); this.fingerPose(); this.animate(0.016);
  }
  dispose() { this.root.removeFromParent(); this.gunRoot.removeFromParent(); for (const x of this.mats) x.dispose(); }
  fingerPose() { if (this.armed) { this.rig.fingers('R', [ON_TRIGGER, ...CURL.R.slice(1)], THUMB.R, SPLAY[1]); this.rig.fingers('L', this.raise > 0.3 || this.state !== 'idle' ? CURL.L : RELAXED, this.state !== 'idle' ? THUMB.L : TH_R); } else for (const s of 'LR') this.rig.fingers(s, FLAT, TH_R); }

  // -------------------------------------------------------------- senses
  hear(p, kind, dist) {
    if (this.down || this.cuffed || this.state === 'surrender' || this.state === 'engage') return; this.last.copy(p).add(a.set(gauss() * dist * 0.10, 0, gauss() * dist * 0.10));
    if (kind === 'shot') { this.fear = clamp(this.fear + 0.10, 0, 1); this.set('alert'); this.react = rand(0.4, 1.1); if (Math.random() < 0.35) this.shout(['What was that?', 'Someone\'s here!', 'You hear that?']); } else if (kind === 'step') { this.aware = Math.min(0.85, this.aware + 0.22); if (this.state === 'idle' && this.aware > 0.5) this.set('alert'); } else this.set('alert');
  }
  shout(lines) { this.g.audio.play('shoutThem', { gain: 0.9, pos: this.eye, wet: 1.2, lp: this.world.clear(this.eye, this.g.player.eye) ? 0 : 1100 }); const d = this.eye.distanceTo(this.g.player.eye); if (d < 24) this.g.say('Unknown male', d < 14 ? pick(lines) : '[indistinct shouting]', 2); }
  sense(dt) {
    const P = this.g.player; if (P.dead) { this.seen = false; return; } a.copy(P.eye).sub(this.eye); const d = a.length(), dir = Math.atan2(a.x, a.z), off = Math.abs(angDiff(dir, this.lookYaw)), alert = this.state !== 'idle', cone = alert ? 1.45 : 1.05;
    let vis = d < 45 && (off < cone || (d < 1.6 && alert)); if (vis) { b.copy(P.eye); b.y -= 0.35; vis = this.world.clear(this.eye, P.eye) || this.world.clear(this.eye, b); }
    if (vis) { const torch = P.torchState.on ? 1.9 : 1, rate = torch * (alert ? 3 : 1) * lerp(1, 0.6, P.crouch) * (P.speed > 1.5 ? 1.35 : 1) * lerp(1, 0.35, clamp(off / cone, 0, 1)) / (0.16 + d * 0.055); this.aware = Math.min(1, this.aware + rate * dt); } else this.aware = Math.max(0, this.aware - dt * (alert ? 0.12 : 0.25));
    this.seen = vis && this.aware >= 0.999; if (this.seen) { this.last.copy(P.pos); this.lost = 0; this.seenT += dt; } else { this.lost += dt; if (this.lost > 0.8) this.seenT = 0; } this.vis = vis; this.dist = d;
  }
  set(s) { if (this.state === s) return; this.state = s; this.stateT = 0; this.path = null; this.goal = null; this.wait = 0; this.fingerPose(); }

  /** The player is shouting orders. */
  command(aimedAt) {
    if (this.down || this.cuffed || this.state === 'surrender') return; const d = this.dist ?? 99; if (d > 18 || !this.world.clear(this.eye, this.g.player.eye)) { if (d < 18) this.hear(this.g.player.pos, 'shout', d); return; }
    const surprised = this.state === 'idle' ? 0.30 : 0, k = 0.10 + surprised + this.fear * 0.55 + (aimedAt ? 0.26 : 0) + (100 - this.health) * 0.006 - this.nerve * 0.34 + (d < 5 ? 0.1 : 0) - (this.state === 'engage' && this.fired ? 0.12 : 0);
    if (Math.random() < k) this.giveUp(); else { this.aware = 1; if (this.state === 'idle') { this.set(this.nerve < 0.35 ? 'flee' : 'engage'); this.react = rand(0.35, 0.95); } this.fear = clamp(this.fear + 0.08, 0, 1); }
  }
  giveUp() { this.set('surrender'); this.handsWait = rand(0.15, 0.5); this.g.later(rand(0.3, 0.7), () => { if (!this.down) this.shout(['Okay! Okay! Don\'t shoot!', 'Alright, alright!', 'I give up! Don\'t shoot!']); }); }
  dropGun(v) { if (!this.armed) return; this.armed = false; const o = this.gunRoot; o.matrixAutoUpdate = true; o.matrixWorld.decompose(o.position, o.quaternion, o.scale); this.g.fx.drop(o, v || V(rand(-0.6, 0.6), 0.4, rand(-0.6, 0.6)), 0.016, 'gun'); this.fingerPose(); }

  // -------------------------------------------------------------- decisions
  brain(dt) {
    const g = this.g, P = g.player, w = this.world; this.stateT += dt; this.fear = clamp(this.fear - dt * 0.012, 0, 1); let want = 0, look = null, aim = false; this.low = damp(this.low, 0, 3, dt); this.hurtSlow = Math.max(0, this.hurtSlow - dt * 0.4);
    if (this.state !== 'surrender') this.sense(dt);
    if (this.seen && (this.state === 'idle' || this.state === 'alert' || this.state === 'search')) { const was = this.state; this.set(this.nerve < 0.28 && this.fear > 0.3 ? 'flee' : 'engage'); this.react = was === 'idle' ? rand(0.55, 1.15) : rand(0.22, 0.6); if (Math.random() < 0.55) this.shout(['Police! Go, go!', 'He\'s here!', 'Get back!', 'Over there!']); }
    switch (this.state) {
      case 'idle':
        if (this.goal) { want = 0.95; if (this.follow(dt)) { this.goal = null; this.wait = rand(3, 11); this.idleClip = pick(['idle', 'look', 'nervous']); } }
        else if ((this.wait -= dt) < 0) { const p = V(this.home.x + rand(-5, 5), 0, this.home.z + rand(-5, 5)); if (w.walkable(p.x, p.z)) this.go(p); this.wait = 2; } break;
      case 'alert': // freeze, listen, then go and look
        aim = this.stateT > this.react; look = this.last; if (this.stateT > this.react + 1.2 + this.nerve) { if (this.nerve > 0.45 || Math.random() < 0.3) this.set('search'); else if (this.stateT > 14) this.set('idle'); } break;
      case 'search': aim = true; if (!this.goal) { if ((this.wait -= dt) < 0) { const r = 1.5 + this.stateT * 0.4, p = V(this.last.x + rand(-r, r), 0, this.last.z + rand(-r, r)); if (w.walkable(p.x, p.z)) this.go(p); this.wait = rand(0.8, 2.6); } } else { want = this.fear > 0.5 ? 0.9 : 1.35; if (this.follow(dt)) this.goal = null; }
        if (this.stateT > 26) { this.set('idle'); this.home.copy(this.pos); } break;
      case 'engage': {
        aim = true; look = this.last; this.react -= dt; this.shotT -= dt; if (P.dead) { this.set('alert'); this.react = 0; break; }
        if (this.seen) { if (this.react <= 0 && this.shotT <= 0 && this.raise > 0.85 && this.armed) this.shoot(); } else if (this.lost > lerp(5.5, 2.2, this.nerve)) { this.set('search'); break; }
        if ((this.think -= dt) < 0) { this.think = rand(1.1, 2.8); this.decide(); }
        if (this.goal) { want = this.running ? 2.9 : 1.3; if (this.running && want > 2) aim = this.stateT % 1.4 < 0.7 && this.seen; if (this.follow(dt)) { this.goal = null; this.running = false; } }
        if (this.behind && !this.goal) this.low = damp(this.low, this.seen && this.burst > 0 ? 0 : 1, 6, dt); if (this.fear > 0.86 && this.nerve < 0.6 && Math.random() < dt * 0.35) this.giveUp(); break; }
      case 'flee': want = 3.0; if (!this.goal) { let best = null, bs = -1; for (let i = 0; i < 10; i++) { const p = w.randomPoint(pick(Object.values(w.zones)).rect), s = p.distanceTo(P.pos) - p.distanceTo(this.pos) * 0.35 + (w.clear(V(p.x, 1.2, p.z), P.eye) ? -8 : 0); if (s > bs) { bs = s; best = p; } } this.go(best); }
        if (this.follow(dt)) { this.goal = null; this.home.copy(this.pos); this.set(this.nerve < 0.2 ? 'cower' : 'alert'); this.react = 0.5; } if (this.vis && this.dist < 4.5 && Math.random() < dt * 0.8) this.giveUp(); break;
      case 'cower': this.low = damp(this.low, 1, 5, dt); if (this.vis && this.dist < 7 && Math.random() < dt * 0.5) this.giveUp(); break;
      case 'surrender': if (this.stateT > this.handsWait && this.armed) this.dropGun(); this.hands = damp(this.hands, this.stateT > this.handsWait + 0.12 ? 1 : 0, 6, dt); this.kneel = damp(this.kneel, this.stateT > 2.2 ? 1 : 0, 2.4, dt); look = this.cuffed ? null : P.pos; break;
    }
    if (this.hurtSlow > 0) want *= 1 - this.hurtSlow * 0.7;
    this.steer(dt, want); // --- facing
    const moving = this.speed > 0.35, mvYaw = Math.atan2(this.vel.x, this.vel.z); let tgt = look ? Math.atan2(look.x - this.pos.x, look.z - this.pos.z) : moving ? mvYaw : this.state === 'search' || this.state === 'idle' ? this.homeYaw ?? this.yaw : this.aimYaw;
    if (!look && !moving) tgt += noise1(g.time * 0.23, this.seed) * (this.state === 'search' ? 1.5 : 0.75);
    if (moving) this.homeYaw = mvYaw; const turn = this.state === 'engage' ? 7.5 : 4; this.aimYaw += clamp(angDiff(tgt, this.aimYaw), -turn * dt, turn * dt) * 0.9; const pt = look && this.seen ? Math.atan2(P.eye.y - 0.22 - 1.45, Math.max(1, this.dist)) : 0; this.aimPitch = damp(this.aimPitch, pt, 7, dt); this.lookYaw = this.aimYaw;
    if (moving) { const back = Math.abs(angDiff(mvYaw, this.aimYaw)) > 1.75 && (aim || look); this.back = back; const by = back ? mvYaw + Math.PI : mvYaw; this.yaw += angDiff(by, this.yaw) * (1 - Math.exp(-dt * 7)); } else { this.back = false; const off = angDiff(this.aimYaw, this.yaw); if (Math.abs(off) > 0.75) this.turning = true; if (this.turning) { this.yaw += clamp(off, -3.4 * dt, 3.4 * dt); if (Math.abs(off) < 0.12) this.turning = false; } }
    this.raise = damp(this.raise, aim && this.armed ? 1 : 0, this.state === 'engage' ? 8.5 : 5, dt);
  }
  decide() {
    const P = this.g.player, w = this.world, r = Math.random(); this.behind = false; this.running = false;
    if (r < 0.34 + this.fear * 0.4) { // somewhere the player cannot see, near somewhere they can
      let best = null, bs = 1e9; for (let i = 0; i < 18; i++) { const p = V(this.pos.x + rand(-7, 7), 0, this.pos.z + rand(-7, 7)); if (!w.walkable(p.x, p.z)) continue; if (w.clear(V(p.x, 0.75, p.z), P.eye)) continue; const s = p.distanceTo(this.pos) + (p.distanceTo(P.pos) < 4 ? 6 : 0) + (w.clear(V(p.x, 1.5, p.z), P.eye) ? -3 : 0); if (s < bs) { bs = s; best = p; } }
      if (best) { this.go(best); this.running = bs > 2.2; this.behind = true; return; }
    }
    if (r < 0.74) { const s = Math.random() < 0.5 ? 1 : -1, d = rand(1, 2.6), p = V(this.pos.x + Math.cos(this.aimYaw) * s * d, 0, this.pos.z - Math.sin(this.aimYaw) * s * d); if (w.walkable(p.x, p.z)) this.go(p); } else if (this.nerve > 0.6 && this.dist > 7) { const p = this.pos.clone().lerp(P.pos, rand(0.2, 0.45)); if (w.walkable(p.x, p.z)) this.go(p); }
  }
  go(p) { this.goal = p; this.path = this.world.path(this.pos, p); this.pi = 1; if (!this.path) this.goal = null; }
  follow() { if (!this.path) return true; const p = this.path[this.pi]; if (!p) return true; if (Math.hypot(p.x - this.pos.x, p.z - this.pos.z) < 0.28) this.pi++; return this.pi >= this.path.length; }
  steer(dt, want) {
    a.set(0, 0, 0); if (this.path && this.goal && want > 0) { const p = this.path[Math.min(this.pi, this.path.length - 1)]; a.set(p.x - this.pos.x, 0, p.z - this.pos.z); if (a.lengthSq() > 1e-4) a.normalize().multiplyScalar(want); }
    for (const h of this.g.hostiles) if (h !== this && !h.down) { b.copy(this.pos).sub(h.pos).setY(0); const d = b.length(); if (d < 0.7 && d > 1e-3) a.addScaledVector(b, (0.7 - d) * 2 / d); }
    this.vel.x = damp(this.vel.x, a.x, 5.5, dt); this.vel.z = damp(this.vel.z, a.z, 5.5, dt); const ox = this.pos.x, oz = this.pos.z; this.pos.x += this.vel.x * dt; this.pos.z += this.vel.z * dt; this.world.resolve(this.pos, 0.24, 0.3, 1.6); this.speed = damp(this.speed, Math.hypot(this.pos.x - ox, this.pos.z - oz) / Math.max(dt, 1e-3), 10, dt);
    if (this.goal && this.speed < 0.15) { if ((this.stuck = (this.stuck || 0) + dt) > 1.2) { this.stuck = 0; this.goal = null; this.running = false; } } else this.stuck = 0;
  }

  shoot() {
    const P = this.g.player, M = this.gunRoot.matrixWorld, o = V().copy(MUZZLE).applyMatrix4(M), t = V().copy(P.eye); t.y -= rand(0.08, 0.42); const s = (0.052 / this.skill) * (1 + this.fear * 0.8) * (this.speed > 0.6 ? 1.5 : 1) * (this.seenT < 1.2 ? 1.65 : 1) * (P.speed > 2 ? 1.35 : 1) + this.fireErr, d = t.sub(o).normalize();
    d.x += gauss() * s * 0.5; d.y += gauss() * s * 0.38; d.z += gauss() * s * 0.5; d.normalize(); this.fired++; this.gun.fire(false); this.sp.g.kick(5.5); this.sp.p.kick(rand(0.6, 1.3)); this.fireErr = Math.min(0.045, this.fireErr + 0.012);
    q.setFromRotationMatrix(M); this.g.fx.muzzle(o, q, false); this.g.fx.casing(a.copy(EJECT).applyMatrix4(M).clone(), b.set(0, 0.4, 1).applyQuaternion(q).normalize().clone(), this.vel); const blocked = !this.world.clear(o, P.eye); this.g.audio.farShot(o, blocked, this.dist); this.g.noise(this.pos, 40, 'shot', this); P.heardShot(); this.g.bullet(o, d, this);
    if (this.burst <= 0) this.burst = 1 + ((Math.random() * (2 + this.fear * 4)) | 0); this.burst--; this.shotT = this.burst > 0 ? rand(0.17, 0.36) : rand(0.65, 1.9); if (--this.mag <= 0) { this.mag = 7; this.shotT = rand(2.2, 3.4); this.low = 0.6; this.g.audio.play('magIn', { gain: 0.7, pos: this.pos, wet: 0.8, delay: 1.3 }); this.g.audio.play('slide', { gain: 0.7, pos: this.pos, wet: 0.8, delay: 1.9 }); this.behind = true; }
  }

  // -------------------------------------------------------------- being shot
  hitTest(o, d, far) { let best = null; if (a.copy(this.pos).sub(o).lengthSq() > far * far * 1.3) return null; const B = this.rig.bones; for (const [n0, n1, r, dmg, idx, lift] of VOL) { const p = a.setFromMatrixPosition(B[n0].matrixWorld), s = b.setFromMatrixPosition(B[n1].matrixWorld); if (lift) { p.y += this.rag ? 0 : lift; s.copy(p); s.y += 0.04; } const [dist, t] = raySeg(o, d, p, s); if (dist < r && t < far && (!best || t < best.t)) best = { t: Math.max(0, t - r * 0.7), dmg, i: idx, head: n0 === 'Head', limb: idx >= 5 }; } return best; }
  hit(h, o, d) {
    const point = V().copy(o).addScaledVector(d, h.t); this.g.fx.hitPuff(point, d); this.g.audio.play('flesh', { gain: 0.9, pos: point, wet: 0.4 }); if (this.down) { this.rag.impulse(point, d, 2.2); return; }
    this.health -= h.dmg * rand(0.85, 1.2); this.fear = clamp(this.fear + 0.4, 0, 1); this.aware = 1; this.lost = 0; this.last.copy(this.g.player.pos); const side = Math.sin(angDiff(Math.atan2(d.x, d.z), this.yaw));
    if (this.health <= 0) { this.fallDown({ i: h.i, dir: d.clone(), power: h.head ? 2.0 : rand(1.7, 2.9), head: h.head, point }); return; }
    // Alive: balance physics take over the body until it is steady again, or is not.
    this.stumble(h, d, point); this.sp.p.kick(rand(3, 6)); this.sp.y.kick(-side * rand(4, 8)); this.sp.r.kick(side * rand(3, 6)); this.vel.addScaledVector(a.copy(d).setY(0), rand(0.7, 1.4)); this.hurtSlow = 1; this.react = rand(0.35, 0.8); this.raise *= 0.35; this.fireErr = 0.05; this.g.audio.play('grunt', { gain: 0.9, pos: this.eye, wet: 0.8 });
    if (h.i === 8 || h.i === 6) { if (Math.random() < 0.65) this.dropGun(a.copy(d).multiplyScalar(1.4).clone()); } if (!this.armed) this.set(Math.random() < 0.5 ? 'flee' : 'surrender'); else if (this.nerve < 0.45 && Math.random() < 0.5) this.set('flee'); else if (this.state !== 'surrender') this.set('engage'); this.handsWait ??= 0.2; this.g.score.wounded++;
  }
  /** Hands the skeleton to the balance simulation while the hit is being absorbed. */
  stumble(h, d, point) {
    const hit = { i: h.i, dir: a.copy(d).setY(d.y * 0.3).normalize().clone(), power: 0.8, live: true, point, gun: this.armed }; if (this.phys) { this.phys.brace(hit); return; }
    if (this.state === 'surrender' && this.kneel > 0.4) return; const B = this.rig.bones; this.pre = Object.fromEntries(Object.entries(B).map(([n, b2]) => [n, [b2.quaternion.clone(), b2.position.clone()]]));
    if (this.armed) this.gunRel = new THREE.Matrix4().copy(B.R_Hand.matrixWorld).invert().multiply(this.gunRoot.matrixWorld); this.phys = new Ragdoll(this.rig, this.world, this.vel.clone(), hit, this.g.audio); this.ease = 0;
  }
  /** Runs the stumble; gives the body back to the animation from wherever it ended up. */
  balance(dt) {
    const R = this.phys, B = this.rig.bones, p = R.p; R.update(dt); this.stateT += dt; this.fear = clamp(this.fear + dt * 0.05, 0, 1); this.pos.set(p[0].x, 0, p[0].z); this.eye.setFromMatrixPosition(B.Head.matrixWorld); this.eye.y += 0.08; this.carry();
    if (R.lost) { this.phys = null; this.fallDown({ i: 1, dir: V(0, 0, 0), power: 0, head: false, rag: R }); return; } if (!R.steady) return;
    a.copy(p[9]).sub(p[10]).setY(0); const yaw = Math.atan2(-a.z, a.x), P = B.Pelvis, wp = V().setFromMatrixPosition(P.matrixWorld), wq = P.getWorldQuaternion(Q()); this.yaw = yaw; this.vel.set(0, 0, 0); this.speed = 0; this.root.position.set(this.pos.x, 0, this.pos.z); this.root.rotation.set(0, yaw, 0); this.root.updateMatrixWorld(true);
    P.position.copy(wp).applyMatrix4(m.copy(P.parent.matrixWorld).invert()); P.quaternion.copy(P.parent.getWorldQuaternion(q).invert().multiply(wq)); this.from = Object.entries(B).map(([n, b2]) => [b2, b2.quaternion.clone(), b2.position.clone()]); for (const n in this.pre) { B[n].quaternion.copy(this.pre[n][0]); B[n].position.copy(this.pre[n][1]); } this.phys = null; this.ease = 1; this.raise = 0; this.fingerPose(); this.animate(1e-4); this.settle(1e-4);
  }
  carry() { if (this.armed && this.gunRel) { this.gunRoot.matrix.copy(this.rig.bones.R_Hand.matrixWorld).multiply(this.gunRel); this.gunRoot.updateMatrixWorld(true); } }
  fallDown(hit) { this.down = true; this.state = 'down'; this.downT = this.g.time; this.dropGun(V(hit.dir.x * 0.9 + rand(-0.5, 0.5), rand(0.3, 1.1), hit.dir.z * 0.9 + rand(-0.5, 0.5))); const v = this.vel.clone(); for (const k of ['L', 'R']) this.rig.fingers(k, LIMP, THUMB[k]); const was = hit.rag || this.phys; this.phys = null; this.ease = 0; if (was) { if (!hit.rag) { was.fate(hit.head || Math.random() < 0.4 ? 'cut' : 'legs'); was.push(hit.i, hit.dir, hit.power * 1.15 / 90); } this.rag = was; } else this.rag = new Ragdoll(this.rig, this.world, v, hit, this.g.audio); this.rag.onLand = (p) => { this.g.fx.scuff(p); this.g.fx.scuff(p); }; if (!hit.head) this.g.audio.play('grunt', { gain: 0.9, pos: this.eye, wet: 0.9, rate: 0.9 }); this.g.onDown(this, hit); }
  suppress(d) { if (this.down) return; this.fear = clamp(this.fear + 0.16, 0, 1); this.sp.p.kick(2.4); this.fireErr = Math.min(0.06, this.fireErr + 0.03); if (this.state === 'idle' || this.state === 'alert') { this.set('engage'); this.react = 0.4; this.last.copy(this.g.player.pos); } if (Math.random() < 0.5) this.think = 0; }
  arrest() { this.cuffed = true; this.root.updateMatrixWorld(); }

  // -------------------------------------------------------------- animation
  animate(dt) {
    const B = this.rig.bones, sp = this.speed, W = this.w, T = this.g.time; this.fireErr = Math.max(0, (this.fireErr || 0) - dt * 0.05); const tgt = { idle: 0, look: 0, nervous: 0, walk: 0, walkfast: 0, run: 0, crouch: 0 };
    const mv = clamp((sp - 0.12) / 0.45, 0, 1), cr = Math.max(this.low, this.kneel) * (1 - mv); if (mv > 0) { if (sp < 1.0) tgt.walk = mv; else if (sp < 1.5) { const k = (sp - 1) / 0.5; tgt.walk = mv * (1 - k); tgt.walkfast = mv * k; } else { const k = clamp((sp - 1.5) / 1.1, 0, 1); tgt.walkfast = mv * (1 - k); tgt.run = mv * k; } } tgt[this.state === 'idle' ? this.idleClip : 'idle'] += (1 - mv) * (1 - cr); tgt.crouch = cr;
    let sum = 0; for (const n in W) { W[n] = damp(W[n], tgt[n], 9, dt); sum += W[n]; } for (const n in W) { this.act[n].setEffectiveWeight(W[n] / sum); if (GAIT[n]) this.act[n].timeScale = clamp(sp / GAIT[n], 0.5, 1.7) * (this.back ? -1 : 1); }
    // Keep the three gaits in step with each other so blends do not trip.
    const lead = W.run > W.walkfast && W.run > W.walk ? 'run' : W.walkfast > W.walk ? 'walkfast' : 'walk', ph = this.act[lead].time / this.act[lead].getClip().duration; for (const n in GAIT) if (n !== lead) this.act[n].time = ph * this.act[n].getClip().duration;
    this.mixer.update(dt); const half = Math.floor(ph * 2); if (sp > 0.5 && half !== this.half) { this.half = half; const d = this.pos.distanceTo(this.g.player.pos); if (d < 26) { this.g.audio.play('step', { gain: clamp(0.34 * sp, 0.2, 0.9), pos: this.pos, wet: 0.8, lp: this.world.clear(this.eye, this.g.player.eye) ? 0 : 900 }); } }
    this.root.position.set(this.pos.x, 0, this.pos.z); this.root.rotation.set(0, this.yaw, 0); this.root.updateMatrixWorld(true);
    // --- spine: twist to the aim, lean into it, soak up hits
    for (const k in this.sp) this.sp[k].step(dt); const aimK = Math.max(this.raise, this.hands * 0.5), tw = clamp(angDiff(this.aimYaw, this.yaw), -1.35, 1.35) * lerp(0.55, 1, aimK), hunch = this.raise * 0.13 + this.fear * 0.08 + this.low * 0.05, side = q2.setFromAxisAngle(YUP, this.yaw + tw); const right = a.set(1, 0, 0).applyQuaternion(side).clone(), fw = b.set(0, 0, 1).applyQuaternion(side).clone();
    for (const [n, k] of [['Spine', 0.28], ['Spine1', 0.34], ['Spine2', 0.38]]) this.turn(B[n], tw * k + this.sp.y.x * 0.55 * k, right, (hunch - this.aimPitch * this.raise * 0.8 + this.sp.p.x * 0.5 + noise1(T * 0.5, this.seed) * 0.03) * k, fw, this.sp.r.x * 0.5 * k);
    const bow = this.cuffed || this.kneel > 0.5 ? 0.35 : 0; this.turn(B.Head, angDiff(this.lookYaw, this.yaw + tw) * 0.5 + noise1(T * 0.6, this.seed + 5) * 0.12 * (1 - this.raise), right, -hunch * 0.7 - this.aimPitch * 0.3 + bow, fw, this.raise * 0.07); this.eye.setFromMatrixPosition(B.Head.matrixWorld); this.eye.y += 0.08;
    if (this.down) return;
    const sh = V().setFromMatrixPosition(B.L_UpperArm.matrixWorld).add(a.setFromMatrixPosition(B.R_UpperArm.matrixWorld)).multiplyScalar(0.5), k = this.height;
    if (this.armed) {
      this.gun.update(dt); const r = this.raise, idle = this.state === 'idle' || this.state === 'cower', wob = 0.012 + this.fear * 0.03, ya = this.aimYaw + noise1(T * 1.1, this.seed + 1) * wob * 2, pi = lerp(idle ? -1.15 : -0.72, this.aimPitch, r) + this.sp.g.x * 0.62 + noise1(T * 1.3, this.seed + 2) * wob, ow = lerp(idle ? this.yaw + tw - 0.12 : ya + 0.25, ya, r);
      q.setFromEuler(E.set(-pi, ow, lerp(-0.15, -0.05, r), 'YXZ')).multiply(X2FWD); a.set(Math.sin(ow), 0, Math.cos(ow)); c.set(-a.z, 0, a.x); const dist = lerp(idle ? 0.16 : 0.31, 0.45, r), yOff = lerp(idle ? -0.46 : -0.25, 0.085 + Math.sin(this.aimPitch) * 0.45, r); const gp = sh.clone().addScaledVector(a, dist * k).addScaledVector(c, lerp(idle ? 0.16 : 0.04, 0.015, r)); gp.y += yOff * k; gp.addScaledVector(a, -this.sp.g.x * 0.14);
      m.compose(gp, q, ONE); this.gunRoot.matrix.copy(m); this.gunRoot.updateMatrixWorld(true); holdGun(this.rig, 'R', m, c.multiplyScalar(0.55).add(V(0, -1, 0)).clone()); if (!idle || r > 0.25) { c.set(-a.z, 0, a.x).multiplyScalar(-0.55); c.y = -1; holdGun(this.rig, 'L', m, c.clone()); }
    } else if (this.hands > 0.02) for (const s of ['L', 'R']) {
      const g = s === 'L' ? 1 : -1, h = this.hands, side2 = V().copy(right).multiplyScalar(g), cu = this.cuffT = damp(this.cuffT || 0, this.cuffed ? 1 : 0, 1.6, dt), S = V().setFromMatrixPosition(B[s + '_UpperArm'].matrixWorld), jit = noise1(T * 2.2, this.seed + g) * 0.012 * (1 + this.fear);
      const hi = S.clone().addScaledVector(side2, 0.15).addScaledVector(fw, 0.16).add(V(0, 0.30 + jit, 0)), lo = V().setFromMatrixPosition(B.Pelvis.matrixWorld).addScaledVector(fw, -0.17).addScaledVector(side2, 0.045).add(V(0, 0.07, 0)), H0 = V().setFromMatrixPosition(B[s + '_Hand'].matrixWorld), HQ = B[s + '_Hand'].getWorldQuaternion(Q());
      const f = V(0, 1, 0).addScaledVector(side2, -0.12).lerp(V(0, -0.8, 0).addScaledVector(side2, -0.6), cu).normalize(), idx = side2.clone().multiplyScalar(-1).lerp(fw.clone().multiplyScalar(-1), cu); const hq = this.rig.handQuat(s, f, idx, Q()); H0.lerp(hi.lerp(lo, cu), h); HQ.slerp(hq, h); this.rig.solve(s, H0, HQ, V(0, -1, 0).addScaledVector(side2, 0.7).addScaledVector(fw, -0.5 * cu));
    }
  }
  /** World-space yaw, pitch and roll added to one bone and everything above it. */
  turn(bone, yaw, right, pitch, fw, roll) { const dq = q.setFromAxisAngle(YUP, yaw).multiply(q2.setFromAxisAngle(right, pitch)).multiply(new THREE.Quaternion().setFromAxisAngle(fw, roll)); bone.parent.updateWorldMatrix(false, false); const pw = bone.parent.getWorldQuaternion(Q()), w = dq.clone().multiply(pw).multiply(bone.quaternion); bone.quaternion.copy(pw.invert().multiply(w)); bone.updateMatrixWorld(true); }

  update(dt) {
    if (this.down) this.rag.update(dt); else if (this.phys) this.balance(dt); else { this.brain(dt); this.animate(dt); if (this.ease > 0) this.settle(dt); }
    b.setFromMatrixPosition(this.rig.bones.Spine1.matrixWorld); this.world.probeAt(b, this.probe); const z = this.world.zoneAt(b, this.zone); if (z !== this.zone) { this.zone = z; for (const x of this.mats) this.world.setZone(x, z); }
  }
  settle(dt) { this.ease = Math.max(0, this.ease - dt / 0.42); const e = this.ease * this.ease * (3 - 2 * this.ease); for (const o of this.from) { const [bone, r, p] = o, t = bone.quaternion; if (!o.last) { o.last = t.clone(); if (t.dot(r) < 0) r.set(-r.x, -r.y, -r.z, -r.w); } else if (t.dot(o.last) < 0) t.set(-t.x, -t.y, -t.z, -t.w); o.last.copy(t); t.set(t.x + (r.x - t.x) * e, t.y + (r.y - t.y) * e, t.z + (r.z - t.z) * e, t.w + (r.w - t.w) * e).normalize(); /* always the same way round, never flipping to the shorter side midway */ if (bone === this.rig.bones.Pelvis) bone.position.lerp(p, e); } this.root.updateMatrixWorld(true); this.carry(); }
  /** Centre and radius of the face, for the privacy mosaic. */
  face(out) { out.setFromMatrixPosition(this.rig.bones.Head.matrixWorld); b.set(0, 0.075, 0.03).applyQuaternion(this.rig.bones.Head.getWorldQuaternion(q).multiply(q2.copy(this.rig.rest.Head.q).invert())); return out.add(b); }
}
