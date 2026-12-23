// The operator: movement, the chest-mounted camera, the free-aiming pistol and
// the stress model that ties them together.
//
// The gun answers the mouse first. The camera is strapped to a body, so it only
// follows once the gun has moved far enough, and it follows with weight.
import * as THREE from 'three';
import { Rig } from './ik.js';
import { makePistol, holdGun, MUZZLE, EJECT, OPEN, SHUT, CURL, THUMB, GRIP, ON_TRIGGER, SPLAY } from './weapon.js';
import * as H from './hands.js';
import { roundOff } from './smooth.js';
import { raySeg } from './hostile.js';
import { Spring, clamp, damp, lerp, noise1, rand, smooth, track, angDiff, pick } from './util.js';

const V = (x = 0, y = 0, z = 0) => new THREE.Vector3(x, y, z), Q = () => new THREE.Quaternion(), E = new THREE.Euler();
const GUN2CAM = Q().setFromAxisAngle(V(0, 1, 0), Math.PI / 2), YUP = V(0, 1, 0);
const MAG = 8;
const t1 = V(), t2 = V(), t3 = V(), q1 = Q(), q2 = Q(), m1 = new THREE.Matrix4();
const TRIGGER = ON_TRIGGER, INDEXED = CURL.R[0];

export class Player {
  constructor(game, armsGltf, gunGltf) {
    this.g = game; const w = (this.world = game.world);
    this.probe = Array.from({ length: 6 }, () => V()); this.mats = [];
    const dress = (m) => { const c = m.clone(); w.dynamic(c, this.probe); this.mats.push(c); return c; };
    this.armsRoot = armsGltf.scene; this.armsRoot.traverse((o) => { if (o.isMesh) { if (o.isSkinnedMesh) o.geometry = roundOff(o.geometry, w.q.torchShadow > 600 ? 2 : 1); o.frustumCulled = false; o.material = dress(o.material); o.material.defines.CLOTH = ''; o.material.userData.u.tNoise = { value: w.noise }; o.material.color.multiplyScalar(0.72); o.castShadow = false; o.receiveShadow = true; } });
    w.scene.add(this.armsRoot); this.rig = new Rig(this.armsRoot);
    this.gun = makePistol(gunGltf, 'a', dress); this.gunRoot = this.gun.root; this.gunRoot.matrixAutoUpdate = false; this.gunRoot.traverse((o) => { o.castShadow = false; }); w.scene.add(this.gunRoot);
    this.magHome = m1.compose(this.gun.parts.mag.position, this.gun.parts.mag.quaternion, V(1, 1, 1)).clone();
    this.weaponLight(dress);
    this.heldMag = this.gun.parts.mag.clone(true); this.heldMag.matrixAutoUpdate = false; this.heldMag.visible = false; w.scene.add(this.heldMag);
    this.torch = new THREE.SpotLight(0xf2f6ff, 0, 34, 0.46, 0.55, 2); this.torch.castShadow = true; this.torch.shadow.mapSize.setScalar(w.q.torchShadow); Object.assign(this.torch.shadow.camera, { near: 0.12, far: 26 }); this.torch.shadow.bias = -0.0012; this.torch.shadow.normalBias = 0.02; this.torch.shadow.autoUpdate = false; this.torch.shadow.needsUpdate = true; this.torch.map = cookie();
    w.scene.add(this.torch, this.torch.target); this.torchState = { on: false, pos: V(), dir: V(0, 0, -1) };
    this.cam = game.camera; this.pose0 = POSE0; this.reset();
  }

  weaponLight(dress) {
    const met = dress(new THREE.MeshStandardMaterial({ color: 0x16171a, roughness: 0.42, metalness: 0.75 })), g = (this.lightBody = new THREE.Group());
    const add = (geo, x, y, z = 0) => { const m = new THREE.Mesh(geo, met); m.position.set(x, y, z); m.receiveShadow = true; m.frustumCulled = false; g.add(m); };
    add(new THREE.CylinderGeometry(0.0125, 0.0125, 0.042, 20).rotateZ(Math.PI / 2), 0.128, 0.0245); add(new THREE.CylinderGeometry(0.0155, 0.014, 0.017, 20).rotateZ(-Math.PI / 2), 0.156, 0.0245); add(new THREE.BoxGeometry(0.052, 0.009, 0.019), 0.122, 0.0405); add(new THREE.BoxGeometry(0.014, 0.013, 0.027), 0.101, 0.027);
    this.lens = new THREE.Mesh(new THREE.CircleGeometry(0.0135, 20).rotateY(Math.PI / 2), new THREE.MeshBasicMaterial({ color: 0x20242a, toneMapped: false })); this.lens.position.set(0.1652, 0.0245, 0); this.lens.frustumCulled = false; g.add(this.lens); this.gunRoot.add(g);
  }

  reset(pos = V(0, 0, 6), yaw = 0) {
    Object.assign(this, { yaw, pitch: 0, aimYaw: yaw, aimPitch: 0, ads: 0, crouch: 0, lean: 0, sprint: 0, ready: 0, health: 100, dead: false, deadT: 0, stress: 0.12, headshot: false, exert: 0, stride: 0, breath: 0, sinceShot: 99, string: 0, sinceDanger: 99, act: null, actT: 0, ammo: MAG, chambered: true, magIn: true, mags: 6, wantCrouch: false, aiming: false, speed: 0, hurt: 0, idleT: 0, readFlash: 0, trig: 0, lensBusy: 0, regripWait: rand(0.35, 0.7), zone: null, nearMissT: 9, holdBreath: 0, one: 0 });
    this.body?.hide(); this.lostGun = null; this.pos = pos.clone(); this.vel = V(); this.slip = { p: 0, y: 0, r: 0 }; this.eye = V();
    this.cY = new Spring(150, 20); this.cP = new Spring(150, 20);
    const S = (k, c) => new Spring(k, c); this.sp = { x: S(260, 15), y: S(300, 16), z: S(300, 20), p: S(420, 19), yw: S(420, 21), r: S(300, 16) }; // camera shake
    this.gs = { x: S(170, 17), y: S(170, 17), z: S(330, 19), p: S(230, 15), yw: S(210, 17), r: S(190, 15) }; // gun on the arms
    // Recoil gets its own, much stiffer set: peak muzzle rise at ~50 ms, home by ~220 ms with a small dip below the target.
    this.rc = { p: S(330, 28), z: S(520, 36), y: S(380, 31), yw: S(330, 28), r: S(330, 28), push: S(210, 24) }; this.knocks = []; this.shk = { p: S(2600, 42), r: S(2200, 38), z: S(1500, 40) }; this.heat = 0;
    this.trk = new Float32Array(6); this.camOff = new Float32Array(6); this.habitT = rand(0.5, 1.1); this.habitDone = false; this.bod = new Float32Array(3); this.bal = { x: 0, z: 0, vx: 0, vz: 0, t: 9, n: 0, last: 0 }; this.gun.locked = false; this.gun.slide = 0; this.gun.parts.mag.visible = true; this.heldMag.visible = false; this.armsRoot.visible = this.gunRoot.visible = true;
    this.fov = 0; this.setTorch(false, true);
  }

