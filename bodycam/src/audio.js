// All sound is synthesised here, then pushed through a chain that mimics the
// tiny microphone on a body-worn camera: no low end, clipped transients, and an
// automatic gain control that ducks everything after a gunshot.
import { clamp, lerp, rand } from './util.js';

function biquad(x, sr, type, f, q = 0.707) {
  const w = 2 * Math.PI * Math.min(f, sr * 0.45) / sr, c = Math.cos(w), a = Math.sin(w) / (2 * q);
  let b0, b1, b2; const a0 = 1 + a, a1 = -2 * c, a2 = 1 - a;
  if (type === 'lp') { b0 = b2 = (1 - c) / 2; b1 = 1 - c; } else if (type === 'hp') { b0 = b2 = (1 + c) / 2; b1 = -(1 + c); } else { b0 = a; b1 = 0; b2 = -a; }
  let x1 = 0, x2 = 0, y1 = 0, y2 = 0; const y = new Float32Array(x.length);
  for (let i = 0; i < x.length; i++) { const v = (b0 * x[i] + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2) / a0; x2 = x1; x1 = x[i]; y2 = y1; y1 = v; y[i] = v; }
  return y;
}
const white = (n) => { const x = new Float32Array(n); for (let i = 0; i < n; i++) x[i] = Math.random() * 2 - 1; return x; };
const env = (x, sr, f) => { for (let i = 0; i < x.length; i++) x[i] *= f(i / sr); return x; };
const mix = (n, ...parts) => { const y = new Float32Array(n); for (const [p, g, o = 0] of parts) for (let i = 0; i < p.length && i + o < n; i++) y[i + o] += p[i] * g; return y; };
const drive = (x, k, g = 1) => { for (let i = 0; i < x.length; i++) x[i] = Math.tanh(x[i] * k) * g; return x; };

export class Audio {
  constructor() { this.ctx = null; this.volume = 1; this.agcHit = 0; }

  start() {
    if (this.ctx) { this.ctx.resume(); return; }
    const AC = window.AudioContext || window.webkitAudioContext; if (!AC) return;
    const c = (this.ctx = new AC({ latencyHint: 'interactive' })), sr = (this.sr = c.sampleRate);
    this.bus = c.createGain();
    const hp = c.createBiquadFilter(); hp.type = 'highpass'; hp.frequency.value = 95;
    const pk = c.createBiquadFilter(); pk.type = 'peaking'; pk.frequency.value = 2300; pk.gain.value = 4.5; pk.Q.value = 0.8;
    const lp = c.createBiquadFilter(); lp.type = 'lowpass'; lp.frequency.value = 8200;
    const ws = c.createWaveShaper(), curve = new Float32Array(1024);
    for (let i = 0; i < 1024; i++) { const x = (i / 511.5 - 1) * 1.6; curve[i] = Math.tanh(x * 1.35) * 0.82; }
    ws.curve = curve; ws.oversample = '2x';
    const cp = c.createDynamicsCompressor(); cp.threshold.value = -22; cp.ratio.value = 5; cp.attack.value = 0.002; cp.release.value = 0.35; cp.knee.value = 10;
    this.muffle = c.createBiquadFilter(); this.muffle.type = 'lowpass'; this.muffle.frequency.value = 18000;
    this.agc = c.createGain(); this.master = c.createGain(); this.master.gain.value = 0.9 * this.volume;
    this.bus.connect(hp).connect(pk).connect(lp).connect(ws).connect(cp).connect(this.agc).connect(this.muffle).connect(this.master).connect(c.destination);
    // Two rooms, cross-faded as the player moves between them.
    this.sendHall = c.createGain(); this.sendRoom = c.createGain(); this.sendHall.gain.value = 0; this.sendRoom.gain.value = 1;
    this.wet = c.createGain(); this.wet.gain.value = 1;
    for (const [send, ir, g] of [[this.sendHall, this.ir(2.9, 0.022, 3400, 9), 1.15], [this.sendRoom, this.ir(0.75, 0.005, 5200, 5), 0.9]]) {
      const cv = c.createConvolver(); cv.buffer = ir; const o = c.createGain(); o.gain.value = g; this.wet.connect(send); send.connect(cv).connect(o).connect(this.bus);
    }
    this.build();
    this.ambience();
  }

  buf(x) { const b = this.ctx.createBuffer(1, x.length, this.sr); b.copyToChannel(x, 0); return b; }

