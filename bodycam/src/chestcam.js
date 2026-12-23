// The camera is clipped to a vest. It goes wherever the chest goes: with a walk,
// a stumble, or a body that hits the floor and stays there. The clip has a little
// play in it, so every knock shakes the picture before it settles.
import * as THREE from 'three';
import { Hostile } from './hostile.js';
import { Spring, clamp, rand, smooth } from './util.js';

const V = (x = 0, y = 0, z = 0) => new THREE.Vector3(x, y, z), a = V(), b = V(), c = V(), q = new THREE.Quaternion(), q2 = new THREE.Quaternion(), turn = new THREE.Quaternion().setFromAxisAngle(V(0, 1, 0), Math.PI), E = new THREE.Euler();
const CLIP = V(0.045, 0.015, 0.192); // left of the zip, on the front of the vest, from the upper spine

export class ChestCam {
  constructor(world) { this.w = world; this.q = new THREE.Quaternion(); this.p = V(); this.at = V(); this.v = V(); this.off = V(); this.edge = [0, 1]; this.oq = new THREE.Quaternion(); this.sp = { p: new Spring(330, 13), r: new Spring(290, 12), y: new Spring(330, 15) }; this.cut(); }
  /** Start fresh on somebody's chest. */
  cut() { this.fresh = true; this.k = 0; this.still = 0; this.cover = 0; for (const s of Object.values(this.sp)) s.x = s.v = 0; }
  /** Start from where the picture is now, so the change of owner cannot be seen. */
  from(cam) { this.cut(); this.k = 1; this.p0 = cam.position.clone(); this.q0 = cam.quaternion.clone(); }
  /** Where the clip is on this body, and which way the lens faces. */
  mount(who, pos, rot) { const B = who.rig.bones.Spine2; rot.copy(B.getWorldQuaternion(q)).multiply(q2.copy(who.rig.rest.Spine2.q).invert()); pos.setFromMatrixPosition(B.matrixWorld).add(b.copy(CLIP).applyQuaternion(rot)); rot.multiply(turn); }
  follow(who, dt, cam) {
    const T = this.oq, S = this.sp; this.mount(who, this.p, T); if (this.fresh) { this.fresh = false; this.q.copy(T); this.at.copy(this.p); this.v.set(0, 0, 0); if (this.k) { this.off.copy(this.p0).sub(this.p); this.rel = T.clone().invert().multiply(this.q0); } }
    // Knocks: any sudden change of the chest's speed throws the clip about.
    c.copy(this.p).sub(this.at).divideScalar(Math.max(dt, 1e-3)); this.at.copy(this.p); a.copy(c).sub(this.v); this.v.copy(c); const hit = a.length(), dead = who.down; if (hit > 0.05 && hit < 30) { a.multiplyScalar(Math.min(1, 6 / hit)).applyQuaternion(b2.copy(T).invert()); const g = dead ? 1.5 : 0.32; S.p.kick(a.y * g + a.z * g * 0.5); S.r.kick(-a.x * g * 1.2); S.y.kick(a.x * g * 0.6); }
    for (const s of Object.values(S)) s.step(dt); this.q.slerp(T, 1 - Math.exp(-dt * (dead ? 38 : 19)));
    cam.position.copy(this.p); cam.quaternion.copy(this.q).multiply(q.setFromEuler(E.set(clamp(S.p.x, -0.5, 0.5), clamp(S.y.x, -0.4, 0.4), clamp(S.r.x, -0.6, 0.6), 'YXZ')));
    if (this.k > 0) { this.k = Math.max(0, this.k - dt / 0.26); const k = smooth(this.k); cam.position.addScaledVector(this.off, k); cam.quaternion.multiply(q.identity().slerp(this.rel, k)); }
    cam.position.y = Math.max(cam.position.y, 0.05); if (dead) this.w.resolve(cam.position, 0.055, cam.position.y - 0.05, cam.position.y + 0.05); cam.updateMatrixWorld();
    // Lying on the lens: the floor shuts out the light except along the edge that is lifted.
    const e = cam.matrixWorld.elements, down = e[9], low = cam.position.y; this.cover = dead ? smooth(clamp((down - 0.45) / 0.4, 0, 1)) * smooth(clamp((0.30 - low) / 0.17, 0, 1)) : 0; const l = Math.hypot(e[1], e[5]) || 1; this.edge = [e[1] / l, e[5] / l]; this.still = this.v.length() < 0.06 ? this.still + dt : 0;
  }
}
const b2 = new THREE.Quaternion();