  // -------------------------------------------------------------- stress
  shock(k) { this.stress = clamp(this.stress + k, 0, 1); this.sinceDanger = 0; }
  /** Middle of the chest, for anyone aiming at us. */
  aimAt(out) { return out.copy(this.eye).setY(this.eye.y - 0.10); }
  /** What a bullet along this line would do: the head sits just above the camera. */
  hitTest(o, d, far) { const up = lerp(0.215, 0.17, this.crouch), h0 = t1.copy(this.eye).setY(this.eye.y + up - 0.03), h1 = t2.copy(this.eye).setY(this.eye.y + up + 0.05), [hd, ht] = raySeg(o, d, h0, h1); if (hd < 0.125 && ht < far) return { t: ht, head: true, dmg: 999 }; const [m, t] = raySeg(o, d, t1.set(this.pos.x, 0.72 * lerp(1, 0.6, this.crouch), this.pos.z), t2.copy(this.eye).setY(this.eye.y + 0.02)); if (t < far && m < 0.20) return { t, dmg: rand(30, 44) }; const [ml, tl] = raySeg(o, d, t1.set(this.pos.x, 0.1, this.pos.z), t2.set(this.pos.x, 0.72 * lerp(1, 0.6, this.crouch), this.pos.z)); if (tl < far && ml < 0.15) return { t: tl, dmg: rand(16, 26) }; return t < far ? { t, miss: m } : null; }
  /** The ground jumps. */
  quake(k) { this.shock(0.5 * Math.min(1, k)); for (const n of ['p', 'r', 'yw']) this.sp[n].kick(rand(-6, 6) * k); this.sp.y.kick(rand(-2, 2) * k); this.gs.p.kick(rand(-5, 5) * k); this.bal.vx += rand(-0.6, 0.6) * k; this.bal.vz += rand(-0.6, 0.6) * k; this.bal.t = 0; this.g.audio.ring(0.55 * Math.min(1.6, k)); }
  heardShot(src) { if (src?.team && src.team === this.team) { this.shock(0.05); return; } this.shock(0.16); if (!this.contact) { this.contact = true; this.contactT = 0; } }
  nearMiss(d) { this.shock(0.17); this.sp.p.kick(rand(-0.6, 0.6)); this.sp.r.kick(rand(-0.9, 0.9)); this.g.audio.play('whiz', { gain: 1.1, wet: 0.3 }); if (d < 0.35 && !this.act && Math.random() < 0.5) this.begin(H.shieldEyes()); }

  damage(n, from, { by = null, head = false, blast = false } = {}) {
    if (this.dead) return; this.health = head ? 0 : this.health - n; this.headshot = head || blast; this.shock(0.4); this.hurt = Math.min(1, this.hurt + 0.75); this.g.pipe.glitch = 1; this.g.audio.play('flesh', { gain: 1.5, wet: 0.1 }); if (!head) this.g.audio.play('grunt', { gain: 0.9, wet: 0.25, rate: 0.95 }); this.g.audio.ring(0.55); t1.copy(from).sub(this.eye); this.lastHit = { i: head ? 2 : Math.random() < 0.7 ? 1 : 0, dir: t1.clone().setY(t1.y * 0.4).normalize().multiplyScalar(-1), power: blast ? 5.5 : head ? 2.1 : rand(1.8, 2.8), head, point: this.eye.clone().setY(this.eye.y + (head ? 0.2 : -0.12)) }; if (!blast) this.g.fx.blood.hit(this.lastHit.point, this.lastHit.dir, { head, own: true });
    t1.copy(from).sub(this.pos); const side = Math.sin(angDiff(Math.atan2(-t1.x, -t1.z), this.yaw));
    this.sp.r.kick(-side * 7 + rand(-2, 2)); this.sp.p.kick(rand(-5, -2)); this.sp.z.kick(1.6); this.sp.x.kick(side * 1.4); this.gs.p.kick(rand(-4, 4)); this.gs.x.kick(side * 1.2); this.gs.r.kick(rand(-6, 6)); this.slip.r += rand(-0.07, 0.07); this.slip.p += rand(-0.04, 0.04);
    this.vel.addScaledVector(t1.setY(0).normalize(), -1.7); if (this.act?.reload && Math.random() < 0.6) this.abort();
    // Knocked off balance: the torso goes first, the feet have to catch up with it.
    const f = Math.cos(angDiff(Math.atan2(-t1.x, -t1.z), this.yaw)), k = rand(1.0, 1.7) * (1 + this.crouch * -0.35); this.bal.vx += -side * k * 0.9 + rand(-0.4, 0.4); this.bal.vz += f * k; this.bal.t = 0; this.bal.n = 1 + ((Math.random() * 3) | 0); this.ads *= 0.3;
    if (this.health <= 0) { this.die(); this.g.onPlayerDown?.(by, head); }
  }
  die() { this.dead = true; this.deadT = 0; if (this.headshot) { this.g.pipe.glitch = 1.6; this.g.audio.ring(1.4); } this.act = null; this.heldMag.visible = false; const c = this.gunRoot.clone(true); c.matrixAutoUpdate = true; this.gunRoot.matrixWorld.decompose(c.position, c.quaternion, c.scale); this.world.scene.add(c); this.g.fx.drop(c, V(rand(-0.6, 0.6), 0.6, rand(-0.6, 0.6)), 0.016, 'gun'); this.lostGun = c; this.gunRoot.visible = this.armsRoot.visible = false; this.body.drop(this, this.lastHit); }

  // -------------------------------------------------------------- actions
  begin(a) { this.act = a; this.actT = 0; this.actE = 0; if (a.reload && this.magIn) this.kindLast = a.kind; }
  abort() { // interrupted: whatever state the magazine is in stays that way
    if (this.act?.reload) this.g.audio.play('cloth', { gain: 0.5 });
    this.gun.held = 0; this.lensFix = false; this.heldMag.visible = false; if (this.magIn) this.gun.parts.mag.visible = true; // a check that was cut short puts the magazine back
    this.act = { ...H.regrip(), dur: 0.36, keys: [{ t: 0, pose: this.lastPose || H.POSE.belt }, { t: 0.36, pose: H.POSE.grip }], events: [], gun: [{ t: 0, v: Array.from(this.trk) }, { t: 0.36, v: [0, 0, 0, 0, 0, 0] }] }; this.actT = 0; this.actE = 0;
  }
  reload() {
    if (this.dead || this.act?.reload || (this.act && this.act.name === 'cuff')) return; if (this.magIn && this.ammo >= MAG && this.chambered) return this.check();
    if (this.mags <= 0) { this.g.say('You', 'I\'m out.'); return; } this.begin(H.reload(this.stress, this.gun.locked || !this.chambered, !this.magIn));
  }
  check() { if (!this.act && !this.dead) this.begin(H.magCheck()); }

