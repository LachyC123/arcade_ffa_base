// Small maths helpers shared by everything that moves.
export const clamp = (x, a, b) => Math.max(a, Math.min(b, x));
export const lerp = (a, b, t) => a + (b - a) * t;
export const damp = (a, b, rate, dt) => a + (b - a) * (1 - Math.exp(-rate * dt));
export const smooth = (t) => { t = clamp(t, 0, 1); return t * t * (3 - 2 * t); };
export const smoother = (t) => { t = clamp(t, 0, 1); return t * t * t * (t * (t * 6 - 15) + 10); };
export const rand = (a = 1, b) => (b === undefined ? Math.random() * a : a + Math.random() * (b - a));
export const pick = (a) => a[(Math.random() * a.length) | 0];
export const gauss = () => { let s = 0; for (let i = 0; i < 6; i++) s += Math.random(); return (s - 3) / 0.7071; };
export const angDiff = (a, b) => { let d = (a - b) % (Math.PI * 2); if (d > Math.PI) d -= Math.PI * 2; if (d < -Math.PI) d += Math.PI * 2; return d; };

const hash = (n) => { const s = Math.sin(n * 127.1) * 43758.5453; return s - Math.floor(s); };
/** Smooth 1D noise in -1..1. */
export function noise1(t, seed = 0) {
  const i = Math.floor(t), f = t - i, u = f * f * (3 - 2 * f);
  return lerp(hash(i + seed * 57.3), hash(i + 1 + seed * 57.3), u) * 2 - 1;
}

/** Damped spring, sub-stepped so it behaves the same at 30 and 144 Hz. */
export class Spring {
  constructor(k, c) { this.k = k; this.c = c; this.x = 0; this.v = 0; }
  step(dt, goal = 0) {
    const n = Math.max(1, Math.ceil(dt * 240)), h = dt / n;
    for (let i = 0; i < n; i++) { this.v += ((goal - this.x) * this.k - this.v * this.c) * h; this.x += this.v * h; }
    return this.x;
  }
  kick(v) { this.v += v; }
}

/** Piecewise track: keys [{t, v:[...]}], eased between keys. */
export function track(keys, t, out) {
  let i = 0; while (i < keys.length - 1 && keys[i + 1].t <= t) i++;
  const a = keys[i], b = keys[Math.min(i + 1, keys.length - 1)];
  const k = b === a ? 0 : smooth((t - a.t) / (b.t - a.t));
  for (let j = 0; j < a.v.length; j++) out[j] = lerp(a.v[j], b.v[j], k);
  return out;
}
/** One lost file should not stop the whole game: ask again a few times, a little later each time. */
export async function again(ask, name, tries = 4) {
  for (let i = 1; ; i++) { try { return await ask(); } catch (e) { if (i >= tries) { e.file = name; throw e; } await new Promise((r) => setTimeout(r, 350 * i * i)); } }
}
/** fetch that treats a refused file as lost, instead of handing over the error page as if it were data. */
export const read = (url, as) => again(() => fetch(url).then((r) => { if (!r.ok) throw new Error(`${r.status} ${url}`); return r[as](); }), url);
