// People who talk. Nine voices and a dispatcher, all in Russian, heard the way a camera
// on a chest hears them:
//   the wearer    through the breastbone and from under the chin, and too loud when shouting
//   people near   thin and hard, darker when they face away, and they tear when they yell close by
//   far away      whatever comes round the corners, with the room on top
//   the radio     a small speaker on the same vest: narrow, crushed, hiss, a click and a tail
// Everybody has one mouth: a hit stops a sentence, and so does running out of breath.
import { Vector3 } from 'three';
import { clamp, lerp, pick, rand } from './util.js';

const M0 = new Vector3();
const FILE = new URL('../assets/audio/voice.bin', import.meta.url).href;
/** Which recorded person stands behind which name. */
const CAST = { Marek: 'anton', Orlov: 'vital', Danko: 'alex', Levin: 'andrii', Sergei: 'red1', Petrov: 'red2', Sokol: 'red3', Varga: 'red4', Dragan: 'red1' };
const SHIFT = { Dragan: 0.925, Orlov: 1.01, Levin: 0.985 };
/** How it leaves the mouth: how loud, how much of the room answers, how far it carries, and whether it can interrupt. */
const YELL = [2.3, 1.15, 1.7, 2], TALK = [0.85, 0.6, 1, 1], HUSH = [0.5, 0.5, 0.7, 1], PAIN = [2.0, 1.1, 1.5, 4], WEAK = [0.6, 0.6, 1, 3], AIR = [0.30, 0.25, 0.7, 0];
const HOW = { copy: TALK, hold: TALK, tape: TALK, swap: TALK, clean: TALK, ready: HUSH, go: HUSH, wake: TALK, gone: HUSH, hear: HUSH, set: TALK, holding: TALK, down: TALK, clear: TALK, cuff: TALK, start: TALK, fired: TALK, close: TALK, empty: TALK, chat: TALK, comeon: TALK, scream: PAIN, ouch: PAIN, cry: PAIN, leg: PAIN, hurt: YELL, groan: WEAK, gasp: WEAK, moan: WEAK, help: WEAK, wheeze: AIR, pant: AIR, phew: AIR, cough: [0.75, 0.6, 1, 1], throat: [0.4, 0.4, 0.8, 0], effort: [0.6, 0.5, 1, 1], pull: [1.3, 0.9, 1.3, 1], haul: [0.75, 0.6, 1, 0], lens: [0.8, 0.5, 1, 3] };
const ONCE = new Set(['hear', 'near', 'curse', 'contact', 'angry', 'back', 'police', 'ready', 'lost', 'load']);
/** Said again in English under the picture until the recordings are here, or if they never come. */
const PLAIN = { contact: 'Contact!', one: 'I see one!', two: 'Two of them!', three: 'Three of them!', move: 'Moving!', flank: 'Going round!', load: 'Reloading!', pin: 'Keeping his head down!', hold: 'Holding here.', lost: 'Man down!', killed: 'He\'s down!', hurt: 'I\'m hit!', leg: 'My leg!', tape: 'Watch the tape. Blue is us, red is them.', swap: 'We swapped sides. Starting from here.', bombset: 'Bomb is set, hold them off!', bombdrop: 'Bomb is on the floor, pick it up!', bombA: 'They set the bomb, site A!', bombB: 'They set the bomb, site B!', copy: 'Copy.', clean: 'Clear.', police: 'Police! Show me your hands!', push: 'On me, move up!', jam: 'Jammed!', empty: 'I\'m empty, no rounds.', down: 'He\'s down.', clear: 'Building clear. Send the medics in.', cuff: 'Stay down, don\'t move.', fired: 'Shots fired, shots fired. Halden Works, main building.', start: 'Unit 12, going in.', dstart: 'Unit 12, Halden Works. Caller reports several armed people inside. Nearest backup is eight minutes away.', dfired: 'Copy, shots fired. Units are eight minutes out.', friendly: 'Don\'t shoot, friendly!' };