/** The player's own body. Kept out of sight until it is needed. */
export class Fallen extends Hostile {
  constructor(game, gltf, clips, gun, skin) { super(game, gltf, clips, gun, V(0, 0, 0), 0, skin); this.own = true; this.cam = new ChestCam(game.world); this.hide(); }
  hide() { this.root.visible = this.gunRoot.visible = false; this.down = false; this.rag = null; this.g.fx.blood.heal(this); }
  /** Takes over from the living player, in the same pose, at the moment the bullet lands. */
  drop(P, hit) {
    const cr = P.crouch, w = this.world; Object.assign(this, { down: false, state: 'engage', armed: true, raise: 1, low: cr, kneel: 0, hands: 0, speed: 0, fear: 0, yaw: P.yaw + Math.PI, aimYaw: P.aimYaw + Math.PI, lookYaw: P.yaw + Math.PI, aimPitch: clamp(P.aimPitch, -0.9, 0.9), rl: 0, zone: null, phys: null, ease: 0 }); this.pos.copy(P.pos).setY(0); this.vel.copy(P.vel).setY(0); for (const n in this.w) this.w[n] = 0; this.w.idle = 1 - cr; this.w.crouch = cr; this.fid = this.gest = null; this.free = this.psi = this.lookPitch = 0; this.jolt.t = 9; this.head.v = this.trunk.v = this.hip.v = 0; this.legs.fresh = true; this.fingerPose(); this.animate(1e-4);
    this.cam.mount(this, a, q); a.sub(P.cam.position).setY(0); if (a.length() > 0.3) a.setLength(0.3); this.pos.sub(a); w.resolve(this.pos, 0.24, 0.2, 1.4); this.legs.fresh = true; this.animate(1e-4); this.root.visible = true; this.armed = false; this.fallDown(hit); this.g.fx.blood.wound(this, hit.point, hit.dir, hit);
    // Which way the torso goes: mostly the way the bullet was travelling, now and then not.
    const f = Math.sin(this.yaw) * hit.dir.x + Math.cos(this.yaw) * hit.dir.z, s = Math.cos(this.yaw) * hit.dir.x - Math.sin(this.yaw) * hit.dir.z, r = Math.random(); this.rag.over = r < 0.62 ? [f * 1.25 + rand(-0.25, 0.25), s * 1.25 + rand(-0.35, 0.35)] : r < 0.82 ? [rand(-0.4, 0.3), Math.random() < 0.5 ? -1 : 1] : r < 0.92 ? [1, rand(-0.5, 0.5)] : [-1, rand(-0.5, 0.5)];
    if (Math.abs(this.rag.over[1]) > 0.55 || Math.random() < 0.3) this.rag.twist = rand(0.7, 1) * -Math.sign(this.rag.over[1] || 1); else this.rag.twist = rand(-0.5, 0.5); const land = this.rag.onLand; this.rag.onLand = (p, vy) => { land?.(p); this.g.pipe.glitch = Math.max(this.g.pipe.glitch, clamp(vy * 0.32, 0.2, 1)); const au = this.g.audio, k = clamp(vy * 0.6, 0.4, 1.8); au.play('thud', { gain: k, wet: 0.15, rate: rand(0.7, 0.9) }); au.knock('bump', k * 1.1, rand(0.6, 0.8)); au.knock('tick', k, 1, 0.02); au.knock('cloth', 1.4, 0.8); au.play('gear', { gain: k, wet: 0.2 }); this.g.pipe.smudge = Math.min(1, this.g.pipe.smudge + 0.12); }; this.cam.from(P.cam);
  }
}
