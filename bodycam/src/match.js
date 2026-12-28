// Team rounds: Black kit with blue tape (your side) against camouflage with red tape.
//   elim   last side standing takes the round
//   bomb   one side carries a device to a painted site and sets it, the other stops them
// First to N rounds. Sides swap once, half way.
import * as THREE from 'three';
import { Soldier } from './soldier.js';
import { cuff } from './hands.js';
import { ChestCam } from './chestcam.js';
import * as hud from './hud.js';
import { post, wayRound } from './tactics.js';
import { visit } from './deeds.js';
import { Mind, PLANS, TRAITS, agree, around, nature, reachable } from './mind.js';
import { clamp, pick, rand } from './util.js';

const V = (x = 0, y = 0, z = 0) => new THREE.Vector3(x, y, z), at = (x, y) => V(x, 0, -y), a = V(), b = V();
const other = (t) => (t === 'blue' ? 'red' : 'blue');
const NAMES = { blue: ['Marek', 'Orlov', 'Danko', 'Levin'], red: ['Sergei', 'Petrov', 'Sokol', 'Varga', 'Dragan'] };
// Where each side starts.
const SPAWN = { south: { rect: [-4.2, -6.2, 4.8, -2.2], mid: [0.4, -4.2], north: true }, north: { rect: [14, 37.6, 22.5, 42.4], mid: [18, 40], north: false } };
const SITES = [{ k: 'A', p: at(20.6, 21.2), place: 'machine hall' }, { k: 'B', p: at(3.6, 37.2), place: 'washroom' }];
const LIVE = { elim: 120, bomb: 110 }, FUSE = 38, PLANT = 3.4, DEFUSE = 5.2, PREP = 4.2, POST = 4.8;
const shuffle = (l) => { l = [...l]; for (let i = l.length - 1; i > 0; i--) { const j = (Math.random() * (i + 1)) | 0; [l[i], l[j]] = [l[j], l[i]]; } return l; };

export class Match {
  /** o: { kind, size, target, level } */
  constructor(game, o) {
    Object.assign(this, { g: game, w: game.world, ...o, round: 0, score: { blue: 0, red: 0 }, phase: 'prep', t: 0, left: 0, over: false, stats: new Map(), bots: [], intel: { blue: new Map(), red: new Map() }, talk: { blue: 0, red: 0 }, watch: null, past: [], fate: new Map(), who: new Map(), plan: {}, fav: { blue: { ...PLANS }, red: { ...PLANS } }, sites: [1, 1], sorts: { blue: shuffle(TRAITS), red: shuffle(TRAITS) } }); this.lens = new ChestCam(game.world); const P = game.player; P.team = 'blue'; P.name = 'You';
    this.stat(P); for (let i = 1; i < this.size; i++) this.stat({ name: NAMES.blue[i - 1], team: 'blue' }); for (let i = 0; i < this.size; i++) this.stat({ name: NAMES.red[i], team: 'red' });
    if (this.kind === 'bomb') this.dress(); this.start();
  }
  stat(x) { const k = x.name; if (!this.stats.has(k)) this.stats.set(k, { name: x.name, team: x.team, k: 0, hs: 0, d: 0, o: 0 }); return this.stats.get(k); }
  get everyone() { return [this.g.player, ...this.bots]; }
  alive(team) { return this.everyone.filter((x) => x.team === team && !x.dead); }
  foes(team) { return this.up[other(team)]; }
  mates(me) { return this.up[me.team].filter((x) => x !== me); }
  /** Whoever is still up to speak on the radio. */
  get voice() { return this.up.blue.find((x) => x !== this.g.player) || null; }
  get attack() { return this.sideOf('blue') === 'south' ? 'blue' : 'red'; }
  sideOf(team) { const swapped = this.round > this.target - 1; return (team === 'blue') !== swapped ? 'south' : 'north'; }