  ir(rt, pre, lpf, taps) {
    const sr = this.sr, n = (rt * sr) | 0, b = this.ctx.createBuffer(2, n, sr);
    for (let ch = 0; ch < 2; ch++) {
      const w = white(n), dark = biquad(w, sr, 'lp', lpf * 0.35), mid = biquad(w, sr, 'lp', lpf), y = b.getChannelData(ch), p = (pre * sr) | 0;
      for (let i = p; i < n; i++) { const t = (i - p) / sr, k = Math.min(1, t / (rt * 0.35)); y[i] = lerp(mid[i], dark[i] * 1.8, k) * Math.exp(-6.9 * t / rt) * 0.55 * Math.min(1, t * 90); }
      for (let k = 0; k < taps; k++) { const at = p + ((Math.random() ** 1.5) * 0.085 * sr * Math.min(1.4, rt)) | 0; for (let j = 0; j < 40 && at + j < n; j++) y[at + j] += (Math.random() * 2 - 1) * Math.exp(-j / 9) * 0.6 / (1 + k * 0.35); }
    }
    return b;
  }

  // ------------------------------------------------------------ synthesis
  build() {
    const sr = this.sr, S = (this.s = {}), N = (t) => (t * sr) | 0, many = (k, f) => Array.from({ length: k }, (_, i) => this.buf(f(i)));
    const ring = (n, fs, ds, amps) => { const y = new Float32Array(n); fs.forEach((f, j) => { const p = Math.random() * 6.28; for (let i = 0; i < n; i++) { const t = i / sr; y[i] += Math.sin(6.2832 * f * t + p) * Math.exp(-t / ds[j]) * (amps ? amps[j] : 1); } }); return y; };
    const grains = (n, k, f0, f1, len = 0.004) => { const y = new Float32Array(n); for (let g = 0; g < k; g++) { const at = (Math.random() ** 1.6 * n * 0.9) | 0, f = rand(f0, f1), a = Math.random() ** 2; for (let i = 0; i < N(len * 4) && at + i < n; i++) { const t = i / sr; y[at + i] += Math.sin(6.2832 * f * t) * Math.exp(-t / len) * a; } } return y; };

    S.shot = many(5, () => {
      const n = N(0.7), f0 = rand(48, 60);
      const crack = env(white(n), sr, (t) => Math.exp(-t / 0.0042)), snap = env(biquad(white(n), sr, 'bp', rand(2100, 2700), 0.6), sr, (t) => Math.exp(-t / 0.026));
      const body = env(biquad(white(n), sr, 'lp', 760), sr, (t) => Math.exp(-t / 0.085)), tail = env(biquad(white(n), sr, 'lp', 1700), sr, (t) => Math.exp(-t / 0.24));
      const boom = new Float32Array(n); let ph = 0; for (let i = 0; i < n; i++) { const t = i / sr; ph += 6.2832 * (f0 + 150 * Math.exp(-t / 0.022)) / sr; boom[i] = Math.sin(ph) * Math.exp(-t / 0.1); }
      return drive(mix(n, [crack, 1.5], [snap, 2.4], [body, 2.6], [tail, 0.35], [boom, 1.5]), 2.4, 0.95);
    });
    S.shotFar = many(4, () => { const n = N(0.8); return drive(mix(n, [env(biquad(white(n), sr, 'bp', 1500, 0.5), sr, (t) => Math.exp(-t / 0.02)), 2.2], [env(biquad(white(n), sr, 'lp', 620), sr, (t) => Math.exp(-t / 0.13)), 2.6]), 1.8, 0.8); });
    S.action = many(4, () => { const n = N(0.16); return mix(n, [env(biquad(white(n), sr, 'hp', 2600), sr, (t) => Math.exp(-t / 0.006)), 0.5], [ring(n, [1870, 2950, 4210, 6150], [0.014, 0.02, 0.012, 0.008]), 0.16], [env(biquad(white(n), sr, 'hp', 1800), sr, (t) => (t > 0.045 ? Math.exp(-(t - 0.045) / 0.008) : 0)), 0.55]); });
    S.magOut = many(2, () => { const n = N(0.22); return mix(n, [ring(n, [2400, 3900], [0.008, 0.006]), 0.35], [env(biquad(white(n), sr, 'bp', 3200, 0.8), sr, (t) => Math.exp(-t / 0.004) + 0.35 * Math.max(0, Math.sin(Math.min(1, t / 0.16) * 3.14)) * (t < 0.16 ? 1 : 0)), 0.5]); });
    S.magIn = many(3, () => { const n = N(0.25), o = N(0.07); return mix(n, [env(biquad(white(n), sr, 'bp', 2600, 0.7), sr, (t) => (t < 0.07 ? 0.3 * t / 0.07 : 0)), 0.8], [env(biquad(white(n), sr, 'lp', 1400), sr, (t) => Math.exp(-t / 0.014)), 1.8, o], [ring(n, [1350, 2280, 3600], [0.02, 0.014, 0.01]), 0.3, o]); });
    S.slide = many(3, () => { const n = N(0.24), o = N(0.1); return mix(n, [env(biquad(white(n), sr, 'bp', 3400, 0.6), sr, (t) => (t < 0.09 ? 0.45 * Math.sin(t / 0.09 * 3.14) : 0)), 0.9], [env(biquad(white(n), sr, 'hp', 1300), sr, (t) => Math.exp(-t / 0.011)), 1.3, o], [ring(n, [1600, 2700, 4400], [0.022, 0.018, 0.01]), 0.3, o]); });
    S.click = many(2, () => { const n = N(0.05); return mix(n, [env(biquad(white(n), sr, 'hp', 2500), sr, (t) => Math.exp(-t / 0.002)), 0.8], [ring(n, [2900, 4700], [0.005, 0.004]), 0.25]); });
    S.casing = many(6, () => { const n = N(0.22), b = rand(0.88, 1.15); return mix(n, [ring(n, [3350 * b, 5480 * b, 7900 * b, 10400 * b], [0.055, 0.04, 0.028, 0.018], [1, 0.8, 0.5, 0.3]), 0.25], [env(white(n), sr, (t) => Math.exp(-t / 0.0012)), 0.35]); });
    S.step = many(8, () => {
      const n = N(0.3), o = N(rand(0.055, 0.085));
      const heel = env(biquad(white(n), sr, 'lp', rand(150, 230)), sr, (t) => Math.exp(-t / 0.028)), sole = env(biquad(white(n), sr, 'bp', rand(700, 1200), 0.7), sr, (t) => Math.exp(-t / 0.018));
      return mix(n, [heel, 5], [sole, 0.7], [sole, 0.45, o], [biquad(grains(n, 46, 1800, 6800, 0.0012), sr, 'hp', 1600), 0.42]);
    });
    S.glass = many(3, () => { const n = N(0.35); return mix(n, [grains(n, 40, 3200, 9800, 0.006), 0.3]); });
    S.cloth = many(5, (i) => { const n = N(0.42), s = rand(0, 60); return env(biquad(biquad(white(n), sr, 'hp', 1100), sr, 'lp', 4200), sr, (t) => 0.5 * Math.sin(Math.min(1, t / 0.42) * 3.14) * (0.45 + 0.55 * Math.sin(t * 47 + s) * Math.sin(t * 91 + s * i))); });
    S.concrete = many(4, () => { const n = N(0.55); return mix(n, [env(biquad(white(n), sr, 'bp', 1900, 0.5), sr, (t) => Math.exp(-t / 0.012)), 2.4], [env(biquad(white(n), sr, 'lp', 500), sr, (t) => Math.exp(-t / 0.03)), 2], [grains(n, 60, 1400, 7000, 0.0016), 0.35]); });
    S.metal = many(3, () => { const n = N(0.8), b = rand(0.8, 1.3); return mix(n, [ring(n, [620 * b, 1130 * b, 1910 * b, 2870 * b, 4300 * b], [0.22, 0.16, 0.12, 0.07, 0.04], [0.6, 0.9, 1, 0.8, 0.5]), 0.28], [env(white(n), sr, (t) => Math.exp(-t / 0.004)), 0.9]); });
    S.whiz = many(4, () => { const n = N(0.2); return mix(n, [env(white(n), sr, (t) => Math.exp(-t / 0.0016)), 1.4], [env(biquad(white(n), sr, 'bp', rand(3000, 4600), 1.4), sr, (t) => Math.exp(-t / 0.045)), 1.1]); });
    S.flesh = many(3, () => { const n = N(0.2); return mix(n, [env(biquad(white(n), sr, 'lp', 420), sr, (t) => Math.exp(-t / 0.03)), 4], [env(biquad(white(n), sr, 'bp', 1300, 0.6), sr, (t) => Math.exp(-t / 0.012)), 1]); });
    S.fall = many(3, () => { const n = N(0.6), o = N(rand(0.12, 0.2)); const th = env(biquad(white(n), sr, 'lp', 150), sr, (t) => Math.exp(-t / 0.06)); return mix(n, [th, 9], [th, 5, o], [env(biquad(white(n), sr, 'bp', 1500, 0.5), sr, (t) => Math.exp(-t / 0.09)), 0.5]); });
    S.drip = many(4, () => { const n = N(0.12), f = rand(900, 1900), y = new Float32Array(n); let ph = 0; for (let i = 0; i < n; i++) { const t = i / sr; ph += 6.2832 * f * (1 + t * 7) / sr; y[i] = Math.sin(ph) * Math.exp(-t / 0.018) * 0.4; } return y; });
    S.zip = many(1, () => { const n = N(0.55), y = grains(n, 0, 1, 1); for (let k = 0; k < 26; k++) { const at = N(0.03 + k * 0.016); for (let i = 0; i < 260; i++) y[at + i] += (Math.random() * 2 - 1) * Math.exp(-i / 34) * 0.7; } return biquad(y, sr, 'hp', 1500); });
    S.beep = many(1, () => { const n = N(0.42), y = new Float32Array(n); for (let i = 0; i < n; i++) { const t = i / sr, on = (t < 0.12) || (t > 0.2 && t < 0.32); y[i] = on ? Math.sin(6.2832 * 2350 * t) * 0.32 + Math.sin(6.2832 * 4700 * t) * 0.07 : 0; } return y; });
    S.sniff = many(3, () => { const n = N(0.34), y = biquad(biquad(white(n), sr, 'hp', 900), sr, 'lp', rand(3200, 4600)); for (let i = 0; i < n; i++) { const t = i / sr; y[i] *= (Math.exp(-(((t - 0.09) / 0.045) ** 2)) + 0.7 * Math.exp(-(((t - 0.23) / 0.035) ** 2))) * 0.6; } return y; });
    S.blip = many(1, () => { const n = N(0.09), y = new Float32Array(n); for (let i = 0; i < n; i++) { const t = i / sr; y[i] = (Math.sin(6.2832 * 3120 * t) * 0.5 + Math.sin(6.2832 * 6240 * t) * 0.12) * Math.min(1, t * 900, (0.09 - t) * 400); } return y; });
    S.sting = many(1, () => { const n = N(0.9), y = new Float32Array(n); for (const [f, at] of [[620, 0], [930, 0.16]]) for (let i = N(at); i < n; i++) { const t = i / sr - at; y[i] += Math.sin(6.2832 * f * t) * Math.exp(-t / 0.2) * Math.min(1, t * 300) * 0.34; } return y; });
    S.boom = many(1, () => { const n = N(2.6), y = new Float32Array(n); let ph = 0; for (let i = 0; i < n; i++) { const t = i / sr; ph += 6.2832 * (30 + 90 * Math.exp(-t / 0.05)) / sr; y[i] = Math.sin(ph) * Math.exp(-t / 0.45); } return drive(mix(n, [y, 2.4], [env(white(n), sr, (t) => Math.exp(-t / 0.02)), 2.6], [env(biquad(white(n), sr, 'lp', 520), sr, (t) => Math.exp(-t / 0.5)), 5], [env(biquad(white(n), sr, 'lp', 2400), sr, (t) => Math.exp(-t / 0.16)), 1.6], [grains(n, 240, 500, 5200, 0.003), 0.4]), 2.2, 0.95); });
    // Breath in / out: noise through a throat-like set of formants.
    S.breath = many(6, (i) => { const inn = i % 2 === 0, L = inn ? 0.62 : 0.78, n = N(L), w = white(n); return env(mix(n, [biquad(w, sr, 'bp', inn ? 1650 : 780, 1.3), 1], [biquad(w, sr, 'bp', inn ? 2900 : 1500, 1.6), 0.6], [biquad(w, sr, 'hp', 4200), 0.1]), sr, (t) => Math.sin(Math.min(1, t / L) ** (inn ? 1.3 : 0.6) * 3.14159) * 0.55); });
    S.grunt = many(5, () => this.voice(rand(0.2, 0.36), rand(105, 140), [[640, 1040, 2450]], 0.5));
    S.shoutOwn = many(3, () => this.voice(rand(0.75, 0.95), 175, [[720, 1180, 2500], [560, 1700, 2500], [450, 900, 2300], [700, 1250, 2550]], 0.35));
    S.shoutThem = many(4, () => this.voice(rand(0.45, 0.8), rand(150, 190), [[660, 1100, 2400], [420, 1900, 2600], [600, 950, 2300]], 0.35));
    S.radio = many(5, () => {
      const T = rand(1.1, 2.0), v = this.voice(T, rand(100, 135), Array.from({ length: 9 }, () => [rand(320, 760), rand(900, 2100), rand(2300, 2900)]), 0.12), n = v.length + N(0.22);
      const x = biquad(biquad(v, sr, 'hp', 480), sr, 'lp', 2700), sq = env(biquad(white(N(0.09)), sr, 'bp', 2100, 0.6), sr, () => 0.55);
      return drive(mix(n, [sq, 0.8], [x, 2.6, N(0.07)], [env(biquad(white(v.length), sr, 'bp', 1800, 0.5), sr, () => 0.06), 1, N(0.07)], [sq, 0.9, n - N(0.1)]), 2.2, 0.5);
    });
  }

