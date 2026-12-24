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
import { clamp, pick, rand } from './util.js';

const V = (x = 0, y = 0, z = 0) => new THREE.Vector3(x, y, z), at = (x, y) => V(x, 0, -y), a = V(), b = V();
const other = (t) => (t === 'blue' ? 'red' : 'blue');
const NAMES = { blue: ['Reyes', 'Okafor', 'Lind', 'Marsh'], red: ['Dragan', 'Petrov', 'Sokol', 'Varga', 'Kess'] };
const PLACE = { hall: 'machine hall', corr: 'corridor', offA: 'first office', offB: 'second office', offC: 'third office', offD: 'last office', lobby: 'lobby', wash: 'washroom', bay: 'loading bay' };
// Where each side starts, and the ways through the building from there: [x, y, hold there?].
const SPAWN = { south: { rect: [-4.2, -6.2, 4.8, -2.2], mid: [0.4, -4.2], north: true }, north: { rect: [14, 37.6, 22.5, 42.4], mid: [18, 40], north: false } };
const LANES = {
  south: [[[4, 6], [9, 14, 1], [12, 25, 1], [16, 32], [18, 39]], [[19, 7], [23, 16, 1], [22, 27, 1], [18, 33], [17, 40]], [[-1.5, 11], [-1.5, 22, 1], [-1.5, 31.5], [3, 37, 1], [14, 38]], [[-6, 6], [-6, 12, 1], [-6, 20], [-6, 29, 1], [-1.5, 32], [4, 38]]],
  north: [[[16, 31], [12, 24, 1], [9, 13, 1], [5, 5], [1, -3]], [[22, 29], [23, 18, 1], [20, 8, 1], [5, 4], [0, -3]], [[4, 37], [-1.5, 31, 1], [-1.5, 19, 1], [-1.5, 8], [0, -2]], [[3, 36], [-6, 28, 1], [-6, 19], [-6, 11, 1], [-6, 5], [-1, -1]]],
};
const SITES = [{ k: 'A', p: at(20.6, 21.2), place: 'machine hall' }, { k: 'B', p: at(3.6, 37.2), place: 'washroom' }];
const LIVE = { elim: 120, bomb: 110 }, FUSE = 38, PLANT = 3.4, DEFUSE = 5.2, PREP = 4.2, POST = 4.8;
const shuffle = (l) => { l = [...l]; for (let i = l.length - 1; i > 0; i--) { const j = (Math.random() * (i + 1)) | 0; [l[i], l[j]] = [l[j], l[i]]; } return l; };

export class Match {
  /** o: { kind, size, target, level } */
  constructor(game, o) {
    Object.assign(this, { g: game, w: game.world, ...o, round: 0, score: { blue: 0, red: 0 }, phase: 'prep', t: 0, left: 0, over: false, stats: new Map(), bots: [], intel: { blue: new Map(), red: new Map() }, talk: { blue: 0, red: 0 }, watch: null }); this.lens = new ChestCam(game.world); const P = game.player; P.team = 'blue'; P.name = 'You';
    this.stat(P); for (let i = 1; i < this.size; i++) this.stat({ name: NAMES.blue[i - 1], team: 'blue' }); for (let i = 0; i < this.size; i++) this.stat({ name: NAMES.red[i], team: 'red' });
    if (this.kind === 'bomb') this.dress(); this.start();
  }
  stat(x) { const k = x.name; if (!this.stats.has(k)) this.stats.set(k, { name: x.name, team: x.team, k: 0, hs: 0, d: 0, o: 0 }); return this.stats.get(k); }
  get everyone() { return [this.g.player, ...this.bots]; }
  alive(team) { return this.everyone.filter((x) => x.team === team && !x.dead); }
  foes(team) { return this.up[other(team)]; }
  mates(me) { return this.up[me.team].filter((x) => x !== me); }
  /** Whoever is still up to speak on the radio. */
  get voice() { return this.up.blue.find((x) => x !== this.g.player)?.name || 'Control'; }
  get attack() { return this.sideOf('blue') === 'south' ? 'blue' : 'red'; }
  sideOf(team) { const swapped = this.round > this.target - 1; return (team === 'blue') !== swapped ? 'south' : 'north'; }