  event(n) {
    const a = this.g.audio, near = { wet: 0.25 };
    if (n === 'release') { a.play('magOut', { gain: 0.75, ...near }); this.dropMag(this.gun.parts.mag); this.magIn = false; this.left = 0; this.ammo = 0; this.gun.parts.mag.visible = false; this.gs.y.kick(0.12); }
    else if (n === 'grab') { a.play('cloth', { gain: 0.75, ...near }); this.heldMag.visible = true; }
    else if (n === 'slip') { this.dropMag(this.heldMag, true); this.heldMag.visible = false; this.mags = Math.max(1, this.mags - 1); a.play('grunt', { gain: 0.35, rate: 1.1 }); this.shock(0.05); }
    else if (n === 'clack') { a.play('click', { gain: 1, ...near }); a.play('metal', { gain: 0.10, rate: 1.9, ...near }); this.gs.y.kick(0.35); this.gs.r.kick(rand(-1.4, 1.4)); this.sp.p.kick(rand(-0.2, 0.2)); }
    else if (n === 'seat') { a.play('magIn', { gain: 1.0, ...near }); this.magIn = true; this.mags--; this.ammo = MAG; this.gun.parts.mag.visible = true; this.heldMag.visible = false; this.gs.y.kick(0.55); this.gs.p.kick(0.9); this.sp.y.kick(0.1); }
    else if (n === 'drop') { a.play('slide', { gain: 0.95, ...near }); this.gun.release(); this.gs.p.kick(-1.3); this.gs.z.kick(-0.35); if (this.ammo > 0) { this.ammo--; this.chambered = true; } }
    else if (n === 'unseat') { a.play('click', { gain: 0.7, ...near }); this.gun.parts.mag.visible = false; this.heldMag.visible = true; }
    else if (n === 'read') this.g.say('', this.ammo > 6 ? 'Magazine full' : this.ammo > 4 ? 'More than half' : this.ammo > 2 ? 'Less than half' : this.ammo > 0 ? 'Almost empty' : 'Empty', 1.2);
    else if (n === 'seatcheck') { a.play('magIn', { gain: 0.75, ...near }); this.gun.parts.mag.visible = true; this.heldMag.visible = false; this.gs.y.kick(0.35); }
    else if (n === 'cloth') a.play('cloth', { gain: 0.5, ...near }); else if (n === 'zip') { a.play('zip', { gain: 0.9, ...near }); this.g.cuffed(); }
    else if (n === 'lensTouch') { a.play('cloth', { gain: 1.4, wet: 0.05, rate: 0.6 }); a.play('step', { gain: 0.5, wet: 0, rate: 1.6 }); this.sp.p.kick(1.0); this.sp.r.kick(rand(-1.5, 1.5)); this.lensBusy = 1; }
    else if (n === 'lensTurn') { a.play('click', { gain: 0.5, wet: 0 }); this.sp.r.kick(-this.slip.r * 12); this.sp.yw.kick(rand(-0.8, 0.8)); this.lensFix = true; }
    else if (n === 'lensSet') { a.play('cloth', { gain: 0.9, wet: 0.05, rate: 0.7 }); this.sp.p.kick(-0.7); this.lensFix = false; this.slip.p = this.slip.r = this.slip.y = 0; }
    else if (n === 'lensGrab') { a.play('cloth', { gain: 1.5, wet: 0.03, rate: 0.55 }); a.play('step', { gain: 0.7, wet: 0, rate: 1.7 }); this.sp.p.kick(0.8); this.sp.r.kick(rand(-1.2, 1.2)); this.lensBusy = 0.7; }
    else if (n === 'lensCreak') { a.play('cloth', { gain: 1.2, wet: 0.03, rate: rand(0.5, 0.8) }); a.play('click', { gain: 0.35, wet: 0, rate: rand(0.6, 0.9) }); this.lensBusy = 0.5; }
    else if (n === 'lensPress') { a.play('step', { gain: 0.9, wet: 0, rate: 1.5 }); a.play('click', { gain: 0.6, wet: 0 }); this.sp.z.kick(0.35); this.sp.p.kick(-0.9); this.slip.p = rand(-0.022, 0.022); this.slip.r = rand(-0.030, 0.030); this.slip.y = rand(-0.02, 0.02); }
    else if (n === 'wipe') { a.play('cloth', { gain: 1.7, wet: 0.02, rate: rand(0.8, 1.0) }); this.sp.yw.kick(rand(-0.5, 0.5)); this.wiping = 0.3; this.g.fx.blood.wipe(); }
    else if (n === 'slideBack') { a.play('click', { gain: 0.8, ...near, rate: 0.8 }); this.gun.held = 0.34; } else if (n === 'slideHome') { a.play('slide', { gain: 0.45, ...near, rate: 1.15 }); this.gun.held = 0; this.gs.z.kick(-0.12); }
    else if (n === 'pat') { a.play('cloth', { gain: 1.1, wet: 0.08, rate: rand(0.7, 0.85) }); a.play('step', { gain: 0.35, wet: 0.05, rate: 1.8 }); } else if (n === 'glove') a.play('cloth', { gain: 0.45, wet: 0.05, rate: 1.35 }); else if (n === 'sigh') a.play('sniff', { gain: 0.5, wet: 0.05, rate: 0.62 });
    else if (n === 'radioKey') a.play('radio', { gain: 0.5, wet: 0.05, rate: 1.1 });
  }
  dropMag(src, full) { const c = this.gun.parts.mag.clone(true); c.visible = true; src.updateWorldMatrix(true, false); if (src === this.heldMag) this.heldMag.matrixWorld.decompose(c.position, c.quaternion, c.scale); else src.matrixWorld.decompose(c.position, c.quaternion, c.scale); this.world.scene.add(c); this.g.fx.drop(c, t1.copy(this.vel).multiplyScalar(0.6).add(V(rand(-0.15, 0.15), -0.7, rand(-0.15, 0.15))), 0.010); }

  setTorch(on, quiet) { this.torchState.on = on; this.torch.intensity = on ? 62 : 0; this.lens.material.color.setRGB(...(on ? [22, 24, 26] : [0.03, 0.035, 0.04])); this.torch.shadow.autoUpdate = on; this.torch.shadow.needsUpdate = true; if (!quiet) this.g.audio.play('click', { gain: 0.8, wet: 0.2 }); }

