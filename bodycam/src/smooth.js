// Rounds off low-poly skinned meshes that are seen from very close: every edge
// gets a midpoint lifted onto the curved surface its normals describe (PN triangles).
import * as THREE from 'three';

const V = () => new THREE.Vector3(), a = V(), b = V(), na = V(), nb = V(), e = V(), n = V(), h = V();

export function roundOff(geo, levels = 1) {
  const A = geo.attributes, idx = geo.index, has = (k) => !!A[k];
  let P = [], N = [], U = [], C = [], J = [], W = [], I = [];
  for (let i = 0; i < A.position.count; i++) {
    P.push([A.position.getX(i), A.position.getY(i), A.position.getZ(i)]); N.push([A.normal.getX(i), A.normal.getY(i), A.normal.getZ(i)]); if (has('uv')) U.push([A.uv.getX(i), A.uv.getY(i)]); if (has('color')) C.push([A.color.getX(i), A.color.getY(i), A.color.getZ(i)]);
    J.push([A.skinIndex.getX(i), A.skinIndex.getY(i), A.skinIndex.getZ(i), A.skinIndex.getW(i)]); W.push([A.skinWeight.getX(i), A.skinWeight.getY(i), A.skinWeight.getZ(i), A.skinWeight.getW(i)]);
  }
  for (let i = 0, c = idx ? idx.count : A.position.count; i < c; i++) I.push(idx ? idx.getX(i) : i);
  // Vertices split by a texture seam must agree on their normal or the surface cracks open.
  const groups = new Map(); P.forEach((p, i) => { const k = p.map((v) => Math.round(v * 2e4)).join(); (groups.get(k) || groups.set(k, []).get(k)).push(i); });
  for (const g of groups.values()) if (g.length > 1) { n.set(0, 0, 0); for (const i of g) n.add(a.fromArray(N[i])); if (n.lengthSq() > 1e-6) { n.normalize(); for (const i of g) N[i] = n.toArray(); } }
  for (let l = 0; l < levels; l++) {
    const mid = new Map(), out = [];
    const split = (i, j) => {
      const key = i < j ? i * 1048576 + j : j * 1048576 + i; let m = mid.get(key); if (m !== undefined) return m;
      a.fromArray(P[i]); b.fromArray(P[j]); na.fromArray(N[i]); nb.fromArray(N[j]); e.subVectors(b, a); m = P.length; mid.set(key, m);
      const da = e.dot(na), db = -e.dot(nb); P.push([0, 1, 2].map((k) => (a.getComponent(k) + b.getComponent(k)) / 2 - (da * na.getComponent(k) + db * nb.getComponent(k)) / 8));
      h.addVectors(na, nb); const v = 2 * e.dot(h) / Math.max(1e-12, e.lengthSq()); h.addScaledVector(e, -v); if (h.lengthSq() < 1e-6) h.addVectors(na, nb); N.push(n.addVectors(na, nb).multiplyScalar(0.25).addScaledVector(h.normalize(), 0.5).normalize().toArray());
      if (U.length) U.push([(U[i][0] + U[j][0]) / 2, (U[i][1] + U[j][1]) / 2]); if (C.length) C.push(C[i].map((x, k) => (x + C[j][k]) / 2));
      const w = new Map(); for (const q of [i, j]) for (let k = 0; k < 4; k++) if (W[q][k] > 0) w.set(J[q][k], (w.get(J[q][k]) || 0) + W[q][k]);
      const top = [...w].sort((x, y) => y[1] - x[1]).slice(0, 4), s = top.reduce((x, y) => x + y[1], 0); while (top.length < 4) top.push([0, 0]); J.push(top.map((x) => x[0])); W.push(top.map((x) => x[1] / s)); return m;
    };
    for (let i = 0; i < I.length; i += 3) { const x = I[i], y = I[i + 1], z = I[i + 2], xy = split(x, y), yz = split(y, z), zx = split(z, x); out.push(x, xy, zx, xy, y, yz, zx, yz, z, xy, yz, zx); }
    I = out;
  }
  const g = new THREE.BufferGeometry(), F = (d, s) => new THREE.BufferAttribute(new Float32Array(d.flat()), s);
  g.setAttribute('position', F(P, 3)); g.setAttribute('normal', F(N, 3)); if (U.length) g.setAttribute('uv', F(U, 2)); if (C.length) g.setAttribute('color', F(C, 3)); g.setAttribute('skinIndex', new THREE.BufferAttribute(new Uint16Array(J.flat()), 4)); g.setAttribute('skinWeight', F(W, 4)); g.setIndex(I); return g;
}