  // ------------------------------------------------------------------ rounds
  start() {
    const g = this.g, w = this.w; this.round++; this.phase = 'prep'; this.t = 0; this.left = PREP; this.watch = null; this.winner = null; g.clearTimers(); g.fx.tidy(); for (const t of ['blue', 'red']) { this.intel[t].clear(); this.talk[t] = 0; }
    const old = this.bots; this.bots = []; const taken = [];
    const spot = (S) => { for (let k = 0; k < 80; k++) { const p = w.randomPoint(S.rect); if (taken.every((q0) => q0.distanceTo(p) > (k < 50 ? 1.35 : 0.8))) { taken.push(p); return p; } } const p = w.randomPoint(S.rect); taken.push(p); return p; };
    for (const team of ['blue', 'red']) {
      const S = SPAWN[this.sideOf(team)], n = team === 'blue' ? this.size - 1 : this.size, lanes = shuffle(LANES[this.sideOf(team)]);
      if (team === 'blue') { let p = at(...S.mid); if (!w.walkable(p.x, p.z)) p = w.randomPoint(S.rect); taken.push(p); g.player.reset(p, S.north ? 0 : Math.PI); g.player.mags = 4; }
      for (let i = 0; i < n; i++) { const skin = g.slots[team][i], s = new Soldier(g, this, skin.gltf, g.clips, g.pistol, spot(S), (S.north ? Math.PI : 0) + rand(-0.3, 0.3), skin, { team, name: NAMES[team][i], level: this.level, n: i }); s.way = lanes[i % lanes.length]; s.step = 0; s.mayPlant = false; this.bots.push(s); }
    }
    // The last one lines up behind a friend, a hand's reach away, and goes with them.
    for (const team of ['blue', 'red']) {
      const L = this.bots.filter((x) => x.team === team), me = pick(L), S = SPAWN[this.sideOf(team)], f = team === 'blue' && (L.length < 2 || Math.random() < 0.45) ? g.player : pick(L.filter((x) => x !== me)); if (!me || !f) continue;
      for (const s of [0.10, -0.12, 0.3, -0.3]) { a.set(f.pos.x + s, 0, f.pos.z + (S.north ? 0.80 : -0.80)); if (!w.walkable(a.x, a.z) || this.bots.some((x) => x !== me && x !== f && x.pos.distanceTo(a) < 0.75) || (f !== g.player && team === 'blue' && g.player.pos.distanceTo(a) < 0.8)) continue; me.pos.copy(a); me.home.copy(a); me.yaw = me.aimYaw = me.lookYaw = me.seek = S.north ? Math.PI : 0; me.tapFor = f; me.tapAt = rand(0.75, 1.3); if (f.way) me.way = f.way; break; }
    }
    g.hostiles = this.bots; this.refresh(); g.retire(old);
    // the device
    if (this.kind === 'bomb') { this.site = pick(SITES); const att = this.attack, bots = this.bots.filter((x) => x.team === att); this.dev = { state: 'carried', by: att === 'blue' ? g.player : pick(bots), p: V(), work: 0, who: null, fuse: 0, beep: 0 }; this.box.visible = false; const def = shuffle(this.bots.filter((x) => x.team === other(att))); def.forEach((d, i) => { d.post = SITES[(i + (this.round % 2)) % 2]; }); }
    const mine = this.kind === 'bomb' ? (this.attack === 'blue' ? ['Attack', 'You carry the bomb. Plant it at A or B.'] : ['Defend', 'Keep them off both sites.']) : ['Eliminate', 'Last side standing takes the round.'];
    hud.card(`Round ${this.round}`, mine[0], mine[1], 3); hud.watching(null); hud.clearFeed(); g.audio.play('beep', { gain: 0.7, wet: 0, delay: 0.1 }); g.reboot(); this.paint(true);
    if (this.round === 1) g.later(1.3, () => { g.audio.play('radio', { gain: 0.55, wet: 0.03 }); g.say(this.voice, 'Watch the tape. Blue is us, red is them.', 3.4); });
    else if (this.round === this.target) g.later(1.2, () => g.say(this.voice, `Sides are swapped. We start from the ${this.sideOf('blue') === 'south' ? 'lobby' : 'loading bay'}.`, 3));
  }
  refresh() { this.up = { blue: this.alive('blue'), red: this.alive('red') }; }
  end(team, why) {
    if (this.phase !== 'live') return; const g = this.g; this.phase = 'post'; this.left = POST; this.winner = team; if (team) this.score[team]++; const mine = team === 'blue'; hud.progress(null);
    hud.card(why, !team ? 'Round drawn' : mine ? 'Round won' : 'Round lost', `${this.score.blue} to ${this.score.red}`, POST, team || 'none'); g.later(0.5, () => g.audio.play('radio', { gain: 0.6, wet: 0.03 })); g.later(0.25, () => g.audio.play('sting', { gain: mine ? 0.55 : 0.45, wet: 0.2, rate: mine ? 1 : 0.72 }));
    if (Math.max(this.score.blue, this.score.red) >= this.target || this.round >= this.target * 2 + 2) this.over = true; this.paint(true);
  }