  // ------------------------------------------------------------------ rounds
  start() {
    const g = this.g, w = this.w; this.round++; this.phase = 'prep'; this.t = 0; this.left = PREP; this.watch = null; this.winner = null; g.clearTimers(); g.fx.tidy(); for (const t of ['blue', 'red']) { this.intel[t].clear(); this.talk[t] = 0; }
    const old = this.bots; this.bots = []; const taken = []; reachable(w, at(...SPAWN.south.mid)); this.forget();
    const spot = (S) => { for (let k = 0; k < 80; k++) { const p = w.randomPoint(S.rect); if (taken.every((q0) => q0.distanceTo(p) > (k < 50 ? 1.35 : 0.8))) { taken.push(p); return p; } } const p = w.randomPoint(S.rect); taken.push(p); return p; };
    for (const team of ['blue', 'red']) {
      const S = SPAWN[this.sideOf(team)], n = team === 'blue' ? this.size - 1 : this.size; this.plan[team] = this.agree(team);
      if (team === 'blue') { let p = at(...S.mid); if (!w.walkable(p.x, p.z)) p = w.randomPoint(S.rect); taken.push(p); g.player.reset(p, S.north ? 0 : Math.PI); g.player.mags = 4; }
      for (let i = 0; i < n; i++) { const skin = g.slots[team][i], s = new Soldier(g, this, skin.gltf, g.clips, g.pistol, spot(S), (S.north ? Math.PI : 0) + rand(-0.3, 0.3), skin, { team, name: NAMES[team][i], level: this.level, n: i }); if (!this.who.has(s.name)) this.who.set(s.name, nature(this.sorts[team][i % 5])); s.settleIn(new Mind(s, this.who.get(s.name), this, this.fate.get(s.name))); s.step = 0; this.bots.push(s); }
    }
    // The last one lines up behind a friend, a hand's reach away, and goes with them.
    for (const team of ['blue', 'red']) {
      const L = this.bots.filter((x) => x.team === team), me = pick(L), S = SPAWN[this.sideOf(team)], f = team === 'blue' && (L.length < 2 || Math.random() < 0.45) ? g.player : pick(L.filter((x) => x !== me)); if (!me || !f) continue;
      for (const s of [0.10, -0.12, 0.3, -0.3]) { a.set(f.pos.x + s, 0, f.pos.z + (S.north ? 0.80 : -0.80)); if (!w.walkable(a.x, a.z) || this.bots.some((x) => x !== me && x !== f && x.pos.distanceTo(a) < 0.75) || (f !== g.player && team === 'blue' && g.player.pos.distanceTo(a) < 0.8)) continue; me.pos.copy(a); me.home.copy(a); me.yaw = me.aimYaw = me.lookYaw = me.seek = S.north ? Math.PI : 0; me.tapFor = f; me.tapAt = rand(0.75, 1.3); if (Math.random() < 0.35 + me.mind.pack * 0.6) me.mind.pal = f; break; }
    }
    this.fate = new Map(); g.hostiles = this.bots; this.refresh(); g.retire(old);
    // the device
    if (this.kind === 'bomb') { this.site = SITES[Math.random() * (this.sites[0] + this.sites[1]) < this.sites[0] ? 0 : 1]; const att = this.attack, bots = this.bots.filter((x) => x.team === att); this.dev = { state: 'carried', by: att === 'blue' ? g.player : pick(bots), p: V(), work: 0, who: null, fuse: 0, beep: 0 }; this.box.visible = false; const def = shuffle(this.bots.filter((x) => x.team === other(att))); const odd = Math.random() < 0.5 ? 1 : 0, all = Math.random() < 0.16 ? pick(SITES) : null; def.forEach((d, i) => { d.post = all || SITES[(i + odd) % 2]; }); }
    const mine = this.kind === 'bomb' ? (this.attack === 'blue' ? ['Attack', 'You carry the bomb. Plant it at A or B.'] : ['Defend', 'Keep them off both sites.']) : ['Eliminate', 'Last side standing takes the round.'];
    hud.card(`Round ${this.round}`, mine[0], mine[1], 3); hud.watching(null); hud.clearFeed(); g.audio.play('beep', { gain: 0.7, wet: 0, delay: 0.1 }); g.reboot(); this.paint(true);
    g.voices.clear(); if (this.round === 1) g.later(0.9, () => g.voices.say(this.voice, 'tape'));
    else if (this.round === this.target) g.later(0.9, () => g.voices.say(this.voice, 'swap'));
  }
  refresh() { this.up = { blue: this.alive('blue'), red: this.alive('red') }; }
  end(team, why) {
    this.settle(team);
    if (this.phase !== 'live') return; const g = this.g; this.phase = 'post'; this.left = POST; this.winner = team; if (team) this.score[team]++; const mine = team === 'blue'; hud.progress(null);
    hud.card(why, !team ? 'Round drawn' : mine ? 'Round won' : 'Round lost', `${this.score.blue} to ${this.score.red}`, POST, team || 'none'); if (mine) g.later(rand(1.2, 2), () => g.voices.say(this.voice, 'clean', { radio: true })); else g.later(rand(0.8, 1.6), () => g.voices.say(this.up.red[0], pick(['killed', 'angry']))); g.later(0.25, () => g.audio.play('sting', { gain: mine ? 0.55 : 0.45, wet: 0.2, rate: mine ? 1 : 0.72 }));
    if (Math.max(this.score.blue, this.score.red) >= this.target || this.round >= this.target * 2 + 2) this.over = true; this.paint(true);
  }