export class Voices {
  constructor(game) {
    this.g = game; this.a = game.audio; this.mouths = new Map(); this.bag = new Map(); this.cache = new Map(); this.waiting = []; this.airT = 0; this.air = null; this.chatT = rand(25, 50); this.checkT = 0; this.subs = true; this.said = new Map();
  }
  /** Eight megabytes of people: asked for once the building stands. */
  open() {
    return (this.file ||= fetch(FILE).then((r) => (r.ok ? r.arrayBuffer() : null)).catch(() => null).then((b) => { if (b) { const n = new DataView(b).getUint32(0, true), h = JSON.parse(new TextDecoder().decode(new Uint8Array(b, 4, n))); this.bytes = new Uint8Array(b, 4 + n); this.rate = h.rate; this.en = h.en; this.v = h.v; } }));
  }
  /** Recorded voice and pitch of whoever this is. */
  of(x) {
    if (x === this.g.player) return ['you', 1]; if (x === 'disp') return ['disp', 1]; if (x.name && CAST[x.name]) return [CAST[x.name], SHIFT[x.name] || 1]; const i = x.id || 0; return ['red' + (1 + i % 4), [1, 0.93, 1.05][(i / 4 | 0) % 3]];
  }
  /** The next clip of a line, never the same one twice running. Returns [buffer, English]. */
  clip(v, key) {
    const L = this.v?.[v]?.[key]; if (!L) return null; const id = v + key; let B = this.bag.get(id); if (!B?.length) { const last = this.lastOf?.[id]; B = L.map((_, i) => i).sort(() => Math.random() - 0.5); if (B.length > 1 && B[B.length - 1] === last) B.unshift(B.pop()); this.bag.set(id, B); }
    const i = B.pop(), [at, len, gain, t] = L[i]; (this.lastOf ||= {})[id] = i; const k = id + i; let b = this.cache.get(k); if (b) this.cache.delete(k); else { const y = this.a.unpack(this.bytes, at, len, gain); b = this.a.ctx.createBuffer(1, len, this.rate); b.copyToChannel(y, 0); } this.cache.set(k, b); if (this.cache.size > 90) this.cache.delete(this.cache.keys().next().value); return [b, this.en[t]];
  }
  /** Where the mouth is: a body on the floor speaks from the floor. */
  mouth(x) { const b = x.down && x.rig?.bones?.Head; return b ? M0.setFromMatrixPosition(b.matrixWorld) : x.eye; }
  get on() { return this.a.ctx?.state === 'running'; }
  /** Whether this one is saying something right now. */
  busy(x, rank = 0) { const m = this.mouths.get(x); return !!m && m.end > this.a.ctx.currentTime && m.rank >= rank; }

  // ------------------------------------------------------------------ the parts of the chain
  node(type, f, q = 0.707, g = 0) { const n = this.a.ctx.createBiquadFilter(); n.type = type; n.frequency.value = f; n.Q.value = q; n.gain.value = g; return n; }
  gain(v) { const n = this.a.ctx.createGain(); n.gain.value = v; return n; }
  chain(...n) { for (let i = 1; i < n.length; i++) n[i - 1].connect(n[i]); return n[n.length - 1]; }
  /** One handset on the vest, always there. Whatever goes in comes out of a speaker the size of a coin. */
  set() {
    if (this.air) return this.air; const c = this.a.ctx, inn = this.gain(1), drive = c.createWaveShaper(), n = 1025, k = new Float32Array(n); for (let i = 0; i < n; i++) { const v = (i / (n - 1) * 2 - 1) * 5; k[i] = Math.tanh(v * 1.5 + 0.12) - Math.tanh(0.12); } drive.curve = k; drive.oversample = '2x';
    const lim = c.createDynamicsCompressor(); lim.threshold.value = -30; lim.ratio.value = 12; lim.attack.value = 0.002; lim.release.value = 0.09; lim.knee.value = 4; const pre = this.gain(4.5), post = this.gain(1), hiss = this.gain(0), pop = this.gain(1), cone = this.gain(0.34);
    this.chain(inn, this.node('highpass', 360, 0.8), this.node('highpass', 330, 0.8), this.node('lowpass', 2900, 0.9), lim, pre, this.gain(0.2), drive, post); post.connect(cone); hiss.connect(cone); pop.connect(cone);
    // The cone itself: nothing low, a honk in the middle, a rattle on top. It sits on the same vest as the camera.
    const out = this.chain(cone, this.node('highpass', 420, 0.8), this.node('peaking', 1350, 1.6, 5), this.node('lowpass', 3400, 1.1)); out.connect(this.a.bus); const thro = this.gain(0.35); out.connect(thro).connect(this.a.mic.body); const w = this.gain(0.05); out.connect(w).connect(this.a.wet);
    if (this.a.s.hiss) { const s = c.createBufferSource(); s.buffer = this.a.s.hiss[0]; s.loop = true; s.connect(hiss); s.start(); } return (this.air = { inn, hiss, pop, post });
  }
  /** A click or a tail on the channel. */
  squelch(name, at, g = 1) { const L = this.a.s[name] || this.a.s.click, s = this.a.ctx.createBufferSource(), v = this.gain(g); s.buffer = pick(L); s.playbackRate.value = rand(0.94, 1.06); s.connect(v).connect(this.set().pop); s.start(Math.max(at, this.a.ctx.currentTime)); }

