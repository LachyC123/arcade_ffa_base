// The people in the building. Mocap legs, procedural upper body, and a head that
// notices things, gets scared, gives up, or shoots back badly.
import * as THREE from 'three';
import * as SkeletonUtils from 'three/addons/utils/SkeletonUtils.js';
import { Rig } from './ik.js';
import { Ragdoll } from './ragdoll.js';
import { Legs } from './legs.js';
import { CHEST, GAIT, chest } from './gait.js';
import { Flinch, PLAIN, manner } from './manner.js';
const LIMP = [[16, 24, 14], [22, 30, 16], [26, 34, 18], [30, 38, 20]];
import { grip, press, smother } from './deeds.js';
import { makePistol, holdGun, GRIP, MUZZLE, EJECT, CURL, THUMB, ON_TRIGGER, SPLAY } from './weapon.js';
import { Spring, angDiff, clamp, damp, gauss, lerp, noise1, pick, rand, smooth } from './util.js';

const V = (x = 0, y = 0, z = 0) => new THREE.Vector3(x, y, z), Q = () => new THREE.Quaternion(), E = new THREE.Euler(), YUP = V(0, 1, 0), ONE = V(1, 1, 1);
const X2FWD = Q().setFromAxisAngle(YUP, -Math.PI / 2); // gun +X onto a body's +Z
const a = V(), b = V(), c = V(), q = Q(), q2 = Q(), m = new THREE.Matrix4();
const RELAXED = [[18, 24, 14], [24, 30, 16], [28, 34, 18], [32, 38, 20]], TH_R = [[0.6, 0.45, 0.55], [0.85, 0.3, 0.4], [0.95, 0.15, 0.25]], FLAT = [[4, 6, 4], [4, 6, 4], [5, 7, 4], [7, 9, 5]];
// Bullet volumes: bone to bone, radius, damage, particle index for the ragdoll.
// The head is separate: it is tested first, it wins over the neck and shoulders, and it always kills.
const HEAD = [[0, 0.045, 0.026], [0, 0.132, 0.016]];
const VOL = [['Spine2', 'Neck', 0.155, 74, 1], ['Spine', 'Spine2', 0.165, 62, 1], ['Pelvis', 'Spine', 0.155, 54, 0], ['L_UpperArm', 'L_Forearm', 0.062, 30, 5], ['R_UpperArm', 'R_Forearm', 0.062, 34, 6], ['L_Forearm', 'L_Hand', 0.05, 26, 7], ['R_Forearm', 'R_Hand', 0.05, 30, 8], ['L_Thigh', 'L_Calf', 0.088, 40, 11], ['R_Thigh', 'R_Calf', 0.088, 40, 12], ['L_Calf', 'L_Foot', 0.062, 32, 13], ['R_Calf', 'R_Foot', 0.062, 32, 14]];
/** Things a body does by itself. `free` lets go of the gun with the left hand and lets the arms hang. */
const FIDGET = { roll: { free: 0 }, scan: { free: 0 }, fret: { free: 0.9 }, shakeleg: { free: 0.9 }, shakearms: { free: 1 } }, GAITS = Object.keys(GAIT);
/** Chases an angle the way a joint does: it has to get moving, and it has to stop again. */
export const swing = (S, x, goal, w, z, max, dt) => { const n = Math.max(1, Math.ceil(dt * 120)), h = dt / n; for (let i = 0; i < n; i++) { S.v = clamp(S.v + (angDiff(goal, x) * w * w - 2 * z * w * S.v) * h, -max, max); x += S.v * h; } return x; };
const CH = new Array(6); const FP = V(), FQ = Q(), FM = new THREE.Matrix4(), HELD = new THREE.Matrix4(); let held = false;
/** Where the gun sits in the right hand that holds it. */
const heldBy = (rig) => { if (!held) { held = true; HELD.compose(GRIP.R.p, rig.handQuat('R', GRIP.R.f, GRIP.R.s, Q()), ONE).invert(); } return HELD; };

const NONE = { dip: 0, k: 0, well: 0, seat: 0 };

/** Closest approach of a ray to a segment: returns [distance, t along the ray]. */
export function raySeg(o, d, p, s) {
  const ux = s.x - p.x, uy = s.y - p.y, uz = s.z - p.z, wx = o.x - p.x, wy = o.y - p.y, wz = o.z - p.z, B = d.x * ux + d.y * uy + d.z * uz, C = ux * ux + uy * uy + uz * uz, D = d.x * wx + d.y * wy + d.z * wz, G = ux * wx + uy * wy + uz * wz, den = C - B * B;
  let u = den > 1e-6 ? clamp((G - B * D) / den, 0, 1) : 0.5; const t = Math.max(0, B * u - D); const x = wx + d.x * t - ux * u, y = wy + d.y * t - uy * u, z = wz + d.z * t - uz * u; return [Math.sqrt(x * x + y * y + z * z), t];
}

export class Hostile {
  constructor(game, gltf, clips, gunGltf, pos, yaw, skin = {}) {
    // `skin` keeps materials alive between rounds so nothing recompiles, and can swap the uniform.
    this.g = game; const w = (this.world = game.world); this.skin = skin; skin.mats ||= new Map(); this.probe = (skin.probe ||= Array.from({ length: 6 }, () => V())); this.mats = []; this.mid = V(0, 1, 0); this.headR = gltf.userData.helmet ? 0.134 : 0.110; this.visor = !!gltf.userData.visor;
    const dress = (mt) => { let n = skin.mats.get(mt); if (n) { this.mats.push(n); return n; } n = mt.clone(); if (skin.map && mt.name === 'kit') n.map = skin.map; skin.mats.set(mt, n); if (n.transparent) { n.transparent = false; n.alphaTest = 0.42; n.side = THREE.DoubleSide; n.depthWrite = true; } w.dynamic(n, this.probe, mt.name === 'kit' ? 'KIT' : null); if (mt.name === 'kit') skin.soak = n.userData.u; this.mats.push(n); return n; };
    this.root = SkeletonUtils.clone(gltf.scene); this.root.position.set(0, 0, 0); this.root.quaternion.identity(); this.rig = new Rig(this.root); const seen = new Map();
    this.root.traverse((o) => { if (o.isMesh) { if (!seen.has(o.material)) seen.set(o.material, dress(o.material)); o.material = seen.get(o.material); o.castShadow = o.receiveShadow = true; o.boundingSphere = new THREE.Sphere(V(0, 1, 0), 1.3); (this.skins ||= []).push(o); const L = o.geometry.userData.lod; if (L) w.bodyLod(o, L, this.mid); } });
    this.height = 1; w.scene.add(this.root);
    this.mixer = new THREE.AnimationMixer(this.root); this.act = {}; for (const [n, cl] of Object.entries(clips)) { const x = (this.act[n] = this.mixer.clipAction(cl)); x.play(); x.setEffectiveWeight(0); x.time = rand(cl.duration); }
    this.w = Object.fromEntries(Object.keys(clips).map((n) => [n, 0])); this.w.idle = 1;
    this.gun = makePistol(gunGltf, 'b', dress); this.gunRoot = this.gun.root; this.gunRoot.matrixAutoUpdate = false; w.scene.add(this.gunRoot);
    this.soak = skin.soak; this.wounds = null; if (this.soak) this.soak.uWounds.value = 0; this.pos = pos.clone(); this.vel = V(); this.yaw = yaw; this.aimYaw = yaw; this.aimPitch = 0; this.lookYaw = yaw; this.home = pos.clone();
    this.sp = { p: new Spring(120, 11), y: new Spring(120, 11), r: new Spring(120, 11), g: new Spring(240, 15), gy: new Spring(150, 14), s: new Spring(210, 15), lf: new Spring(70, 11), ls: new Spring(70, 11) };
    this.legs = new Legs(this.rig); for (const n of GAITS) this.act[n].timeScale = 0; this.ph = rand(1); this.lap = 0; this.psi = 0; this.head = { v: 0 }; this.trunk = { v: 0 }; this.hip = { v: 0 }; this.jolt = { t: 9, k: 0 }; this.glance = { t: rand(1, 3), yaw: 0, pitch: 0 }; this.lookPitch = 0; this.exert = 0; this.br = rand(1); this.free = 0; this.fid = null; this.seek = yaw; this.pv = V(); this.af = this.as = 0;
    Object.assign(this, { health: 100, down: false, armed: true, state: 'idle', stateT: 0, aware: 0, raise: 0, low: 0, fear: rand(0.05, 0.35), nerve: rand(0.2, 1), skill: rand(0.55, 1), think: rand(1), seen: false, seenT: 99, lost: 99, burst: 0, shotT: 0, react: 0, path: null, goal: null, speed: 0, wait: rand(1, 6), idleClip: pick(['idle', 'look', 'nervous']), hands: 0, cuffed: false, kneel: 0, fired: 0, mag: 7, seed: rand(100), hurtSlow: 0, zone: null, id: 0, hurts: { L: 0, R: 0, aL: 0, aR: 0, body: 0 }, sore: null, tuck: 0, holdT0: 0 });
    this.man = this.own ? PLAIN : manner(); this.fl = new Flinch(); this.spurt = 0; this.last = V(); this.eye = V(); this.fingerPose(); this.animate(0.016);
  }
  dispose(keep = false) { this.root.removeFromParent(); this.gunRoot.removeFromParent(); for (const o of this.skins) o.skeleton.dispose(); if (!keep) for (const x of this.mats) x.dispose(); }
  /** Who this one is fighting, and where the listener is. */
  get foe() { return this.g.player; }
  get ear() { return this.g.camera.position; }
  get dead() { return this.down; }
  get crouch() { return this.low; }
  aimAt(out) { return out.setFromMatrixPosition(this.rig.bones.Spine2.matrixWorld); }
  fingerPose() { if (this.gest && !this.gest.off && (this.gest.what === 'haul' || this.gest.what === 'shut')) return; if (this.armed) { this.rig.fingers('R', [ON_TRIGGER, ...CURL.R.slice(1)], THUMB.R, SPLAY[1]); this.rig.fingers('L', this.raise > 0.3 || this.state !== 'idle' ? CURL.L : RELAXED, this.state !== 'idle' ? THUMB.L : TH_R); } else for (const s of 'LR') this.rig.fingers(s, FLAT, TH_R); }