  /** Steps the gun's own springs finely enough to land each blow of the slide where it belongs. */
  recoil(dt) {
    const rc = this.rc, K = this.knocks, n = Math.max(1, Math.ceil(dt / 0.003)), h = dt / n;
    for (let i = 0; i < n; i++) { for (let j = K.length - 1; j >= 0; j--) if ((K[j][0] -= h) <= 0) { const [, p, z, y, yw, r, push] = K.splice(j, 1)[0]; rc.p.kick(p); rc.z.kick(z); rc.y.kick(y); rc.yw.kick(yw); rc.r.kick(r); rc.push.kick(push); } for (const k in rc) rc[k].step(h); }
  }
  fire() {
    if (this.dead) return;
    if (this.act) { if (this.act.reload && this.magIn && this.actT > this.act.dur - 0.32) return; if (this.act.name === 'cuff') return; if (this.act.reload && this.chambered && !this.gun.locked) { this.abort(); } else if (this.act.reload) return; else this.abort(); }
    if (this.ready > 0.75 || this.sprint > 0.5 || this.cool > 0) return;
    if (!this.chambered) { if (this.cool <= 0) { this.g.audio.play('click', { gain: 0.9, wet: 0.2 }); this.trig = 1; this.cool = 0.22; this.gs.p.kick(-0.7); } if (this.mags > 0 && !this.act) this.dry = 0.22; return; }
    const last = !this.magIn || this.ammo === 0; if (last) this.chambered = false; else this.ammo--; this.gun.fire(last && this.magIn); if (last && !this.magIn) this.gun.locked = false;
    this.cool = 0.115; this.trig = 1; this.sinceShot = 0; this.string++; this.g.shots++; this.shock(0.055); this.contact ??= true;
    const M = this.gunRoot.matrixWorld, o = t1.copy(MUZZLE).applyMatrix4(M).clone(), d = V(1, 0, 0).applyQuaternion(q1.setFromRotationMatrix(M)).normalize();
    // The barrel itself is good to about a hand's width at 25 m.
    d.x += rand(-0.0035, 0.0035); d.y += rand(-0.0035, 0.0035); d.z += rand(-0.0035, 0.0035); d.normalize();
    this.g.fx.muzzle(o, q1, true); this.g.audio.ownShot(); this.g.audio.ring(0.05); this.g.pipe.flash = 1;
    t2.copy(EJECT).applyMatrix4(M); t3.set(-0.22, 0.75, -1).normalize().applyQuaternion(q1); this.g.fx.casing(t2, t3, this.vel);
    // Two locked arms soak up more than one; a tired, frightened grip soaks up less.
    const loose = (1 + this.stress * 0.45) * lerp(1.12, 0.92, this.ads) * lerp(1, 0.88, this.crouch) * lerp(1, 1.55, this.one) * rand(0.9, 1.12), side = rand(-1, 1), rc = this.rc, sh = this.shk;
    // Three blows, not one: the bullet leaves and the slide drags on the frame; the slide slams into its stop and
    // the muzzle climbs; the slide slams shut and tips it forward again. Then the arms bring it back down.
    const F = loose; this.knocks.push([0, 2.3 * F, 0.95 * F, 0.15 * F, side * 0.4 * F, side * 0.5 * F, 0.36 * F], [OPEN, 5.1 * F, 0.70 * F, 0.55 * F, (side * 1.2 - 0.4) * F, (side * 1.5 - 1.2) * F, 0.34 * F]); if (!last) this.knocks.push([SHUT, -1.25 * F, -0.30 * F, -0.12 * F, 0, side * -0.4 * F, 0]);
    // The chest takes a sharp knock a few milliseconds long, then the body rocks back.
    sh.p.kick((rand(0.5, 1) * (Math.random() < 0.5 ? -1 : 1)) * 1.1 * loose); sh.r.kick(rand(-1, 1) * 1.25 * loose); sh.z.kick(0.42 * loose); this.sp.p.kick(0.42 * loose); this.sp.r.kick(rand(-0.4, 0.4)); this.sp.yw.kick(rand(-0.35, 0.35)); this.sp.y.kick(-0.10);
    this.climb = (this.climb || 0) + 0.021 * loose; this.aimPitch += 0.021 * loose; this.aimYaw += (rand(-0.009, 0.009) - 0.002) * loose; this.heat = Math.min(1, this.heat + 0.16);
    this.g.bullet(o, d, this);
  }