  // ------------------------------------------------------------------ speaking
  /**
   * `keys` is one line or several said in a row. Returns how long it takes, or 0 if nothing was said.
   * o: { radio: true | false | 'auto', sub: show the English, loud, rank, delay }
   */
  say(x, keys, o = {}) {
    if (!x || (x !== 'disp' && x !== this.g.player && !x.pos)) return 0; const a = this.a, me = x === this.g.player, L = [].concat(keys); const sub = o.sub ?? (me || x === 'disp' || x.team === 'blue'), name = me ? 'You' : x === 'disp' ? 'Dispatch' : x.name;
    if (!this.on) return 0; const now = a.ctx.currentTime, how = HOW[L[0]] || YELL, rank = o.rank ?? how[3]; if (this.busy(x, rank)) return 0;
    // Nobody says what somebody next to them has just said.
    const echo = (x.team || 'x') + L[0]; if (ONCE.has(L[0])) { if (now - (this.said.get(echo) ?? -9) < 2.6) return 0; this.said.set(echo, now); }
    if (!this.v) { this.plain(x, L[0], name, sub, how); return 1; } const [v, pitch] = this.of(x), clips = L.map((k) => this.clip(v, k)).filter(Boolean); if (!clips.length) return 0;
    this.hush(x); const text = clips.map((c) => c[1]).filter(Boolean).join(' '), mine = me || (this.g.match?.watch?.who === x && this.g.player.dead), h = mine || x === 'disp' ? null : a.hear(this.mouth(x));
    let radio = x === 'disp' || (o.radio === undefined || o.radio === 'auto' ? !mine && x.team === 'blue' && !(h.vis ? h.d < 13 : h.d < 5.5) && how !== HUSH && how !== PAIN && how !== WEAK && how !== AIR : !!o.radio && !mine); if (radio && now < this.airT) { if (x === 'disp') return 0; radio = false; } // somebody is on the channel already
    const M = { x, rank, src: [], end: 0, radio, key: L[0], how, loud: o.loud ?? 1 }, rate = pitch * rand(0.985, 1.015); let t = now + (o.delay || 0) + (radio ? 0.16 : 0.01);
    const heads = []; if (radio) heads.push(this.set().inn); if (x !== 'disp') heads.push(mine ? this.own(M, x) : this.natural(M, x, h)); const jog = (M.jog = this.gain(1)); for (const n of heads) jog.connect(n);
    clips.forEach(([b], i) => { const s = a.ctx.createBufferSource(); s.buffer = b; s.playbackRate.value = rate; s.connect(jog); s.start(t); M.src.push(s); t += b.duration / rate + (i < clips.length - 1 ? rand(-0.04, 0.10) : 0); }); M.end = t; M.from = now; this.mouths.set(x, M);
    if (radio) this.key(M, now + (o.delay || 0), t, x === 'disp' ? 0 : clamp(h.d / 60, 0, 1)); if (mine && me && how === YELL && Math.random() < 0.7) a.play('inhale', { gain: 0.32, wet: 0.02, rate: 1.3, delay: t - now + 0.06 });
    if (!me && how === YELL && this.g.match?.phase === 'live') this.g.noise(x.pos, 14, 'step', x); // the others have ears too
    if (sub && text && this.subs) this.g.say(name, text, Math.max(1.5, t - now + 0.5)); return t - now;
  }
  /** Before the recordings are here: the made-up voices, and the words underneath. */
  plain(x, key, name, sub, how) {
    const a = this.a, me = x === this.g.player, noise = how === PAIN || how === WEAK; if (how === AIR) return; if (me) a.play(noise ? 'grunt' : 'shoutOwn', { gain: how === YELL ? 0.9 : 0.4, wet: 0.5 }); else if (x === 'disp') a.play('radio', { gain: 0.6, wet: 0.03 }); else a.play(noise ? 'grunt' : 'shoutThem', { gain: how === YELL ? 0.85 : 0.4, pos: M0.copy(this.mouth(x)).clone(), wet: 1, carry: 1.3 });
    const t = PLAIN[x === 'disp' ? 'd' + key : key]; if (sub && t && this.subs && !noise) this.g.say(name, t, 2);
  }
  /** The wearer. The camera hangs a hand's width under the chin: bone and vest from inside, the rest from round the jaw. */
  own(M) {
    const loud = M.how === YELL || M.how === PAIN, c = this.gain(1), k = M.how[0] * M.loud, inn = this.gain(k * (loud ? 0.95 : 1.15)), out = this.gain(k * (loud ? 1.75 : 1.15)); this.chain(c, this.node('lowshelf', 220, 0.7, 5), this.node('peaking', 420, 0.9, 3), this.node('lowpass', 1500, 0.6), inn, this.a.mic.body);
    this.chain(c, this.node('highpass', 170), this.node('peaking', 700, 0.8, 2.5), this.node('lowpass', loud ? 4300 : 3200, 0.6), out, this.a.bus); const w = this.gain(k * M.how[1] * (loud ? 0.42 : 0.2)); c.connect(w).connect(this.a.wet); return c;
  }
  /** Somebody else in the building. Follows them while they speak. */
  natural(M, x, h) {
    const a = this.a, c = a.ctx, inn = this.gain(1), face = this.node('lowpass', 7000, 0.5), way = this.node('lowpass', 9000, 0.5), lvl = this.gain(0), p = c.createPanner(), send = this.gain(0); p.panningModel = a.simple ? 'equalpower' : 'HRTF'; p.rolloffFactor = 0; const st = !a.simple && c.createStereoPanner ? c.createStereoPanner() : null;
    // Studio voices are too full: a mouth across a room has no chest left in it, only the bark.
    this.chain(inn, this.node('highpass', M.how === YELL ? 240 : 170), this.node('peaking', 2100, 0.9, M.how === YELL ? 3.5 : 1.5), face, way, lvl, p); (st ? p.connect(st) : p).connect(a.bus); way.connect(send).connect(a.wet); Object.assign(M, { face, way, lvl, p, st, send, who: x }); this.place(M, h, 0); return inn;
  }
  /** Where they are now, which way they face, and what stands in between. */
  place(M, h = this.a.hear(this.mouth(M.who)), tc = 0.06) {
    const a = this.a, x = M.who, S = a.spot(h, M.how[2]), t = a.ctx.currentTime, set = (q, v) => (tc ? q.setTargetAtTime(v, t, tc) : (q.value = v)), e = a.ear, away = h.vis ? clamp(0.5 - 0.5 * ((e.x - x.eye.x) * Math.sin(x.lookYaw) + (e.z - x.eye.z) * Math.cos(x.lookYaw)) / (h.d || 1), 0, 1) : 0.45, k = M.how[0] * M.loud * S.near * (1 - 0.32 * S.back) * (1 - 0.45 * away);
    set(M.face.frequency, lerp(6800, 1900, away ** 1.3)); set(M.way.frequency, S.top); set(M.lvl.gain, k); set(M.send.gain, M.how[0] * M.loud * M.how[1] * 0.4 * S.near ** 0.3 * (h.vis ? 1 : 0.8)); // the hall answers about the same wherever they stand; what falls off is the voice itself
    set(M.p.positionX, h.x); set(M.p.positionY, h.y); set(M.p.positionZ, h.z); if (M.st) set(M.st.pan, S.pan);
  }
  /** Key down, a voice that comes in a moment too late, key up. */
  key(M, t, end, far) {
    const A = this.set(), h = A.hiss.gain; this.airT = end + 0.35; h.cancelScheduledValues(t); this.squelch('key', t, 0.8); h.setValueAtTime(lerp(0.10, 0.30, far), t + 0.03); h.setValueAtTime(0, end + 0.12); this.squelch('tail', end + 0.10, 0.7); M.keyEnd = end;
    const p = A.post.gain; p.cancelScheduledValues(t); p.setValueAtTime(0, t); p.setValueAtTime(1, t + (Math.random() < 0.3 ? 0.24 : 0.12)); for (let u = t + 0.4; u < end; u += rand(0.25, 1.1)) if (Math.random() < 0.12 + far * 0.5) { p.setValueAtTime(rand(0.05, 0.4), u); p.setValueAtTime(1, u + rand(0.02, 0.07)); } // it breaks up now and then
  }
  /** Stops them in the middle of a word. On the radio, the open channel goes on for a moment. */
  hush(x, fade = 0.025) {
    const M = this.mouths.get(x), t = this.a.ctx?.currentTime; if (!M || !t) return; this.mouths.delete(x); if (M.end <= t) return; M.jog.gain.cancelScheduledValues(t); M.jog.gain.setTargetAtTime(0, t, fade); for (const s of M.src) try { s.stop(t + fade * 6); } catch { /* not started yet */ }
    if (M.radio) { const h = this.set().hiss.gain, end = t + rand(0.25, 0.6); h.cancelScheduledValues(t); h.setValueAtTime(0.2, t); h.setValueAtTime(0, end); this.squelch('tail', end, 0.7); this.airT = end + 0.3; }
  }
  /** A shot next to whoever is transmitting goes out over the air as well. */
  shot(pos) {
    const t = this.a.ctx?.currentTime; if (!t || t > this.airT) return; for (const M of this.mouths.values()) if (M.radio && M.who && M.end > t) { const d = Math.hypot(M.who.pos.x - pos.x, M.who.pos.z - pos.z); if (d < 26) { const s = this.a.ctx.createBufferSource(), g = this.gain(clamp(1.7 - d / 18, 0.2, 1.5)); s.buffer = pick(this.a.s.shotFar); s.connect(g).connect(this.set().inn); s.start(t + d / 343); } return; }
  }
  clear() { for (const x of [...this.mouths.keys()]) this.hush(x); this.waiting = []; this.chatT = rand(20, 45); }