  update(dt, input) {
    const g = this.g, P = g.player; this.t += dt; this.left -= dt; this.input = input; this.refresh();
    if (this.phase === 'prep') { if (this.left <= 0) { this.phase = 'live'; this.t = 0; this.left = LIVE[this.kind]; for (const t of ['blue', 'red']) { const h = pick(this.bots.filter((x) => x.team === t && !x.dead) || []); if (h) g.later(rand(0.05, 0.35), () => { if (!h.down) h.touch('go', 0.55); }); } g.audio.play('blip', { gain: 0.5, wet: 0 }); if (this.round === 1) g.later(1.5, () => g.tips()); } }
    else if (this.phase === 'live') {
      if (this.kind === 'bomb') this.device(dt, input); if (this.phase === 'live') { const { blue, red } = this.up, set = this.dev?.state === 'set';
        if (!blue.length || !red.length) { const win = blue.length ? 'blue' : red.length ? 'red' : null; if (set && win !== this.attack) { /* the device still has to be dealt with */ } else this.end(win, win ? (win === 'blue' ? 'Red team is down' : 'Your team is down') : 'Nobody is left'); }
        else if (this.left <= 0 && !set) { if (this.kind === 'bomb') this.end(other(this.attack), 'Out of time'); else this.end(blue.length === red.length ? null : blue.length > red.length ? 'blue' : 'red', 'Out of time'); } }
    } else if (this.left <= 0 && !this.done && !(this.left > -8 && g.guest?.state === 'near')) { if (this.over) { this.done = true; g.matchOver(this); } else { g.cut(() => this.start()); this.left = 9; } }
    this.paint(); this.tag();
    if (P.dead) { // first the fall and a while of whatever the camera ended up looking at, then the others
      const rest = P.body.cam.still, S = visit(g, dt); if (this.watch || S === 'dark' || (S === 'near' ? P.deadT > 16 : P.body.helper ? P.deadT > 13 : rest > 2.4 || P.deadT > 7) || (P.deadT > 0.9 && input.next)) this.spectate(dt, input); else if (rest > 0.5 && this.phase === 'live' && this.up.blue.length) hud.watching(null, `${g.nextKey()} to follow ${this.up.blue[0].name}`);
    }
  }

  // ------------------------------------------------------------------ who knows what
  report(who, e) { const I = this.intel[who.team], r = I.get(e), now = this.g.time; if (r && now - r.t < 6 && r.sure) { r.p.copy(e.pos); r.t = now; } else I.set(e, { p: e.pos.clone(), t: now, first: now, by: who, sure: true }); }
  heard(who, e, p, kind) { const I = this.intel[who.team], r = I.get(e), now = this.g.time; if (r && r.sure && now - r.t < 2.5) return; if (kind === 'step' && r && now - r.t < 2) return; I.set(e, { p: p.clone(), t: now - (kind === 'step' ? 2 : 0), first: now, by: who, sure: false }); }
  /** Freshest thing this one could act on. News from the others takes a moment to arrive. */
  hot(me) { let best = null, bs = 1e9; const now = this.g.time; for (const [e, r] of this.intel[me.team]) { if (e.dead || now - r.t > 7 || (r.by !== me && now - r.first < 0.8)) continue; const d = r.p.distanceTo(me.pos), s = d + (now - r.t) * 2; if (s < bs) { bs = s; best = { p: r.p, t: r.t, first: r.first, d, e }; } } return best; }
  /** Team-mates (not the player) already busy with this one. */
  others(me, e) { return this.up[me.team].filter((x) => x !== me && x !== this.g.player && (x.target === e || x.job?.flank === e || (x.hold && x.lost < 8))); }
  /** One goes round while the rest keep them looking the wrong way. Never two at once on the same side. */
  flank(me, e, p) {
    const now = this.g.time, T = this.talk, key = me.team + 'Flank'; if (now < (T[key] || 0) || me.job?.work || this.up[me.team].some((x) => x.job?.flank)) return false; T[key] = now + 1.2; const o = this.others(me, e)[0] || me, W = wayRound(this.w, me.pos, p, o.pos); if (!W) return false;
    T[key] = now + rand(4, 8); me.job = { p: W.p, look: p.clone(), hold: rand(1.5, 3.5), near: 0.8, flank: e }; me.arrived = false; me.chase = null; me.hold = null; me.nest = null; me.goal = W.p; me.path = W.path; me.pi = 1; me.running = false; this.count('flank'); me.call('flank'); return true;
  }
  // ------------------------------------------------------------------ what they take along from one round to the next
  home(team) { return at(...SPAWN[this.sideOf(team)].mid); }
  /** Something worth remembering happened here. */
  learn(team, p, o) { const m = this.past.find((x) => x.team === team && !!x.foe === !!o.foe && Math.hypot(x.p.x - p.x, x.p.z - p.z) < 2.6); if (m) { m.w = Math.min(2, m.w + o.w * 0.6); m.by = o.by; return; } this.past.push({ team, p: p.clone().setY(0), ...o }); if (this.past.length > 40) this.past.shift(); }
  /** It fades, and most of it is worth nothing once the ends are swapped. */
  forget() { const k = this.round === this.target ? 0.25 : 0.62; for (const m of this.past) m.w *= k; this.past = this.past.filter((m) => m.w > 0.12); }
  /** What this side wants to do this time, and the places it has in mind for it. */
  agree(team) {
    const f = this.fav[team], k = agree(f), from = this.home(team), to = this.home(other(team)), L = []; for (let i = 0; i < 12; i++) { const p = this.w.randomPoint(this.w.zones[pick(['hall', 'corr', 'offB', 'offC', 'hall', 'offA', 'offD'])].rect), u = p.distanceTo(from) / (p.distanceTo(from) + p.distanceTo(to)); if (u > 0.28 && u < 0.66) L.push(p); }
    L.sort((p, q) => p.x - q.x); return { k: L.length > 1 ? k : 'free', at: k === 'rush' ? [pick(L)] : [L[0], L[L.length - 1]] };
  }
  /** How it went, for next time. */
  settle(win) {
    for (const t of ['blue', 'red']) { const f = this.fav[t], k = this.plan[t].k; for (const n in f) f[n] += (PLANS[n] - f[n]) * 0.3; f[k] *= win === t ? 1.35 : win ? 0.45 : 0.8; } if (this.site) this.sites[this.site.k === 'A' ? 0 : 1] *= win === this.attack ? 1.3 : 0.6; this.sites = this.sites.map((x) => clamp(x, 0.3, 2));
    for (const x of this.bots) { const F = this.fate.get(x.name) || {}; this.fate.set(x.name, F); if (x.down) F.died ??= this.t; }
  }
  count(k) { const n = (this.did ||= {}); n[k] = (n[k] || 0) + 1; }
  contact(who, e) {
    this.learn(who.team, e.pos, { foe: true, w: 0.8, by: who.name }); const g = this.g, now = g.time, T = this.talk, n = this.foes(who.team).filter((x) => x !== e && x.pos.distanceTo(e.pos) < 5).length + 1; if (now < T[who.team]) return; T[who.team] = now + rand(4.5, 7); if (who.team !== 'blue') { if (Math.random() < 0.8) g.voices.say(who, pick(['contact', 'contact', 'contact', 'angry'])); return; } const z = this.w.zoneAt(e.pos).name;
    const near = who.pos.distanceTo(e.pos) < 6; g.voices.say(who, near ? pick(['contact', 'one']) : [Math.random() < 0.45 ? 'contact' : ['one', 'two', 'three'][Math.min(3, n) - 1], z], { rank: 2 }); if (!near) who.touch?.('radio', 1.7); if (Math.random() < 0.4) g.later(2, () => g.player.copy());
  }

