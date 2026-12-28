// The microphone on the chest. A pinhole in a plastic shell, a cheap preamp that
// overloads, a gain control that keeps hunting, and a low-bitrate recorder.
// Sound reaches it two ways: through the air, and through the case itself, which
// is why every turn of the body can be heard: webbing rubs the shell, the clip
// creaks, and the case knocks against the plate when the movement stops.
import { clamp, lerp, rand } from './util.js';

const sat = (x) => clamp(x, 0, 1);

export class BodyMic {
  constructor(c) {
    this.c = c; const bq = (type, f, q = 0.707, g = 0) => { const n = c.createBiquadFilter(); n.type = type; n.frequency.value = f; n.Q.value = q; n.gain.value = g; return n; }, chain = (...n) => { for (let i = 1; i < n.length; i++) n[i - 1].connect(n[i]); return n[n.length - 1]; };
    this.air = c.createGain(); this.body = c.createGain(); this.out = c.createGain(); this.grille = bq('lowpass', 7000, 0.6);
    const pre = c.createGain(); pre.gain.value = 1 / 3;
    // Through the air: no bottom, a box-like middle, the ring of the pinhole, nothing above 7 kHz.
    chain(this.air, bq('highpass', 130), bq('peaking', 850, 0.8, 2.2), bq('peaking', 2900, 1.15, 6), this.grille, bq('lowpass', 7000, 1.0), pre);
    // Through the case: dull, close, and without the pinhole.
    chain(this.body, bq('highpass', 48), bq('lowshelf', 250, 0.7, 4), bq('lowpass', 3300, 0.6), pre);
    // The preamp gives up at a fixed level, and not evenly on both sides.
    const clip = c.createWaveShaper(), n = 2049, k = new Float32Array(n); for (let i = 0; i < n; i++) { const v = (i / (n - 1) * 2 - 1) * 3, y = v / (1 + Math.abs(v) ** 3.2) ** (1 / 3.2); k[i] = y > 0 ? y * 0.92 : y * 0.80; } clip.curve = k; clip.oversample = '2x';
    const dc = bq('highpass', 60), lim = c.createDynamicsCompressor(); lim.threshold.value = -9; lim.ratio.value = 4; lim.attack.value = 0.002; lim.release.value = 0.28; lim.knee.value = 8; const make = c.createGain(); make.gain.value = 0.85;
    this.agc = c.createGain(); this.tap = c.createAnalyser(); this.tap.fftSize = 1024; this.tap.smoothingTimeConstant = 0; this.frame = new Float32Array(1024);
    // The recorder keeps few bits: the noise it adds rides on whatever is loud.
    const rec = c.createWaveShaper(), N = 32769, r = new Float32Array(N), mu = 255, L = 60; for (let i = 0; i < N; i++) { const v = i / (N - 1) * 2 - 1, a = Math.round(Math.log(1 + mu * Math.abs(v)) / Math.log(1 + mu) * L) / L; r[i] = Math.sign(v) * ((1 + mu) ** a - 1) / mu; } rec.curve = r;
    chain(pre, clip, dc, lim, make, this.agc, rec, bq('lowpass', 7300, 0.9), this.out); make.connect(this.tap);
    // Its own hiss sits in front of the gain control, so it swells whenever nothing else is happening.
    const m = c.sampleRate * 3, hb = c.createBuffer(1, m, c.sampleRate), h = hb.getChannelData(0); let b = 0; for (let i = 0; i < m; i++) { const w = Math.random() * 2 - 1; b = b * 0.6 + w * 0.4; h[i] = (w * 0.6 + b) * 0.0011; }
    const hs = c.createBufferSource(); hs.buffer = hb; hs.loop = true; hs.connect(dc); hs.start();
    Object.assign(this, { gain: 1, hit: 0, due: [], cover: 0, arm: 0, rubs: [], wind: null, P: null, R: new Float64Array(9), w: [0, 0, 0], v: [0, 0, 0], W: 0, peak: 0, hush: 0, calm: 1 });
  }

  /** The recorded rubbing and buffeting, always running, silent until something moves. */
  loops(rub, wind) {
    const c = this.c, one = (buf, f) => { const s = c.createBufferSource(), g = c.createGain(), l = c.createBiquadFilter(); s.buffer = buf; s.loop = true; l.type = 'lowpass'; l.frequency.value = f; g.gain.value = 0; s.connect(l).connect(g).connect(this.body); s.start(0, Math.random() * buf.duration); return { s, g, l }; };
    this.rubs = rub.map((b) => one(b, 1500)); this.wind = one(wind, 700);
  }

  /** The bang itself gets through and overloads; a moment later the gain collapses, then creeps back up over a second or two. */
  duck(k, wait = 0.05) { const t = this.c.currentTime; if (wait < 0.12) { this.hit *= 0.35; this.agc.gain.setTargetAtTime(this.gain * (1 - this.hit), t, 0.003); } this.due.push([t + wait, 1 - k]); }