  // ------------------------------------------------------------------ what a body does to a voice
  /** After a hit that did not kill: the noise first, the words a moment later. */
  hit(x, leg) { this.say(x, 'ouch', { rank: 4 }); if (Math.random() < 0.6) this.g.later(rand(0.7, 1.4), () => { if (!x.dead && !x.down) this.say(x, leg && Math.random() < 0.6 && this.v?.[this.of(x)[0]]?.leg ? 'leg' : 'hurt', { rank: 3 }); }); }
  /** Somebody goes down. A head shot is only silence. */
  fall(x, head) {
    this.hush(x, 0.012); if (head) return; const me = x === this.g.player; this.say(x, pick(me ? ['ouch', 'gasp'] : ['ouch', 'gasp', 'scream', 'cry', 'ouch']), { rank: 5 }); if (!me && Math.random() > 0.5) return; // and for some it is not over at once
    const L = me ? ['groan', 'wheeze'] : pick([['groan', 'wheeze'], ['moan', 'help'], ['moan', 'moan'], ['groan'], ['wheeze', 'moan']]); let t = rand(1.3, 2.4); const round = this.g.match?.round; L.forEach((k, i) => { this.g.later(t, () => { if (!x.retired && this.g.match?.round === round) this.say(x, k, { rank: 5, loud: 0.8 * 0.62 ** i, radio: false }); }); t += rand(1.7, 3.2); });
  }
  update(dt) {
    if (!this.on || this.g.mode === 'title') return; const t = this.a.ctx.currentTime, g = this.g; for (const [x, M] of this.mouths) { if (M.end < t) { this.mouths.delete(x); continue; }
      // Every step goes through the voice of someone who runs.
      const sp = x.speed || 0; if (sp > 1.6) { M.ph = (M.ph || 0) + dt * (1.5 + sp * 0.45) * 6.283; M.jog.gain.setTargetAtTime(1 - clamp((sp - 1.4) * 0.17, 0, 0.32) * (0.5 + 0.5 * Math.sin(M.ph)), t, 0.02); } if (M.p && (M.near = (M.near || 0) - dt) < 0) { M.near = 0.05; this.place(M); } }
    if (!this.v || (this.checkT -= dt) > 0) return; this.checkT = 0.5; const e = this.a.ear;
    for (const x of g.hostiles) { if (x.down || x.waiting || this.busy(x)) continue; const d = Math.hypot(x.pos.x - e.x, x.pos.z - e.z); if (d > 9) continue; const hurt = Math.max(x.hurts.L, x.hurts.R, x.hurts.body, x.hurts.aL, x.hurts.aR); if (x.exert > 0.62 && Math.random() < 0.5) this.say(x, 'pant', { rank: 0 }); else if (hurt > 0.4 && Math.random() < 0.16) this.say(x, pick(['wheeze', 'wheeze', 'groan']), { rank: 0, loud: 0.7 }); else if (Math.random() < 0.008) this.say(x, pick(['cough', 'throat', 'phew']), { rank: 0, loud: 0.8 }); }
    // Other people's business on the same channel, when it is quiet.
    if (g.mode === 'play' && (this.chatT -= 0.5) < 0) { this.chatT = rand(45, 95); if (g.player.sinceDanger > 7 && t > this.airT && !g.match?.watch) this.say('disp', 'chat', { sub: false }); }
  }
}