  // -------------------------------------------------------------- per frame
  update(dt, input) {
    const g = this.g, a = g.audio; this.cool = Math.max(0, (this.cool || 0) - dt); this.sinceShot += dt; this.sinceDanger += dt; if (this.sinceShot > 1.4) this.string = Math.max(0, this.string - dt * 3);
    if (this.dead) return this.deathCam(dt); if (this.health < 99 && this.g.fx.blood.on && (this.dripT = (this.dripT ?? 0.3) - dt) < 0) { this.dripT = rand(0.7, 2.6); this.g.fx.blood.fling(V(this.pos.x + rand(-0.1, 0.1), 0.95, this.pos.z + rand(-0.1, 0.1)), this.vel.clone().multiplyScalar(0.7), rand(0.0016, 0.003)); }
    // --- look: gun first, camera second
    const adsK = lerp(1, 0.62, this.ads), tel = input.phone;
    this.telOn = !!tel;
    if (tel) {
      // The phone is the camera: the view follows it at once and the heavier gun is dragged along.
      const p0 = this.pitch; this.yaw += tel.yaw; this.pitch = clamp(this.pitch + tel.pitch, -1.15, 1.1); this.towY = (this.towY || 0) + tel.yaw; this.towP = (this.towP || 0) + this.pitch - p0;
      const k = 1 - Math.exp(-dt * 19), y = this.towY * k, p = this.towP * k; this.towY -= y; this.towP -= p; this.aimYaw += y; this.aimPitch = clamp(this.aimPitch + p, -1.25, 1.2);
      // Recoil slowly gives way to where the phone really points, so level stays level.
      if (tel.fresh) this.phone0 = tel.level - this.pitch; this.phone0 += input.lookY * adsK; const off = tel.level - this.phone0; this.phone0 += off - clamp(off, -1.15, 1.1); const back = (off - this.pitch) * (1 - Math.exp(-dt * 1.1)); this.aimPitch += back; this.pitch += back;
    } else this.towY = this.towP = 0;
    this.phRoll = damp(this.phRoll || 0, tel ? tel.roll : 0, tel ? 40 : 6, dt);
    this.aimYaw -= input.lookX * adsK; this.aimPitch = clamp(this.aimPitch - input.lookY * adsK, -1.25, 1.2);
    if (this.climb > 0) { const r = Math.min(this.climb, this.climb * dt * 5 + dt * 0.012); this.climb -= r; this.aimPitch -= r * 0.72; }
    const dzY = lerp(input.touch ? 0.09 : 0.17, 0.045, this.ads), dzP = lerp(input.touch ? 0.05 : 0.10, 0.03, this.ads);
    const eY = angDiff(this.aimYaw + this.towY, this.yaw), eP = this.aimPitch + this.towP - this.pitch, wantY = eY - clamp(eY, -dzY, dzY) + eY * 0.05, wantP = eP - clamp(eP, -dzP, dzP) + eP * 0.10;
    // A heavy critically-damped chase; the residue is what makes the gun lead the frame.
    this.camVY = damp(this.camVY || 0, wantY * 13.5, 24, dt); this.camVP = damp(this.camVP || 0, wantP * 12.5, 24, dt);
    this.yaw += this.camVY * dt; this.pitch = clamp(this.pitch + this.camVP * dt, -1.15, 1.1);
    const over = angDiff(this.aimYaw + this.towY, this.yaw); if (Math.abs(over) > 0.46) this.yaw += over - Math.sign(over) * 0.46; const overP = this.aimPitch + this.towP - this.pitch; if (Math.abs(overP) > 0.32) this.pitch += overP - Math.sign(overP) * 0.32;

    // --- stance and movement
    const mv = Math.min(1, Math.hypot(input.moveX, input.moveY)), canRun = input.sprint && input.moveY > 0.4 && !this.wantCrouch && !(this.act?.name === 'cuff'), fwd = (this.vF ||= V()).set(-Math.sin(this.yaw), 0, -Math.cos(this.yaw)), right = (this.vR ||= V()).set(-fwd.z, 0, fwd.x); // own vectors: fire() reuses the scratch ones
    if (input.sprint && this.wantCrouch && input.moveY > 0.4) this.wantCrouch = false;
    if (canRun && this.act?.reload && this.actT < this.act.dur * 0.8 && this.sprintT > 0.25) this.abort(); this.sprintT = canRun ? (this.sprintT || 0) + dt : 0;
    this.sprint = damp(this.sprint, canRun && this.speed > 1.4 ? 1 : 0, 7, dt); this.crouch = damp(this.crouch, this.wantCrouch ? 1 : 0, 6.5, dt);
    this.ads = damp(this.ads, input.aim && !this.act?.reload && this.sprint < 0.4 && this.ready < 0.6 ? 1 : 0, 9.5, dt);
    const vmax = (canRun ? 4.35 : lerp(input.walk ? 1.25 : 2.15, 1.25, this.ads)) * lerp(1, 0.55, this.crouch) * (input.moveY < -0.2 ? 0.78 : 1) * (this.health < 45 ? 0.82 : 1);
    t3.set(0, 0, 0).addScaledVector(fwd, input.moveY).addScaledVector(right, input.moveX); if (t3.lengthSq() > 1) t3.normalize(); t3.multiplyScalar(vmax);
    const px = this.vel.x, pz = this.vel.z, rate = mv > 0.05 ? (canRun ? 4.2 : 6.5) : 7.5; this.vel.x = damp(this.vel.x, t3.x, rate, dt); this.vel.z = damp(this.vel.z, t3.z, rate, dt);
    const ax = (this.vel.x - px) / Math.max(dt, 1e-3), az = (this.vel.z - pz) / Math.max(dt, 1e-3), aF = ax * fwd.x + az * fwd.z, aR = ax * right.x + az * right.z;
    const old = V().copy(this.pos), n = Math.max(1, Math.ceil(this.vel.length() * dt / 0.09)); for (let i = 0; i < n; i++) { this.pos.x += this.vel.x * dt / n; this.pos.z += this.vel.z * dt / n; this.world.resolve(this.pos, 0.27, 0.32, lerp(1.7, 1.05, this.crouch)); }
    for (const h of g.hostiles) if (!h.down) { const dx = this.pos.x - h.pos.x, dz = this.pos.z - h.pos.z, d = Math.hypot(dx, dz); if (d < 0.55 && d > 1e-4) { this.pos.x += dx / d * (0.55 - d); this.pos.z += dz / d * (0.55 - d); } }
    const real = Math.hypot(this.pos.x - old.x, this.pos.z - old.z) / Math.max(dt, 1e-3); if (real < this.vel.length() * 0.5) { this.vel.multiplyScalar(Math.exp(-dt * 10)); }
    this.speed = damp(this.speed, real, 14, dt); g.distance += real * dt;
    const vR = this.vel.x * right.x + this.vel.z * right.z;

    // --- lean: only as far as the wall allows
    let lt = input.lean; if (lt) { t3.copy(this.pos).addScaledVector(right, lt * 0.42); const b = t3.clone(); this.world.resolve(b, 0.17, 1.0, 1.6); if (b.distanceTo(t3) > 0.12) lt *= 0.35; } this.lean = damp(this.lean, lt, 7, dt);

    // --- footfalls
    const stepLen = lerp(lerp(0.66, 1.12, this.sprint), 0.5, this.crouch), before = this.stride; if (this.speed > 0.25) this.stride += this.speed * dt / stepLen; const ph = this.stride * Math.PI;
    if (Math.floor(this.stride) !== Math.floor(before)) {
      const s = Math.floor(this.stride) % 2 ? 1 : -1, F = clamp(this.speed / 2.2, 0.3, 2) * lerp(1, 0.55, this.crouch), hard = F * F;
      this.sp.y.kick(-0.30 * hard - 0.05); this.sp.p.kick(-0.34 * hard + rand(-0.12, 0.12) * F); this.sp.r.kick(s * 0.42 * F + rand(-0.2, 0.2) * F); this.sp.x.kick(s * 0.11 * F); this.sp.yw.kick(s * 0.24 * F); this.gs.y.kick(-0.24 * hard); this.gs.r.kick(s * 0.35 * F); this.gs.x.kick(s * 0.09 * F);
      a.play('step', { gain: 0.42 * F ** 0.8, wet: 0.35, rate: lerp(1, 0.9, this.sprint) }); if (this.speed > 1.6 && Math.random() < 0.5) a.play('cloth', { gain: 0.22 * F, wet: 0.05, rate: 1.2 }); if (Math.random() < 0.09) a.play('glass', { gain: 0.35 * F });
      g.noise(this.pos, canRun ? 10 : this.crouch > 0.5 ? 1.6 : input.walk ? 2.4 : 4.2, 'step'); if (canRun) { this.slip.r += rand(-0.010, 0.010) - s * 0.001; this.slip.p -= rand(0, 0.006); this.slip.y += rand(-0.006, 0.006); g.fx.scuff(this.pos); }
      this.slip.r = clamp(this.slip.r, -0.16, 0.16); this.slip.p = clamp(this.slip.p, -0.11, 0.05);
    }

    // --- body state
    this.exert = clamp(this.exert + (this.sprint > 0.5 ? dt * 0.13 : -dt * 0.055), 0, 1);
    const calm = this.sinceDanger > 5 ? 0.045 : 0.008; this.stress = clamp(this.stress - calm * lerp(1, 1.7, this.crouch) * dt, 0.06 + (100 - this.health) * 0.003, 1); this.hurt = damp(this.hurt, (100 - this.health) / 100 * 0.42, 0.9, dt);
    const load = clamp(Math.max(this.exert, this.stress * 0.75), 0, 1), bRate = lerp(0.24, 0.82, load), bPrev = this.breath; this.breath += bRate * dt; const bp = this.breath % 1, breathe = Math.sin(bp * Math.PI * 2) * lerp(0.35, 1.25, load);
    if (Math.floor(this.breath * 2) !== Math.floor(bPrev * 2) && load > 0.16) a.play('breath', { gain: clamp((load - 0.1) * 0.85, 0.03, 0.7), wet: 0.02, rate: lerp(0.9, 1.35, load) });

    // --- balance: x to the right, z backwards, metres the chest has drifted off the feet
    const B = this.bal; B.t += dt; { const late = clamp((B.t - 0.13) / 0.2, 0, 1); for (const ax of ['x', 'z']) { const v = 'v' + ax; B[v] += (B[ax] * lerp(8, -26, late) - B[v] * lerp(0.6, 5.2, late)) * dt; B[ax] = clamp(B[ax] + B[v] * dt, -0.34, 0.34); }
      if (B.n > 0 && B.t > 0.16 + B.last && Math.hypot(B.x, B.z) > 0.05) { B.n--; B.last = B.t + rand(0.02, 0.10); this.vel.addScaledVector(right, B.x * 5.5).addScaledVector(fwd, -B.z * 5.5); this.sp.y.kick(-0.55); this.sp.p.kick(rand(-0.7, 0.2)); this.sp.r.kick(rand(-0.9, 0.9)); this.gs.y.kick(-0.5); a.play('step', { gain: 0.9, wet: 0.3, rate: rand(0.8, 1) }); a.play('cloth', { gain: 0.6, wet: 0.1 }); } if (B.t > 1.6) B.last = 0; }
    this.actions(dt, input, load);
    // --- camera frame, before and after mount shake
    const T = g.time, sp = this.sp; for (const k in sp) sp[k].step(dt); for (const k in this.shk) this.shk[k].step(dt); this.recoil(dt);
    this.sway = lerp(1, 0.55, this.ads);
    const height = lerp(1.47, 0.90, this.crouch) - Math.abs(this.lean) * 0.06 - this.sprint * 0.04, bob = Math.sin(ph * 2) * 0.011 * clamp(this.speed / 2, 0, 1.6), sway = Math.sin(ph) * 0.013 * clamp(this.speed / 2, 0, 1.6);
    this.eye.copy(this.pos); this.eye.y = height + bob + breathe * 0.0035; this.eye.addScaledVector(right, this.lean * 0.36 + sway).addScaledVector(fwd, 0.06 + this.sprint * 0.05 - B.z * 0.75).addScaledVector(right, B.x * 0.75); this.eye.y -= Math.hypot(B.x, B.z) * 0.30;
    const base = q1.setFromEuler(E.set(this.pitch, this.yaw, -this.lean * (tel ? 0 : 0.16) + this.phRoll * 0.8, 'YXZ')), camQ = (this.camQ ||= Q()).copy(base), camM = (this.camM ||= new THREE.Matrix4()).compose(this.eye, camQ, YONE);
    this.tilt = damp(this.tilt || 0, clamp(-vR * 0.011 - aR * 0.0022, -0.05, 0.05), 6, dt); this.nod = damp(this.nod || 0, clamp(aF * 0.0035, -0.045, 0.045), 7, dt);
    if (this.lensFix) { this.slip.r = damp(this.slip.r, 0, 14, dt); this.slip.p = damp(this.slip.p, 0, 14, dt); this.slip.y = damp(this.slip.y, 0, 14, dt); } this.lensBusy = Math.max(0, this.lensBusy - dt * 2);
    if (this.act?.body) track(this.act.body, this.actT, this.bod); else for (let i = 0; i < 3; i++) this.bod[i] = damp(this.bod[i], 0, 7, dt); const co = this.camOff; if (this.act?.cam) track(this.act.cam, this.actT, co); else for (let i = 0; i < 6; i++) co[i] = damp(co[i], 0, 9, dt); if (this.wiping > 0) { this.wiping -= dt; g.pipe.smudge = damp(g.pipe.smudge, 0.04, 9, dt); }
    const tr = this.stress * 0.0022 + 0.0006, wob = this.lensBusy * 0.02;
    E.set(this.pitch + sp.p.x * 0.75 + this.shk.p.x + this.nod + breathe * 0.0036 + this.slip.p + noise1(T * 0.5, 1) * 0.006 + noise1(T * 9, 2) * tr + noise1(T * 14, 8) * wob - this.sprint * 0.05 + this.bod[0] + co[0] + B.z * 0.62, this.yaw + this.bod[1] + co[1] - B.x * 0.35 + sp.yw.x * 0.75 + this.slip.y + noise1(T * 0.42, 3) * 0.007 + noise1(T * 8, 4) * tr, -this.lean * (tel ? 0 : 0.21) + this.phRoll + sp.r.x * 0.75 + this.shk.r.x + this.tilt + this.slip.r + noise1(T * 0.37, 5) * 0.010 + sway * 0.55 + noise1(T * 12, 9) * wob + this.bod[2] + co[2] - B.x * 0.85, 'YXZ');
    this.cam.quaternion.setFromEuler(E); this.cam.position.copy(this.eye).add(t3.set(sp.x.x * 0.8 + co[3], sp.y.x * 0.8 + co[4], sp.z.x * 0.5 + this.shk.z.x + co[5]).applyQuaternion(camQ)); this.cam.updateMatrixWorld();
    this.poseGun(dt, T, load, breathe, ph, camM, camQ, fwd, right);
  }