  update(dt, input) {
    const g = this.g, P = g.player; this.t += dt; this.left -= dt; this.input = input; this.refresh();
    if (this.phase === 'prep') { if (this.left <= 0) { this.phase = 'live'; this.t = 0; this.left = LIVE[this.kind]; for (const t of ['blue', 'red']) { const h = pick(this.bots.filter((x) => x.team === t && !x.dead) || []); if (h) g.later(rand(0.05, 0.35), () => { if (!h.down) h.touch('go', 0.55); }); } g.audio.play('blip', { gain: 0.5, wet: 0 }); if (this.round === 1) g.later(1.5, () => g.tips()); } }
    else if (this.phase === 'live') {
      if (this.kind === 'bomb') this.device(dt, input); if (this.phase === 'live') { const { blue, red } = this.up, set = this.dev?.state === 'set';
        if (!blue.length || !red.length) { const win = blue.length ? 'blue' : red.length ? 'red' : null; if (set && win !== this.attack) { /* the device still has to be dealt with */ } else this.end(win, win ? (win === 'blue' ? 'Red team is down' : 'Your team is down') : 'Nobody is left'); }
        else if (this.left <= 0 && !set) { if (this.kind === 'bomb') this.end(other(this.attack), 'Out of time'); else this.end(blue.length === red.length ? null : blue.length > red.length ? 'blue' : 'red', 'Out of time'); } }
    } else if (this.left <= 0 && !this.done) { if (this.over) { this.done = true; g.matchOver(this); } else { g.cut(() => this.start()); this.left = 9; } }
    this.paint(); this.tag();
    if (P.dead) { // first the fall and a while of whatever the camera ended up looking at, then the others
      const rest = P.body.cam.still; if (this.watch || rest > 2.4 || P.deadT > 7 || (P.deadT > 0.9 && input.next)) this.spectate(dt, input); else if (rest > 0.5 && this.phase === 'live' && this.up.blue.length) hud.watching(null, `${g.nextKey()} to follow ${this.up.blue[0].name}`);
    }
  }

  // ------------------------------------------------------------------ who knows what
  report(who, e) { const I = this.intel[who.team], r = I.get(e), now = this.g.time; if (r && now - r.t < 6 && r.sure) { r.p.copy(e.pos); r.t = now; } else I.set(e, { p: e.pos.clone(), t: now, first: now, by: who, sure: true }); }
  heard(who, e, p, kind) { const I = this.intel[who.team], r = I.get(e), now = this.g.time; if (r && r.sure && now - r.t < 2.5) return; if (kind === 'step' && r && now - r.t < 2) return; I.set(e, { p: p.clone(), t: now - (kind === 'step' ? 2 : 0), first: now, by: who, sure: false }); }
  /** Freshest thing this one could act on. News from the others takes a moment to arrive. */
  hot(me) { let best = null, bs = 1e9; const now = this.g.time; for (const [e, r] of this.intel[me.team]) { if (e.dead || now - r.t > 7 || (r.by !== me && now - r.first < 0.8)) continue; const d = r.p.distanceTo(me.pos), s = d + (now - r.t) * 2; if (s < bs) { bs = s; best = { p: r.p, t: r.t, d, e }; } } return best; }
  /** Team-mates (not the player) already busy with this one. */
  others(me, e) { return this.up[me.team].filter((x) => x !== me && x !== this.g.player && (x.target === e || x.job?.flank === e || (x.hold && x.lost < 8))); }
  /** One goes round while the rest keep them looking the wrong way. Never two at once on the same side. */
  flank(me, e, p) {
    const now = this.g.time, T = this.talk, key = me.team + 'Flank'; if (now < (T[key] || 0) || me.job?.work || this.up[me.team].some((x) => x.job?.flank)) return false; T[key] = now + 1.2; const o = this.others(me, e)[0] || me, W = wayRound(this.w, me.pos, p, o.pos); if (!W) return false;
    T[key] = now + rand(4, 8); me.job = { p: W.p, look: p.clone(), hold: rand(1.5, 3.5), near: 0.8, flank: e }; me.arrived = false; me.chase = null; me.hold = null; me.nest = null; me.goal = W.p; me.path = W.path; me.pi = 1; me.running = false; this.count('flank'); me.call('flank'); return true;
  }
  count(k) { const n = (this.did ||= {}); n[k] = (n[k] || 0) + 1; }
  contact(who, e) {
    if (who.team !== 'blue') return; const g = this.g, now = g.time; if (now < this.talk.blue) return; this.talk.blue = now + rand(4.5, 7); const z = this.w.zoneAt(e.pos).name, n = this.foes('blue').filter((x) => x !== e && x.pos.distanceTo(e.pos) < 5).length + 1;
    g.audio.play('radio', { gain: 0.42, wet: 0.03, rate: rand(1.0, 1.15) }); g.say(who.name, pick([`Contact, ${PLACE[z]}!`, `${n > 1 ? (n === 2 ? 'Two' : 'Three') : 'One'} in the ${PLACE[z]}!`, `They're in the ${PLACE[z]}!`]), 2.2); who.touch?.('radio', 1.7); if (Math.random() < 0.4) g.later(2, () => g.player.copy());
  }