  /** Rough vocal-tract model. Unintelligible on purpose: it is always heard through a wall, a radio or a clipped mic. */
  voice(T, f0, vowels, breath) {
    const sr = this.sr, n = (T * sr) | 0, src = new Float32Array(n); let ph = 0;
    for (let i = 0; i < n; i++) { const t = i / n, f = f0 * (1.12 - 0.32 * t + 0.05 * Math.sin(i / sr * 31)) * (1 + (Math.random() - 0.5) * 0.02); ph += f / sr; const p = ph % 1; src[i] = (p < 0.6 ? 1 - 2 * (p / 0.6) ** 2 : -1) * 0.5 + (Math.random() - 0.5) * breath; }
    const out = new Float32Array(n), seg = n / vowels.length;
    vowels.forEach((v, k) => { const part = new Float32Array(n), a = k * seg, b = a + seg; for (let i = Math.max(0, a - seg * 0.2) | 0; i < Math.min(n, b + seg * 0.2); i++) { const e = Math.min(1, (i - a + seg * 0.2) / (seg * 0.3), (b + seg * 0.2 - i) / (seg * 0.35)); part[i] = src[i] * Math.max(0, e); } v.forEach((f, j) => { const y = biquad(part, sr, 'bp', f, 5 + j * 2); for (let i = 0; i < n; i++) out[i] += y[i] * [1.5, 1.1, 0.5][j]; }); });
    return env(out, sr, (t) => Math.min(1, t * 60, (T - t) * 14));
  }

