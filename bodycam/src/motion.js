// The phone as the camera: turning it turns the view, tilting it tilts the picture.
import * as THREE from 'three';
import { angDiff, clamp } from './util.js';

const RAD = Math.PI / 180, E = new THREE.Euler(), qt = new THREE.Quaternion(), v = new THREE.Vector3(), Z = new THREE.Vector3(0, 0, 1);
/** The sensor frame has z towards the sky; the game has y. */
const TO_Y_UP = new THREE.Quaternion(-Math.SQRT1_2, 0, 0, Math.SQRT1_2);

/** Orientation of a camera looking out of the back of the phone, from the browser's three angles in degrees. */
export function phoneQuat(alpha, beta, gamma, screen, out) {
  out.setFromEuler(E.set(beta * RAD, alpha * RAD, -gamma * RAD, 'YXZ')).multiply(TO_Y_UP);
  return out.multiply(qt.setFromAxisAngle(Z, -screen * RAD));
}

export class Motion {
  constructor() {
    this.on = false; this.live = false; this.raw = new THREE.Quaternion(); this.q = new THREE.Quaternion(); this.fresh = true; this.yaw = 0; this.pitch = 0; this.roll = 0;
    this.listen = (e) => { if (e.alpha == null || e.beta == null || e.gamma == null) return; phoneQuat(e.alpha, e.beta, e.gamma, screen.orientation?.angle ?? +window.orientation ?? 0, this.raw); this.live = true; };
    // Inside a hosted page the viewer may have to allow motion first. Asked for early, because the answer can take a while.
    this.gate = null; try { window.claude?.use?.('permissions')?.then?.((p) => { this.gate = p; }, () => {}); } catch { /* not hosted */ }
  }

  /** Call from a tap: iPhones only show their question then. Resolves to true once the phone really reports its angle. */
  async start() {
    if (this.on && this.live) return true;
    try {
      const ask = window.DeviceOrientationEvent?.requestPermission; if (!window.DeviceOrientationEvent) return false;
      if (ask) { let ok = false; try { ok = (await ask.call(window.DeviceOrientationEvent)) === 'granted'; } catch { /* the page around this one may be blocking it */ } if (!ok && !(await this.host())) return false; } else if (this.gate && !(await this.host())) return false;
    } catch { return false; }
    this.on = true; this.fresh = true; this.live = false; removeEventListener('deviceorientation', this.listen); addEventListener('deviceorientation', this.listen);
    for (let i = 0; i < 12 && !this.live; i++) await new Promise((r) => setTimeout(r, 100));
    if (!this.live) this.stop(); return this.live;
  }
  async host() { if (!this.gate) return false; if ((await this.gate.state?.('motion')) === 'unavailable') return false; const r = await this.gate.request(['motion']); return r === true || r?.motion === 'granted' || r?.motion === true || r === 'granted'; }
  stop() { this.on = this.live = false; removeEventListener('deviceorientation', this.listen); }

  /** How far the phone turned since the last frame, plus its absolute tilt. Null while it is not in use. */
  poll(dt) {
    if (!this.on || !this.live) return null;
    if (this.fresh) this.q.copy(this.raw); else { const off = this.q.angleTo(this.raw); this.q.slerp(this.raw, 1 - Math.exp(-dt * (14 + off * 900))); } // a still hand is smoothed, a quick turn is not
    v.set(0, 0, -1).applyQuaternion(this.q); const flat = Math.hypot(v.x, v.z), pitch = Math.asin(clamp(v.y, -1, 1)), yaw = flat > 0.18 ? Math.atan2(-v.x, -v.z) : this.yaw; // straight up or down has no heading
    v.set(1, 0, 0).applyQuaternion(this.q); const side = v.y; v.set(0, 1, 0).applyQuaternion(this.q); const roll = flat > 0.18 ? Math.atan2(side, v.y) : this.roll;
    const o = { yaw: this.fresh ? 0 : angDiff(yaw, this.yaw), pitch: this.fresh ? 0 : pitch - this.pitch, level: pitch, roll: clamp(roll, -0.7, 0.7), fresh: this.fresh }; this.yaw = yaw; this.pitch = pitch; this.roll = roll; this.fresh = false; return o;
  }
}
