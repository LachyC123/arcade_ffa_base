// What makes one of them play differently from the next. Nobody has a route.
//   nature   who they are for the whole match: pushy, careful, sly, clinging to friends, quick on the trigger
//   mood     how they feel about this round: what happened to them in the last one, and what the others want to do
//   way      they pick the next place to go when they get to one, from what they like, know and fear
//   memory   where somebody was met or killed in earlier rounds; those places get looked at, avoided or hunted
// And every now and then they change their mind for no better reason than being people.
import * as THREE from 'three';
import { post } from './tactics.js';
import { clamp, gauss, lerp, pick, rand } from './util.js';
import { manner } from './manner.js';

const V = (x = 0, y = 0, z = 0) => new THREE.Vector3(x, y, z), A = V(), B = V();
const flat = (a, b) => Math.hypot(a.x - b.x, a.z - b.z);
const ROOMS = ['hall', 'hall', 'hall', 'corr', 'offA', 'offB', 'offC', 'offD', 'lobby', 'wash', 'bay', 'bay'];
export const TRAITS = ['push', 'care', 'sly', 'pack', 'trig'];

/** One person, for one match. */
export function nature(k = pick(TRAITS)) {
  const n = {}; for (const k of TRAITS) n[k] = clamp(0.48 + gauss() * 0.2, 0.05, 0.95); n[k] = rand(0.82, 1); // there is always something they are known for
  if (k !== 'care') n.care = clamp(n.care - (n.push - 0.5) * 0.5, 0.05, 1); n.hand = clamp(gauss() * 0.09, -0.16, 0.16); n.man = manner(); return n;
}

/** What a side feels like doing. What lost the last round is less popular in the next. */
export const PLANS = { free: 3, split: 1.6, rush: 1.1, slow: 1.4, wait: 1 };
export function agree(fav) { let r = Math.random() * Object.values(fav).reduce((s, x) => s + x, 0); for (const [k, v] of Object.entries(fav)) if ((r -= v) < 0) return k; return 'free'; }

/** Floor that hangs together with the rest of the building. */
export function reachable(w, from) {
  if (w.nav.reach) return w.nav.reach; const n = w.nav, R = (n.reach = new Uint8Array(n.g.length)), s = w.nearestCell(from.x, from.z), q = [s]; if (s < 0) return R; R[s] = 1;
  while (q.length) { const k = q.pop(); for (const d of [1, -1, n.nx, -n.nx]) if (n.g[k + d] && !R[k + d]) { R[k + d] = 1; q.push(k + d); } } return R;
}
const ok = (w, x, z) => { if (!w.walkable(x, z)) return false; const [i, j] = w.cell(x, z); return !w.nav.reach || w.nav.reach[j * w.nav.nx + i] === 1; };
/** Somewhere within `ring` metres of `p`. */
export function around(w, p, ring, tries = 24, see = false) { for (let k = 0; k < tries; k++) { const an = rand(6.283), d = rand(ring[0], ring[1]), x = p.x + Math.cos(an) * d, z = p.z + Math.sin(an) * d; if (ok(w, x, z) && (!see || w.clear(A.set(x, 1.5, z), B.set(p.x, 0.6, p.z)))) return V(x, 0, z); } return null; }

export class Mind {
  /** `n` nature, `M` match, `last` how the previous round went for this one. */
  constructor(me, n, M, last) {
    this.me = me; this.M = M; this.w = M.w; this.been = []; this.pal = null; this.stops = 0; this.legs = (Math.random() * 3.2) | 0; for (const k of TRAITS) this[k] = clamp(n[k] + rand(-0.2, 0.2), 0, 1); this.hand = n.hand; this.man = n.man;
    if (last) { if (last.died !== undefined) { if (n.trig + n.push > 1.25) this.push = clamp(this.push + 0.2, 0, 1); else { this.care = clamp(this.care + 0.22, 0, 1); this.push = clamp(this.push - 0.18, 0, 1); } } else if (last.kills) this.push = clamp(this.push + 0.12, 0, 1); }
    const p = M.plan[me.team]; this.plan = Math.random() < 0.78 ? p.k : 'free'; this.first = null;
    if (this.plan === 'rush') { this.push = clamp(this.push + 0.4, 0, 1); this.care *= 0.5; this.first = p.at[0]; } else if (this.plan === 'slow') { this.care = clamp(this.care + 0.28, 0, 1); this.push *= 0.7; } else if (this.plan === 'split') this.first = p.at[me.id % 2];
    this.waitTo = this.plan === 'wait' ? rand(12, 42) : 0; this.hunt = rand(34, 74) * (1.35 - this.push * 0.6); this.start = rand(0, 0.5) + (this.plan === 'rush' ? 0 : rand(0, 2.6) * this.care); this.turn = rand(5, 14); this.eyeT = 0; this.eye = null; this.bored = 0; this.news = 0; this.alone = 0; this.dislikes();
  }
  get base() { return this.M.home(this.me.team === 'blue' ? 'red' : 'blue'); }

