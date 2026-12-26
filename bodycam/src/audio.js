// Recordings (a 9 mm pistol, boots on a factory floor, breath, water) with synthesis
// for what nobody records, placed around the listener and then pushed through the
// microphone of a body-worn camera (see mic.js).
import { clamp, lerp, rand } from './util.js';
import { BodyMic } from './mic.js';

const BANK = new URL('../assets/audio/bank.bin', import.meta.url).href, SOUND = 343;
/** What to play instead until the recordings have arrived, or if they never do. */
const SPARE = { shotMid: 'shotFar', rack: 'slide', dry: 'click', gear: 'cloth', thud: 'fall', inhale: 'breath', exhale: 'breath', pantIn: 'breath', pantOut: 'breath', creak: 'cloth', tick: 'click', bump: 'step', metalhit: 'metal', settle: 'cloth', key: 'click', tail: 'click', doorslam: 'fall', doorbash: 'fall', doorshut: 'knock', doorpush: 'knock', doorcreak: 'scrape' };
const IDX = [-1, -1, -1, -1, 2, 4, 6, 8], STEPS = [7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767];
/** Four bits a sample back to sound. */
function unpack(b, at, n, gain) {
  const y = new Float32Array(n); let p = 0, i = 0; gain /= 32000;
  for (let k = 0; k < n; k++) { const c = (b[at + (k >> 1)] >> ((k & 1) << 2)) & 15, s = STEPS[i]; let d = s >> 3; if (c & 4) d += s; if (c & 2) d += s >> 1; if (c & 1) d += s >> 2; p = clamp(c & 8 ? p - d : p + d, -32768, 32767); i = clamp(i + IDX[c & 7], 0, 88); y[k] = p * gain; }
  return y;
}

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
  /** The packer's four bits, for anybody else who keeps recordings. */
  unpack(b, at, n, gain) { return unpack(b, at, n, gain); }
  constructor(simple = false) { this.ctx = null; this.volume = 1; this.simple = simple; this.world = null; this.ear = { x: 0, y: 1.4, z: 0 }; this.fwd = { x: 0, z: -1 }; this.right = { x: 1, z: 0 }; this.known = new Map(); this.bank = fetch(BANK).then((r) => (r.ok ? r.arrayBuffer() : null)).catch(() => null); this.knock = (n, gain, rate = 1, delay = 0) => this.play(n, { gain, rate, delay, body: true }); }

  start() {
    if (this.ctx) { this.ctx.resume(); return; }
    const AC = window.AudioContext || window.webkitAudioContext; if (!AC) return;
    const c = (this.ctx = new AC({ latencyHint: 'interactive' })), sr = (this.sr = c.sampleRate);
    this.mic = new BodyMic(c); this.bus = this.mic.air;
    // What the wearer's own ears do to it after a blast, and the volume control.
    this.muffle = c.createBiquadFilter(); this.muffle.type = 'lowpass'; this.muffle.frequency.value = 18000; this.master = c.createGain(); this.master.gain.value = 0.9 * this.volume;
    this.mic.out.connect(this.muffle).connect(this.master).connect(c.destination);
    if (!this.simple) { const p = c.createPanner(); p.panningModel = 'HRTF'; p.connect(this.master); } // the tables for hearing direction take a moment to load
    // Two rooms, cross-faded as the player moves between them.
    this.sendHall = c.createGain(); this.sendRoom = c.createGain(); this.sendHall.gain.value = 0; this.sendRoom.gain.value = 1;
    this.wet = c.createGain(); this.wet.gain.value = 1;
    for (const [send, ir, g] of [[this.sendHall, this.ir(2.9, 0.022, 3400, 9), 1.15], [this.sendRoom, this.ir(0.75, 0.005, 5200, 5), 0.9]]) {
      const cv = c.createConvolver(); cv.buffer = ir; const o = c.createGain(); o.gain.value = g; this.wet.connect(send); send.connect(cv).connect(o).connect(this.bus);
    }
    this.build();
    this.ambience();
    this.bank.then((b) => b && this.recordings(b));
  }

  /** Real recordings take the place of the synthesised ones of the same name. */
  recordings(b) {
    const n = new DataView(b).getUint32(0, true), head = JSON.parse(new TextDecoder().decode(new Uint8Array(b, 4, n))), bytes = new Uint8Array(b, 4 + n), out = {};
    for (const [name, list] of Object.entries(head.s)) out[name] = list.map(([at, len, gain]) => { const y = unpack(bytes, at, len, gain), x = this.ctx.createBuffer(1, len, head.rate); x.copyToChannel(y, 0); return x; });
    const { rub, wind, air, ...rest } = out; Object.assign(this.s, rest); if (air) this.quiet(air); this.mic.loops(rub, wind[0]); this.real = true;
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
    S.smash = many(3, () => { const n = N(1.5), b = rand(0.9, 1.12); return mix(n, [env(biquad(white(N(0.2)), sr, 'hp', 2400), sr, (t) => Math.exp(-t / 0.018)), 1.7], [ring(n, [2350 * b, 3480 * b, 4890 * b, 6720 * b, 8840 * b], [0.09, 0.075, 0.06, 0.05, 0.035]), 0.22], [grains(n, 130, 2600, 10500, 0.007), 0.42], [env(biquad(white(N(0.1)), sr, 'bp', 620, 0.8), sr, (t) => Math.exp(-t / 0.02)), 0.8]); });
    S.can = many(4, () => { const n = N(0.3), b = rand(0.88, 1.15); return mix(n, [ring(n, [1130 * b, 1870 * b, 2960 * b, 4420 * b, 6100 * b], [0.05, 0.042, 0.034, 0.022, 0.014], [0.6, 1, 0.9, 0.6, 0.4]), 0.3], [env(biquad(white(n), sr, 'hp', 1800), sr, (t) => Math.exp(-t / 0.0035)), 0.9]); });
    S.hollow = many(4, () => { const n = N(0.3), b = rand(0.86, 1.16); return mix(n, [ring(n, [188 * b, 402 * b, 731 * b, 1290 * b], [0.05, 0.036, 0.022, 0.012], [1, 0.8, 0.6, 0.35]), 0.42], [env(biquad(white(n), sr, 'bp', 1500, 0.5), sr, (t) => Math.exp(-t / 0.007)), 1.1]); });
    S.card = many(4, () => { const n = N(0.3); return mix(n, [env(biquad(white(n), sr, 'lp', 340), sr, (t) => Math.exp(-t / 0.04)), 2.4], [env(biquad(white(n), sr, 'bp', 1700, 0.4), sr, (t) => Math.exp(-t / 0.03)), 0.5]); });
    S.knock = many(4, () => { const n = N(0.22), b = rand(0.85, 1.2); return mix(n, [ring(n, [310 * b, 702 * b, 1260 * b, 2090 * b], [0.028, 0.02, 0.012, 0.007], [1, 0.8, 0.5, 0.3]), 0.5], [env(white(n), sr, (t) => Math.exp(-t / 0.002)), 0.6]); });
    S.scrape = many(4, () => { const n = N(0.3), f = rand(700, 1500), s = rand(120, 190); return env(biquad(white(n), sr, 'bp', f, 1.4), sr, (t) => 1.5 * Math.sin(Math.min(1, t / 0.3) * 3.14) * (0.35 + 0.65 * Math.abs(Math.sin(t * s) * Math.sin(t * 37)))); });
    S.cloth = many(5, (i) => { const n = N(0.42), s = rand(0, 60); return env(biquad(biquad(white(n), sr, 'hp', 1100), sr, 'lp', 4200), sr, (t) => 0.5 * Math.sin(Math.min(1, t / 0.42) * 3.14) * (0.45 + 0.55 * Math.sin(t * 47 + s) * Math.sin(t * 91 + s * i))); });
    S.concrete = many(4, () => { const n = N(0.55); return mix(n, [env(biquad(white(n), sr, 'bp', 1900, 0.5), sr, (t) => Math.exp(-t / 0.012)), 2.4], [env(biquad(white(n), sr, 'lp', 500), sr, (t) => Math.exp(-t / 0.03)), 2], [grains(n, 60, 1400, 7000, 0.0016), 0.35]); });
    S.metal = many(3, () => { const n = N(0.8), b = rand(0.8, 1.3); return mix(n, [ring(n, [620 * b, 1130 * b, 1910 * b, 2870 * b, 4300 * b], [0.22, 0.16, 0.12, 0.07, 0.04], [0.6, 0.9, 1, 0.8, 0.5]), 0.28], [env(white(n), sr, (t) => Math.exp(-t / 0.004)), 0.9]); });
    S.whiz = many(4, () => { const n = N(0.2), f = rand(2400, 3400), hi = biquad(white(n), sr, 'bp', f * 1.25, 2.2), lo = biquad(white(n), sr, 'bp', f * 0.8, 2.2), y = new Float32Array(n); for (let i = 0; i < n; i++) { const t = i / sr - 0.05, k = clamp(t / 0.02 + 0.5, 0, 1); y[i] = lerp(hi[i], lo[i], k) * (t < 0 ? Math.exp(t / 0.006) * 0.5 : Math.exp(-t / 0.026)) * 2.6 + (t > 0 ? (Math.random() * 2 - 1) * Math.exp(-t / 0.0011) * 1.1 : 0); } return y; });
    S.flesh = many(3, () => { const n = N(0.2); return mix(n, [env(biquad(white(n), sr, 'lp', 420), sr, (t) => Math.exp(-t / 0.03)), 4], [env(biquad(white(n), sr, 'bp', 1300, 0.6), sr, (t) => Math.exp(-t / 0.012)), 1]); });
    // What a chest feels of its own pistol, a plate carrier taking a round, a helmet, a bullet leaving steel, and plaster coming down.
    S.thump = many(3, () => { const n = N(0.34), y = new Float32Array(n), f = rand(44, 52); let ph = 0; for (let i = 0; i < n; i++) { const t = i / sr; ph += 6.2832 * (f + 120 * Math.exp(-t / 0.016)) / sr; y[i] = Math.sin(ph) * Math.exp(-t / 0.075); } return drive(mix(n, [y, 1.5], [env(biquad(white(n), sr, 'lp', 340), sr, (t) => Math.exp(-t / 0.022)), 2.2]), 1.6, 0.8); });
    S.plate = many(3, () => { const n = N(0.3), b = rand(0.88, 1.14); return mix(n, [env(biquad(white(n), sr, 'lp', 520), sr, (t) => Math.exp(-t / 0.022)), 4.4], [ring(n, [410 * b, 905 * b, 1530 * b, 2480 * b], [0.030, 0.022, 0.014, 0.009], [1, 0.8, 0.5, 0.3]), 0.34], [env(white(n), sr, (t) => Math.exp(-t / 0.0022)), 0.8]); });
    S.helmet = many(3, () => { const n = N(0.3), b = rand(0.9, 1.12); return mix(n, [ring(n, [760 * b, 1720 * b, 2930 * b, 4350 * b], [0.045, 0.034, 0.020, 0.012], [0.9, 1, 0.6, 0.3]), 0.32], [env(biquad(white(n), sr, 'bp', 1500, 0.6), sr, (t) => Math.exp(-t / 0.010)), 1.8], [env(biquad(white(n), sr, 'lp', 460), sr, (t) => Math.exp(-t / 0.03)), 2.4]); });
    S.rico = many(4, () => { const n = N(0.62), y = new Float32Array(n), f0 = rand(2300, 3300), k = rand(0.16, 0.30), w = rand(38, 74); let ph = 0; for (let i = 0; i < n; i++) { const t = i / sr; ph += 6.2832 * f0 * (0.36 + 0.64 * Math.exp(-t / k)) / sr; y[i] = (Math.sin(ph) + 0.35 * Math.sin(ph * 2.03)) * (0.6 + 0.4 * Math.sin(6.2832 * w * t)) * Math.min(1, t * 220) * Math.exp(-t / 0.15) * 0.34; } return mix(n, [y, 1], [env(biquad(white(n), sr, 'bp', 3600, 0.8), sr, (t) => Math.exp(-t / 0.05)), 0.25]); });
    S.chips = many(4, () => { const n = N(0.95), y = grains(n, 34, 1500, 6200, 0.0022); return biquad(mix(n, [y, 0.7], [env(biquad(white(n), sr, 'bp', 3000, 0.4), sr, (t) => Math.min(1, t * 40) * Math.exp(-t / 0.16)), 0.18]), sr, 'hp', 900); });
    // Just faster than sound: a hard tick with nothing in front of it.
    S.crack = many(4, () => { const n = N(0.16), y = new Float32Array(n), L = N(rand(0.00025, 0.0004)); for (let i = 0; i < L; i++) y[i] = 1 - 2 * i / L; return drive(mix(n, [y, 3], [env(white(n), sr, (t) => Math.exp(-t / 0.0016)), 1.6], [env(biquad(white(n), sr, 'hp', 1900), sr, (t) => Math.exp(-t / 0.016)), 0.55]), 1.5, 0.95); });
    S.fall = many(3, () => { const n = N(0.6), o = N(rand(0.12, 0.2)); const th = env(biquad(white(n), sr, 'lp', 150), sr, (t) => Math.exp(-t / 0.06)); return mix(n, [th, 9], [th, 5, o], [env(biquad(white(n), sr, 'bp', 1500, 0.5), sr, (t) => Math.exp(-t / 0.09)), 0.5]); });
    S.drip = many(4, () => { const n = N(0.12), f = rand(900, 1900), y = new Float32Array(n); let ph = 0; for (let i = 0; i < n; i++) { const t = i / sr; ph += 6.2832 * f * (1 + t * 7) / sr; y[i] = Math.sin(ph) * Math.exp(-t / 0.018) * 0.4; } return y; });
    S.splash = many(5, () => { // a boot into a film of water: a slap, then loose drops
      const n = N(0.42), y = mix(n, [env(biquad(white(n), sr, 'bp', rand(1500, 2300), 0.5), sr, (t) => Math.min(1, t / 0.004) * Math.exp(-t / 0.045)), 1.1], [env(biquad(white(n), sr, 'hp', 3800), sr, (t) => Math.min(1, t / 0.012) * Math.exp(-t / 0.11)), 0.32]);
      for (let k = 0; k < 9; k++) { const at = N(rand(0.03, 0.26)), f = rand(1100, 3600), a = rand(0.04, 0.16); let ph = 0; for (let i = 0; i < N(0.05) && at + i < n; i++) { const t = i / sr; ph += 6.2832 * f * (1 + t * 9) / sr; y[at + i] += Math.sin(ph) * Math.exp(-t / 0.010) * a; } } return y; });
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

  // ------------------------------------------------------------ where a sound comes from
  /**
   * Straight to the ear if nothing is in the way. Otherwise round the corner: the sound has further
   * to go, loses its edge at every bend, and seems to come from the doorway it arrives through.
   */
  hear(pos) {
    const e = this.ear, w = this.world, dx = pos.x - e.x, dy = (pos.y ?? 1) - e.y, dz = pos.z - e.z, d = Math.hypot(dx, dy, dz) || 0.01, open = { x: pos.x, y: pos.y ?? 1, z: pos.z, d, g: 1, lp: 0, vis: true };
    if (!w || d < 1.2 || w.clear(e, pos)) return open;
    const key = [pos.x, pos.z, e.x, e.z].map((v) => Math.round(v * 1.25)).join(), old = this.known.get(key); if (old) return old;
    const wall = { x: pos.x, y: pos.y ?? 1, z: pos.z, d, g: 0.16, lp: 380, vis: false }, P = d < 60 ? w.path(e, pos) : null; let r = wall;
    if (P && P.length > 1) {
      let c = 1; const q = { x: 0, y: 1.45, z: 0 }; for (let i = P.length - 1; i > 0; i--) { q.x = P[i].x; q.z = P[i].z; if (w.clear(e, q)) { c = i; break; } }
      let L = Math.hypot(P[c].x - e.x, P[c].z - e.z), turn = 0, ax = P[c].x - e.x, az = P[c].z - e.z; for (let i = c + 1; i < P.length; i++) { const bx = P[i].x - P[i - 1].x, bz = P[i].z - P[i - 1].z, l = Math.hypot(bx, bz); L += l; if (l > 0.4) { turn += Math.abs(Math.atan2(ax * bz - az * bx, ax * bx + az * bz)); ax = bx; az = bz; } }
      const D = Math.max(d, L), k = Math.exp(-turn * 0.42), l = Math.hypot(P[c].x - e.x, P[c].z - e.z) || 1; if (k * d / D > wall.g) r = { x: e.x + (P[c].x - e.x) / l * D, y: e.y, z: e.z + (P[c].z - e.z) / l * D, d: D, g: k, lp: 5200 * Math.exp(-turn * 0.75) + 420, vis: false };
    }
    if (this.known.size > 160) this.known.clear(); this.known.set(key, r); return r;
  }

  /** How loud and how dull something is from there, and on which side. The wearer's own body stands between the microphone and whatever is behind. */
  spot(h, carry = 1, lp = 0) {
    const e = this.ear, l = Math.hypot(h.x - e.x, h.z - e.z) || 1, near = h.g * 1.6 / (1.6 + Math.max(0, h.d - 1.6) * 1.1 / carry), back = h.d < 0.7 ? 0 : clamp(-((h.x - e.x) * this.fwd.x + (h.z - e.z) * this.fwd.z) / l * 1.25 + 0.05, 0, 1);
    return { near, back, top: Math.min(lp || 2e4, h.lp || 2e4, (1300 + 13500 * Math.exp(-h.d / 13)) * 0.2 ** back), pan: clamp(((h.x - e.x) * this.right.x + (h.z - e.z) * this.right.z) / l * 0.62, -0.62, 0.62) };
  }

  // ------------------------------------------------------------ playback
  /**
   * `pos` places it in the building, `to` is where it has moved to a tenth of a second later,
   * `body` sends it through the case of the camera instead of the air, `carry` is how slowly it fades with distance.
   */
  play(name, { gain = 1, pos = null, rate = 1, wet = 0.35, delay = 0, lp = 0, body = false, to = null, carry = 1, h = null } = {}) {
    if (!this.ctx || this.ctx.state !== 'running') return null; const list = this.s[name] || this.s[SPARE[name]]; if (!list) return null;
    const c = this.ctx, src = c.createBufferSource(), g = c.createGain(); src.buffer = list[(Math.random() * list.length) | 0]; src.playbackRate.value = rate * rand(0.965, 1.035); src.connect(g); let out = g, send = wet; g.gain.value = gain;
    if (body) { g.connect(this.mic.body); src.start(c.currentTime + delay); return src; }
    if (pos) {
      h ||= this.hear(pos); const e = this.ear, { near, back, top, pan } = this.spot(h, carry, lp); if (near * gain < 0.003) return null;
      const f = c.createBiquadFilter(); f.type = 'lowpass'; f.Q.value = 0.5; f.frequency.value = top; g.connect(f); out = f;
      const a = c.createGain(), p = c.createPanner(); a.gain.value = near * (1 - 0.32 * back); p.panningModel = this.simple ? 'equalpower' : 'HRTF'; p.rolloffFactor = 0; p.positionX.value = h.x; p.positionY.value = h.y; p.positionZ.value = h.z; f.connect(a).connect(p); let q = p;
      // A small microphone hears less of a side than a head does, but the player needs to know where to look.
      if (!this.simple && c.createStereoPanner && h.d > 0.7) { q = c.createStereoPanner(); q.pan.value = pan; p.connect(q); if (to) q.pan.linearRampToValueAtTime(clamp(((to.x - e.x) * this.right.x + (to.z - e.z) * this.right.z) / 3 * 0.62, -0.62, 0.62), c.currentTime + delay + 0.1); } q.connect(this.bus);
      if (h.d > 4) delay += h.d / SOUND; send *= near ** 0.8 * (h.vis ? 1 : 0.7);
      if (to) { const t = c.currentTime + delay; for (const [q, u, v] of [[p.positionX, h.x, to.x], [p.positionY, h.y, to.y], [p.positionZ, h.z, to.z]]) { q.setValueAtTime(u, t); q.linearRampToValueAtTime(v, t + 0.1); } }
    } else if (lp) { const f = c.createBiquadFilter(); f.type = 'lowpass'; f.frequency.value = lp; g.connect(f); out = f; f.connect(this.bus); } else g.connect(this.bus);
    if (send > 0.01) { const w = c.createGain(); w.gain.value = send; out.connect(w).connect(this.wet); }
    src.start(c.currentTime + delay); return src;
  }

  ownShot(room = 0) {
    this.play('shot', { gain: 1.7, wet: 1.05 }); this.play('action', { gain: 0.5, delay: 0.031, wet: 0.2 }); this.knock('thump', 1.15, rand(0.92, 1.06)); this.knock('bump', 0.6, rand(0.8, 0.95), 0.03); this.knock('tick', 0.6, 1, 0.045); if (Math.random() < 0.6) this.knock('cloth', 0.6, rand(1, 1.2), 0.05);
    // In a big hall the far wall answers.
    if (room) { this.play('shotFar', { gain: 0.34, wet: 0.9, delay: 0.10 + room * 0.05, rate: rand(0.94, 1.02), lp: 1900 }); this.play('shotFar', { gain: 0.17, wet: 1.1, delay: 0.23 + room * 0.08, rate: rand(0.88, 0.96), lp: 1100 }); }
    this.duck(0.42, 0.10);
  }
  /** Somebody else's shot, either side's: loud and torn close by, a flat crack across the hall, a thud through a wall. */
  farShot(pos) {
    const h = this.hear(pos), near = clamp(1 - h.d / 22, 0, 1); this.play(h.vis && h.d < 4.5 ? 'shot' : h.d < 20 ? 'shotMid' : 'shotFar', { gain: 0.72 + near * 0.1, pos, h, wet: 1.1, carry: 1.45, rate: rand(0.97, 1.03) });
    this.duck(1 - (0.12 + 0.5 * near * near) * h.g, 0.05 + h.d / SOUND); this.voices?.shot(pos);
  }
  /** A bullet going by: the small crack of something just faster than sound, and the tear of the air behind it. */
  whiz(from, to, near = 0.5) {
    const h = { x: from.x, y: from.y, z: from.z, d: 1.4, g: 1, lp: 0, vis: true }; this.play('crack', { gain: 0.9 + near * 1.7, wet: 0.7, pos: from, h: { ...h } }); this.play('whiz', { gain: 1.5 + near * 1.6, wet: 0.25, pos: from, to, h });
    if (near > 0.45) { this.knock('tick', 0.5 * near, rand(0.8, 1.1)); this.duck(1 - 0.35 * near, 0.05); }
  }
  blast(pos, d) { this.play('boom', { gain: 3.4, pos, wet: 2, carry: 3 }); this.duck(0.12); if (d < 26) this.ring(1.5 - d / 26); this.mic?.jolt(clamp(1.6 - d / 24, 0.2, 1.4), this.knock, 1); }
  duck(k, wait) { this.mic?.duck(k, wait); }

  /** 0..1 how deafened the wearer is: low-passes the world and adds a faint ring. */
  ring(k) { this.deaf = Math.max(this.deaf || 0, k); }

  /** The recorded emptiness of a hall takes over from the made-up one: two long takes, out of step, so it never comes round the same. */
  quiet(list) {
    const c = this.ctx, t = c.currentTime, level = (b) => { const x = b.getChannelData(0); let s = 0; for (let i = 0; i < x.length; i += 7) s += x[i] * x[i]; return Math.sqrt(s / (x.length / 7)); };
    this.room?.gain.setTargetAtTime(0.03, t, 1.5); list.forEach((b, i) => { const s = c.createBufferSource(), g = c.createGain(); s.buffer = b; s.loop = true; s.playbackRate.value = i ? 0.94 : 1; g.gain.setValueAtTime(0, t); g.gain.linearRampToValueAtTime(0.0085 / level(b), t + 4); s.connect(g).connect(this.bus); s.start(0, Math.random() * b.duration); });
  }

  ambience() {
    const c = this.ctx, sr = this.sr, n = sr * 9, w = white(n), y = biquad(biquad(w, sr, 'lp', 210), sr, 'hp', 60), h = biquad(white(n), sr, 'bp', 5200, 0.4), wind = biquad(white(n), sr, 'bp', 420, 0.7);
    for (let i = 0; i < n; i++) { const t = i / sr, k = 6.2832 / 9; y[i] = y[i] * 0.9 + h[i] * 0.022 + wind[i] * 0.14 * (0.5 + 0.5 * Math.sin(t * k * 2) * Math.sin(t * k * 3 + 1)); }
    const f = (0.4 * sr) | 0; for (let i = 0; i < f; i++) { const k = i / f; y[i] = y[i] * k + y[n - f + i] * (1 - k); }
    const s = c.createBufferSource(); s.buffer = this.buf(y.subarray(0, n - f)); s.loop = true; const g = (this.room = c.createGain()); g.gain.value = 0.15; s.connect(g).connect(this.bus); s.start();
    this.tone = c.createOscillator(); this.tone.frequency.value = 4300; this.toneG = c.createGain(); this.toneG.gain.value = 0; this.tone.connect(this.toneG).connect(this.master); this.tone.start();
    this.buzz = c.createOscillator(); this.buzz.type = 'sawtooth'; this.buzz.frequency.value = 100; const bf = c.createBiquadFilter(); bf.type = 'bandpass'; bf.frequency.value = 1900; bf.Q.value = 0.8;
    this.buzzP = c.createPanner(); this.buzzP.refDistance = 0.8; this.buzzP.rolloffFactor = 1.8; const bg = c.createGain(); bg.gain.value = 0.05; this.buzz.connect(bf).connect(bg).connect(this.buzzP).connect(this.bus); this.buzz.start();
    this.nextDrip = 2;
  }

  update(dt, listener, zone, lamps) {
    const c = this.ctx; if (!c || c.state !== 'running') return;
    const L = c.listener, p = listener.position, m = listener.matrixWorld.elements, l = Math.hypot(m[8], m[10]) || 1; Object.assign(this.ear, { x: m[12], y: m[13], z: m[14] }); this.fwd.x = -m[8] / l; this.fwd.z = -m[10] / l; this.right.x = -this.fwd.z; this.right.z = this.fwd.x;
    const set = (a, v) => { if (a) a.value = v; };
    if (L.positionX) { set(L.positionX, m[12]); set(L.positionY, m[13]); set(L.positionZ, m[14]); set(L.forwardX, -m[8]); set(L.forwardY, -m[9]); set(L.forwardZ, -m[10]); set(L.upX, m[4]); set(L.upY, m[5]); set(L.upZ, m[6]); } else { L.setPosition(m[12], m[13], m[14]); L.setOrientation(-m[8], -m[9], -m[10], m[4], m[5], m[6]); }
    this.mic.move(dt, m, this.knock); this.mic.update(dt);
    const big = zone === 'hall' ? 1 : zone === 'bay' ? 0.7 : zone === 'corr' ? 0.32 : 0.12, t = c.currentTime;
    this.sendHall.gain.setTargetAtTime(big, t, 0.25); this.sendRoom.gain.setTargetAtTime(1 - big * 0.75, t, 0.25);
    this.deaf = (this.deaf || 0) * Math.exp(-dt * 0.42);
    this.muffle.frequency.setTargetAtTime(lerp(18000, 900, clamp(this.deaf, 0, 1) ** 0.5), t, 0.05); this.toneG.gain.setTargetAtTime(clamp(this.deaf, 0, 1) ** 1.5 * 0.05, t, 0.05);
    let best = null, bd = 1e9; for (const l of lamps) { if (!l.on) continue; const d = Math.hypot(l.x - p.x, -l.y - p.z); if (d < bd) { bd = d; best = l; } }
    if (best) { set(this.buzzP.positionX, best.x); set(this.buzzP.positionY, best.z); set(this.buzzP.positionZ, -best.y); }
    if ((this.nextDrip -= dt) < 0) { this.nextDrip = rand(1.2, 5.5); if (Math.random() < 0.4) this.play('drip', { gain: 0.3, wet: 1.4, pos: { x: p.x + rand(-9, 9), y: 0.3, z: p.z + rand(-9, 9) } }); }
  }
}
