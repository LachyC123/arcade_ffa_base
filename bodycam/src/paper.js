// Loose job cards on the floor. A draught through the broken wall shifts them, a sprinting man drags them along,
// and a shot fired close to the ground makes them jump. Most of the time they just lie there.
import * as THREE from 'three';
import { clamp, rand } from './util.js';

const V = (x = 0, y = 0, z = 0) => new THREE.Vector3(x, y, z), tv = V(), tq = new THREE.Quaternion(), up = V(0, 1, 0), e = new THREE.Euler();
// east, north: places where nothing else stands
const LIE = [[6.4, 12.4], [6.2, 20.8], [14.6, 8.8], [16.9, 21.4], [20.6, 15.2], [9.4, 29.4], [16.8, 30.4], [17.4, 38.4]];

function sheet() {
  const c = document.createElement('canvas'); c.width = 256; c.height = 362; const g = c.getContext('2d'); g.fillStyle = '#c9c0a8'; g.fillRect(0, 0, 256, 362);
  g.fillStyle = '#3d3a36'; g.font = '700 17px sans-serif'; g.fillText('HALDEN WORKS', 18, 32); g.font = '11px sans-serif'; g.fillText('JOB CARD', 18, 48); g.strokeStyle = 'rgba(60,56,50,.65)'; g.lineWidth = 1;
  for (let y = 62; y < 330; y += 19) { g.beginPath(); g.moveTo(18, y); g.lineTo(238, y); g.stroke(); if (Math.random() < 0.6) { g.strokeStyle = 'rgba(38,48,86,.7)'; g.beginPath(); let x = 24; g.moveTo(x, y - 5); while (x < rand(90, 225)) { x += rand(2, 6); g.lineTo(x, y - 5 + rand(-4, 3)); } g.stroke(); g.strokeStyle = 'rgba(60,56,50,.65)'; } }
  for (const x of [18, 92, 166, 238]) { g.beginPath(); g.moveTo(x, 62); g.lineTo(x, 328); g.stroke(); }
  for (let i = 0; i < 26; i++) { const x = rand(256), y = rand(362), r = rand(12, 74), d = g.createRadialGradient(x, y, r * 0.2, x, y, r); d.addColorStop(0, `rgba(84,64,38,${rand(0.05, 0.2)})`); d.addColorStop(0.85, `rgba(84,64,38,${rand(0.05, 0.22)})`); d.addColorStop(1, 'rgba(84,64,38,0)'); g.fillStyle = d; g.fillRect(0, 0, 256, 362); }
  const t = new THREE.CanvasTexture(c); t.colorSpace = THREE.SRGBColorSpace; t.anisotropy = 4; return t;
}

export class Papers {
  constructor(world, count = 8) {
    this.world = world; this.t = rand(100); const map = sheet();
    this.list = LIE.slice(0, count).map(([x, n], i) => {
      const g = new THREE.PlaneGeometry(0.21, 0.297, 5, 6).rotateX(-Math.PI / 2), P = g.attributes.position, a = rand(0.004, 0.02), b = rand(0.003, 0.016), f = rand(6.28), k = rand(-0.4, 0.4);
      for (let j = 0; j < P.count; j++) { const u = P.getX(j), w = P.getZ(j), s = u * Math.cos(k) + w * Math.sin(k); P.setY(j, 0.003 + a * (0.5 + 0.5 * Math.sin(s * 26 + f)) + b * (w / 0.148) ** 2 * (i % 2 ? 1 : w > 0 ? 1.8 : 0.1)); }
      g.computeVertexNormals(); const probe = Array.from({ length: 6 }, () => V()), m = world.dynamic(new THREE.MeshStandardMaterial({ map, roughness: 0.94, side: THREE.DoubleSide }), probe), o = new THREE.Mesh(g, m); o.castShadow = o.receiveShadow = true;
      o.position.set(x, 0.002, -n); o.rotation.y = rand(6.28); world.scene.add(o); const s = { o, m, probe, home: o.position.clone(), v: V(), w: V(), q: new THREE.Quaternion(), down: true, yaw: o.rotation.y, k: rand(6.28), age: 0 }; this.light(s); return s;
    });
  }