  // ------------------------------------------------------------------ jobs
  /** What to do when nobody is in sight. */
  job(me) {
    const w = this.w, mind = me.mind, near = (p, r, see = true) => around(w, p, r, 24, see) || p.clone();
    if (this.kind === 'bomb') {
      const D = this.dev, att = me.team === this.attack, fromS = me.team === this.attack, enemy = at(...(this.sideOf(other(me.team)) === 'south' ? SPAWN.south : SPAWN.north).mid);
      if (D.state === 'set') {
        if (att) return { p: post(w, D.p, [3, 8.5], enemy) || near(D.p, [3, 8.5]), look: a.copy(D.p).lerp(enemy, 0.3).clone(), hold: rand(4, 10), run: true, stay: true, crouch: Math.random() < 0.5 };
        const mates = this.up[me.team].filter((x) => x !== this.g.player && !x.target).sort((x, y) => x.pos.distanceTo(D.p) - y.pos.distanceTo(D.p)); if (mates[0] === me && (!D.who || D.who === me)) return { p: D.p.clone(), look: D.p, near: 1.1, run: true, work: 'defuse' }; return { p: near(D.p, [2, 6]), look: null, hold: rand(2, 5), run: true };
      }
      if (att) {
        if (D.state === 'dropped') { const n = this.up[me.team].filter((x) => x !== this.g.player).sort((x, y) => x.pos.distanceTo(D.p) - y.pos.distanceTo(D.p))[0]; if (n === me) return { p: D.p.clone(), near: 0.8, run: true, work: 'pick' }; }
        const crowd = () => { let n = 0; for (const [e, r] of this.intel[me.team]) if (!e.dead && this.g.time - r.t < 8 && r.p.distanceTo(this.site.p) < 10) n++; return n; };
        if (D.by === me) { if (me.step++ < mind.legs) return { ...mind.next(this.site.p, 1.2), tail: null }; if (crowd() > 1 && !me.swapped && Math.random() < 0.6) { me.swapped = true; this.site = SITES.find((s) => s !== this.site); this.count('swap'); return mind.next(this.site.p, 1.4); } return { p: near(this.site.p, [0, 1.3], false), near: 0.8, slow: true, work: 'plant', look: enemy }; }
        if (me.step++ < mind.legs || (mind.sly > 0.78 && this.t < 60)) return mind.next(this.site.p, mind.sly > 0.78 ? 0.35 : 1); return { p: post(w, this.site.p, [2.5, 8], enemy) || near(this.site.p, [2.5, 8]), look: a.copy(this.site.p).lerp(enemy, 0.35).clone(), hold: rand(4, 9), slow: true, stay: true, crouch: Math.random() < 0.4 };
      }
      // Defending: near the thing, in the way to it, or out looking. News from the other end pulls some of them over.
      let S = me.post; const F = S === SITES[0] ? SITES[1] : SITES[0]; for (const [e, r] of this.intel[me.team]) if (!e.dead && this.g.time - r.t < 6 && r.p.distanceTo(F.p) < 12 && Math.random() < 0.22 + mind.push * 0.3) { S = me.post = F; me.step = 0; this.count('rotate'); break; }
      const r = Math.random(); if (r < 0.10 + mind.push * 0.38) { const j = mind.next(b.copy(S.p).lerp(enemy, 0.3).clone(), 0.9); if (!j.tail) return j; } if (r > 0.82 - mind.care * 0.2) { const q = around(w, a.copy(S.p).lerp(enemy, rand(0.15, 0.4)), [0, 5]); if (q) return { ...mind.settle(q, 1.3), run: me.step++ === 0 }; }
      return { p: post(w, S.p, [2, 9], enemy) || near(S.p, [2, 9]), look: a.copy(S.p).lerp(enemy, 0.25).clone(), hold: rand(5, 11), run: me.step++ === 0, slow: me.step > 1, stay: true, crouch: Math.random() < 0.45 };
    }
    return mind.next();
  }
  /** Hands busy with the device. Returns false when finished or no longer possible. */
  working(me, what, dt) {
    const D = this.dev; if (!D || this.phase !== 'live') return false; const d = Math.hypot(D.p.x - me.pos.x, D.p.z - me.pos.z);
    if (what === 'pick') { if (D.state === 'dropped' && d < 1.3) { D.state = 'carried'; D.by = me; this.box.visible = false; me.step = 1; } return false; }
    if (what === 'plant') { if (D.state !== 'carried' || D.by !== me) return false; if ((me.work += dt) > PLANT) { me.work = 0; this.set(me); return false; } return true; }
    if (D.state !== 'set' || d > 1.8 || (D.who && D.who !== me)) { me.work = 0; return false; } D.who = me; if ((me.work += dt) > DEFUSE) { me.work = 0; this.defused(me); return false; } return true;
  }
  set(me) { const D = this.dev, g = this.g, f = me === g.player ? me.yaw : me.yaw + Math.PI; D.state = 'set'; D.by = null; D.p.copy(me.pos).add(a.set(-Math.sin(f) * 0.55, 0, -Math.cos(f) * 0.55)); this.w.resolve(D.p, 0.2, 0.05, 0.5); D.p.y = 0; D.fuse = FUSE; this.place(rand(6.28)); this.stat(me).o++; for (const x of this.bots) if (!x.job?.work) x.job = null; const S = SITES.reduce((m, s) => (s.p.distanceTo(D.p) < m.p.distanceTo(D.p) ? s : m)); if (me.team === 'blue') g.voices.say(me === g.player ? this.voice : me, 'bombset', { rank: 3 }); else { g.voices.say(me, 'bombset', { rank: 3 }); g.later(rand(0.8, 1.6), () => g.voices.say(this.voice, 'bomb' + S.k, { rank: 3, radio: true })); } hud.card(`Site ${S.k}`, 'Bomb planted', me.team === 'blue' ? 'Keep them away from it.' : `Hold ${g.useKey()} next to it to defuse it.`, 2.6); }
  defused(me) { const D = this.dev; D.state = 'safe'; D.who = null; this.stat(me).o++; this.lamp.visible = false; this.g.audio.play('click', { gain: 1, pos: D.p }); this.end(me.team, me === this.g.player ? 'You defused the bomb' : `${me.name} defused the bomb`); }
  /** Beeping, dropping, picking up, and the player's own hands. */
  device(dt, input) {
    const D = this.dev, g = this.g, P = g.player; if (D.state === 'carried') { if (D.by.dead) { D.p.copy(D.by.pos).setY(0); D.state = 'dropped'; D.by = null; this.place(rand(6.28)); if (this.attack === 'blue') g.later(rand(0.9, 1.6), () => { if (D.state === 'dropped') g.voices.say(this.voice, 'bombdrop', { rank: 3 }); }); for (const x of this.bots) if (!x.job?.work) x.job = null; } else D.p.copy(D.by.pos); }
    if (D.who?.dead || (D.who && D.who !== P && !D.who.job?.work)) D.who = null;
    if (D.state === 'dropped' && P.team === this.attack && !P.dead && P.pos.distanceTo(D.p) < 1.1) { D.state = 'carried'; D.by = P; this.box.visible = false; g.audio.play('cloth', { gain: 0.8 }); g.say('', 'You picked up the bomb', 1.8); }
    if (D.by === P && this.bots.length) { const n = SITES.find((s) => s.p.distanceTo(P.pos) < 13); if (n && n !== this.site) { this.site = n; for (const x of this.bots) if (x.team === 'blue' && !x.target) { x.job = null; x.step = Math.max(2, x.step); } } } // the others follow whoever carries it
    if (D.state === 'set') {
      D.fuse -= dt; this.left = D.fuse; if ((D.beep -= dt) < 0) { D.beep = clamp(D.fuse / FUSE, 0.05, 1) ** 0.8 * 1.05 + 0.07; g.audio.play('blip', { gain: 0.9, pos: D.p, wet: 0.7 }); this.blink = 0.07; } this.blink -= dt; this.lamp.visible = this.blink > 0; if (D.fuse <= 0) { this.boom(); return; }
    }
    // --- player
    let job = null; if (!P.dead) { if (D.by === P) { const s = SITES.find((x) => x.p.distanceTo(P.pos) < 3); if (s) job = ['plant', PLANT, 'Plant the bomb']; } else if (D.state === 'set' && P.team !== this.attack && P.pos.distanceTo(D.p) < 1.9) job = ['defuse', DEFUSE, 'Defuse the bomb']; }
    if (job && input.use && P.speed < 0.6 && P.sinceShot > 0.4 && !(D.who && D.who !== P)) { if (!this.busy) { this.busy = { ...cuff(), name: 'device', events: [] }; P.wantCrouch = true; } if (job[0] === 'defuse') D.who = P; if (!P.act || P.act.name !== 'device') P.begin({ ...this.busy, keys: this.busy.keys.map((k) => ({ ...k })) }); if (P.actT > 1.6) P.actT = 0.95; if (Math.random() < dt * 2.2) g.audio.play(pick(['click', 'cloth']), { gain: 0.6 }); this.work = (this.work || 0) + dt; hud.progress(job[2], this.work / job[1]); if (this.work >= job[1]) { this.work = 0; hud.progress(null); P.wantCrouch = false; this.busy = null; if (P.act?.name === 'device') P.abort(); if (job[0] === 'plant') this.set(P); else this.defused(P); } }
    else { if (this.busy) { this.busy = null; P.wantCrouch = false; if (P.act?.name === 'device') P.abort(); if (D.who === P) D.who = null; } this.work = 0; hud.progress(job ? `Hold ${g.useKey()}: ${job[2].toLowerCase()}` : null, 0); }
  }
  boom() {
    const g = this.g, D = this.dev, p = D.p.clone().setY(0.4); D.state = 'gone'; this.box.visible = this.lamp.visible = false; g.fx.blast(p); const d0 = g.camera.position.distanceTo(p); g.audio.blast(p, d0); g.pipe.flash = Math.max(g.pipe.flash, clamp(26 / (d0 * d0 + 1), 0, 6)); g.pipe.glitch = clamp(1.4 - d0 / 30, 0.2, 1); g.pipe.smudge = Math.min(1, g.pipe.smudge + clamp(6 / (d0 + 1), 0, 0.8)); g.player.quake(clamp(9 / (d0 + 1), 0.12, 2.2));
    for (const x of this.everyone) if (!x.dead) { const d = x.pos.distanceTo(D.p); x.startle?.(clamp(1.3 - d / 40, 0.3, 1)); if (d < 5 || (d < 10 && this.w.clear(p, x.eye))) { a.copy(x.pos).sub(D.p).setY(0).normalize(); if (x === g.player) x.damage(999, D.p, { by: null, blast: true }); else { x.killer = null; x.fallDown({ i: 1, dir: a.clone().setY(0.25), power: 5.5, head: false, point: x.pos.clone().setY(1.1) }); } } } this.refresh(); this.end(this.attack, 'The bomb went off');
  }