  // ------------------------------------------------------------ playback
  play(name, { gain = 1, pos = null, rate = 1, wet = 0.35, delay = 0, lp = 0 } = {}) {
    if (!this.ctx || !this.s[name] || this.ctx.state !== 'running') return null;
    const c = this.ctx, list = this.s[name], src = c.createBufferSource(), g = c.createGain();
    src.buffer = list[(Math.random() * list.length) | 0]; src.playbackRate.value = rate * rand(0.965, 1.035);
    let out = g;
    if (lp) { const f = c.createBiquadFilter(); f.type = 'lowpass'; f.frequency.value = lp; g.connect(f); out = f; }
    if (pos) {
      const p = c.createPanner(); p.panningModel = 'equalpower'; p.distanceModel = 'inverse'; p.refDistance = 1.6; p.rolloffFactor = 1.1;
      p.positionX.value = pos.x; p.positionY.value = pos.y; p.positionZ.value = pos.z; out.connect(p); p.connect(this.bus);
    } else out.connect(this.bus);
    const w = c.createGain(); w.gain.value = wet; out.connect(w).connect(this.wet);
    g.gain.value = gain; src.connect(g); src.start(c.currentTime + delay);
    return src;
  }

  ownShot() {
    this.play('shot', { gain: 1.5, wet: 1.1 }); this.play('action', { gain: 0.5, delay: 0.03, wet: 0.2 });
    this.duck(0.34);
  }
  farShot(pos, blocked, dist) {
    const near = clamp(1 - dist / 22, 0, 1);
    this.play(near > 0.35 && !blocked ? 'shot' : 'shotFar', { gain: 1.3 + near * 1.3, pos, wet: 1.6, lp: blocked ? 1500 : 0 });
    this.duck(0.65 - near * 0.25);
  }
  blast(pos, d) { this.play('boom', { gain: 3.4, pos, wet: 2 }); this.duck(0.12); if (d < 26) this.ring(1.5 - d / 26); }
  duck(k) { this.agcHit = Math.max(this.agcHit, 1 - k); }