  /** A handful of places this one would rather not cross today. Different every round, so the same errand takes another way. */
  dislikes() {
    const n = 0.8 + this.sly * 0.8, L = (this.spots = []); for (let i = 0; i < 9; i++) { const p = this.w.randomPoint(this.w.zones[pick(ROOMS)].rect); L.push([p.x, p.z, rand(1.6, 4.6), rand(0.7, 2.6) * n]); }
    if (this.sly > 0.55) L.push([13, -17, 9, 1.6]); // the middle of the big hall
    for (const m of this.M.past) if (m.team === this.me.team && m.died) L.push([m.p.x, m.p.z, 3, m.w * (3.2 * this.care - 1.6 * this.push)]);
    // Laid out on the walking grid once, so that asking costs nothing.
    const n1 = this.w.nav, G = new Float32Array(n1.g.length); for (const [x, z, r, k] of L) { if (k <= 0) continue; const ci = (x - n1.x0) / n1.c, cj = (-z - n1.y0) / n1.c, R = r / n1.c; for (let j = Math.max(0, Math.ceil(cj - R)); j <= Math.min(n1.ny - 1, cj + R); j++) { const h = Math.sqrt(Math.max(0, R * R - (j - cj) ** 2)); for (let i = Math.max(0, Math.ceil(ci - h)); i <= Math.min(n1.nx - 1, ci + h); i++) G[j * n1.nx + i] += k; } }
    this.cost = (x, z) => G[Math.floor((-z - n1.y0) / n1.c) * n1.nx + Math.floor((x - n1.x0) / n1.c)] || 0;
  }
  /** The nearest thing worth a look from here: a corner somebody came round before. */
  recall(ahead = null) {
    const me = this.me; let best = null, bs = 0.05; for (const m of this.M.past) { if (m.team !== me.team || !m.foe) continue; const d = flat(m.p, me.pos); if (d < 2.5 || d > 19) continue; if (ahead !== null) { const y = Math.atan2(m.p.x - me.pos.x, m.p.z - me.pos.z); if (Math.cos(y - ahead) < 0.25) continue; } const s = m.w * (m.by === me.name ? 1.7 : 1) / (4 + d); if (s > bs && this.w.clear(me.eye, A.copy(m.p).setY(1.4))) { bs = s; best = m.p; } } return best;
  }
  /** While walking: eyes and muzzle go to the bad corners by themselves. */
  scan(dt) { if ((this.eyeT -= dt) < 0) { this.eyeT = rand(0.5, 1.3); this.eye = Math.random() < 0.35 + this.care * 0.6 ? this.recall(this.me.yaw) : null; } return this.eye; }
  /** From here, where would they come from: down the way they have to take. */
  threat(p) { const m = this.recall(); if (m && Math.random() < 0.7) return m.clone(); const L = this.w.path(p, this.base); if (!L) return this.base.clone(); let l = 0; for (let i = 1; i < L.length; i++) { l += flat(L[i], L[i - 1]); if (l > 5) return L[i].clone(); } return L[L.length - 1].clone(); }

  // ------------------------------------------------------------------ the next thing to do
  /** `to`: something everybody wants to get to, or null. */
  next(to = null, pull = 1) {
    const me = this.me, M = this.M, w = this.w, t = M.t; this.alone -= 1; this.stops++;
    const f = this.friend(); if (f) return this.tail(f);
    if (t > this.hunt && !to) { const F = M.foes(me.team), h = M.hot(me), x = F.length ? pick(F) : null, p = h ? h.p : x ? around(w, x.pos, [2, 10]) : null; if (p) return { p: p.clone(), hold: rand(0.6, 2.6), slow: Math.random() < this.care * 0.5, free: true }; } // late: enough of this, go and find them
    if (this.stops > 1 && Math.random() < (t < this.waitTo ? 0.75 : 0.10 + this.care * 0.34)) return this.settle(me.pos, t < this.waitTo ? 1.6 : 1);
    if (this.first) { const p = around(w, this.first, [0, 3]) || this.first; this.first = null; return { p, hold: rand(0, 1), run: this.plan === 'rush' || Math.random() < 0.6, wait: this.start, free: true }; }
    const home = this.base, d0 = flat(me.pos, home), bold = t < this.waitTo ? -0.5 : this.push * 1.1 + 0.15, L = M.up[me.team].filter((x) => x !== me); let best = null, bs = -1e9;
    for (let k = 0; k < 22; k++) {
      const p = w.randomPoint(w.zones[pick(ROOMS)].rect), d = flat(p, me.pos); if (d < 4 || d > 13 + this.push * 14 || !ok(w, p.x, p.z)) continue; let s = rand(0, 5.5) + clamp(d0 - flat(p, home), -9, 11) * 0.42 * bold - Math.max(0, d - 12) * 0.12;
      if (to) s -= Math.max(0, flat(p, to) - 5) * 0.34 * pull;
      for (const q of this.been) if (flat(p, q) < 5) s -= 2.6; for (const x of L) { const q = x.job?.p; if (q && flat(q, p) < 4) s -= 1.8; if (flat(x.pos, p) < 7) s += this.pack * 2.2 - 0.9; }
      for (const m of M.past) if (m.team === me.team && flat(m.p, p) < 6) s += m.w * (this.push * 3.4 - this.care * 3.2); s -= this.cost(p.x, p.z) * 0.8; if (this.sly > 0.5 && w.zoneAt(p).name !== 'hall') s += this.sly * 1.6;
      if (s > bs) { bs = s; best = p; }
    }
    if (!best) return { p: around(w, me.pos, [2, 9]) || me.pos.clone(), hold: rand(0.4, 2), free: true };
    this.been.push(best.clone()); if (this.been.length > 5) this.been.shift(); const r = Math.random(), hurry = t < 9 && Math.random() < this.push;
    if (r < this.care * 0.42) { const j = this.settle(best, 1); return { ...j, wait: this.start }; }
    return { p: best, hold: r > 0.75 ? rand(1.2, 3.6) * (0.6 + this.care) : rand(0, 0.7), look: null, run: hurry || Math.random() < this.push * 0.3, slow: !hurry && Math.random() < this.care * 0.65, sneak: !hurry && Math.random() < this.sly * 0.45, crouch: Math.random() < 0.3, wait: this.start, free: true };
  }
  /** Find a corner near `p` and sit on whatever they would have to come through. */
  settle(p, k) { const at = post(this.w, p, [0.5, 6.5], this.base) || p.clone(); return { p: at, look: this.threat(at), hold: rand(2, 8) * (0.5 + this.care) * k, crouch: Math.random() < 0.3 + this.care * 0.3, slow: Math.random() < 0.5, stay: this.care > 0.55, free: true }; }