  // ------------------------------------------------------------------ kills
  down(x, by, head) {
    const g = this.g; { const o = x === g.player ? x.body : x; o.openTo = by && by.team !== x.team ? by.eye.clone() : null; o.openBy = by; o.helper = null; } this.refresh(); this.stat(x).d++; if (by && by !== x) { const s = this.stat(by); if (by.team === x.team) s.k--; else { s.k++; if (head) s.hs++; } } hud.feed(by, x, head); if (this.phase === 'live') this.word(x, by);
    if (by && by.team !== x.team) { this.learn(x.team, by.pos, { foe: true, w: 1.3, by: x.name }); this.learn(x.team, x.pos, { died: true, w: 1, by: x.name }); const F = this.fate.get(by.name) || {}; F.kills = (F.kills || 0) + 1; this.fate.set(by.name, F); } { const F = this.fate.get(x.name) || {}; F.died = this.t; this.fate.set(x.name, F); }
    if (by && by.team !== x.team && this.phase === 'live') for (const m of this.mates(x)) if (m !== g.player && !m.target && m.pos.distanceTo(x.pos) < 16 && this.w.clear(m.eye, x.eye)) { m.alertT = 10; this.heard(m, by, V(by.pos.x + rand(-1.5, 1.5), 0, by.pos.z + rand(-1.5, 1.5)), 'shot'); }
    if (this.phase === 'live') for (const m of this.mates(x)) if (m !== g.player && (m.pos.distanceTo(x.pos) < 5 || (m.pos.distanceTo(x.pos) < 16 && this.w.clear(m.eye, x.eye)))) m.lost1(x);
    if (this.watch?.who === x) this.watch.t = 3.4; this.paint(true);
  }