  actions(dt, input, load) {
    const g = this.g;
    if (input.fire) { if (!this.fireHeld) this.fire(); this.fireHeld = true; } else this.fireHeld = false;
    if (this.dry > 0 && (this.dry -= dt) <= 0) this.reload();
    if (input.reload) this.reload(); if (input.check) this.check(); if (input.torch) this.setTorch(!this.torchState.on); if (input.crouch) { this.wantCrouch = !this.wantCrouch; g.audio.play('cloth', { gain: 0.5, wet: 0.1 }); }
    if (this.act) {
      this.actT += dt; const E0 = this.act.events; while (this.actE < E0.length && E0[this.actE].t <= this.actT) this.event(E0[this.actE++].name);
      if (this.act && this.actT >= this.act.dur) { this.act = null; this.idleT = 0; }
    } else if (!input.fire) { // things a body does by itself
      this.idleT += dt;
      if (this.string >= 5 && this.sinceShot > this.regripWait) { this.string = 0; this.regripWait = rand(0.3, 0.8); this.begin(H.regrip()); }
      else if (g.match?.phase === 'prep' && !this.habitDone) { if ((this.habitT -= dt) < 0) { this.habitDone = true; this.habit(true); } }
      else if ((this.habitT -= dt) < 0) { if (this.sinceDanger > 5 && this.idleT > 1.5 && this.ads < 0.1 && this.sprint < 0.1 && this.speed < 1.9 && this.ready < 0.3 && !g.match?.busy) this.habit(); else this.habitT = 1.2; }
      else if (Math.abs(this.slip.r) + Math.abs(this.slip.p) > 0.075 && this.sprint < 0.1 && this.sinceDanger > 3.5 && this.idleT > 1.2 && this.ads < 0.2) this.begin(H.fixCamera());
      else if (this.contact === true && this.sinceDanger > 4 && !this.calledIn) { this.calledIn = true; this.begin(H.radioCall(1.9)); g.say('You', 'Shots fired, shots fired. Halden Works, main building.', 3); g.later(3.4, () => { g.audio.play('radio', { gain: 0.8, wet: 0.03 }); g.say('Dispatch', 'Copy, shots fired. Units are eight minutes out.', 3.4); }); }
    }
  }