  /** 0..1 how deafened the wearer is: low-passes the world and adds a faint ring. */
  ring(k) { this.deaf = Math.max(this.deaf || 0, k); }

  ambience() {
    const c = this.ctx, sr = this.sr, n = sr * 9, w = white(n), y = biquad(biquad(w, sr, 'lp', 210), sr, 'hp', 60), h = biquad(white(n), sr, 'bp', 5200, 0.4), wind = biquad(white(n), sr, 'bp', 420, 0.7);
    for (let i = 0; i < n; i++) { const t = i / sr, k = 6.2832 / 9; y[i] = y[i] * 0.9 + h[i] * 0.022 + wind[i] * 0.14 * (0.5 + 0.5 * Math.sin(t * k * 2) * Math.sin(t * k * 3 + 1)); }
    const f = (0.4 * sr) | 0; for (let i = 0; i < f; i++) { const k = i / f; y[i] = y[i] * k + y[n - f + i] * (1 - k); }
    const s = c.createBufferSource(); s.buffer = this.buf(y.subarray(0, n - f)); s.loop = true; const g = c.createGain(); g.gain.value = 0.34; s.connect(g).connect(this.bus); s.start();
    this.tone = c.createOscillator(); this.tone.frequency.value = 4300; this.toneG = c.createGain(); this.toneG.gain.value = 0; this.tone.connect(this.toneG).connect(this.master); this.tone.start();
    this.buzz = c.createOscillator(); this.buzz.type = 'sawtooth'; this.buzz.frequency.value = 100; const bf = c.createBiquadFilter(); bf.type = 'bandpass'; bf.frequency.value = 1900; bf.Q.value = 0.8;
    this.buzzP = c.createPanner(); this.buzzP.refDistance = 0.8; this.buzzP.rolloffFactor = 1.8; const bg = c.createGain(); bg.gain.value = 0.05; this.buzz.connect(bf).connect(bg).connect(this.buzzP).connect(this.bus); this.buzz.start();
    this.nextDrip = 2;
  }