  // ------------------------------------------------------------------ jobs
  /** What to do when nobody is in sight. */
  job(me) {
    const w = this.w, near = (p, r, tries = 24, see = true) => { for (let k = 0; k < tries; k++) { const an = rand(6.283), d = rand(r[0], r[1]); a.set(p.x + Math.cos(an) * d, 0, p.z + Math.sin(an) * d); if (w.walkable(a.x, a.z) && (!see || w.clear(b.set(a.x, 1.5, a.z), V(p.x, 0.6, p.z)))) return a.clone(); } return p.clone(); };
    if (this.kind === 'bomb') {
      const D = this.dev, att = me.team === this.attack, fromS = me.team === this.attack, enemy = at(...(this.sideOf(other(me.team)) === 'south' ? SPAWN.south : SPAWN.north).mid);
      if (D.state === 'set') {
        if (att) return { p: post(w, D.p, [3, 8.5], enemy) || near(D.p, [3, 8.5]), look: a.copy(D.p).lerp(enemy, 0.3).clone(), hold: rand(4, 10), run: true, stay: true, crouch: Math.random() < 0.5 };
        const mates = this.up[me.team].filter((x) => x !== this.g.player && !x.target).sort((x, y) => x.pos.distanceTo(D.p) - y.pos.distanceTo(D.p)); if (mates[0] === me && (!D.who || D.who === me)) return { p: D.p.clone(), look: D.p, near: 1.1, run: true, work: 'defuse' }; return { p: near(D.p, [2, 6]), look: null, hold: rand(2, 5), run: true };
      }
      if (att) {
        if (D.state === 'dropped') { const n = this.up[me.team].filter((x) => x !== this.g.player).sort((x, y) => x.pos.distanceTo(D.p) - y.pos.distanceTo(D.p))[0]; if (n === me) return { p: D.p.clone(), near: 0.8, run: true, work: 'pick' }; }
        if (D.by === me) { if (me.step === 0) { me.step = 1; return { p: at(...me.way[0]), wait: rand(2, 4), hold: rand(2, 4), run: true }; } return { p: near(this.site.p, [0, 1.3], 24, false), near: 0.8, slow: true, work: 'plant', look: enemy }; }
        if (me.step < 2) { const p = me.way[me.step++]; return { p: at(p[0], p[1]), hold: p[2] ? rand(1.5, 4) : rand(0, 0.8), run: true }; } return { p: post(w, this.site.p, [2.5, 8], enemy) || near(this.site.p, [2.5, 8]), look: a.copy(this.site.p).lerp(enemy, 0.35).clone(), hold: rand(4, 9), slow: true, stay: true, crouch: Math.random() < 0.4 };
      }
      const S = me.post; return { p: post(w, S.p, [2, 9], enemy) || near(S.p, [2, 9]), look: a.copy(S.p).lerp(enemy, 0.25).clone(), hold: rand(5, 11), run: me.step++ === 0, slow: me.step > 1, stay: true, crouch: Math.random() < 0.45 };
    }
    if (me.step < me.way.length && this.t < 70) { const p = me.way[me.step++], nx = me.way[Math.min(me.step, me.way.length - 1)]; return { p: near(at(p[0], p[1]), [0, 1.4], 12, false), look: p[2] ? at(nx[0], nx[1]) : null, hold: p[2] ? rand(2.5, 9) * (1.3 - me.nerve * 0.6) : rand(0.2, 1.4), run: me.step === 1, crouch: p[2] && Math.random() < 0.35 }; }
    const F = this.foes(me.team), f = F.length ? pick(F) : null; return { p: f ? near(f.pos, [2, 9], 16, false) : w.randomPoint(w.zones.hall.rect), hold: rand(0.8, 3) }; // late in a round, go hunting
  }
  /** Hands busy with the device. Returns false when finished or no longer possible. */
  working(me, what, dt) {
    const D = this.dev; if (!D || this.phase !== 'live') return false; const d = Math.hypot(D.p.x - me.pos.x, D.p.z - me.pos.z);
    if (what === 'pick') { if (D.state === 'dropped' && d < 1.3) { D.state = 'carried'; D.by = me; this.box.visible = false; me.step = 1; } return false; }
    if (what === 'plant') { if (D.state !== 'carried' || D.by !== me) return false; if ((me.work += dt) > PLANT) { me.work = 0; this.set(me); return false; } return true; }
    if (D.state !== 'set' || d > 1.8 || (D.who && D.who !== me)) { me.work = 0; return false; } D.who = me; if ((me.work += dt) > DEFUSE) { me.work = 0; this.defused(me); return false; } return true;
  }
  set(me) { const D = this.dev, g = this.g, f = me === g.player ? me.yaw : me.yaw + Math.PI; D.state = 'set'; D.by = null; D.p.copy(me.pos).add(a.set(-Math.sin(f) * 0.55, 0, -Math.cos(f) * 0.55)); this.w.resolve(D.p, 0.2, 0.05, 0.5); D.p.y = 0; D.fuse = FUSE; this.place(rand(6.28)); this.stat(me).o++; for (const x of this.bots) if (!x.job?.work) x.job = null; const S = SITES.reduce((m, s) => (s.p.distanceTo(D.p) < m.p.distanceTo(D.p) ? s : m)); g.audio.play('radio', { gain: 0.6, wet: 0.03 }); g.say(me.team === 'blue' ? me.name : this.voice, me.team === 'blue' ? 'Bomb is planted. Hold them off.' : `Bomb is planted at ${S.k}, ${S.place}!`, 3); hud.card(`Site ${S.k}`, 'Bomb planted', me.team === 'blue' ? 'Keep them away from it.' : `Hold ${g.useKey()} next to it to defuse it.`, 2.6); }
  defused(me) { const D = this.dev; D.state = 'safe'; D.who = null; this.stat(me).o++; this.lamp.visible = false; this.g.audio.play('click', { gain: 1, pos: D.p }); this.end(me.team, me === this.g.player ? 'You defused the bomb' : `${me.name} defused the bomb`); }
  /** Beeping, dropping, picking up, and the player's own hands. */
  device(dt, input) {
    const D = this.dev, g = this.g, P = g.player; if (D.state === 'carried') { if (D.by.dead) { D.p.copy(D.by.pos).setY(0); D.state = 'dropped'; D.by = null; this.place(rand(6.28)); if (this.attack === 'blue') g.say(this.voice, 'Bomb is down! Somebody pick it up!', 2.4); for (const x of this.bots) if (!x.job?.work) x.job = null; } else D.p.copy(D.by.pos); }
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
    const g = this.g; this.refresh(); this.stat(x).d++; if (by && by !== x) { const s = this.stat(by); if (by.team === x.team) s.k--; else { s.k++; if (head) s.hs++; } } hud.feed(by, x, head); if (x.team === 'blue' && x !== g.player && this.phase === 'live') { this.talk.blue = Math.min(this.talk.blue, g.time + 0.6); const m = this.mates(x).find((y) => y !== g.player); if (m && Math.random() < 0.7) g.later(rand(0.5, 1), () => { if (!m.dead) g.say(m.name, pick([`${x.name} is down!`, `We lost ${x.name}.`, `${x.name}'s hit, ${x.name}'s down!`]), 2); }); }
    if (by && by.team !== x.team && this.phase === 'live') for (const m of this.mates(x)) if (m !== g.player && !m.target && m.pos.distanceTo(x.pos) < 16 && this.w.clear(m.eye, x.eye)) { m.alertT = 10; this.heard(m, by, V(by.pos.x + rand(-1.5, 1.5), 0, by.pos.z + rand(-1.5, 1.5)), 'shot'); }
    if (this.phase === 'live') for (const m of this.mates(x)) if (m !== g.player && (m.pos.distanceTo(x.pos) < 5 || (m.pos.distanceTo(x.pos) < 16 && this.w.clear(m.eye, x.eye)))) m.lost1(x);
    if (this.watch?.who === x) this.watch.t = 3.4; this.paint(true);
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