  light(s) { this.world.probeAt(tv.copy(s.o.position).setY(0.3), s.probe); this.world.setZone(s.m, this.world.zoneAt(s.o.position)); }

  /** Moving air: from a muzzle, or from somebody running past. */
  push(from, reach, speed) {
    for (const s of this.list) { const d = tv.subVectors(s.o.position, from), l = d.length(); if (l > reach) continue; const k = speed * (1 - l / reach); s.v.x += d.x / (l + 0.2) * k; s.v.z += d.z / (l + 0.2) * k; s.v.y += k * rand(0.35, 0.8); this.lift(s, k); }
  }
  lift(s, k) { if (s.down) s.age = 0; s.down = false; s.w.set(rand(-1, 1), rand(-0.6, 0.6), rand(-1, 1)).multiplyScalar(2 + k * 2.2); }

  update(dt, movers) {
    this.t += dt; const t = this.t, gust = Math.max(0, Math.sin(t * 0.31) * Math.sin(t * 0.127 + 1.3) * 1.5 - 0.72) * (0.7 + 0.3 * Math.sin(t * 3.7));
    for (const m of movers) { const v = m.vel, sp = v ? Math.hypot(v.x, v.z) : 0; if (sp > 2.6) for (const s of this.list) if (s.down) { const dx = s.o.position.x - m.pos.x, dz = s.o.position.z - m.pos.z; if (dx * dx + dz * dz < 0.36) { s.v.set(v.x * rand(0.25, 0.5), rand(0.25, 0.7), v.z * rand(0.25, 0.5)); this.lift(s, sp * 0.3); } } }
    for (const s of this.list) {
      const o = s.o, p = o.position;
      if (s.down) {
        if (gust > 0.12 && Math.random() < dt * 1.6 * gust) { const a = Math.atan2(s.home.z - p.z, s.home.x - p.x), far = clamp(p.distanceTo(s.home) / 2.5, 0, 1), th = far > 0.5 ? a + rand(-0.6, 0.6) : rand(6.28); s.v.set(Math.cos(th), 0, Math.sin(th)).multiplyScalar(rand(0.3, 0.9)); s.v.y = Math.random() < 0.4 ? rand(0.3, 0.6) : 0.05; this.lift(s, s.v.y); }
        continue;
      }
      // A sheet falls slowly, slips sideways as it tilts and never lands where you expect.
      s.age += dt; s.v.y = Math.max(s.v.y - 9.8 * dt * (s.v.y > 0 ? 0.22 : 0.35), -0.85); const dr = Math.exp(-dt * 2.4); s.v.x *= dr; s.v.z *= dr; tv.copy(up).applyQuaternion(o.quaternion); s.v.x += tv.x * 2.4 * dt; s.v.z += tv.z * 2.4 * dt; p.addScaledVector(s.v, dt);
      const a = s.w.length(); if (a > 0.01) o.quaternion.premultiply(tq.setFromAxisAngle(tv.copy(s.w).divideScalar(a), a * dt)); s.w.multiplyScalar(Math.exp(-dt * 1.6)); s.w.x += Math.sin(t * 9 + s.k) * 14 * dt; s.w.z += Math.cos(t * 7.6 + s.k) * 14 * dt;
      if (p.y < 0.03 && s.v.y <= 0) { // flat again: slide to a stop
        p.y = Math.max(0.002, p.y - dt * 0.4); s.v.y = 0; const fr = Math.exp(-dt * 7); s.v.x *= fr; s.v.z *= fr; e.setFromQuaternion(o.quaternion, 'YXZ'); tq.setFromAxisAngle(up, e.y); o.quaternion.slerp(tq, 1 - Math.exp(-dt * 14)); s.w.multiplyScalar(fr);
        if (Math.hypot(s.v.x, s.v.z) < 0.03 && o.quaternion.angleTo(tq) < 0.03) { o.quaternion.copy(tq); p.y = 0.002; s.down = true; s.v.set(0, 0, 0); this.light(s); }
      }
      this.world.resolve(p, 0.16, 0, 0.3);
    }
  }
}