  // -------------------------------------------------------------- senses
  hear(p, kind, dist) {
    if (this.down || this.cuffed || this.state === 'surrender' || this.state === 'engage') return; this.last.copy(p).add(a.set(gauss() * dist * 0.10, 0, gauss() * dist * 0.10));
    if (kind === 'shot') { this.fear = clamp(this.fear + 0.10, 0, 1); this.set('alert'); this.react = rand(0.4, 1.1); if (Math.random() < 0.45) this.shout('hear'); } else if (kind === 'step') { this.aware = Math.min(0.85, this.aware + 0.22); if (this.state === 'idle' && this.aware > 0.5) this.set('alert'); } else this.set('alert');
  }
  /** One line in their own voice. Nobody translates it. */
  shout(key, o) { return this.g.voices.say(this, key, o); }
  sense(dt) {
    const P = this.foe; if (P.dead) { this.seen = false; return; } a.copy(P.eye).sub(this.eye); const d = a.length(), dir = Math.atan2(a.x, a.z), off = Math.abs(angDiff(dir, this.lookYaw)), alert = this.state !== 'idle', cone = alert ? 1.45 : 1.05;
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
  giveUp() { this.set('surrender'); this.handsWait = rand(0.15, 0.5); this.g.later(rand(0.3, 0.7), () => { if (!this.down) this.shout('yield', { rank: 3 }); }); }
  dropGun(v) { if (!this.armed) return; this.armed = false; const o = this.gunRoot; o.matrixAutoUpdate = true; o.matrixWorld.decompose(o.position, o.quaternion, o.scale); this.g.fx.drop(o, v || V(rand(-0.6, 0.6), 0.4, rand(-0.6, 0.6)), 0.016, 'gun'); this.fingerPose(); }

  // -------------------------------------------------------------- decisions
  brain(dt) {
    const g = this.g, P = this.foe, w = this.world; this.stateT += dt; this.fear = clamp(this.fear - dt * 0.012, 0, 1); let want = 0, look = null, aim = false; this.low = damp(this.low, 0, 3, dt); this.hurtSlow = Math.max(0, this.hurtSlow - dt * 0.4);
    if (this.state !== 'surrender') this.sense(dt);
    if (this.shut) { const R = smother(this, dt); if (R) { this.steer(dt, R[0]); this.orient(dt, R[1], R[2], false); return; } }
    if (this.seen && (this.state === 'idle' || this.state === 'alert' || this.state === 'search')) { const was = this.state; this.set(this.nerve < 0.28 && this.fear > 0.3 ? 'flee' : 'engage'); this.react = was === 'idle' ? rand(0.55, 1.15) : rand(0.22, 0.6); if (Math.random() < 0.75) this.shout(pick(this.g.score.said ? ['contact', 'contact', 'back', 'angry'] : ['police', 'contact', 'back'])); }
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
    this.steer(dt, want); this.orient(dt, look, aim, this.state === 'engage');
  }
  /**
   * Turns the body the way people turn: eyes and head first, then the shoulders and the gun, then the hips, and the feet last.
   * `look` is a point to face, or null to face where the feet are going.
   */
  orient(dt, look, aim, hot) {
    const g = this.g, P = this.foe, k = this.turnK || 1, moving = this.speed > 0.35, mvYaw = Math.atan2(this.vel.x, this.vel.z); let tgt = look ? Math.atan2(look.x - this.pos.x, look.z - this.pos.z) : moving ? mvYaw : this.state === 'search' || this.state === 'idle' ? this.homeYaw ?? this.yaw : this.aimYaw;
    if (!look && !moving) tgt += noise1(g.time * 0.23, this.seed) * (this.state === 'search' ? 1.5 : 0.75); if (moving) this.homeYaw = mvYaw;
    const G = this.glance; if ((G.t -= dt) < 0) { const w = hot ? 0.35 : moving ? 0.8 : 0.95; if (hot && this.seen) { G.yaw = G.pitch = 0; G.t = 0.3; } else if (Math.random() < 0.5) { G.yaw = 0; G.pitch = rand(-0.05, 0.05); G.t = rand(0.5, hot || aim ? 1.5 : 2.6); } else { G.yaw = rand(-w, w); G.pitch = rand(-0.10, 0.16); G.t = rand(0.35, 1.2); if (this.fl.heat > 0.15 && !look && moving && Math.random() < 0.6) G.yaw = clamp(angDiff(Math.atan2(this.last.x - this.pos.x, this.last.z - this.pos.z), tgt), -1.15, 1.15); } } if (this.peer) { const p = this.peer; if ((p.t -= dt) < -p.dur) this.peer = null; else if (p.t < 0 && !(hot && this.seen)) { G.yaw = clamp(angDiff(Math.atan2(p.p.x - this.pos.x, p.p.z - this.pos.z), tgt), -1.2, 1.2); G.pitch = 0; G.t = 0.1; } } if (hot && this.seen) G.yaw = G.pitch = 0;
    this.lookYaw = swing(this.head, this.lookYaw, tgt + G.yaw, hot ? 22 : 13, 0.95, 9, dt); this.lookPitch = damp(this.lookPitch, G.pitch, 9, dt);
    this.seek += angDiff(tgt, this.seek) * (1 - Math.exp(-dt * (hot ? 18 : 8))); this.aimYaw = swing(this.trunk, this.aimYaw, this.seek, (hot ? 11.5 : 5.6) * k, 0.84, (hot ? 7.6 : 3.4) * k, dt);
    const pt = look && this.seen ? Math.atan2(P.aimAt(a).y - 1.45, Math.max(1, this.dist)) : 0; this.aimPitch = damp(this.aimPitch, pt, 7, dt);
    if (moving) { // hips halfway between where we look and where we go; past a quarter turn it is easier to walk backwards
      const go = angDiff(mvYaw, this.aimYaw), A = Math.abs(go), ahead = this.speed > 2.15 || !(aim || look); if (this.back ? A < 1.4 || ahead : A > 1.9 && !ahead) this.back = !this.back; if (ahead && A > 1.5) aim = false;
      this.yaw = swing(this.hip, this.yaw, ahead ? mvYaw : this.aimYaw + (this.back ? angDiff(go, Math.PI) : go) * 0.5, 8.5, 0.95, 6, dt);
    } else {
      this.back = false; const off = angDiff(this.aimYaw, this.yaw), A = Math.abs(off); this.square = A > 0.24 ? (this.square || 0) + dt : 0; if (A > 0.62 || this.square > 1.3) this.turning = true; else if (A < 0.07) this.turning = false;
      this.yaw = swing(this.hip, this.yaw, this.turning ? this.aimYaw : this.yaw, hot ? 8.5 : 5, 1, 3.8, dt);
    }
    const w = (hot ? 11 : 6.5) * (1 - this.hurts.aR * 0.35); this.rv = (this.rv || 0) + (((aim && this.armed ? 1 : 0) - this.raise) * w * w - 1.6 * w * (this.rv || 0)) * dt; this.raise = clamp(this.raise + this.rv * dt, 0, 1.04);
  }
  /** Something bangs or cracks past: shoulders up, head down, knees give. Mostly over in half a second. */
  startle(k) { const j = this.jolt; if (k < 0.08 || (j.t < 0.4 && k <= j.k)) return; j.t = 0; j.k = Math.min(1, k); this.fid = null; this.sp.gy.kick(rand(-1.6, 1.6) * k); }
  get jump() { const { t, k } = this.jolt; return t > 4 ? 0 : k * (t < 0.05 ? 0 : t < 0.15 ? smooth((t - 0.05) / 0.10) : 0.8 * Math.exp(-(t - 0.15) * 3.6) + 0.2 * Math.exp(-(t - 0.15) * 0.8)); }
  /**
   * A bullet has gone by, or into the wall beside them. The body gets out of the way by itself: away from that side, down, arms in,
   * and a hand up in front of the face if there is one to spare. Then they look where it came from. `at`: { p, from }.
   */
  flinch(k, at = null) {
    const M = this.man, yaw = this.aimYaw, rx = Math.cos(yaw), rz = -Math.sin(yaw); let lat = 0, high = true; if (at) { a.setFromMatrixPosition(this.rig.bones.Head.matrixWorld); lat = (at.p.x - a.x) * rx + (at.p.z - a.z) * rz; high = at.p.y > a.y - 0.55; }
    const n = this.fl.add(k, lat, high, M); if (!n || this.phys) return 0; const s = Math.sign(lat) || (Math.random() < 0.5 ? -1 : 1); this.fid = null; this.sp.gy.kick(rand(-1.8, 1.8) * n);
    if (this.speed > 1.9) { this.spurt = rand(0.7, 1.9); this.sp.p.kick(rand(1, 4.5) * n); this.sp.r.kick(s * rand(0.5, 3) * n); this.vel.multiplyScalar(1 - 0.16 * n * Math.random()); const j = -s * rand(0.2, 1.1) * n; this.vel.x += rx * j; this.vel.z += rz * j; }
    else if (!this.gest?.on && !(this.hk > 0.1)) { const j = rand(0.35, 1.05) * n; this.vel.x -= rx * s * j; this.vel.z -= rz * s * j; }
    if (n > 0.45 && this.state !== 'surrender' && Math.random() < M.hand * (at?.wall ? 0.8 : 0.4)) this.touch('guard', rand(0.05, 0.38), { side: s });
    if (at?.from && !this.peer) this.peer = { t: rand(0.28, 0.75), dur: rand(0.35, 1.1), p: at.from }; return n;
  }
  /** Plays one of the little things from the clips once. */
  fidget(n) { if (this.fid || !this.act[n]) return; this.act[n].time = 0; this.fid = { n, t: 0, dur: Math.min(8, this.act[n].getClip().duration) }; }
  decide() {
    const P = this.foe, r = Math.random(); this.behind = false; this.running = false; if (r < 0.34 + this.fear * 0.4 && this.cover(P)) return;
    if (r < 0.74) this.strafe(); else if (this.nerve > 0.6 && this.dist > 7) this.press(P);
  }
  /** Somewhere the other one cannot see, near somewhere they can. */
  cover(P) {
    const w = this.world; let best = null, bs = 1e9; for (let i = 0; i < 18; i++) { const p = V(this.pos.x + rand(-7, 7), 0, this.pos.z + rand(-7, 7)); if (!w.walkable(p.x, p.z)) continue; if (w.clear(V(p.x, 0.75, p.z), P.eye)) continue; const s = p.distanceTo(this.pos) + (p.distanceTo(P.pos) < 4 ? 6 : 0) + (w.clear(V(p.x, 1.5, p.z), P.eye) ? -3 : 0); if (s < bs) { bs = s; best = p; } }
    if (!best) return false; this.go(best); this.running = bs > 2.2; this.behind = true; return true;
  }
  strafe() { const s = Math.random() < 0.5 ? 1 : -1, d = rand(1, 2.6), p = V(this.pos.x + Math.cos(this.aimYaw) * s * d, 0, this.pos.z - Math.sin(this.aimYaw) * s * d); if (this.world.walkable(p.x, p.z)) this.go(p); }
  press(P) { const p = this.pos.clone().lerp(P.pos, rand(0.2, 0.45)); if (this.world.walkable(p.x, p.z)) this.go(p); }
  go(p, cost) { this.goal = p; this.path = this.world.path(this.pos, p, cost); this.pi = 1; if (!this.path) this.goal = null; }
  follow() { if (!this.path) return true; const p = this.path[this.pi]; if (!p) return true; if (Math.hypot(p.x - this.pos.x, p.z - this.pos.z) < 0.28) this.pi++; return this.pi >= this.path.length; }
  steer(dt, want) {
    const M = this.man, run = want > 2.2, near = this.goal && this.path; this.spurt = Math.max(0, this.spurt - dt);
    if (want > 0) want *= M.pace * (run ? 1.12 + 0.20 * this.fl.heat + (this.spurt > 0 ? 0.10 : 0) - this.exert * 0.10 : 1);
    if (run && near && !this.way) { // nobody takes a corner at full speed, or stops on a coin
      const L = this.path, i = Math.min(this.pi, L.length - 1), p = L[i], n = L[i + 1]; let left = Math.hypot(p.x - this.pos.x, p.z - this.pos.z); if (n && left < 1.3) { const an = Math.abs(angDiff(Math.atan2(n.x - p.x, n.z - p.z), Math.atan2(p.x - this.pos.x, p.z - this.pos.z))); want *= 1 - 0.42 * clamp((an - 0.45) / 1.3, 0, 1) * (1 - left / 1.3); }
      for (let k = i + 1; k < L.length && left < 2.2; k++) left += Math.hypot(L[k].x - L[k - 1].x, L[k].z - L[k - 1].z); want = Math.min(want, Math.sqrt(11 * left) + 0.7);
    }
    const bad = Math.max(this.hurts.L, this.hurts.R); if (bad > 0.1) want = Math.min(want, lerp(2.6, 1.15, bad));
    a.set(0, 0, 0); if (this.way && want > 0) a.copy(this.way).multiplyScalar(want); else if (this.path && this.goal && want > 0) { const p = this.path[Math.min(this.pi, this.path.length - 1)]; a.set(p.x - this.pos.x, 0, p.z - this.pos.z); if (a.lengthSq() > 1e-4) a.normalize().multiplyScalar(want); }
    for (const h of this.g.hostiles) if (h !== this && !h.down) { b.copy(this.pos).sub(h.pos).setY(0); const d = b.length(); if (d < 0.7 && d > 1e-3) a.addScaledVector(b, (0.7 - d) * 2 / d); }
    { const up = a.lengthSq() > this.vel.lengthSq(), k = 1 - Math.exp(-dt * (up ? 4.6 : 6.5)), dx = (a.x - this.vel.x) * k, dz = (a.z - this.vel.z) * k, l = Math.hypot(dx, dz), top = (up ? 7 : 10) * dt, s = l > top ? top / l : 1; this.vel.x += dx * s; this.vel.z += dz * s; } const ox = this.pos.x, oz = this.pos.z; this.pos.x += this.vel.x * dt; this.pos.z += this.vel.z * dt; this.world.resolve(this.pos, 0.24, 0.3, 1.6); this.g.things.walk(this.pos, this.vel, dt); { const held = this.g.doors.walk(this, dt, 0.24); if (held) this.vel.multiplyScalar(Math.exp(-dt * held * 7)); } this.speed = damp(this.speed, Math.hypot(this.pos.x - ox, this.pos.z - oz) / Math.max(dt, 1e-3), 10, dt);
    if (this.goal && this.speed < 0.15) { if ((this.stuck = (this.stuck || 0) + dt) > 1.2) { this.stuck = 0; this.goal = null; this.running = false; } } else this.stuck = 0;
  }

  /** `at`: a place to keep somebody's head down, instead of somebody. */
  shoot(at = null) { this.shotAt = this.g.time;
    const P = this.foe, M = this.gunRoot.matrixWorld, o = V().copy(MUZZLE).applyMatrix4(M), t = at ? V().copy(at) : P.aimAt(V()); t.y += rand(-0.17, 0.17); const one = Math.max(this.hurts.aL, this.hurts.aR * 0.8, (this.hk || 0) * 0.9), s = (0.052 / this.skill) * (1 + this.fear * 0.8) * (1 + one * 0.55) * (this.speed > 0.6 ? 1.5 : 1) * (this.seenT < 1.2 ? 1.65 : 1) * (P.speed > 2 ? 1.35 : 1) + this.fireErr, d = t.sub(o).normalize();
    d.x += gauss() * s * 0.5; d.y += gauss() * s * 0.38; d.z += gauss() * s * 0.5; d.normalize(); this.fired++; this.gun.fire(false); this.sp.g.kick(5.5 * (1 + one * 0.6)); this.sp.p.kick(-rand(0.9, 1.6)); this.sp.gy.kick(rand(-0.4, 0.4)); this.fireErr = Math.min(0.045, this.fireErr + 0.012);
    q.setFromRotationMatrix(M); this.g.dazzle(o, this.g.fx.muzzle(o, q, false)); q.setFromRotationMatrix(M); this.g.fx.casing(a.copy(EJECT).applyMatrix4(M).clone(), b.set(0, 0.4, 1).applyQuaternion(q).normalize().clone(), this.vel); this.g.audio.farShot(o); this.g.noise(this.pos, 40, 'shot', this); this.g.player.heardShot(this); this.g.bullet(o, d, this);
    if (this.rhythm) this.rhythm(at); else { if (this.burst <= 0) this.burst = 1 + ((Math.random() * (2 + this.fear * 4)) | 0); this.burst--; this.shotT = this.burst > 0 ? rand(0.17, 0.36) : rand(0.65, 1.9); } if (--this.mag <= 0) this.reload();
  }
  /** Old magazine out, left hand to the pouch, new one in. The animation follows `rl`. */
  reload() { if (this.rl > 0) return; this.rlen = this.rl = rand(2.1, 2.9) * (1 + Math.max(this.hurts.aL, this.hurts.aR) * 0.55); this.rlDone = false; this.mag = 7; this.shotT = this.rl + rand(0.1, 0.4); this.burst = 0; this.low = Math.max(this.low, 0.4); this.behind = true; const near = { gain: 0.7, pos: this.pos, wet: 0.8 }; this.g.audio.play('magOut', { ...near, delay: 0.12 }); this.g.audio.play('magIn', { ...near, delay: this.rl * 0.76 }); this.g.audio.play('slide', { ...near, delay: this.rl * 0.9 }); }

  // -------------------------------------------------------------- being shot
  /** Closest thing a bullet meets on this body. Anything through the head or helmet counts as the head. */
  hitTest(o, d, far) {
    if (a.copy(this.mid).sub(o).lengthSq() > (far + 2) * (far + 2)) return null; const m0 = raySeg(o, d, a.copy(this.mid).setY(this.mid.y - 0.8), b.copy(this.mid).setY(this.mid.y + 0.9)); if (m0[0] > 1.3) return null; const B = this.rig.bones; let best = null;
    const hb = B.Head, hq = hb.getWorldQuaternion(q).multiply(q2.copy(this.rig.rest.Head.q).invert()); c.setFromMatrixPosition(hb.matrixWorld); const lo = a.fromArray(HEAD[0]).applyQuaternion(hq).add(c), hi = b.fromArray(HEAD[1]).applyQuaternion(hq).add(c), [hd, ht] = raySeg(o, d, lo, hi); if (hd < this.headR && ht < far + 0.1) return { t: Math.max(0, ht - this.headR * 0.7), dmg: 999, i: 2, head: true, limb: false };
    if (this.visor) { const [vd, vt] = raySeg(o, d, a.set(0, 0.10, 0.09).applyQuaternion(hq).add(c), b.set(0, 0.10, 0.185).applyQuaternion(hq).add(c)); if (vd < 0.062 && vt < far + 0.1) return { t: Math.max(0, vt - 0.05), dmg: 999, i: 2, head: true, limb: false }; } // goggles flipped down in front of the helmet
    for (const [n0, n1, r, dmg, idx] of VOL) { const [dist, t] = raySeg(o, d, a.setFromMatrixPosition(B[n0].matrixWorld), b.setFromMatrixPosition(B[n1].matrixWorld)); if (dist < r && t < far && (!best || t < best.t)) best = { t: Math.max(0, t - r * 0.7), dmg, i: idx, head: false, limb: idx >= 5 }; } return best;
  }
  hit(h, o, d, from = this.g.player) {
    const point = V().copy(o).addScaledVector(d, h.t); this.g.fx.hitPuff(point, d); this.g.fx.blood.hit(point, d, { head: h.head, limb: h.limb, down: this.down }); this.g.fx.blood.wound(this, point, d, h); this.g.audio.play(h.head ? 'helmet' : h.limb || !this.armour ? 'flesh' : 'plate', { gain: 1.3, pos: point, wet: 0.5, carry: 1.4 }); if (this.down) { this.rag.impulse(point, d, 2.2); return; }
    this.health = h.head ? 0 : this.health - h.dmg * rand(0.85, 1.2) * (this.armour || 1); this.killer = from; this.fear = clamp(this.fear + 0.4, 0, 1); this.aware = 1; this.lost = 0; this.last.copy(from.pos); const side = Math.sin(angDiff(Math.atan2(d.x, d.z), this.yaw));
    if (this.health <= 0) { this.fallDown({ i: h.i, dir: d.clone(), power: h.head ? 2.0 : rand(1.7, 2.9), head: h.head, point }); return; }
    // Alive: balance physics take over the body until it is steady again, or is not.
    this.stumble(h, d, point); this.sp.p.kick(rand(3, 6)); this.sp.y.kick(-side * rand(4, 8)); this.sp.r.kick(side * rand(3, 6)); this.vel.addScaledVector(a.copy(d).setY(0), rand(0.7, 1.4)); this.hurtSlow = 1; this.react = rand(0.35, 0.8); this.raise *= 0.35; this.fireErr = 0.05; this.g.voices.hit(this, h.i >= 11);
    this.g.score.wounded++; this.injure(h, point); this.afterHit(h, d, from);
  }
  /** What a hit leaves behind: a bad leg, an arm that will not hold, a place to press a hand on. */
  injure(h, point) {
    const H = this.hurts, s = { 5: 'aL', 7: 'aL', 6: 'aR', 8: 'aR', 11: 'L', 13: 'L', 12: 'R', 14: 'R' }[h.i] || 'body'; H[s] = clamp(H[s] + rand(0.55, 0.95), 0, 1); const n = s === 'aL' ? 'L_UpperArm' : s === 'aR' ? 'R_UpperArm' : s === 'body' ? (h.i === 0 ? 'Pelvis' : 'Spine1') : s + '_Thigh', B = this.rig.bones[n];
    this.sore = { n, s, p: point.clone().applyMatrix4(m.copy(B.matrixWorld).invert()), t: rand(4, 9) };
  }
  /** A hand goes back to the wound, now and then, whenever there is a moment for it. */
  nurse(dt, calm) { const S = this.sore; if (!S || S.s === 'aL' || this.hurts.aL > 0.4 || this.gest || this.rl > 0 || (S.t -= dt * (calm ? 1 : 0.35)) > 0) return; S.t = rand(3.5, 9); this.touch('hurt', calm ? rand(1.2, 3) : rand(0.5, 1.1)); }
  afterHit(h, d) {
    if (h.i === 8 || h.i === 6) { if (Math.random() < 0.65) this.dropGun(a.copy(d).multiplyScalar(1.4).clone()); } if (!this.armed) this.set(Math.random() < 0.5 ? 'flee' : 'surrender'); else if (this.nerve < 0.45 && Math.random() < 0.5) this.set('flee'); else if (this.state !== 'surrender') this.set('engage'); this.handsWait ??= 0.2;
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
    P.position.copy(wp).applyMatrix4(m.copy(P.parent.matrixWorld).invert()); P.quaternion.copy(P.parent.getWorldQuaternion(q).invert().multiply(wq)); this.legs.adopt(yaw); this.from = Object.entries(B).map(([n, b2]) => [b2, b2.quaternion.clone(), b2.position.clone()]); for (const n in this.pre) { B[n].quaternion.copy(this.pre[n][0]); B[n].position.copy(this.pre[n][1]); } this.phys = null; this.ease = 1; this.raise = 0; this.fingerPose(); this.animate(1e-4); this.settle(1e-4); if (this.sore && this.sore.s !== 'aL' && this.hurts.aL < 0.4 && !this.gest) this.touch('hurt', rand(0.7, 2.2));
  }
  carry() { if (this.armed && this.gunRel) { this.gunRoot.matrix.copy(this.rig.bones.R_Hand.matrixWorld).multiply(this.gunRel); this.gunRoot.updateMatrixWorld(true); } }
  fallDown(hit) { this.down = true; this.state = 'down'; this.rl = 0; this.downT = this.g.time; this.dropGun(V(hit.dir.x * 0.9 + rand(-0.5, 0.5), rand(0.3, 1.1), hit.dir.z * 0.9 + rand(-0.5, 0.5))); const v = this.vel.clone(); for (const k of ['L', 'R']) this.rig.fingers(k, LIMP, THUMB[k]); const was = hit.rag || this.phys; this.phys = null; this.ease = 0; if (was) { if (!hit.rag) { was.quick = !!hit.head; was.fate(hit.head || Math.random() < 0.4 ? 'cut' : 'legs'); was.push(hit.i, hit.dir, hit.power * 1.15 / 90); } this.rag = was; } else this.rag = new Ragdoll(this.rig, this.world, v, hit, this.g.audio); this.rag.onLand = (p) => { this.g.fx.scuff(p); this.g.fx.scuff(p); }; if (!this.own) this.g.voices.fall(this, hit.head); this.g.onDown(this, hit); }
  suppress(d, from, at = null) { if (this.down || this.state === 'surrender') return; this.flinch(1.1 - d * (at?.wall ? 0.42 : 0.5), at); if (d > 1.2 && this.state !== 'idle') return; if (Math.random() < 0.14) this.shout(pick(['near', 'curse'])); this.fear = clamp(this.fear + 0.16, 0, 1); this.sp.p.kick(2.4); this.fireErr = Math.min(0.06, this.fireErr + 0.03); if (this.state === 'idle' || this.state === 'alert') { this.set('engage'); this.react = 0.4; this.last.copy((from || this.g.player).pos); } if (Math.random() < 0.5) this.think = 0; }
  arrest() { this.cuffed = true; this.root.updateMatrixWorld(); }

  // -------------------------------------------------------------- animation
  animate(dt) {
    const N = this.man, F = this.fl, own1 = this.own; F.step(dt); const B = this.rig.bones, sp = this.speed, W = this.w, T = this.g.time, tgt = (this.tg ||= {}); this.fireErr = Math.max(0, (this.fireErr || 0) - dt * 0.05); this.jolt.t += dt; for (const n in W) tgt[n] = 0;
    this.lean = damp(this.lean || 0, this.wantLean || 0, 7, dt); const hk = (this.hk = damp(this.hk || 0, this.gest && !this.gest.off && (this.gest.what === 'haul' || this.gest.what === 'shut') ? 1 : 0, 5.5, dt)); const e = this.jump, mv = clamp((sp - 0.12) / 0.45, 0, 1), cr = Math.max(this.low, this.kneel) * (1 - mv), HU = this.hurts, bad = Math.max(HU.L, HU.R), sore = sp < 1.7 ? Math.max(bad * 0.85, clamp((45 - this.health) / 45, 0, 0.45)) : 0; if (mv > 0) { if (sp < 1.0) tgt.walk = mv; else if (sp < 1.5) { const k = (sp - 1) / 0.5; tgt.walk = mv * (1 - k); tgt.walkfast = mv * k; } else { const k = clamp((sp - 1.5) / 1.1, 0, 1); tgt.walkfast = mv * (1 - k); const k2 = own1 ? 0 : clamp((sp - 2.2) / 1.5, 0, 0.85) * k; tgt.run = mv * k * (1 - k2); tgt.sprint = mv * k * k2; } tgt.limp = (tgt.walk + tgt.walkfast) * sore; tgt.walk *= 1 - sore; tgt.walkfast *= 1 - sore; }
    if (this.fid) { this.fid.t += dt; if (this.fid.t > this.fid.dur || mv > 0.2 || cr > 0.4 || this.raise > 0.6 || this.down) this.fid = null; } tgt[this.fid ? this.fid.n : this.state === 'idle' || this.waiting ? this.idleClip : 'idle'] += (1 - mv) * (1 - cr); tgt.crouch = cr;
    let sum = 0; for (const n in W) { W[n] = damp(W[n], tgt[n], this.fid ? 5 : 9, dt); sum += W[n]; } for (const n in W) this.act[n].setEffectiveWeight(W[n] / sum);
    // One stride for all the gaits, so blends between them do not trip. Its speed and length come from how fast the body really moves.
    let gw = 0, rate = 0, pace = 0, long = 0; const own = this.gaitOf, win = (this.win ||= { L: [0, 0], R: [0, 0] }); win.L[0] = win.L[1] = win.R[0] = win.R[1] = 0; for (const n of GAITS) { const G = GAIT[n], w = W[n] + 1e-6, ts = clamp(sp / G.speed, 0.55, 1.65); gw += w; rate += w * ts / G.dur; pace += w * ts * G.speed; long += w * G.speed * G.dur; for (const s of 'LR') { win[s][0] += w * G[s][0]; win[s][1] += w * G[s][1]; } } for (const s of 'LR') { win[s][0] /= gw; win[s][1] /= gw; }
    if (mv > 0.03 && !this.going) { this.going = true; const [L, R] = this.legs.feet, first = (L.out.x - R.out.x) * this.vel.x + (L.out.z - R.out.z) * this.vel.z <= 0; this.ph = (first ? 0.46 : 0.96) + (this.back ? 0.08 : 0) + (own1 ? 0 : rand(-0.01, 0.06)); L.first = R.first = true; } else if (mv <= 0) this.going = false; // the foot that is behind goes first
    const short = (1 - this.low * mv * 0.32) * (1 - mv * (0.30 * Math.abs(Math.sin(this.psi)) + (this.back ? 0.16 : 0))) / lerp(1, N.cad * (1 + F.k * 0.18), mv), beat = own1 ? 1 : 1 + mv * (N.loose * 0.045 * noise1(T * 1.9, this.seed + 9) + this.apart(dt)); // side steps and steps back are shorter and quicker
    this.ph += dt * rate / gw / short * beat * (this.back ? -1 : 1); if (this.ph >= 1) { this.ph -= 1; this.lap ^= 1; } else if (this.ph < 0) { this.ph += 1; this.lap ^= 1; } if (own) { const t = own.back ? win.L[1] - own.at / 2 : win.L[0] + own.at / 2; this.ph = t - Math.floor(t); this.lap = Math.floor(t) & 1; } for (const n of GAITS) { const G = GAIT[n]; this.act[n].time = ((this.lap + this.ph + G.off) % (G.strides || 1)) * G.dur; }
    // The mixer skips bones whose clip did not change, so hand it back exactly what it left behind.
    if (this.raw) for (const r of this.raw) { r.b.quaternion.copy(r.q); if (r.p) r.b.position.copy(r.p); } else this.raw = Object.entries(B).filter(([n]) => !/Finger/.test(n)).map(([n, x]) => ({ b: x, q: Q(), p: n === 'Pelvis' ? V() : null })); this.mixer.update(dt); for (const r of this.raw) { r.q.copy(r.b.quaternion); if (r.p) r.p.copy(r.b.position); }
    this.root.position.set(this.pos.x, 0, this.pos.z); this.root.rotation.set(0, this.yaw, 0); this.root.updateMatrixWorld(true); this.legs.read(this.root.position, this.yaw);
    // --- spine: twist to the aim, lean into it, soak up hits, lean into a start and back out of a stop
    const S = this.sp, tw = clamp(angDiff(this.aimYaw, this.yaw), -1.35, 1.35) * lerp(0.55, 1, Math.max(this.raise, this.hands * 0.5)) - hk * 0.26, face = this.yaw + tw, right = V(Math.cos(face), 0, -Math.sin(face)), fw = V(Math.sin(face), 0, Math.cos(face)); if (dt > 0.004) { a.copy(this.vel).sub(this.pv).divideScalar(dt); this.pv.copy(this.vel); { const r1 = own1 ? 0 : clamp((sp - 1.5) / 1.2, 0, 1); this.af = clamp(a.dot(fw) * lerp(0.022, 0.030, r1), -lerp(0.13, 0.20, r1), lerp(0.13, 0.22, r1)); this.as = clamp(a.dot(right) * lerp(0.020, 0.034, r1), -lerp(0.10, 0.24, r1), lerp(0.10, 0.24, r1)); } } for (const k in S) S[k].step(dt, k === 'lf' ? this.af : k === 'ls' ? this.as : k === 'gy' ? clamp(-this.trunk.v * 0.017, -0.12, 0.12) : 0);
    this.exert = clamp(this.exert + (sp > 2 ? dt * 0.16 : -dt * 0.05), 0, 1); const puff = Math.max(this.exert, this.fear * 0.55, sore * 0.7); this.br += dt * lerp(0.25, 0.8, puff); // hurt people breathe quick and shallow
    const air = Math.sin(this.br * Math.PI * 2) * lerp(0.009, 0.036, puff);
    const on = (s) => { const w0 = win[s], L = w0[1] - w0[0], u = (((this.ph - w0[0]) % 1) + 1) % 1; return u < L ? Math.sin(u / L * Math.PI) : 0; }, bl = HU.L * on('L') * mv, br2 = HU.R * on('R') * mv, limp = bl + br2; // over the bad leg the whole trunk leans, and the step is a quick drop
    // Running: the whole body tips forward from the hips, the knees stay bent, and it all gets lower with every bullet that comes near.
    const run = own1 ? 0 : mv * clamp((sp - 1.6) / 1.1, 0, 1), hot = F.heat, uneven = run ? 1 + 0.25 * N.loose * noise1(T * 1.3, this.seed + 12) : 1, stoop = run * clamp((0.215 + N.lean + hot * 0.18 + this.fear * 0.06) * uneven, 0.03, 0.52) * (1 - this.raise * 0.25), bank = run * S.ls.x; for (let i = 0; i < 6; i++) CH[i] = 0; if (run > 0) chest(CHEST.run, this.ph - win.L[0], run, CH);
    if (run > 0) { this.turn(B.Pelvis, 0, right, stoop * 0.40, fw, -bank * 0.45); }
    const hunch = this.raise * 0.13 + this.fear * 0.08 + this.low * (0.05 + mv * 0.33) + e * 0.26 + S.lf.x + sore * 0.10 + HU.body * 0.10 + limp * 0.05 + (own1 ? mv * clamp(sp - 1.6, 0, 1.4) * 0.05 : stoop * 0.60 + F.curl) + hk * (this.bow = damp(this.bow ?? 1, this.gest?.what === 'shut' ? lerp(0.42, 0.86, clamp((0.27 - this.gest.gap) / 0.20, 0, 1)) : 1, 9, dt)) * (0.74 + (1 - mv) * 0.10), kinds = [['Spine', 0.28], ['Spine1', 0.34], ['Spine2', 0.38]];
    // Into a side step a little, and low down from one bent leg to the other.
    this.tip = damp(this.tip || 0, mv * clamp(this.vel.x * right.x + this.vel.z * right.z, -1.6, 1.6) * 0.030, 6, dt);
    const tilt = -this.tip - hk * 0.30 + Math.sin(this.ph * Math.PI * 2) * mv * (0.008 + this.low * 0.040) - (bl - br2) * 0.13 - (1 - mv) * (HU.R - HU.L) * 0.035; this.ph += dt * limp * 0.55 * (this.back ? -1 : 1);
    for (const [n, k] of kinds) this.turn(B[n], (tw + CH[3] * (N.twist - 1) * 0.8 + F.twist) * k + S.y.x * 0.55 * k, right, (hunch - this.aimPitch * this.raise * 0.8 + S.p.x * 0.5 + noise1(T * 0.5, this.seed) * 0.03) * k - (n === 'Spine2' ? air : 0), fw, (S.r.x * 0.5 - S.ls.x + sore * 0.05 - this.lean * 0.30 + tilt + F.roll - CH[5] * (N.roll - 1) * 0.6 + N.side * run) * k);
    const shrug = F.shrug + run * (0.05 + hot * 0.12) + e * 0.34 + this.raise * 0.07 + this.fear * 0.06 + air * 0.9; this.turn(B.L_Clavicle, 0, right, 0, fw, shrug + F.one); this.turn(B.R_Clavicle, 0, right, 0, fw, -shrug + F.one);
    const bow = this.cuffed || this.kneel > 0.5 ? 0.35 : 0, hy = clamp(angDiff(this.lookYaw, face), -1.25, 1.25) * (this.fid ? 0.35 : 0.95); this.turn(B.Head, hy + noise1(T * 0.6, this.seed + 5) * 0.08 * (1 - this.raise) + F.turn, right, -Math.min(0.62, (hunch - F.curl) * 0.72 + stoop * 0.34 * (1 - hot * 0.35)) + F.tuck + N.head * mv * 0.6 - this.aimPitch * 0.3 + bow + e * 0.34 + this.lookPitch * (1 - this.raise * 0.5) + (this.rlk || 0) * (this.seen ? 0.16 : 0.36) + (this.nod || 0), fw, this.raise * 0.07 - hy * 0.07);
    if (sp > 0.15) { const p = angDiff(Math.atan2(this.vel.x, this.vel.z), this.yaw); this.psi += angDiff(clamp(this.back ? angDiff(p, Math.PI) : p, -1.4, 1.4), this.psi) * (1 - Math.exp(-dt * 12)); }
    this.legs.solve(dt, { pos: this.root.position, yaw: this.yaw, mv, psi: this.psi, amp: own ? clamp(own.len * gw / long, 0.3, 1.4) : clamp(sp * gw / pace, 0.3, 1.35) * short, phase: this.ph, win, stance: clamp(this.raise, 0, 1) * (1 - cr), hot: this.state === 'engage' || this.jolt.t < 0.6 || F.k > 0.1, drop: F.sink * (1 - cr * 0.65) * (1 - run * 0.28) + run * (0.012 + N.low + hot * 0.085 - CH[1] * (N.bounce - 1) * 0.55) + (mv - run) * hot * 0.05 * (1 - this.low) + clamp(this.raise, 0, 1) * (0.028 + mv * 0.034) * (1 - cr) + this.low * mv * 0.245 + e * 0.085 * (1 - cr) + limp * 0.035 + hk * mv * 0.11, shift: bad > 0.1 || run > 0 || F.k > 0.01 ? V().copy(right).multiplyScalar((bad > 0.1 ? (HU.R - HU.L) * 0.055 * (1 - mv) : 0) + F.side + bank * 0.42).addScaledVector(fw, -stoop * 0.17 - F.curl * 0.12) : null, splay: N.wide * mv + mv * (0.012 + this.low * 0.020 + 0.02 * Math.abs(Math.sin(this.psi))), onFoot: this.foot ||= () => this.footfall() });
    this.eye.setFromMatrixPosition(B.Head.matrixWorld); this.eye.y += 0.08;
    if (this.down) return;
    const sh = V().setFromMatrixPosition(B.L_UpperArm.matrixWorld).add(a.setFromMatrixPosition(B.R_UpperArm.matrixWorld)).multiplyScalar(0.5), k = this.height;
    if (this.armed) {
      this.gun.update(dt); const rl = this.reloading(dt), dk = (this.dk = damp(this.dk || 0, this.g.time - (this.tuckT ?? -9) < 0.12 ? 1 : 0, 11, dt)), r = this.raise * (1 - rl.dip * 0.35) * (1 - dk * 0.62), two = run * (1 - r), sway = Math.sin((this.ph - win.L[0]) * Math.PI * 2), idle = this.state === 'idle' || this.state === 'cower', one = (this.tuck = damp(this.tuck, HU.aL > 0.4 ? 1 : 0, 5, dt)), wob = (0.012 + this.fear * 0.03) * (1 + Math.max(one, HU.aR, hk) * 1.1), ya = this.aimYaw + S.gy.x + F.twist * 0.8 + run * CH[3] * lerp(0.7, 0.12, this.raise) + noise1(T * 1.1, this.seed + 1) * wob * 2, pi = lerp(idle ? -1.15 : -0.72, this.aimPitch, r) + rl.dip * 0.42 + S.g.x * 0.62 + S.s.x * 0.25 - e * 0.16 - F.fold * 0.30 + two * N.hold[3] * 0.6 + run * lerp(0.08, 0.02, r) * Math.cos((this.ph - win.L[0]) * Math.PI * 4) + noise1(T * 1.3, this.seed + 2) * wob, ow = lerp(idle ? face - 0.12 : ya + 0.25, ya, r); this.rlk = rl.k;
      q.setFromEuler(E.set(-pi, ow, lerp(-0.15, -0.05, r) - rl.dip * 0.45 - S.gy.x * 0.5, 'YXZ')).multiply(X2FWD); a.set(Math.sin(ow), 0, Math.cos(ow)); c.set(-a.z, 0, a.x); const dist = -F.fold * 0.19 + two * (N.hold[2] - 0.05) + lerp(idle ? 0.16 : 0.31, 0.45 + Math.max(one, hk) * 0.045, r) - e * 0.06, yOff = lerp(idle ? -0.46 : -0.25, 0.085 + Math.sin(this.aimPitch) * 0.45, r) + S.s.x * 0.12 - F.fold * 0.05 * (1 - r * 0.5) + two * (N.hold[1] + 0.05) + run * CH[1] * 0.5; const gp = sh.clone().addScaledVector(a, dist * k).addScaledVector(c, lerp(idle ? 0.16 : 0.04, 0.015, r) + two * N.hold[0] - run * sway * lerp(0.045, 0.014, r) * N.twist); gp.y += yOff * k; gp.addScaledVector(a, -S.g.x * 0.14);
      // Running, or shaking the arms out: the gun goes wherever the filmed hand goes.
      this.free = damp(this.free, rl.k > 0 || this.gest ? 0 : this.fid ? FIDGET[this.fid.n].free : idle ? 0.92 : sp > 2.1 ? (own1 ? 0.9 : N.two ? 0.10 : 0.9 * N.swing) : 0, 5.5, dt); const fr = this.free * (1 - smooth(this.raise * 2.2)), rp = c.clone().multiplyScalar(0.55).add(V(0, -1, 0)); let lh = null;
      if (fr > 0.01) { const hand = B.R_Hand.matrixWorld.decompose(FP, FQ, b) && FM.compose(FP, FQ, ONE).multiply(heldBy(this.rig)); hand.decompose(FP, FQ, b); gp.lerp(FP, fr); q.slerp(FQ, fr * (sp > 1 ? 0.5 : 0.85)); rp.lerp(this.elbow('R'), fr); const el = this.elbow('L'), L = { p: V(), q: Q(), k: fr }; B.L_Hand.matrixWorld.decompose(L.p, L.q, b); lh = L; lh.pole = el; }
      m.compose(gp, q, ONE); this.gunRoot.matrix.copy(m); this.gunRoot.updateMatrixWorld(true); holdGun(this.rig, 'R', m, rp); if (!idle || r > 0.25 || this.gest?.what === 'door') { c.set(-a.z, 0, a.x).multiplyScalar(-0.55); c.y = -1; if (lh) c.lerp(lh.pole, fr); const to = rl.k > 0 ? this.pouch(rl, right, fw, m) : this.gest ? this.gesture(dt, right, fw) : one > 0.02 ? this.cradle(one, right, fw, lh) : lh; if (to?.pole && to !== lh) c.lerp(to.pole, to.k); holdGun(this.rig, 'L', m, c.clone(), to); }
    } else if (this.hands > 0.02) for (const s of ['L', 'R']) {
      const g = s === 'L' ? 1 : -1, h = this.hands, side2 = V().copy(right).multiplyScalar(g), cu = this.cuffT = damp(this.cuffT || 0, this.cuffed ? 1 : 0, 1.6, dt), S = V().setFromMatrixPosition(B[s + '_UpperArm'].matrixWorld), jit = noise1(T * 2.2, this.seed + g) * 0.012 * (1 + this.fear);
      const hi = S.clone().addScaledVector(side2, 0.15).addScaledVector(fw, 0.16).add(V(0, 0.30 + jit, 0)), lo = V().setFromMatrixPosition(B.Pelvis.matrixWorld).addScaledVector(fw, -0.17).addScaledVector(side2, 0.045).add(V(0, 0.07, 0)), H0 = V().setFromMatrixPosition(B[s + '_Hand'].matrixWorld), HQ = B[s + '_Hand'].getWorldQuaternion(Q());
      const f = V(0, 1, 0).addScaledVector(side2, -0.12).lerp(V(0, -0.8, 0).addScaledVector(side2, -0.6), cu).normalize(), idx = side2.clone().multiplyScalar(-1).lerp(fw.clone().multiplyScalar(-1), cu); const hq = this.rig.handQuat(s, f, idx, Q()); H0.lerp(hi.lerp(lo, cu), h); HQ.slerp(hq, h); this.rig.solve(s, H0, HQ, V(0, -1, 0).addScaledVector(side2, 0.7).addScaledVector(fw, -0.5 * cu));
    }
  }
  /** People who run side by side do not keep step. Whoever happens to land at the same moment as a friend drifts off the beat. */
  apart(dt) {
    let push = 0; if (this.speed > 0.8) for (const o of this.g.hostiles) if (o !== this && !o.down && o.speed > 0.8 && Math.abs(o.pos.x - this.pos.x) < 7 && Math.abs(o.pos.z - this.pos.z) < 7) { let d = this.ph - o.ph; d -= Math.round(d); if (Math.abs(d) < 0.17) push += (d || (this.seed > o.seed ? 1e-3 : -1e-3)) > 0 ? 1 - d / 0.17 : -1 - d / 0.17; }
    return (this.off = damp(this.off || 0, clamp(push, -1, 1) * 0.10, 4, dt));
  }
  /** Which way an elbow points in the clip. */
  elbow(s) { const B = this.rig.bones, S = V().setFromMatrixPosition(B[s + '_UpperArm'].matrixWorld), H = V().setFromMatrixPosition(B[s + '_Hand'].matrixWorld); return V().setFromMatrixPosition(B[s + '_Forearm'].matrixWorld).sub(S.lerp(H, 0.5)).normalize(); }
  /** A foot comes down. */
  footfall() { const sp = this.speed, d = this.pos.distanceTo(this.ear), t = this.g.time; if (this.down || t - (this.stepAt ?? -1) < 0.14) return; this.stepAt = t; this.sp.s.kick(-0.35 - sp * 0.35); if (sp > 0.5) this.g.onStep(this); if (d < 16 && this.g.world.wetAt(this.pos) > 0.3) { this.g.fx.ripple(this.pos.x + rand(-0.15, 0.15), this.pos.z + rand(-0.15, 0.15), clamp(0.3 + sp * 0.22, 0.3, 1)); this.g.audio.play('splash', { gain: 0.3, pos: a.copy(this.pos).setY(0.1), wet: 0.9, rate: rand(0.85, 1.15) }); } if (d < 26) this.g.audio.play('step', { gain: sp > 0.5 ? clamp(0.34 * sp, 0.2, 0.9) : 0.10, pos: a.copy(this.pos).setY(0.1), wet: 0.8 }); if (sp > 1.6 && d < 14 && Math.random() < 0.6) this.g.audio.play('gear', { gain: 0.5, pos: this.eye, wet: 0.6, rate: rand(0.9, 1.15) }); }
  reloading(dt) {
    if (!(this.rl > 0)) return NONE; this.rl -= dt; const u = clamp(1 - this.rl / this.rlen, 0, 1), up = (x, y) => { const k = clamp((u - x) / (y - x), 0, 1); return k * k * (3 - 2 * k); }, mag = this.gun.parts.mag;
    if (u > 0.08 && mag.visible && !this.rlDone) { this.rlDone = true; const o = mag.clone(true); mag.matrixWorld.decompose(o.position, o.quaternion, o.scale); this.world.scene.add(o); this.g.fx.drop(o, V(this.vel.x * 0.6, -0.5, this.vel.z * 0.6), 0.01); mag.visible = false; } if (u > 0.78 && this.rlDone) mag.visible = true;
    return { dip: up(0, 0.16) * (1 - up(0.86, 1)), k: up(0.06, 0.16) * (1 - up(0.9, 1)), well: up(0.5, 0.72), seat: up(0.72, 0.80) };
  }
  /** Left hand up to the radio on the shoulder, or to the camera on the chest. */
  touch(what, dur, o) { if (this.rl > 0 || this.gest || (this.hurts.aL > 0.4 && what !== 'hurt')) return false; this.gest = { what, t: 0, dur, ...o }; this.fid = null; if (what !== 'radio' && what !== 'cam') this.rig.fingers('L', what === 'hurt' ? RELAXED : FLAT, TH_R); return true; }
  /** A door in the way: a hand on it, or a shoulder into it at a run. */
  atDoor(L, what, palm, k) {
    if (what === 'hand') { if (this.gest && !/haul|shut|hurt/.test(this.gest.what)) this.gest = null; if (!(this.seen && this.raise > 0.85)) this.touch('door', 9, { palm }); }
    else if (what === 'bash') { const s = Math.random() < 0.7 ? 1 : -1; this.sp.p.kick(rand(1.5, 3) * k); this.sp.r.kick(s * rand(2, 4) * k); this.sp.y.kick(s * rand(2, 4) * k); this.sp.gy.kick(rand(-1, 1)); this.fid = null; } else { this.sp.p.kick(-2 * k); this.startle(0.35 * k); }
  }
  /** An arm that has been hit is held against the body. The other one does the work. */
  cradle(k, left, fw, lh) { const p = V().setFromMatrixPosition(this.rig.bones.Spine1.matrixWorld).addScaledVector(fw, 0.255).addScaledVector(left, 0.06).add(V(0, -0.05 + Math.sin(this.br * 6.283) * 0.006, 0)), h = this.rig.handQuat('L', V().copy(left).multiplyScalar(-0.86).add(V(0, -0.34, 0)).addScaledVector(fw, 0.1).normalize(), V(0, 1, 0).addScaledVector(fw, 0.25), Q()); return { p, q: h, k: Math.max(k, lh?.k || 0) }; }
  gesture(dt, right, fw) {
    if (this.gest.what === 'haul' || this.gest.what === 'shut') { const G = this.gest; G.t += dt; if (G.off) { if (G.t > G.dur + 0.32) { this.gest = null; this.fingerPose(); return null; } G.shut = Math.max(0, G.shut - dt * 6); } return (G.what === 'haul' ? grip : press)(this, G, smooth(clamp(G.t / 0.42, 0, 1)) * (G.off ? 1 - smooth(clamp((G.t - G.dur) / 0.32, 0, 1)) : 1)); }
    const G = this.gest, B = this.rig.bones; G.t += dt; if (G.t > G.dur + 0.75 || this.rl > 0) { this.gest = null; this.fingerPose(); return null; } const s = (x) => { const k = clamp(x, 0, 1); return k * k * (3 - 2 * k); }, k = s(G.t / 0.38) * s((G.dur + 0.75 - G.t) / 0.42), left = V().copy(right), chest = V().setFromMatrixPosition(B.Spine2.matrixWorld), wig = G.what === 'cam' ? Math.sin(G.t * 9) * 0.012 : 0;
    if (G.what === 'go') { const chop = Math.sin(clamp((G.t - 0.3) / 0.6, 0, 1) * Math.PI * 4) * 0.05, idx2 = V(0, 1, 0).addScaledVector(left, 0.25); return { p: V().setFromMatrixPosition(B.L_UpperArm.matrixWorld).addScaledVector(fw, 0.44 + chop).addScaledVector(left, 0.03).add(V(0, 0.03 + chop * 0.5, 0)), q: this.rig.handQuat('L', V().copy(fw).add(V(0, 0.10, 0)).normalize(), idx2, Q()), k }; } // a flat hand: that way, go
    if (G.what === 'guard') { // forearm up beside the helmet, the way people keep off stones and splinters
      const h0 = V().setFromMatrixPosition(B.Head.matrixWorld), k2 = s(G.t / 0.17) * s((G.dur + 0.55 - G.t) / 0.34), o = G.side > 0 ? 0 : 0.05; return { p: h0.addScaledVector(left, 0.17 - o).addScaledVector(fw, 0.07 + o).add(V(0, 0.11, 0)), q: this.rig.handQuat('L', V(0, 0.55, 0).addScaledVector(left, -0.75).addScaledVector(fw, -0.1).normalize(), V().copy(fw).multiplyScalar(-1).add(V(0, 0.2, 0)), Q()), k: k2 * 0.96 };
    }
    if (G.what === 'hurt') { // palm on the place, pressed in, elbow in
      const S = this.sore, w0 = V().copy(S.p).applyMatrix4(B[S.n].matrixWorld), mid = V().setFromMatrixPosition(B[S.n === 'L_Thigh' || S.n === 'R_Thigh' ? S.n : 'Spine1'].matrixWorld), rel = V().copy(w0).sub(mid), leg = /Thigh/.test(S.n), fx = clamp(rel.dot(fw), leg ? 0.125 : 0.215, leg ? 0.15 : 0.235), lx = clamp(rel.dot(left), -0.10, leg ? 0.10 : 0.12), y = clamp(w0.y, mid.y - 0.30, mid.y + 0.16) + Math.sin(this.br * 6.283) * 0.006;
      const p = mid.addScaledVector(fw, fx + 0.035).addScaledVector(left, lx + (leg ? 0.02 : 0.07)); p.y = y; return { p, q: this.rig.handQuat('L', V().copy(left).multiplyScalar(-0.9).add(V(0, leg ? -0.5 : -0.12, 0)).addScaledVector(fw, 0.12).normalize(), V(0, 1, 0).addScaledVector(fw, 0.2), Q()), k: k * 0.98 };
    }
    if (G.what === 'door') { // palm on the leaf, for as long as it takes
      const d = G.palm, p = V(), pn = V(); this.g.doors.point(d.L, d.u, 1.26 - this.low * 0.32, d.side, p, pn); const far = V().copy(p).sub(V().setFromMatrixPosition(B.L_UpperArm.matrixWorld)).length(); if (G.t < G.dur && ((!d.on && G.t > 0.22) || far > 0.74 || this.speed > 2.5)) { G.dur = G.t; G.end = Math.min(1, G.t / 0.18); } const f = V(d.L.c * -d.side * 0.25, 1, d.L.s * d.side * 0.25); f.addScaledVector(pn, -f.dot(pn)).normalize();
      if (G.t > G.dur + 0.3) { this.gest = null; this.fingerPose(); return null; } return { p: p.addScaledVector(pn, 0.036).addScaledVector(f, -0.075), q: this.rig.handQuat('L', f, V().crossVectors(pn.negate(), f), Q()), k: s(G.t / 0.18) * s((G.dur + 0.3 - G.t) / 0.28) };
    }
    if (G.what === 'wall') { // flat hand on the plaster beside him
      const f = V(0, 0.95, 0).addScaledVector(fw, 0.25), pn = V().copy(G.n).multiplyScalar(-1); f.addScaledVector(pn, -f.dot(pn)).normalize(); if (G.t < G.dur && (V().copy(G.p).sub(V().setFromMatrixPosition(B.L_UpperArm.matrixWorld)).length() > 0.62 || this.raise > 0.7)) G.t = G.dur; return { p: V().copy(G.p).addScaledVector(G.n, 0.035), q: this.rig.handQuat('L', f, V().crossVectors(pn, f), Q()), k };
    }
    if (G.what === 'tap' || G.what === 'check') { // two pats on a friend's shoulder; or fingers on a neck
      const o = G.who, tp = V(); if (G.what === 'check') tp.setFromMatrixPosition(o.rig.bones.Neck.matrixWorld).add(V(0, 0.09, 0)); else if (o.rig) { const l = V().setFromMatrixPosition(o.rig.bones.L_UpperArm.matrixWorld), r = V().setFromMatrixPosition(o.rig.bones.R_UpperArm.matrixWorld); tp.copy(l.distanceToSquared(this.pos) < r.distanceToSquared(this.pos) ? l : r).add(V(0, 0.075, 0)); } else tp.set(o.pos.x, 1.50, o.pos.z).addScaledVector(left, -0.14);
      if (G.what === 'tap') { const pat = Math.max(0, Math.sin((G.t - 0.38) / 0.24 * Math.PI)) * (G.t > 0.38 && G.t < 0.86 ? 1 : 0); tp.y += pat * 0.055; if (!G.hit && G.t > 0.4) { G.hit = 1; o.tapped?.(this); this.g.audio.play('cloth', { gain: 0.6, pos: tp, wet: 0.4, rate: rand(0.8, 1) }); } }
      const way = V().copy(tp).sub(V().setFromMatrixPosition(B.L_UpperArm.matrixWorld)).setY(0).normalize(); tp.addScaledVector(way, -0.10); return { p: tp, q: this.rig.handQuat('L', V().copy(way).add(V(0, G.what === 'check' ? -0.7 : -0.12, 0)).normalize(), V().crossVectors(way, V(0, -1, 0)).negate(), Q()), k };
    }
    const p = G.what === 'radio' ? chest.addScaledVector(left, 0.10).addScaledVector(fw, 0.17).add(V(0, 0.02, 0)) : chest.addScaledVector(left, 0.06 + wig).addScaledVector(fw, 0.26).add(V(0, -0.08 + wig * 0.6, 0)), f = V(0, 0.92, 0).addScaledVector(left, -0.30).addScaledVector(fw, -0.12).normalize(), idx = V().copy(left).multiplyScalar(-0.9).addScaledVector(V(0, 1, 0), -0.25); return { p, q: this.rig.handQuat('L', f, idx, Q()), k };
  }
  /** Where the left hand is while it fetches a magazine. */
  pouch(rl, right, fw, gunM) {
    const B = this.rig.bones, belt = V().setFromMatrixPosition(B.Pelvis.matrixWorld).addScaledVector(right, 0.17).addScaledVector(fw, 0.15).add(V(0, 0.10, 0)), well = V(-0.055, lerp(-0.24, -0.135, rl.seat), -0.045).applyMatrix4(gunM), gq2 = Q().setFromRotationMatrix(gunM), f0 = V().copy(right).multiplyScalar(-0.35).addScaledVector(fw, 0.4).add(V(0, -1, 0)).normalize(), s0 = fw.clone(), f1 = V(0.16, 0.92, 0.34).applyQuaternion(gq2), s1 = V(0.8, -0.1, -0.1).applyQuaternion(gq2);
    const qa = this.rig.handQuat('L', f0, s0, Q()), qb = this.rig.handQuat('L', f1, s1, Q()); return { p: belt.lerp(well, rl.well), q: qa.slerp(qb, rl.well), k: rl.k };
  }
  /** World-space yaw, pitch and roll added to one bone and everything above it. */
  turn(bone, yaw, right, pitch, fw, roll) { const dq = q.setFromAxisAngle(YUP, yaw).multiply(q2.setFromAxisAngle(right, pitch)).multiply(new THREE.Quaternion().setFromAxisAngle(fw, roll)); bone.parent.updateWorldMatrix(false, false); const pw = bone.parent.getWorldQuaternion(Q()), w = dq.clone().multiply(pw).multiply(bone.quaternion); bone.quaternion.copy(pw.invert().multiply(w)); bone.updateMatrixWorld(true); }

  update(dt) {
    if (this.wounds) this.g.fx.blood.tend(this, dt); if (this.down) { if (!this.rag.held) this.rag.update(dt); this.g.things.fall(this.rag, dt); } else if (this.phys) { this.balance(dt); this.g.things.fall(this.phys, dt); } else { this.brain(dt); this.animate(dt); if (this.ease > 0) this.settle(dt); }
    this.mid.setFromMatrixPosition(this.rig.bones.Spine1.matrixWorld); this.mid.y -= 0.1; for (const o of this.skins) o.boundingSphere.center.copy(this.mid).applyMatrix4(m.copy(o.matrixWorld).invert());
    b.setFromMatrixPosition(this.rig.bones.Spine1.matrixWorld); this.world.probeAt(b, this.probe); const z = this.world.zoneAt(b, this.zone); if (z !== this.zone) { this.zone = z; for (const x of this.mats) this.world.setZone(x, z); }
  }
  settle(dt) { this.ease = Math.max(0, this.ease - dt / 0.42); const e = this.ease * this.ease * (3 - 2 * this.ease); for (const o of this.from) { const [bone, r, p] = o, t = bone.quaternion; if (!o.last) { o.last = t.clone(); if (t.dot(r) < 0) r.set(-r.x, -r.y, -r.z, -r.w); } else if (t.dot(o.last) < 0) t.set(-t.x, -t.y, -t.z, -t.w); o.last.copy(t); t.set(t.x + (r.x - t.x) * e, t.y + (r.y - t.y) * e, t.z + (r.z - t.z) * e, t.w + (r.w - t.w) * e).normalize(); /* always the same way round, never flipping to the shorter side midway */ if (bone === this.rig.bones.Pelvis) bone.position.lerp(p, e); } this.root.updateMatrixWorld(true); this.carry(); }
  /** Centre and radius of the face, for the privacy mosaic. */
  face(out) { out.setFromMatrixPosition(this.rig.bones.Head.matrixWorld); b.set(0, 0.075, 0.03).applyQuaternion(this.rig.bones.Head.getWorldQuaternion(q).multiply(q2.copy(this.rig.rest.Head.q).invert())); return out.add(b); }
}