  update(dt, listener, zone, lamps) {
    const c = this.ctx; if (!c || c.state !== 'running') return;
    const L = c.listener, p = listener.position, m = listener.matrixWorld.elements;
    const set = (a, v) => { if (a) a.value = v; };
    if (L.positionX) { set(L.positionX, p.x); set(L.positionY, p.y); set(L.positionZ, p.z); set(L.forwardX, -m[8]); set(L.forwardY, -m[9]); set(L.forwardZ, -m[10]); set(L.upX, m[4]); set(L.upY, m[5]); set(L.upZ, m[6]); } else { L.setPosition(p.x, p.y, p.z); L.setOrientation(-m[8], -m[9], -m[10], m[4], m[5], m[6]); }
    const big = zone === 'hall' ? 1 : zone === 'bay' ? 0.7 : zone === 'corr' ? 0.32 : 0.12, t = c.currentTime;
    this.sendHall.gain.setTargetAtTime(big, t, 0.25); this.sendRoom.gain.setTargetAtTime(1 - big * 0.75, t, 0.25);
    this.agcHit *= Math.exp(-dt * 1.5); this.agc.gain.setTargetAtTime(1 - this.agcHit, t, this.agcHit > 0.3 ? 0.012 : 0.09);
    this.deaf = (this.deaf || 0) * Math.exp(-dt * 0.42);
    this.muffle.frequency.setTargetAtTime(lerp(18000, 900, clamp(this.deaf, 0, 1) ** 0.5), t, 0.05); this.toneG.gain.setTargetAtTime(clamp(this.deaf, 0, 1) ** 1.5 * 0.05, t, 0.05);
    let best = null, bd = 1e9; for (const l of lamps) { if (!l.on) continue; const d = Math.hypot(l.x - p.x, -l.y - p.z); if (d < bd) { bd = d; best = l; } }
    if (best) { set(this.buzzP.positionX, best.x); set(this.buzzP.positionY, best.z); set(this.buzzP.positionZ, -best.y); }
    if ((this.nextDrip -= dt) < 0) { this.nextDrip = rand(1.2, 5.5); this.play('drip', { gain: 0.5, wet: 1.4, pos: { x: p.x + rand(-9, 9), y: 0.3, z: p.z + rand(-9, 9) } }); }
  }
}