  /** Somebody always says something when a person drops: the ones who saw it, and the one who did it. */
  word(x, by) {
    const g = this.g, seen = this.mates(x).filter((y) => y !== g.player && (y.pos.distanceTo(x.pos) < 14 || this.w.clear(y.eye, x.eye))).sort((p, q) => p.pos.distanceTo(x.pos) - q.pos.distanceTo(x.pos)), m = seen[0] || (x.team === 'blue' ? this.mates(x).find((y) => y !== g.player) : null);
    if (m && Math.random() < 0.8) { this.talk[x.team] = Math.max(this.talk[x.team], g.time + 1.8); g.later(rand(0.45, 1.1), () => { if (!m.dead) g.voices.say(m, x.name === 'Sergei' && Math.random() < 0.7 ? 'sergei' : pick(['lost', 'lost', 'curse']), { rank: 2 }); }); if (x.team === 'red' && Math.random() < 0.35) g.later(rand(2.2, 4), () => { if (!m.dead && this.phase === 'live') g.voices.say(m, 'angry'); }); }
    if (by && by.team !== x.team && !by.dead && Math.random() < 0.55) g.later(rand(0.4, 1.1), () => { if (!by.dead) g.voices.say(by, by === g.player ? 'down' : 'killed'); });
  }

  // ------------------------------------------------------------------ after you are out
  spectate(dt, input) {
    const g = this.g, P = g.player, list = this.up.blue.filter((x) => x !== P), W = this.watch;
    if (!W && this.phase !== 'live') return; // the round is over: the body's own camera has the last word
    if (!W || (W.who.dead && (W.t -= dt) < 0 && this.phase === 'live') || (input?.next && list.length > 1)) { let n = list[0]; if (W) n = list[(list.indexOf(W.who) + 1) % Math.max(1, list.length)] || W.who; if (n && n !== W?.who) { this.watch = { who: n, t: 3.4 }; this.lens.cut(); g.reboot(0.6); hud.watching(n.name, list.length > 1 && g.nextKey()); $unit(n); } else if (!W) return; }
    this.lens.follow(this.watch.who, dt, g.camera);
  }

