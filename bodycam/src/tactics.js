// What somebody who has been trained does with a building: finds things to stand
// behind, works out a way round that the other one cannot see, and never walks
// round a corner faster than the gun in front of them.
import * as THREE from 'three';
import { rand } from './util.js';

const A = new THREE.Vector3(), B = new THREE.Vector3();
const flat = (a, b) => Math.hypot(a.x - b.x, a.z - b.z);

/** Extra cost of a square metre of floor when `eyes` might be watching it. */
export function watched(w, eyes) {
  const memo = new Map();
  return (x, z) => {
    const i = Math.round(x / 1.4) * 1.4, j = Math.round(z / 1.4) * 1.4, k = Math.round(i * 10) * 8192 + Math.round(j * 10); let v = memo.get(k); if (v !== undefined) return v; v = 0;
    A.set(i, 1.3, j); for (const e of eyes) { const d = A.distanceTo(e); if (d < 4) v += 6; if (d < 40 && w.clear(A, e)) v += 3.2; } memo.set(k, v); return v;
  };
}

/** How much of a path those eyes can see, 0..1, and how long it is. */
export function exposure(w, path, eyes) {
  let L = 0, seen = 0, n = 0;
  for (let i = 1; i < path.length; i++) { const a = path[i - 1], b = path[i], l = flat(a, b), s = Math.max(1, Math.round(l / 1.2)); L += l; for (let k = 0; k < s; k++) { n++; A.lerpVectors(a, b, (k + 0.5) / s).setY(1.4); if (eyes.some((e) => w.clear(A, e))) seen++; } }
  return [n ? seen / n : 0, L];
}

/**
 * Somewhere to fight from. Crouched there nobody in `eyes` sees you, and there is a way to shoot back:
 * standing up (low), or stepping out to `q`. Null if the room offers nothing.
 */
export function coverSpot(w, me, eyes, { r = 7, mates = [], old = null, tries = 30 } = {}) {
  const T = eyes[0], P = new THREE.Vector3(); let best = null, bs = 1e9;
  for (let i = 0; i < tries; i++) {
    const an = rand(6.283), d = r * Math.sqrt(Math.random()); P.set(me.x + Math.cos(an) * d, 1.0, me.z + Math.sin(an) * d);
    if (!w.walkable(P.x, P.z) || eyes.some((e) => w.clear(P, e))) continue;
    const far = flat(P, T); let s = d * 0.9 + (far < 4.5 ? 8 : 0) + Math.max(0, far - 24) * 0.4;
    for (const m of mates) if (flat(m.pos, P) < 1.6) s += 6; if (old && flat(old, P) < 1.5) s += 4; if (s > bs) continue;
    P.y = 1.56; const low = w.clear(P, T); let q = null, side = 0;
    if (!low) { // round the edge: which side opens first?
      const ux = (T.x - P.x) / far, uz = (T.z - P.z) / far; out: for (const k of [0.45, 0.75, 1.05]) for (const g of Math.random() < 0.5 ? [1, -1] : [-1, 1]) { A.set(P.x + uz * k * g, 1.5, P.z - ux * k * g); if (w.walkable(A.x, A.z) && w.clear(A, T)) { q = A.clone().setY(0); side = g; break out; } }
      s += q ? 0.5 : 9;
    }
    if (s < bs) { bs = s; best = { p: P.clone().setY(0), q, side, low, cost: s }; }
  }
  return best;
}

/** A place to come at `p` from the side: open to it, well away from the line `from` is holding. */
export function wayRound(w, me, p, from) {
  const eye = B.copy(p).setY(1.5).clone(), h = Math.atan2(from.x - p.x, from.z - p.z), list = [];
  for (let i = 0; i < 40; i++) {
    const an = rand(6.283), d = rand(3.5, 10), x = p.x + Math.sin(an) * d, z = p.z + Math.cos(an) * d; if (!w.walkable(x, z)) continue;
    const off = Math.abs(Math.atan2(Math.sin(an - h), Math.cos(an - h))); if (off < 0.95 || !w.clear(A.set(x, 1.5, z), eye)) continue; list.push({ q: new THREE.Vector3(x, 0, z), s: Math.hypot(x - me.x, z - me.z) - off * 3 });
  }
  // One route a go: working it out takes a few milliseconds, and there is always a next time.
  list.sort((a, b) => a.s - b.s); const cost = watched(w, [eye]), o = list[(Math.random() ** 2 * list.length) | 0]; if (!o) return null;
  const path = w.path(me, o.q, cost); if (!path || path.length < 2) return null; const [seen, L] = exposure(w, path, [eye]); return L > 42 || seen > 0.55 ? null : { p: o.q, path, seen, L };
}

/** A spot with something solid at its back or side, but a view of what matters. */
export function post(w, c, ring, see) {
  let best = null, bs = -1e9; for (let i = 0; i < 34; i++) {
    const an = rand(6.283), d = rand(ring[0], ring[1]); A.set(c.x + Math.cos(an) * d, 1.0, c.z + Math.sin(an) * d); if (!w.walkable(A.x, A.z)) continue; const p = A.clone().setY(0);
    A.y = 1.5; if (!w.clear(A, B.copy(c).setY(0.7))) continue; let walls = 0; for (let k = 0; k < 8; k++) { const g = k * 0.7854; if (!w.clear(B.set(p.x, 1.0, p.z), A.set(p.x + Math.cos(g) * 1.1, 1.0, p.z + Math.sin(g) * 1.1))) walls++; }
    const s = Math.min(walls, 4) + (see && w.clear(B.set(p.x, 1.5, p.z), A.copy(see).setY(1.4)) ? 1.5 : 0) + rand(0.8); if (s > bs) { bs = s; best = p; }
  } return best;
}
