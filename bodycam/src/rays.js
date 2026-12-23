// Every solid triangle of the building in one tree, so a bullet, a droplet or a
// probe of a wall finds what it hits in microseconds instead of milliseconds.
import * as THREE from 'three';

const LEAF = 4, stack = new Int32Array(96), v = new THREE.Vector3();

export class Rays {
  constructor(meshes) {
    let n = 0; const parts = meshes.map((m) => { m.updateMatrixWorld(true); const g = m.geometry, L = m.userData.lod?.[Math.min(1, m.userData.lod.length - 1)], s = L ? L[0] : 0, c = L ? L[1] : (g.index || g.attributes.position).count; n += c / 3; return [m, g, s, c]; });
    const T = new Float32Array(n * 9), C = new Float32Array(n * 3), own = new Uint16Array(n); let k = 0; this.meshes = meshes;
    parts.forEach(([m, g, s, c], id) => {
      const P = g.attributes.position, ix = g.index, W = new Float32Array(P.count * 3); for (let i = 0; i < P.count; i++) v.fromBufferAttribute(P, i).applyMatrix4(m.matrixWorld).toArray(W, i * 3);
      for (let i = s; i < s + c; i += 3, k++) { own[k] = id; for (let q = 0; q < 3; q++) { const a = (ix ? ix.getX(i + q) : i + q) * 3; for (let x = 0; x < 3; x++) { T[k * 9 + q * 3 + x] = W[a + x]; C[k * 3 + x] += W[a + x] / 3; } } }
    });
    const ids = new Uint32Array(n).map((_, i) => i), box = [], info = [];
    const build = (s, e) => {
      const at = info.length / 2, b = [1e9, 1e9, 1e9, -1e9, -1e9, -1e9], cb = [1e9, 1e9, 1e9, -1e9, -1e9, -1e9]; info.push(0, 0);
      for (let i = s; i < e; i++) { const t = ids[i]; for (let x = 0; x < 3; x++) { for (let q = 0; q < 3; q++) { const y = T[t * 9 + q * 3 + x]; if (y < b[x]) b[x] = y; if (y > b[x + 3]) b[x + 3] = y; } const y = C[t * 3 + x]; if (y < cb[x]) cb[x] = y; if (y > cb[x + 3]) cb[x + 3] = y; } }
      for (const y of b) box.push(y); if (e - s <= LEAF) { info[at * 2] = s; info[at * 2 + 1] = s - e; return at; }
      const ex = [cb[3] - cb[0], cb[4] - cb[1], cb[5] - cb[2]], ax = ex[0] > ex[1] ? (ex[0] > ex[2] ? 0 : 2) : ex[1] > ex[2] ? 1 : 2, mid = (cb[ax] + cb[ax + 3]) / 2; let i = s, j = e - 1;
      while (i <= j) { if (C[ids[i] * 3 + ax] < mid) i++; else { const t = ids[i]; ids[i] = ids[j]; ids[j--] = t; } } if (i === s || i === e) i = (s + e) >> 1;
      build(s, i); info[at * 2] = build(i, e); info[at * 2 + 1] = ax; return at;
    };
    build(0, n); this.box = new Float32Array(box); this.info = new Int32Array(info); this.T = new Float32Array(n * 9); this.own = new Uint16Array(n); ids.forEach((t, i) => { this.T.set(T.subarray(t * 9, t * 9 + 9), i * 9); this.own[i] = own[t]; }); this.count = n;
  }
  /** Nearest surface along a ray: { point, distance, normal, object } or null. The normal faces the ray. */
  cast(o, d, far = 80) {
    const { box: B, info: I, T } = this, ox = o.x, oy = o.y, oz = o.z, dx = d.x, dy = d.y, dz = d.z, ix = 1 / (dx || 1e-12), iy = 1 / (dy || 1e-12), iz = 1 / (dz || 1e-12); let best = far, hit = -1, sp = 0; stack[sp++] = 0;
    while (sp) {
      const n = stack[--sp], b = n * 6; let t0 = 0, t1 = best, a = (B[b] - ox) * ix, c = (B[b + 3] - ox) * ix, s; if (a > c) { s = a; a = c; c = s; } if (a > t0) t0 = a; if (c < t1) t1 = c; if (t0 > t1) continue;
      a = (B[b + 1] - oy) * iy; c = (B[b + 4] - oy) * iy; if (a > c) { s = a; a = c; c = s; } if (a > t0) t0 = a; if (c < t1) t1 = c; if (t0 > t1) continue; a = (B[b + 2] - oz) * iz; c = (B[b + 5] - oz) * iz; if (a > c) { s = a; a = c; c = s; } if (a > t0) t0 = a; if (c < t1) t1 = c; if (t0 > t1) continue;
      const q = I[n * 2 + 1]; if (q >= 0) { const r = I[n * 2]; if ((q === 0 ? dx : q === 1 ? dy : dz) >= 0) { stack[sp++] = r; stack[sp++] = n + 1; } else { stack[sp++] = n + 1; stack[sp++] = r; } continue; }
      for (let i = I[n * 2], e = i - q; i < e; i++) {
        const k = i * 9, ax = T[k], ay = T[k + 1], az = T[k + 2], e1x = T[k + 3] - ax, e1y = T[k + 4] - ay, e1z = T[k + 5] - az, e2x = T[k + 6] - ax, e2y = T[k + 7] - ay, e2z = T[k + 8] - az, px = dy * e2z - dz * e2y, py = dz * e2x - dx * e2z, pz = dx * e2y - dy * e2x, det = e1x * px + e1y * py + e1z * pz; if (det > -1e-12 && det < 1e-12) continue;
        const f = 1 / det, tx = ox - ax, ty = oy - ay, tz = oz - az, u = (tx * px + ty * py + tz * pz) * f; if (u < 0 || u > 1) continue; const qx = ty * e1z - tz * e1y, qy = tz * e1x - tx * e1z, qz = tx * e1y - ty * e1x, w = (dx * qx + dy * qy + dz * qz) * f; if (w < 0 || u + w > 1) continue; const t = (e2x * qx + e2y * qy + e2z * qz) * f; if (t > 1e-5 && t < best) { best = t; hit = i; }
      }
    }
    if (hit < 0) return null; const k = hit * 9, N = new THREE.Vector3(T[k + 3] - T[k], T[k + 4] - T[k + 1], T[k + 5] - T[k + 2]).cross(v.set(T[k + 6] - T[k], T[k + 7] - T[k + 1], T[k + 8] - T[k + 2])).normalize(); if (N.dot(d) > 0) N.negate();
    return { distance: best, point: new THREE.Vector3(ox + dx * best, oy + dy * best, oz + dz * best), normal: N, object: this.meshes[this.own[hit]] };
  }
}