  /** Small things people do with their hands when nothing is happening. Pulling the trigger ends any of them at once. */
  habit(first) {
    this.habitT = rand(8, 17); const g = this.g, near = g.match?.mates(this).some((m) => m.pos.distanceTo(this.pos) < 9 && this.world.clear(this.eye, m.eye)), L = [['adjustCamera', first ? 4 : 2.6 + (Math.abs(this.slip.r) + Math.abs(this.slip.p)) * 30], ['wipeLens', 0.5 + g.pipe.smudge * 9 + g.fx.blood.dirty * 5], ['chamberCheck', this.chambered && this.magIn && !this.gun.locked ? 1.5 : 0], ['patPouch', 1.4], ['flexHand', 1.2], ['hitchVest', 1.6], ['signal', near ? 1.7 : 0]].filter(([n]) => n !== this.lastHabit); let r = Math.random() * L.reduce((s, x) => s + x[1], 0); const n = (L.find((x) => (r -= x[1]) < 0) || L[0])[0]; this.lastHabit = n; this.begin(H[n]()); if (Math.random() < 0.3) g.later(rand(0.2, 1.2), () => { if (!this.dead) g.audio.play('sniff', { gain: 0.45, wet: 0.05, rate: rand(0.9, 1.1) }); });
  }
  /** A short answer on the radio when a team-mate has said something and there is time for it. */
  copy() { if (this.act || this.dead || this.sinceDanger < 2 || this.ads > 0.1 || this.sprint > 0.1) return; this.begin(H.radioCall(0.55)); this.g.later(0.45, () => { if (!this.dead) this.g.say('You', pick(['Copy.', 'Roger.', 'Got it.', 'Moving.']), 1.3); }); }

  poseGun(dt, T, load, breathe, ph, camM, camQ, fwd, right) {
    const gs = this.gs, a = this.ads, s = this.sprint;
    // Wall proximity pulls the gun into a compressed ready.
    t1.set(-Math.sin(this.aimYaw) * Math.cos(this.aimPitch), Math.sin(this.aimPitch), -Math.cos(this.aimYaw) * Math.cos(this.aimPitch)); this.aimDir = (this.aimDir || V()).copy(t1);
    let block = 0; for (const d of [0.72, 0.55, 0.38]) if (!this.world.clear(this.eye, t2.copy(this.eye).addScaledVector(t1, d), 0.03)) block += 1 / 3; this.ready = damp(this.ready, block, 10, dt);
    // Inertia: the gun trails a turn, then catches up.
    const rY = angDiff(this.aimYaw, this.lastAY ?? this.aimYaw) / Math.max(dt, 1e-3), rP = (this.aimPitch - (this.lastAP ?? this.aimPitch)) / Math.max(dt, 1e-3); this.lastAY = this.aimYaw; this.lastAP = this.aimPitch;
    const k = lerp(1, 0.45, a); gs.yw.step(dt, clamp(-rY * 0.013, -0.11, 0.11) * k); gs.p.step(dt, clamp(-rP * 0.012, -0.08, 0.08) * k); gs.r.step(dt, clamp(rY * 0.016, -0.13, 0.13) * k - this.lean * 0.05); gs.x.step(dt, clamp(rY * 0.0035, -0.02, 0.02) * k); gs.y.step(dt, clamp(-rP * 0.003, -0.015, 0.015) * k); gs.z.step(dt);
    if (this.act) track(this.act.gun, this.actT, this.trk); else for (let i = 0; i < 6; i++) this.trk[i] = damp(this.trk[i], 0, 12, dt); const R = this.trk;
    this.one = damp(this.one, this.act && this.act.name !== 'regrip' && !this.act.stay ? 1 : 0, 10, dt);
    const w = clamp(this.speed / 2.1, 0, 1.7), sw = lerp(1.25, 0.72, a) * lerp(0.7, 1.7, load) * lerp(1, 0.75, this.crouch) * (1 + this.one * 0.9), trem = (0.0007 + 0.0022 * this.stress) * lerp(1, 0.8, a) * (1 + this.one);
    // Heartbeat shows in the sights as a small double tick.
    this.pulse = ((this.pulse || 0) + dt * lerp(1.15, 2.5, load)) % 1; const beat = (Math.exp(-(((this.pulse - 0.10) / 0.045) ** 2)) + 0.55 * Math.exp(-(((this.pulse - 0.32) / 0.055) ** 2))) * lerp(0.0007, 0.0034, load); const rc = this.rc;
    const H0 = POSE0.hip, A0 = POSE0.ads; let x = lerp(H0[0], A0[0], a), y = lerp(H0[1], A0[1], a), z = lerp(H0[2], A0[2], a), pi = 0, yw = lerp(0.02, 0, a), ro = lerp(0.05, 0, a);
    // sprint: gun comes in and down across the chest
    x = lerp(x, -0.02, s); y = lerp(y, -0.215, s); z = lerp(z, -0.30, s); pi = lerp(pi, -0.62, s); yw = lerp(yw, 0.62, s); ro = lerp(ro, 0.22, s);
    const c = smooth(this.ready); x = lerp(x, 0.03, c); y = lerp(y, -0.20, c); z = lerp(z, -0.235, c); pi = lerp(pi, 0.86, c); yw = lerp(yw, 0.12, c); ro = lerp(ro, 0.1, c);
    x += gs.x.x + R[0] + (Math.sin(ph) * 0.011 * w + noise1(T * 0.7, 11) * 0.0035 * sw) * lerp(1, 0.4, a) + Math.sin(ph) * 0.02 * s; y += gs.y.x * 0.6 + rc.y.x + R[1] + (-Math.abs(Math.sin(ph)) * 0.010 * w + breathe * 0.0022) * lerp(1, 0.4, a) + Math.abs(Math.sin(ph)) * 0.03 * s - this.lens0; z += gs.z.x + rc.z.x + R[2] + this.nod * 0.25;
    const slow = T * 0.62, fig = 0.0102 * sw; // a lazy, never-repeating figure of eight
    x -= this.bal.x * 0.35; z -= this.bal.z * 0.20; ro += this.bal.x * 1.1; pi += this.bal.z * 0.5; yw += this.bal.x * 0.5; // the arms lag behind a body that is going over
    pi += gs.p.x + rc.p.x + R[3] + (Math.sin(slow * 2.1 + noise1(T * 0.21, 17) * 2) * 0.6 + noise1(T * 0.83, 12)) * fig + breathe * 0.0036 * sw + beat + noise1(T * 10.5, 13) * trem + noise1(T * 17, 18) * trem * 0.5 + Math.cos(ph * 2) * 0.007 * w * sw;
    yw += gs.yw.x + rc.yw.x + R[4] + (Math.sin(slow * 1.05 + noise1(T * 0.17, 19) * 2) * 0.8 + noise1(T * 0.71, 14)) * fig + noise1(T * 9.3, 15) * trem + Math.sin(ph) * 0.009 * w * sw;
    ro += gs.r.x + rc.r.x + R[5] + noise1(T * 0.45, 16) * 0.014 * sw + Math.sin(ph) * 0.016 * w;
    // The gun swings about the shoulders with the free aim, a little less than it rotates.
    const fY = angDiff(this.aimYaw, this.yaw), fP = this.aimPitch - this.pitch, swing = lerp(0.72, 1, a), off = t2.set(x, y, z).applyEuler(E.set(fP * swing, fY * swing, 0, 'YXZ')), pos = (this.gunPos ||= V()).copy(off).applyMatrix4(camM);
    // Converge the bore on what the eye is looking at, then add the disturbance.
    const far = this.eye.clone().addScaledVector(this.aimDir, 14), dir = far.sub(pos).normalize(), yaw = Math.atan2(-dir.x, -dir.z), pit = Math.asin(clamp(dir.y, -1, 1)), gq = (this.gunQ ||= Q()).setFromEuler(E.set(pit, yaw, -this.lean * (this.telOn ? 0 : 0.13) + this.phRoll * 0.8, 'YXZ')).multiply(q2.setFromEuler(E.set(pi, yw, -ro, 'YXZ'))).multiply(GUN2CAM);
    this.gunRoot.matrix.compose(pos, gq, YONE); this.gunRoot.updateMatrixWorld(true); this.trig = Math.max(0, this.trig - dt * 8); this.gun.update(dt);
    // --- arms: shoulders sit behind and below the lens and follow the reach
    const M = this.gunRoot.matrixWorld, root = this.armsRoot, by = this.yaw + fY * 0.45; root.quaternion.setFromEuler(E.set(-(this.pitch * 0.55 + fP * 0.3) , by + Math.PI, this.lean * 0.1, 'YXZ'));
    root.position.copy(this.eye).add(t3.fromArray(POSE0.chest).add(t1.set(0, rc.push.x * 0.25, rc.push.x)).applyEuler(E.set(this.pitch * 0.55, by, 0, 'YXZ'))).sub(t3.set(0, 1.428, 0).applyQuaternion(root.quaternion)); root.updateMatrixWorld(true);
    let hand = null; if (this.act) { hand = H.sample(this.rig, this.act, this.actT, M, gq, camM, camQ, (this.hold ||= { p: V(), q: Q(), k: 1 })); this.lastPose = nearest(this.act, this.actT); } else if (!this.gripped) this.rig.fingers('L', CURL.L, THUMB.L); this.gripped = !this.act;
    // Bring the shoulders forward if either hand would overreach.
    const need = Math.max(this.reach('R', t3.copy(GRIP.R.p).applyMatrix4(M)), hand ? this.reach('L', hand.p) * 0.8 : this.reach('L', t3.copy(GRIP.L.p).applyMatrix4(M))); if (need > 0) { root.position.addScaledVector(this.aimDir, need); root.updateMatrixWorld(true); }
    this.finger = damp(this.finger ?? 0, a > 0.4 || this.sinceShot < 1.2 ? 1 : 0, 12, dt); const cur = CURL.R.map((r, i) => (i ? r : r.map((v, j) => lerp(INDEXED[j], TRIGGER[j] + this.trig * 9, this.finger)))); this.rig.fingers('R', cur, THUMB.R, lerp(SPLAY[0], SPLAY[1], this.finger));
    holdGun(this.rig, 'R', M, t3.fromArray(POSE0.elbow).applyQuaternion(camQ)); holdGun(this.rig, 'L', M, t3.set(-POSE0.elbow[0], POSE0.elbow[1], POSE0.elbow[2]).applyQuaternion(camQ), hand); root.updateMatrixWorld(true);
    if (this.heldMag.visible) { // the magazine is seated exactly when the hand reaches its `in` pose
      const h = this.rig.bones.L_Hand; if (!this.magLocal) { const o = H.resolve(this.rig, H.POSE.in, new THREE.Matrix4(), Q(), new THREE.Matrix4(), Q(), { p: V(), q: Q() }); this.magLocal = new THREE.Matrix4().compose(o.p, o.q, YONE).invert().multiply(this.magHome); }
      t1.setFromMatrixPosition(h.matrixWorld); this.heldMag.matrix.compose(t1, hand ? hand.q : h.getWorldQuaternion(q2), YONE).multiply(this.magLocal); this.heldMag.updateMatrixWorld(true);
    }
    if ((this.heat = Math.max(0, this.heat - dt * 0.09)) > 0.12 && this.sinceShot > 0.12 && Math.random() < dt * 16 * this.heat) this.g.fx.wisp(t1.copy(MUZZLE).applyMatrix4(M), this.heat);
    // --- torch rides the gun
    const t = this.torchState; t.pos.set(0.168, 0.0245, 0).applyMatrix4(M); t.dir.set(1, 0, 0).applyQuaternion(gq); this.torch.position.copy(t.pos); this.torch.target.position.copy(t.pos).addScaledVector(t.dir, 5); this.torch.target.updateMatrixWorld();
    this.probe.body.set(-this.aimDir.x * 0.8, -0.45, -this.aimDir.z * 0.8, 0.9); this.world.probeAt(this.eye, this.probe); const z2 = this.world.zoneAt(this.pos, this.zone); if (z2 !== this.zone) { this.zone = z2; for (const m of this.mats) this.world.setZone(m, z2); }
  }
  get lens0() { return 0; }
  reach(side, p) { const A = this.rig.arms[side]; A.U.getWorldPosition(t2); return Math.max(0, t2.distanceTo(p) - (A.a + A.b) * 0.965); }