  // ------------------------------------------------------------------ picture
  paint(force) {
    const s = Math.max(0, Math.ceil(this.phase === 'post' ? 0 : this.left)), k = `${this.phase}${s}${this.up.blue.length}${this.up.red.length}${this.dev?.state}`; if (!force && k === this.painted) return; this.painted = k;
    hud.bar({ score: this.score, size: this.size, up: { blue: this.up.blue.length, red: this.up.red.length }, time: this.phase === 'post' ? '' : `${(s / 60) | 0}:${String(s % 60).padStart(2, '0')}`, round: `Round ${this.round}`, hot: this.phase === 'live' && (s <= 10 || this.dev?.state === 'set'), note: this.dev?.state === 'set' ? 'Bomb planted' : this.phase === 'prep' ? 'Get ready' : `First to ${this.target}` });
  }
  /** Names a team-mate you are looking at, so nobody has to guess in the dark. */
  tag() {
    const g = this.g, P = g.player; let best = null, bd = 0.075; if (!P.dead && P.aimDir) for (const m of this.up.blue) { if (m === P) continue; a.copy(m.pos).setY(1.25).sub(P.eye); const d = a.length(); if (d > 24) continue; const an = Math.acos(clamp(a.divideScalar(d).dot(P.aimDir), -1, 1)); if (an < bd + 0.25 / d && this.w.clear(P.eye, m.eye)) { bd = an; best = m; } } if (!best) { hud.tag(null); return; } a.copy(best.eye).setY(best.eye.y + 0.24).project(g.camera); hud.tag(best.name, a.x * 0.5 + 0.5, 0.5 - a.y * 0.5);
  }
  scoreboard(show) { hud.board(show, this); }

