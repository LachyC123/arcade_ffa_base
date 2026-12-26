// Two things that make a crowd of soldiers look like people and not like copies of one:
// everybody runs in their own way, and nobody stands still when a bullet goes past their ear.
import { clamp, rand, smooth } from './util.js';

/**
 * How one person moves. Made once for the whole match, so that you could tell them apart from behind.
 *   pace, cad   how fast they like to go, and whether that is many short steps or few long ones
 *   lean, low   how far over they bend, and how deep in the knees they stay
 *   roll, twist, bounce   how much the shoulders and the head go along with each step
 *   two         runs with both hands on the gun, or with one arm free to swing
 */
export function manner() {
  return { pace: rand(0.93, 1.08), cad: rand(0.90, 1.12), lean: rand(-0.07, 0.10), low: rand(0, 0.05), roll: rand(0.5, 1.7), twist: rand(0.5, 1.5), bounce: rand(0.7, 1.45), wide: rand(-0.004, 0.026), loose: rand(0.5, 1.4), side: rand(-0.035, 0.035), head: rand(-0.07, 0.08), two: Math.random() < 0.5, hold: [rand(-0.04, 0.07), rand(-0.09, 0.05), rand(-0.05, 0.03), rand(-0.2, 0.35)], swing: rand(0.72, 1), jumpy: rand(0.72, 1.28), hand: rand(0.2, 1) };
}
/** Nobody in particular: the body that carries the camera is moved by the player. */
export const PLAIN = { pace: 1, cad: 1, lean: 0, low: 0, roll: 1, twist: 1, bounce: 1, wide: 0, loose: 0, side: 0, head: 0, two: false, hold: [0, 0, 0, 0], swing: 1, jumpy: 1, hand: 0 };

const OUT = ['k', 'curl', 'tuck', 'roll', 'twist', 'turn', 'sink', 'side', 'shrug', 'one', 'fold'];
/**
 * The body's own answer to a bullet, before any thinking: away from it, smaller, lower. Never the same twice. It comes a moment
 * after the crack, is quick to arrive, stays for as long as the fright does, and wears off. Whoever is shot at a lot
 * jumps less every time, but keeps their head down: that is `heat`, and it takes many seconds to go.
 */
export class Flinch {
  constructor() { this.L = []; this.heat = 0; this.used = 0; for (const n of OUT) this[n] = 0; }
  /** `k` how close, `lat` metres to the side it went by (positive: their left), `high` level with the head or over it. Returns how hard it landed. */
  add(k, lat, high, man) {
    k = clamp(k * man.jumpy * rand(0.8, 1.2) / (1 + this.used * 0.24), 0, 1); this.used = Math.min(6, this.used + 1); this.heat = clamp(this.heat + 0.10 + k * 0.42, 0, 1); if (k < 0.07) return 0;
    const now = this.L.find((x) => x.t < 0.18); if (now) { if (k <= now.k) return 0; now.k = k; return 0; } // two at once are one fright
    const s = Math.abs(lat) < 0.10 ? (Math.random() < 0.5 ? -1 : 1) * rand(0.2, 0.7) : clamp(lat / 0.30, -1, 1), up = high ? 1 : 0.35; if (this.L.length > 2) this.L.shift();
    this.L.push({ t: 0, k, wait: rand(0.05, 0.10), rise: rand(0.07, 0.12), hold: rand(0.02, 0.10) + k * rand(0.04, 0.42), fall: rand(0.16, 0.42), v: { k: 1, curl: rand(0.18, 0.42) * (0.5 + 0.5 * up), tuck: rand(0.22, 0.48) * up, roll: s * rand(0.18, 0.42), twist: -s * rand(0.03, 0.18), turn: -s * rand(0.10, 0.50), sink: rand(0.12, 0.27) * up, side: -s * rand(0.04, 0.12), shrug: rand(0.22, 0.48), one: s * rand(0.05, 0.22), fold: rand(0.4, 1) } }); return k;
  }
  step(dt) {
    this.heat = Math.max(0, this.heat - dt * 0.105); this.used = Math.max(0, this.used - dt * 0.45); for (const n of OUT) this[n] = 0; if (!this.L.length) return;
    for (const x of this.L) { const t = (x.t += dt) - x.wait, e = t < 0 ? 0 : t < x.rise ? smooth(t / x.rise) : t < x.rise + x.hold ? 1 : Math.exp(-(t - x.rise - x.hold) / x.fall); x.over = t > x.rise + x.hold + x.fall * 5; for (const n of OUT) this[n] += x.v[n] * x.k * e; } this.L = this.L.filter((x) => !x.over);
    this.k = Math.min(1, this.k); this.curl = Math.min(0.5, this.curl); this.tuck = Math.min(0.6, this.tuck); this.sink = Math.min(0.30, this.sink); this.shrug = Math.min(0.6, this.shrug); this.fold = Math.min(1, this.fold); this.roll = clamp(this.roll, -0.4, 0.4); this.turn = clamp(this.turn, -0.6, 0.6);
  }
}