  // ------------------------------------------------------------------ friends
  friend() {
    const me = this.me, M = this.M; if (this.alone > 0) return null; if (this.pal?.dead) this.pal = null;
    if (!this.pal && Math.random() < (this.pack - 0.35) * 0.7) { const L = M.mates(me).filter((x) => x.mind?.pal !== me && !x.job?.work && x.pos.distanceTo(me.pos) < 14); this.pal = L.sort((a, b) => a.pos.distanceTo(me.pos) - b.pos.distanceTo(me.pos))[0] || null; }
    return this.pal;
  }
  /** Close behind a friend, a little to one side, looking where they do not. */
  tail(f) {
    const v = f.vel, l = v ? Math.hypot(v.x, v.z) : 0, y = l > 0.4 ? Math.atan2(v.x, v.z) : (f.yaw || 0) + (f === this.M.g.player ? Math.PI : 0), d = rand(1.5, 2.9), s = (this.arm ||= Math.random() < 0.5 ? 1 : -1) * rand(0.2, 1.1), x = f.pos.x - Math.sin(y) * d + Math.cos(y) * s, z = f.pos.z - Math.cos(y) * d - Math.sin(y) * s;
    const p = ok(this.w, x, z) ? V(x, 0, z) : around(this.w, f.pos, [1.1, 2.8], 24, true) || f.pos.clone(), out = y + (this.arm > 0 ? 1 : -1) * rand(0.7, 2.6); return { p, near: 0.9, run: l > 2.1 || f.pos.distanceTo(this.me.pos) > 7, hold: rand(0.6, 2), look: V(p.x + Math.sin(out) * 6, 0, p.z + Math.cos(out) * 6), tail: f, again: 0.6, wait: this.start };
  }
  /** They walk on: so do we. True when the job has to be drawn up again. */
  tailing(dt, J) { const f = J.tail; if (f.dead) { this.pal = null; return true; } if ((J.again -= dt) > 0) return false; J.again = rand(0.4, 0.8); if (flat(J.p, f.pos) > 3.8) { this.bored = 0; return true; } if ((this.bored += 0.6) > 9 + this.pack * 14) { this.bored = 0; this.pal = null; this.alone = 3; return true; } return false; }

  // ------------------------------------------------------------------ second thoughts
  /** Somewhere between two steps: stop and listen, look back, or do something else after all. */
  doubt(dt, J) {
    if ((this.turn -= dt) > 0 || J.work || J.flank || J.check || J.tail) return null; this.turn = rand(4, 13) * (1.3 - this.care * 0.5); const r = Math.random(); return r < 0.24 + this.care * 0.26 ? 'listen' : r < 0.62 ? null : J.free && r < 0.84 ? 'other' : 'back';
  }
  /** News of somebody: what this one makes of it. Decided once for each piece of news. */
  answer(h) {
    if (this.news === h.first && h.d > 5) return this.said; this.news = h.first; const L = { go: 0.25 + this.push * 1.1, round: 0.1 + this.sly * 0.9, wait: 0.08 + this.care * 0.9, no: h.d < 7 ? 0 : 0.25 + (1 - this.push) * 0.3 }; let r = Math.random() * (L.go + L.round + L.wait + L.no); for (const k in L) if ((r -= L[k]) < 0) return (this.said = k); return (this.said = 'go');
  }
}
