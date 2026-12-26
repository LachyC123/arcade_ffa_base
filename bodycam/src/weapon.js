// The pistol: model parts, slide/hammer/trigger motion, and how hands hold it.
// Gun space: +X muzzle, +Y up, +Z right-hand side.
import * as THREE from 'three';
import { basis } from './ik.js';

export const MUZZLE = new THREE.Vector3(0.172, 0.0665, 0);
export const EJECT = new THREE.Vector3(0.020, 0.078, -0.006); // out of the open top and, unlike almost every other pistol, to the left
export const OPEN = 0.011, SHUT = 0.031; const TRAVEL = 0.041;
const V = (x, y, z) => new THREE.Vector3(x, y, z);

// Wrist position, knuckle direction and index-side direction, all in gun space.
export const GRIP = {
  R: { p: V(-0.067, 0.024, 0.027), f: V(0.93, -0.26, -0.13), s: V(0.27, 0.96, 0.05) },
  L: { p: V(-0.047, -0.025, -0.050), f: V(0.84, -0.16, 0.36), s: V(0.24, 0.95, -0.14) },
};
// First entry of R is the trigger finger lying straight along the frame.
export const CURL = {
  R: [[-7, 6, 5], [60, 88, 52], [64, 90, 54], [66, 92, 56]],
  L: [[52, 74, 38], [56, 78, 42], [60, 80, 44], [62, 82, 46]],
};
export const ON_TRIGGER = [14, 62, 30], SPLAY = [20, 15]; // splay: along the frame, on the trigger
export const THUMB = {
  R: [[0.62, 0.30, 0.72], [0.93, 0.10, 0.36], [0.99, -0.06, 0.12]],
  L: [[0.74, 0.62, 0.10], [0.96, 0.26, 0.02], [0.99, 0.10, 0.08]],
};

// Your own hands have their own bones, so their own hold: solved so that the pad of the finger lies on the trigger,
// the web sits high behind the slide and the wrist stays nearly straight.
export const OWN = {
  GRIP: { R: { p: V(-0.0744, 0.0168, 0.0327), f: V(0.995, -0.096, 0.006), s: V(0.096, 0.994, -0.045) }, L: { p: V(-0.043, -0.021, -0.054), f: V(0.964, -0.077, 0.256), s: V(0.121, 0.98, -0.159) } },
  CURL: { R: [[-4, 10, 8], ...CURL.R.slice(1)], L: CURL.L }, THUMB, TRIGGER: [0, 95, 50], SPLAY: [12, 5],
};

export function makePistol(gltf, variant, dress) {
  const root = new THREE.Group(), parts = {};
  const pick = { body: `pistol_${variant}`, slide: `slide_${variant}`, hammer: `hammer_${variant}`, trigger: `trigger_${variant}`, mag: variant === 'a' ? 'magazine_loaded' : 'magazine_empty', round: 'bullet' };
  const dy = variant === 'b' ? 0.15 : 0;
  for (const [k, n] of Object.entries(pick)) {
    const src = gltf.scene.getObjectByName('service_pistol_' + n);
    if (!src) continue;
    const o = src.clone(true);
    o.traverse((m) => { if (m.isMesh) { m.material = dress(m.material); m.material.color.multiplyScalar(0.7); m.castShadow = true; m.receiveShadow = true; m.frustumCulled = false; } });
    o.position.y -= dy;
    if (k === 'mag') o.position.x += 0.1;
    parts[k] = o; o.userData.home = o.position.clone(); o.userData.rot = o.quaternion.clone();
    if (k !== 'round') root.add(o);
  }
  return new Pistol(root, parts);
}

const CAUGHT = 0.40; // how far open an empty case holds the slide when it is trapped there
class Pistol {
  constructor(root, parts) { this.root = root; this.parts = parts; this.slide = 0; this.slideV = 0; this.locked = false; this.trig = 0; }
  fire(last, jam) { this.cyc = 0; this.locked = last; this.trig = 1; this.jammed = !!jam; }
  release() { this.locked = false; }
  update(dt) {
    // A locked-breech 9 mm throws its slide back in about 11 ms and the spring takes about 20 ms to shut it.
    // At thirty pictures a second most shots show it once, half open, or not at all.
    if (this.cyc >= 0) { this.cyc += dt; const t = this.cyc; if (t < OPEN) this.slide = 1 - (1 - t / OPEN) ** 1.5; else if (this.locked) { this.slide = 0.92; this.cyc = -1; } else if (t < SHUT) { this.slide = 1 - ((t - OPEN) / (SHUT - OPEN)) ** 1.3; if (this.jammed && this.slide < CAUGHT) { this.slide = CAUGHT; this.cyc = -1; } } else if (t < SHUT + 0.012) this.slide = 0.045 * Math.sin((t - SHUT) / 0.012 * Math.PI); else { this.slide = 0; this.cyc = -1; } }
    else { const goal = this.locked ? 0.92 : this.held || (this.jammed ? CAUGHT : 0); this.slide += (goal - this.slide) * (1 - Math.exp(-dt * 90)); }
    this.trig = Math.max(0, this.trig - dt * 9);
    const { slide, hammer, trigger } = this.parts;
    if (slide) slide.position.x = slide.userData.home.x - TRAVEL * this.slide;
    if (hammer) hammer.quaternion.copy(hammer.userData.rot).multiply(tq.setFromAxisAngle(zAxis, 0.9 * Math.min(1, this.slide * 2)));
    if (trigger) trigger.quaternion.copy(trigger.userData.rot).multiply(tq.setFromAxisAngle(zAxis, -0.35 * this.trig));
  }
}
const tq = new THREE.Quaternion(), zAxis = V(0, 0, 1);

const gq = new THREE.Quaternion(), hq = new THREE.Quaternion(), hp = new THREE.Vector3(), f = new THREE.Vector3(), s = new THREE.Vector3(), pole = new THREE.Vector3();
/** Pull one hand of `rig` onto the gun. blend target lets reloads move the left hand away. */
export function holdGun(rig, side, gunMatrix, poleWorld, override, grips = GRIP) {
  const g = grips[side];
  gq.setFromRotationMatrix(gunMatrix);
  hp.copy(g.p).applyMatrix4(gunMatrix);
  f.copy(g.f).applyQuaternion(gq); s.copy(g.s).applyQuaternion(gq);
  rig.handQuat(side, f, s, hq);
  if (override && override.k > 0) { hp.lerp(override.p, override.k); hq.slerp(override.q, override.k); }
  rig.solve(side, hp, hq, pole.copy(poleWorld));
}
export { basis };