  /** Nobody is holding the camera any more. It stays clipped to the body and ends up however the body does. */
  deathCam(dt) {
    this.deadT += dt; this.body.update(dt); this.body.cam.follow(this.body, dt, this.cam); this.hurt = damp(this.hurt, 0, 1.6, dt); this.sinceShot += dt;
    const t = this.torchState; if (t.on && this.lostGun) { this.lostGun.updateMatrixWorld(); t.pos.set(0.168, 0.0245, 0).applyMatrix4(this.lostGun.matrixWorld); t.dir.set(1, 0, 0).transformDirection(this.lostGun.matrixWorld); this.torch.position.copy(t.pos); this.torch.target.position.copy(t.pos).addScaledVector(t.dir, 5); this.torch.target.updateMatrixWorld(); } // the light on the dropped pistol keeps burning
  }
}
const YONE = V(1, 1, 1);
/** Where the pistol rests relative to the lens, and where the shoulders are behind it. */
export const POSE0 = { hip: [0.05, -0.150, -0.325], ads: [0, -0.097, -0.335], chest: [0, -0.235, 0.14], elbow: [0.75, -1, 0.1] };
const nearest = (act, t) => { let p = act.keys[0].pose; for (const k of act.keys) if (k.t <= t) p = k.pose; return p; };

/** Reflector pattern: hot centre, faint rings, soft spill. */
function cookie() {
  const n = 256, c = document.createElement('canvas'); c.width = c.height = n; const g = c.getContext('2d'), r = g.createRadialGradient(n / 2, n / 2, 0, n / 2, n / 2, n / 2);
  for (const [o, v] of [[0, 255], [0.16, 250], [0.24, 168], [0.30, 112], [0.36, 122], [0.42, 92], [0.62, 74], [0.80, 54], [0.92, 22], [1, 0]]) r.addColorStop(o, `rgb(${v},${v},${v})`); g.fillStyle = r; g.fillRect(0, 0, n, n);
  const t = new THREE.CanvasTexture(c); t.colorSpace = THREE.SRGBColorSpace; return t;
}