  update(dt) {
    const t = this.c.currentTime, x = this.frame; this.tap.getFloatTimeDomainData(x); let e = 0; for (let i = 0; i < x.length; i += 2) e += x[i] * x[i]; const db = 10 * Math.log10(e * 2 / x.length + 1e-9), want = clamp(10 ** ((-26 - db) / 20), 0.7, 1.9);
    this.gain = lerp(this.gain, want, 1 - Math.exp(-dt * (want < this.gain ? 5 : 0.8))); this.hit *= Math.exp(-dt * 1.6); for (let i = this.due.length - 1; i >= 0; i--) if (this.due[i][0] <= t) this.hit = Math.max(this.hit, this.due.splice(i, 1)[0][1]);
    this.agc.gain.setTargetAtTime(this.gain * (1 - this.hit), t, this.hit > 0.3 ? 0.012 : 0.09);
    this.grille.frequency.setTargetAtTime(7000 * 0.11 ** this.cover, t, 0.05); this.air.gain.setTargetAtTime(1 - this.cover * 0.5, t, 0.05);
  }

  /** What the case does to the sound when the camera moves. `m` is the camera's world matrix, `hit(name, gain, rate, delay)` plays a knock through the case. */
  move(dt, m, hit) {
    const R = this.R, t = this.c.currentTime; if (dt <= 0) return; const first = !this.P, p = this.P || (this.P = [m[12], m[13], m[14]]), d = [m[12] - p[0], m[13] - p[1], m[14] - p[2]], far = Math.hypot(...d); p[0] = m[12]; p[1] = m[13]; p[2] = m[14];
    // How far it turned since the last frame, about its own three axes.
    let x = 0, y = 0, z = 0; for (let i = 0; i < 3; i++) { x += R[3 + i] * m[8 + i] - R[6 + i] * m[4 + i]; y += R[6 + i] * m[i] - R[i] * m[8 + i]; z += R[i] * m[4 + i] - R[3 + i] * m[i]; } for (let i = 0; i < 3; i++) { R[i] = m[i]; R[3 + i] = m[4 + i]; R[6 + i] = m[8 + i]; }
    if (first || far > 1.5) { this.w.fill(0); this.v.fill(0); this.peak = 0; return; } // cut to another camera
    const k = 1 - Math.exp(-dt / 0.035), w = this.w, v = this.v, s = -0.5 / dt; w[0] = lerp(w[0], x * s, k); w[1] = lerp(w[1], y * s, k); w[2] = lerp(w[2], z * s, k);
    const kv = 1 - Math.exp(-dt / 0.06); let acc = 0; for (let i = 0; i < 3; i++) { const n = lerp(v[i], d[i] / dt, kv); acc += ((n - v[i]) / dt) ** 2; v[i] = n; } acc = Math.sqrt(acc);
    const W = Math.hypot(...w), sp = Math.hypot(v[0], v[2]), was = this.W; this.W = W; this.hush -= dt;
    // Webbing across the shell: turning the body rubs it one way, bending the other.
    const turn = sat((Math.abs(w[1]) + Math.abs(w[2]) * 0.8 - 0.10) / 3.4) ** 0.75, bend = sat((Math.abs(w[0]) - 0.10) / 2.6) ** 0.75, haul = sat((acc - 2.5) / 30) * 0.45 + this.arm * 0.4, quick = sat(W / 5);
    [[turn * 1.15 + haul * 0.6], [bend * 1.0 + haul]].forEach(([g], i) => { const r = this.rubs[i]; if (!r) return; r.g.gain.setTargetAtTime(g, t, g > r.last ? 0.018 : 0.07); r.last = g; r.s.playbackRate.setTargetAtTime(lerp(0.72, 1.35, quick), t, 0.05); r.l.frequency.setTargetAtTime(lerp(900, 4200, quick), t, 0.04); });
    if (this.wind) this.wind.g.gain.setTargetAtTime(sat((sp - 2.2) / 4) * 0.45 + sat((W - 5) / 12) * 0.6, t, 0.09);
    // It starts late, and it knocks when the turn stops.
    this.peak = Math.max(W, this.peak * Math.exp(-dt * 3.2)); if (W < 0.5) this.calm += dt;
    if (this.hush < 0) {
      if (this.peak > 1.9 && W < this.peak * 0.42) { const g = sat(this.peak / 9); hit('bump', 0.30 + g * 0.9, rand(0.85, 1.15)); if (Math.random() < 0.35 + g * 0.5) hit('tick', 0.35 + g * 0.6, rand(0.8, 1.2), rand(0.008, 0.03)); this.peak = W; this.hush = rand(0.22, 0.34); }
      else if (this.calm > 0.25 && was < 1.4 && W >= 1.4) { if (Math.random() < 0.45) hit('creak', rand(0.5, 1.0), rand(0.85, 1.2)); hit('cloth', rand(0.45, 0.8), rand(0.9, 1.15)); this.calm = 0; this.hush = 0.12; }
    }
  }

  /** A blow that reaches the case through the body: a boot, a landing, the kick of the gun. */
  jolt(k, hit, loose = 0.3) { hit('bump', k, rand(0.75, 1.0)); if (Math.random() < loose) hit('tick', k * rand(0.5, 1.1), rand(0.8, 1.25), rand(0.01, 0.04)); }
}