  // ------------------------------------------------------------------ things in the building that only this game needs
  dress() {
    const g = this.g, w = this.w; if (g.props) { Object.assign(this, g.props); for (const m of this.marks) m.visible = true; return; } this.marks = SITES.map((s) => { const m = siteMark(w, s); w.scene.add(m); return m; });
    this.box = new THREE.Group(); const probe = (this.boxProbe = Array.from({ length: 6 }, () => V())); for (const u of w.lib.ammo_box || []) { const m = new THREE.Mesh(u.geometry.clone(), w.dynamic(u.material.clone(), probe)); m.geometry.setDrawRange(...u.userData.lod[0]); m.applyMatrix4(u.matrixWorld); m.castShadow = m.receiveShadow = true; this.box.add(m); }
    const met = w.dynamic(new THREE.MeshStandardMaterial({ color: 0x1b1d1f, roughness: 0.6 }), probe), size = new THREE.Box3().setFromObject(this.box), top = size.max.y, cx = (size.min.x + size.max.x) / 2, cz = (size.min.z + size.max.z) / 2; const pad = new THREE.Mesh(new THREE.BoxGeometry(0.09, 0.022, 0.15), met); pad.position.set(cx, top + 0.011, cz); this.box.add(pad);
    const wire = (c, dx) => { const m = new THREE.Mesh(new THREE.TubeGeometry(new THREE.CatmullRomCurve3([V(cx + dx, top + 0.02, cz + 0.06), V(cx + dx * 2, top + 0.06, cz + 0.12), V(cx + dx * 2.4, top + 0.01, size.max.z + 0.015), V(cx + dx, top - 0.06, size.max.z + 0.004)]), 14, 0.0028, 6), w.dynamic(new THREE.MeshStandardMaterial({ color: c, roughness: 0.5 }), probe)); this.box.add(m); }; wire(0x8d1a12, 0.02); wire(0x111111, -0.02); wire(0x9a8420, 0.008);
    this.lamp = new THREE.Mesh(new THREE.SphereGeometry(0.0055, 10, 8), new THREE.MeshBasicMaterial({ color: new THREE.Color(60, 2.4, 1.2), toneMapped: false })); this.lamp.position.set(cx + 0.025, top + 0.026, cz - 0.05); this.lamp.visible = false; this.box.add(this.lamp); this.box.scale.setScalar(1.15); this.box.visible = false; w.scene.add(this.box); g.props = { marks: this.marks, box: this.box, lamp: this.lamp, boxProbe: probe };
  }
  place(yaw) { const D = this.dev; this.box.position.copy(D.p); this.box.rotation.set(0, yaw, 0); this.box.visible = true; this.w.probeAt(a.copy(D.p).setY(0.4), this.boxProbe); const z = this.w.zoneAt(D.p); this.box.traverse((o) => { if (o.isMesh && o.material.userData.u) this.w.setZone(o.material, z); }); }
  dispose() { this.g.retire(this.bots); this.bots = []; for (const m of this.marks || []) m.visible = false; if (this.box) this.box.visible = this.lamp.visible = false; hud.clear(); }
}
const $unit = (n) => { const e = document.getElementById('unit'); e.dataset.own ??= e.textContent; e.textContent = n ? 'X60' + (n.name.charCodeAt(0) * 7919 + n.name.charCodeAt(1) * 104729).toString(16).toUpperCase().slice(-5) : e.dataset.own; };
export const ownUnit = () => $unit(null);

/** A letter sprayed on the floor through a stencil. */
function siteMark(w, s) {
  const c = document.createElement('canvas'); c.width = c.height = 512; const g = c.getContext('2d'); g.fillStyle = '#e9c23a'; g.strokeStyle = '#e9c23a'; g.lineWidth = 26; g.beginPath(); g.arc(256, 256, 206, 0.12, 6.0); g.stroke(); g.font = '700 300px "Barlow Semi Condensed", Arial Narrow, sans-serif'; g.textAlign = 'center'; g.textBaseline = 'middle'; g.fillText(s.k, 256, 270); g.clearRect(0, 248, 512, 9);
  g.globalAlpha = 0.5; for (let i = 0; i < 900; i++) { const an = rand(6.283), r = 206 + (Math.random() - 0.5) * 90; g.fillRect(256 + Math.cos(an) * r, 256 + Math.sin(an) * r, 2, 2); } g.globalCompositeOperation = 'destination-out'; g.globalAlpha = 1; for (let i = 0; i < 1500; i++) { g.globalAlpha = rand(0.2, 0.9); const x = rand(512), y = rand(512), r = rand(1, 7) * (Math.random() < 0.05 ? 3 : 1); g.beginPath(); g.ellipse(x, y, r, r * rand(0.3, 1), rand(3), 0, 7); g.fill(); }
  const t = new THREE.CanvasTexture(c); t.colorSpace = THREE.SRGBColorSpace; t.anisotropy = 8; const probe = Array.from({ length: 6 }, () => V()), m = w.dynamic(new THREE.MeshStandardMaterial({ map: t, transparent: true, depthWrite: false, roughness: 0.75, polygonOffset: true, polygonOffsetFactor: -3, polygonOffsetUnits: -3 }), probe); w.probeAt(a.copy(s.p).setY(0.3), probe); w.setZone(m, w.zoneAt(s.p));
  const o = new THREE.Mesh(new THREE.PlaneGeometry(2.3, 2.3).rotateX(-Math.PI / 2), m); o.position.copy(s.p).setY(0.004); o.rotation.y = s.k === 'A' ? 0.12 : -1.45; o.receiveShadow = true; o.renderOrder = 2; return o;
}
