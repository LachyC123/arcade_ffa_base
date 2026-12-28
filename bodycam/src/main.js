// Boot, menu, the main loop, and the rules of the solo job. Team rounds live in match.js.
import * as THREE from 'three';
import { World, ASSETS } from './world.js';
import { BodycamPipeline } from './bodycam.js';
import { PRESETS, TOUCH, pickQuality } from './quality.js';
import { Audio } from './audio.js';
import { Voices } from './voices.js';
import { Loose } from './loose.js';
import { Doors } from './doors.js';
import { FX } from './fx.js';
import { Papers } from './paper.js';
import { Player } from './player.js';
import { Hostile, raySeg } from './hostile.js';
import { Match, ownUnit } from './match.js';
import * as hud from './hud.js';
import { Fallen } from './chestcam.js';
import { cuff } from './hands.js';
import { visit } from './deeds.js';
import { Input } from './input.js';
import { again, clamp, damp, pick, rand } from './util.js';

const $ = (id) => document.getElementById(id), V = (x = 0, y = 0, z = 0) => new THREE.Vector3(x, y, z);
// Black kit with blue tape for your side, camouflage with red tape for theirs.
const KIT = { blue: [['entry1'], ['soldier3', 1], ['soldier1', 1], ['soldier2', 1]], red: [['soldier3'], ['soldier1'], ['soldier2'], ['soldier3'], ['soldier1']] };
const CHARS = ['Male_Adult_05', 'Male_Adult_07', 'Male_Adult_11', 'Male_Adult_20'], ROOMS = [['hall', 5], ['offA', 1], ['offB', 1.4], ['offC', 1.4], ['offD', 1.4], ['wash', 1.5], ['bay', 2], ['corr', 1.1]];
const store = { get(k, d) { try { return localStorage.getItem('halden.' + k) ?? d; } catch { return d; } }, set(k, v) { try { localStorage.setItem('halden.' + k, v); } catch { /* private mode */ } } };
const a = V(), b = V();
const SOFT = [['Pelvis', 0.20], ['Spine2', 0.21], ['L_Calf', 0.12], ['R_Calf', 0.12], ['L_Foot', 0.115], ['R_Foot', 0.115]];
const FACE = [[0, 0.13], [0, -0.09], [0.1, 0.02], [-0.1, 0.02], [0.07, 0.1], [-0.07, 0.1]];

class Game {
  constructor() {
    const saved = store.get('q', 'auto'); this.q = saved !== 'auto' && PRESETS[saved] ? { name: saved, ...PRESETS[saved] } : pickQuality();
    const r = (this.r = new THREE.WebGLRenderer({ canvas: $('view'), antialias: false, powerPreference: 'high-performance', preserveDrawingBuffer: !!window.__shots })); r.setPixelRatio(1); r.shadowMap.enabled = true; r.shadowMap.type = THREE.PCFShadowMap; r.info.autoReset = false;
    this.camera = new THREE.PerspectiveCamera(86, 1, 0.035, 900); this.audio = new Audio(this.q.name === 'low'); this.pipe = new BodycamPipeline(r, { bloomLevels: this.q.bloom, samples: this.q.samples, codec: this.q.codec, bodies: this.q.bodies }); this.pipe.mirror = this.q.mirror; this.voices = this.audio.voices = new Voices(this); this.voices.subs = $('o-subs').value !== 'off';
    this.input = new Input($('view'), $('touch'), TOUCH); this.input.onPause = () => this.pause(); this.hostiles = []; this.match = null; this.gone = []; this.timers = []; this.time = 0; this.frame = 0; this.mode = 'load'; this.scale = 1; this.distance = 0; this.shots = 0; this.score = this.blank(); this.faceV = V();
    addEventListener('resize', () => this.size()); this.size(); document.addEventListener('visibilitychange', () => { if (document.hidden && this.mode === 'play') this.pause(); });
  }
  blank() { return { hits: 0, down: 0, held: 0, wounded: 0, bad: 0, t: 0 }; }
  size() {
    const W = innerWidth, H = innerHeight, dpr = Math.min(devicePixelRatio || 1, 2); let s = this.q.scale * this.scale * dpr; const px = W * H * s * s, cap = this.q.maxPixels * this.scale * this.scale; if (px > cap) s *= Math.sqrt(cap / px); const w = Math.max(2, Math.round(W * s)), h = Math.max(2, Math.round(H * s));
    this.r.setSize(w, h, false); this.pipe.setSize(w, h); this.camera.aspect = W / H; const v = 80 * Math.PI / 180, maxH = 118 * Math.PI / 180; this.camera.fov = Math.min(80, 2 * Math.atan(Math.tan(maxH / 2) / this.camera.aspect) * 180 / Math.PI, v * 58); this.camera.updateProjectionMatrix(); if (this.fx) this.fx.pxHeight = h; if (this.world) this.world.pxHeight = h;
  }

  async load() {
    const bar = $('load').querySelector('i'), txt = $('load').querySelector('span'), names = { STRUCTURE: 'Reading the building', LIGHTING: 'Reading the light', SURFACES: 'Reading surfaces', PROPS: 'Reading what was left behind' }; const step = (k, l) => { bar.style.width = clamp(k * 100, 2, 100) + '%'; if (l) txt.textContent = names[l] || l; };
    const w = (this.world = new World(this.r, this.q)), gl = w.gltf, get = (p) => again(() => gl.loadAsync(ASSETS + p), p); const kits = ['soldier1', 'soldier2', 'soldier3', 'entry1'], people = Promise.all([get('chars/arms.glb'), get('chars/anims.glb'), get('props/service_pistol.glb'), w.lods('chars'), ...kits.map((c) => get(`chars/${c}.glb`)), ...kits.slice(0, 3).map((c) => again(() => w.tl.loadAsync(`${ASSETS}chars/${c}_black.webp`), c))]);
    await w.load(step); this.audio.world = w; step(0.84, 'Reading people'); const [arms, anims, pistol, lods, s1, s2, s3, e1, b1, b2, b3] = await people, body = { soldier1: s1, soldier2: s2, soldier3: s3, entry1: e1 }, black = { soldier1: b1, soldier2: b2, soldier3: b3 }; this.pistol = pistol; this.lods = lods; this.clips = {};
    for (const t of Object.values(black)) { t.flipY = false; t.colorSpace = THREE.SRGBColorSpace; t.anisotropy = this.q.anisotropy; } for (const [n, g] of Object.entries(body)) { this.detail(g, n); g.userData.helmet = true; g.userData.visor = n === 'soldier3'; g.scene.traverse((o) => { if (o.isMesh) o.material.name = 'kit'; }); }
    this.slots = Object.fromEntries(Object.entries(KIT).map(([t, l]) => [t, l.map(([n, dark]) => ({ gltf: body[n], map: dark ? black[n] : null }))]));
    for (const c of anims.animations) { const n = c.clone(); n.tracks = n.tracks.filter((t) => !/Finger/.test(t.name)); this.clips[c.name] = n; }
    step(0.9, 'Setting exposure'); await new Promise((r) => setTimeout(r, 30)); this.r.shadowMap.needsUpdate = true; w.captureProbes(); this.pipe.sun = w.sun;
    const li = { ultra: 0, low: 2 }[this.q.name] ?? 1; if (li) { let i = 0; arms.scene.traverse((o) => { if (o.isMesh) { const l = lods.arms?.[i++]?.[li - 1]; if (l) o.geometry.setIndex(new THREE.BufferAttribute(l, 1)); } }); } // your own arms: a fraction of a millimetre off the full mesh
    this.fx = new FX(w, this.audio, this.q); this.papers = this.fx.papers = new Papers(w, this.q.name === 'low' ? 4 : 8); this.pipe.drops = this.fx.blood.specks; this.fx.blood.on = $('o-blood').value !== 'off'; this.fx.soft = $('o-flash').value === 'soft'; this.things = new Loose(w, this.fx, this.audio); this.doors = new Doors(this, this.fx); this.fx.band = (y0, y1) => this.pipe.band.set(y0, y1, 1); this.size(); this.player = new Player(this, arms, pistol); this.slots.you = [{ gltf: body.entry1, map: null }]; this.player.body = new Fallen(this, body.entry1, this.clips, pistol, this.slots.you[0]); step(0.96); this.placeTitle(); await new Promise((r) => setTimeout(r, 30));
    // Draw once with everything switched on so nothing has to compile mid-fight.
    this.fx.muzzle(V(0, 1, 4), new THREE.Quaternion(), true); this.player.setTorch(true, true); this.player.body.root.visible = true; this.player.body.uOwn.value = 1; this.pipe.render(w.scene, this.camera, 1 / 60, 0); this.player.setTorch(false, true); this.player.body.hide(); step(1); this.mode = 'title'; this.voices.open();
  }

  /** Hooks up the lighter index lists of a character model. */
  detail(gltf, name) { let i = 0; gltf.scene.traverse((o) => { if (o.isMesh && this.lods[name]?.[i]) o.geometry.userData.lod = this.world.stack(o.geometry, this.lods[name][i++]); }); }
  /** The people of the solo job are only fetched when someone picks it. */
  people() { return (this.crowd ||= Promise.all(CHARS.map((c) => this.world.gltf.loadAsync(`${ASSETS}chars/${c}.glb`).then((g) => { this.detail(g, c); return g; }))).then((l) => { this.chars = l; })); }
  populate(n) {
    this.retire(this.hostiles); this.hostiles = []; const w = this.world, start = V(0, 1.5, 6), order = [...this.chars].sort(() => Math.random() - 0.5);
    for (let i = 0; i < n; i++) {
      let p = null; for (let k = 0; k < 60; k++) { let r = rand(ROOMS.reduce((s, x) => s + x[1], 0)), room = ROOMS[0]; for (const x of ROOMS) if ((r -= x[1]) < 0) { room = x; break; } const c = w.randomPoint(w.zones[room[0]].rect); if (c.distanceTo(start) < 10.5 || w.clear(a.set(c.x, 1.5, c.z), start) || this.hostiles.some((h) => h.pos.distanceTo(c) < 3.2)) continue; p = c; break; }
      if (!p) continue; const h = new Hostile(this, order[i % order.length], this.clips, this.pistol, p, rand(6.28)); h.id = i; this.hostiles.push(h);
    }
  }

  // ---------------------------------------------------------------- flow
  /** Out of the scene now, freed once their replacements have been drawn. */
  retire(list) { for (const h of list) { if (h.retired) continue; h.retired = true; h.root.visible = h.gunRoot.visible = false; this.gone.push([h, this.frame + 3]); } }
  clearTimers() { this.timers = []; $('say').replaceChildren(); }
  /** A few soldiers waiting in the hall behind the menu. */
  placeTitle() {
    this.player.armsRoot.visible = this.player.gunRoot.visible = false; this.player.body?.hide(); this.titleCam = [V(4.2, 1.5, -4.5), V(15, 1.75, -21)]; this.camera.position.copy(this.titleCam[0]); this.camera.lookAt(this.titleCam[1]); this.camera.updateMatrixWorld(); this.player.pos.set(-8, 0, 5); this.player.eye.set(-8, 1.5, 5); this.retire(this.hostiles); this.hostiles = [];
    for (const [t, i, x, y, yaw] of [['blue', 0, 7.6, 9.6, 2.7], ['blue', 1, 9.6, 12.4, 2.2], ['blue', 3, 6.9, 13.6, 3.4]]) { const k = this.slots[t][i], h = new Hostile(this, k.gltf, this.clips, this.pistol, V(x, 0, -y), yaw, k); h.home.copy(h.pos); h.wait = rand(6, 30); this.hostiles.push(h); }
  }
  get kind() { return document.querySelector('[name=mode]:checked')?.value || 'elim'; }
  async start() {
    this.audio.start(); this.audio.volume = +$('o-vol').value; if (this.audio.master) this.audio.master.gain.value = 0.9 * this.audio.volume; this.input.sens = +$('o-sens').value; const resume = this.mode === 'pause', kind = this.kind;
    if (!resume && kind === 'solo' && !this.chars) { $('go').disabled = true; $('go').querySelector('span').textContent = 'Reading people'; this.input.lock(); try { await this.people(); } catch { this.crowd = null; $('go').disabled = false; $('go').querySelector('span').textContent = 'Could not load, try again'; this.input.unlock(); return; } $('go').disabled = false; }
    if (!resume) {
      this.match?.dispose(); this.match = null; this.retire(this.hostiles); this.hostiles = []; hud.clear(); // nobody from the menu scene or the last job stays behind
      ownUnit(); this.clearTimers(); this.fx.tidy(); this.peek = false; this.hudT = 0; this.score = this.blank(); this.shots = 0; this.distance = 0; this.over = false; this.cutting = null; $('cut').className = ''; this.reboot(0); this.pipe.dazed = 0; this.player.contact = undefined; this.player.team = 'blue';
      if (kind === 'solo') this.solo(); else { this.player.calledIn = true; this.match = new Match(this, { kind, size: +$('o-size').value, target: +$('o-target').value, level: $('o-level').value }); }
    }
    if ($('o-gyro').checked) this.gyro(true); this.mode = 'play'; $('say').hidden = false; $('menu').className = 'playing'; $('report').hidden = true; $('touch').hidden = !TOUCH || this.player.dead; this.input.enable(true); this.input.lock(); $('view').focus?.(); showKeys();
  }
  solo() { this.populate(+$('o-count').value); this.player.reset(V(0, 0, 6), 0); this.player.calledIn = false; this.audio.play('beep', { gain: 0.8, wet: 0, delay: 0.15 }); this.later(1.2, () => this.audio.play('beep', { gain: 0.55, wet: 0 })); this.voices.clear(); this.later(2.2, () => this.voices.say('disp', 'start')); this.later(11, () => this.voices.say(this.player, 'start')); }
  /** Black for a moment, then the next clip. */
  cut(fn) { this.cutting = { t: 0.24, fn }; $('cut').className = 'on'; this.audio.play('click', { gain: 0.5, wet: 0 }); }
  /** The camera wakes up: exposure starts wrong and the first frames are damaged. */
  reboot(k = 1) { this.pipe._reset = true; this.pipe.glitch = k; if (k) this.pipe.flash = Math.max(this.pipe.flash || 0, 0.5 * k); }
  useKey() { return TOUCH ? 'the voice button' : 'T'; }
  nextKey() { return TOUCH ? 'Tap' : 'Click'; }
  tips() { if (store.get('tips') || this.match?.round !== 1) return; store.set('tips', '1'); this.say('', TOUCH ? 'Tap the top of the screen for the score.' : 'Tab shows the score and names. Hold it for everyone\'s numbers.', 6); }
  quit() { this.match?.dispose(); this.match = null; ownUnit(); this.clearTimers(); this.fx.tidy(); this.pipe.glitch = 0; this.audio.ctx?.resume(); this.audio.deaf = 0; this.mode = 'title'; $('menu').className = ''; $('go').querySelector('span').textContent = 'Start recording'; $('touch').hidden = true; this.placeTitle(); this.reboot(0); }
  /** Phone motion on or off. Has to run inside a tap, because iPhones ask for permission there. */
  async gyro(on) {
    const m = this.input.motion, note = $('gyro-note'), box = $('o-gyro'); if (!m) return; if (!on) { m.stop(); store.set('gyro', '0'); note.textContent = ''; showKeys(); return; }
    store.set('gyro', '1'); const ok = await m.start(); if (!ok && box.checked) { box.checked = false; store.set('gyro', '0'); this.input.motion.stop(); if (this.mode === 'play') this.say('Camera', 'This app does not share phone motion. Open the game in Safari or Chrome.', 4); } if (!box.checked && ok) m.stop();
    note.textContent = ok ? 'Hold the phone the way you want to play, then start. That angle becomes level.' : 'No motion from this phone. Open the game in Safari or Chrome and allow motion.'; showKeys();
  }
  pause() { if (this.mode !== 'play') return; this.mode = 'pause'; this.input.enable(false); this.input.unlock(); this.audio.ctx?.suspend(); $('menu').className = 'paused'; $('go').querySelector('span').textContent = 'Resume'; $('touch').hidden = true; $('say').hidden = true; }
  finish(win) {
    if (this.over) return; this.over = true; const show = () => {
      if (!win && this.guest?.state === 'near' && this.player.deadT < 16) return this.later(0.3, show);
      this.mode = 'end'; this.input.enable(false); this.input.unlock(); $('touch').hidden = true; const s = this.score, m = (s.t / 60) | 0, sec = String((s.t % 60) | 0).padStart(2, '0'), n = this.hostiles.length;
      $('r-title').textContent = win ? 'Building clear' : 'Officer down'; $('r-text').textContent = win ? (s.bad ? 'Force was used on someone who had surrendered. This footage is flagged for review.' : s.held > s.down ? 'Most of them walked out. That is the hard way to do it.' : s.held ? 'Every room checked.' : 'Nobody was taken alive.') : 'The camera kept recording until backup arrived.';
      const rows = [['Time inside', `${m}:${sec}`], ['Detained', `${s.held} of ${n}`], ['Down', `${s.down} of ${n}`], ['Rounds fired', this.shots], ['Rounds on target', this.shots ? `${s.hits}` : '0'], ['Distance walked', `${Math.round(this.distance)} m`]]; const dl = document.createElement('dl'); dl.append(...rows.map(([k, v]) => { const d = document.createElement('div'), t = document.createElement('dt'), x = document.createElement('dd'); t.textContent = k; x.textContent = v; d.append(t, x); return d; })); $('r-list').replaceChildren(dl);
      $('report').hidden = false; $('go').querySelector('span').textContent = 'Go in again'; $('menu').className = 'ended';
    }; this.later(win ? 5 : 6.5, show);
  }
  /** The picture stays clean. A press brings up score, clock and names for a moment, holding it brings up everyone's numbers. */
  glance(dt, key) {
    if (key && !this.keyWas) this.hudT = 4.5; this.keyWas = key; this.held = key ? (this.held || 0) + dt : 0; if (!this.peek) this.hudT = Math.max(0, (this.hudT || 0) - dt); const on = $('o-hud').value === 'on' || key || this.hudT > 0; if (on !== this.hudOn) { this.hudOn = on; document.body.classList.toggle('hud', on); } this.match.scoreboard(this.held > 0.3 || this.peek);
  }
  /** The same on a phone: tap the top of the screen once for the score, again for the full table, once more to close it. */
  tapHud() { if (this.peek) { this.peek = false; this.hudT = 0; } else if (this.hudT > 0) this.peek = true; else this.hudT = 4.5; }
  matchOver(m) {
    this.over = true; this.mode = 'end'; this.input.enable(false); this.input.unlock(); $('touch').hidden = true; hud.progress(null); hud.watching(null); hud.tag(null); $('card').hidden = $('match').hidden = $('board').hidden = true; const { blue, red } = m.score, me = m.stats.get('You'), won = blue > red;
    $('r-title').textContent = blue === red ? 'Match drawn' : won ? 'Match won' : 'Match lost'; $('r-text').textContent = `${blue} to ${red}. You put ${me.k} down, ${me.hs} of them with a shot to the head.`; $('r-list').replaceChildren(...hud.table(m)); $('report').hidden = false; $('go').querySelector('span').textContent = 'Play again'; $('menu').className = 'ended';
  }
  later(t, fn) { this.timers.push({ t: this.time + t, fn }); }
  say(who, text, dur = 2.4) { const p = document.createElement('p'); p.textContent = who ? `${who}: ${text}` : text; if (!text) return; const box = $('say'); while (box.children.length > 1) box.firstChild.remove(); box.append(p); this.later(dur, () => p.remove()); }

  // ---------------------------------------------------------------- events
  noise(p, radius, kind, src) { for (const h of this.hostiles) { if (h === src || h.down) continue; const d = h.pos.distanceTo(p); if (d < radius * (kind === 'shot' || this.world.clear(a.set(p.x, 1.5, p.z), h.eye) ? 1 : 0.55)) h.hear(p, kind, d, src); } }
  /** Boots on concrete give people away. */
  onStep(h) { if (this.match) this.noise(h.pos, h.speed > 2.2 ? 11 : h.speed > 1.2 ? 5 : 2.5, 'step', h); }
  /** One bullet, from anyone, into anyone. A head is a head, whoever it belongs to. */
  bullet(o, d, from) {
    let w = this.world.raycast(o, d, 90), far = w ? w.distance : 90, L = this.things.shot(o, d, far); if (L && !L.thing.spec.thin) { far = L.t; w = null; } const P = this.player, mine = from === P; if (mine) this.noise(P.pos, 45, 'shot', P); let best = null, who = null;
    for (const h of this.hostiles) { if (h === from || (!this.match && !mine)) continue; const x = h.hitTest(o, d, far); if (x && (!best || x.t < best.t)) { best = x; who = h; } } let pass = null; if (!mine && !P.dead) { const x = P.hitTest(o, d, far); if (x?.miss === undefined ? x && (!best || x.t < best.t) : false) { best = x; who = P; } else { pass = x?.miss; if (pass < 1.7) a.copy(o).addScaledVector(d, x.t); } } const by = a.clone();
    const near1 = new Set(); for (const h of this.hostiles) if (h !== who && h !== from && !h.down && (mine || this.match)) { const [m, t] = raySeg(o, d, a.set(h.pos.x, 0.4, h.pos.z), b.set(h.pos.x, 1.7, h.pos.z)); if (m < 2.2 && t < (best ? best.t : far) + 0.6) { near1.add(h); h.suppress(m, from, { p: V().copy(o).addScaledVector(d, t), from: from.pos.clone() }); } }
    const end = who ? best.t : far, shut = this.doors.shot(o, d, end); for (const s of shut) { this.doors.strike(s, d, this.camera.position); if (!mine && !P.dead && from.team !== P.team) { const l = a.copy(o).addScaledVector(d, s.t).distanceTo(this.camera.position); if (l < 1.8) P.closeStrike(l); } if (who && !best.head) best.dmg *= 0.72; } // two sheets of steel take some of it
    if (L && L.t <= end + 0.01) { this.things.strike(L, d); this.fx.impact({ point: L.point, normal: L.normal, loose: true, object: { userData: { surface: L.skin } } }, d); } this.things.panes.cross(o, d, end);
    { const s = who ? null : w ? w.point : L && L.t <= end + 0.01 ? L.point : null; if (s) for (const h of this.hostiles) if (h !== from && !h.down && !near1.has(h) && (mine || this.match)) { const l = Math.hypot(s.x - h.pos.x, s.y - 1.25, s.z - h.pos.z); if (l < 1.7) h.suppress(l, from, { p: V().copy(s), from: from.pos.clone(), wall: true }); } } // splinters and dust in the face
    if (who === P) { P.damage(best.dmg, o, { by: from, head: best.head, part: best.part }); return; } if (pass !== null && pass < 1.7) P.nearMiss(pass, by.clone().addScaledVector(d, -1.6), by.clone().addScaledVector(d, 3.5));
    if (who) { if (mine && !who.down) { this.score.hits++; if (who.state === 'surrender' && !who.armed) this.score.bad++; } who.hit(best, o, d, from); return; } if (w) { const near = w.point.distanceTo(this.camera.position); this.fx.impact(w, d, this.camera.position); if (near < 1.8) this.pipe.smudge = Math.min(1, this.pipe.smudge + 0.09); if (!mine && !P.dead && from.team !== P.team) P.closeStrike(near); }
  }
  /** Somebody else's flash, seen by our lens. */
  dazzle(p, k) { const c = this.camera, d = a.copy(p).sub(c.position).length(); if (d > 20 || d < 0.05 || a.divideScalar(d).dot(c.getWorldDirection(b)) < 0.35 || !this.world.clear(c.position, p)) return; this.pipe.burn(k * 0.75 * (1 - d / 20), this.around(c.position)); }
  /** How bright it is where the lens is. */
  around(p) { this.fx.lightAt(p, b); return b.x * 0.3 + b.y * 0.59 + b.z * 0.11; }
  onPlayerDown(by, head) { if (this.match) { this.match.down(this.player, by, head); $('touch').hidden = true; } }
  onDown(h, hit) { if (h.own) return; if (this.match) { this.match.down(h, h.killer, hit?.head); return; } this.score.down++; this.check(); if (!this.over && this.player.sinceDanger < 30 && Math.random() < 0.7) this.later(rand(1.2, 2.2), () => { if (!this.player.dead && this.mode === 'play') this.voices.say(this.player, 'down'); }); }
  check() { if (!this.over && this.hostiles.every((h) => h.down || h.cuffed)) { this.finish(true); this.later(1.8, () => { this.later(this.voices.say(this.player, 'clear', { rank: 3 }) + 0.7, () => this.voices.say('disp', 'clear')); }); } }
  near() { let best = null, bd = 1.9; for (const h of this.hostiles) if (h.state === 'surrender' && !h.cuffed && !h.armed && h.hands > 0.7) { const d = h.pos.distanceTo(this.player.pos); if (d < bd) { bd = d; best = h; } } return best; }
  shout() {
    const P = this.player; if (P.dead || (this.shoutT || 0) > this.time) return; if (this.match) { this.callout(); return; } const n = this.near(); if (n) { if (!P.act) { this.arrest = n; P.begin(cuff()); } return; } this.shoutT = this.time + 1.5;
    this.voices.say(P, 'police', { rank: 3 }); this.score.said = true; this.noise(P.pos, 16, 'voice');
    for (const h of this.hostiles) { if (h.down) continue; const [m] = raySeg(P.eye, P.aimDir, a.set(h.pos.x, 0.5, h.pos.z), b.set(h.pos.x, 1.7, h.pos.z)); this.later(rand(0.35, 0.9), () => h.command(m < 0.6)); }
  }
  /** Voice key in a match: call out what you are looking at, or bring the others up. */
  callout() {
    const P = this.player, M = this.match; if (M.phase !== 'live' || M.busy) return; let e = null, bd = 0.14; for (const x of M.up.red) { a.copy(x.pos).setY(1.2).sub(P.eye); const an = Math.acos(clamp(a.normalize().dot(P.aimDir), -1, 1)); if (an < bd && this.world.clear(P.eye, x.eye)) { bd = an; e = x; } } this.shoutT = this.time + 1.5; this.noise(P.pos, 13, 'step', P);
    if (e) { M.report(P, e); this.voices.say(P, 'contact', { rank: 3 }); return; } this.voices.say(P, 'push', { rank: 3 }); for (const m of M.mates(P)) if (!m.target && m.pos.distanceTo(P.pos) < 22 && !m.job?.work) { a.copy(P.eye).addScaledVector(P.aimDir, 5).setY(0); m.chase = null; m.goal = null; m.job = { p: this.world.walkable(a.x, a.z) ? a.clone() : P.pos.clone(), hold: 7, run: true, near: 1.4 }; m.arrived = false; }
  }
  cuffed() { const h = this.arrest; if (!h || h.down) return; h.arrest(); this.score.held++; this.voices.say(this.player, 'cuff'); this.check(); }
  /** Touch only: a light pull towards a visible target, so thumbs can keep up. */
  assist(dt) { const P = this.player; let best = null, bd = 0.13; for (const h of this.hostiles) { if (h.down || !h.armed || h.team === P.team) continue; a.setFromMatrixPosition(h.rig.bones.Spine2.matrixWorld).sub(P.eye); const d = a.length(); if (d > 24) continue; a.divideScalar(d); const an = Math.acos(clamp(a.dot(P.aimDir || a), -1, 1)); if (an < bd && this.world.clear(P.eye, h.eye)) { bd = an; best = a.clone(); } } if (best) { const y = Math.atan2(-best.x, -best.z), p = Math.asin(best.y); let dy = y - P.aimYaw; dy = Math.atan2(Math.sin(dy), Math.cos(dy)); const k = 1 - Math.exp(-dt * (P.ads > 0.5 ? 4.2 : 2.4)); P.aimYaw += dy * k; P.aimPitch += (p - P.aimPitch) * k; } }

  // ---------------------------------------------------------------- frame
  step(dt) {
    this.time += dt; this.frame++; while (this.gone.length && this.gone[0][1] < this.frame) { const h = this.gone.shift()[0]; h.dispose(this.keeps(h)); } const play = this.mode === 'play' || (this.mode === 'end' && false); for (let i = this.timers.length - 1; i >= 0; i--) if (this.timers[i].t <= this.time) this.timers.splice(i, 1)[0].fn();
    const P = this.player, w = this.world;
    if (this.mode === 'title') { for (const h of this.hostiles) h.update(dt); const t = this.time; this.camera.position.copy(this.titleCam[0]).add(a.set(Math.sin(t * 0.23) * 0.05, Math.sin(t * 1.4) * 0.006, Math.sin(t * 0.17) * 0.05)); this.camera.lookAt(b.copy(this.titleCam[1]).add(a.set(Math.sin(t * 0.13) * 1.1, Math.sin(t * 0.31) * 0.12, 0))); this.camera.updateMatrixWorld(); } else if (play) {
      if (!this.over) this.score.t += dt; const i = this.input.poll(dt), M = this.match; if (M?.phase === 'prep') { i.moveX = i.moveY = 0; i.fire = false; } if (TOUCH) this.assist(dt); if (i.shout) this.shout(); P.update(dt, i); for (const h of this.hostiles) h.update(dt); if (M) { M.update(dt, i); this.glance(dt, i.board); if (this.cutting && (this.cutting.t -= dt) < 0) { const f = this.cutting.fn; if (f) { this.cutting = { t: 0.16 }; f(); } else { this.cutting = null; $('cut').className = ''; } } if (P.dead) $('touch').hidden = true; else if (TOUCH) $('touch').hidden = false; } else if (P.dead) { if (!this.over) { $('touch').hidden = true; this.finish(false); } visit(this, dt); }
      const n = !M && !P.dead && !P.act && this.near(), el = $('hint'); el.classList.toggle('on', !!n); if (n) el.textContent = TOUCH ? 'Tap the voice button to cuff' : 'T  Cuff';
    }
    if (this.mode !== 'end') { this.doors.update(dt); this.fx.update(dt, this.camera, w.sun, P.torchState); w.breeze(this.time); this.papers.update(dt, [P, ...this.hostiles]); } const zone = w.zoneAt(this.camera.position, this.lastZone); this.lastZone = zone;
    const busy = play && this.hostiles.some((h) => (h.speed > 0.15 || h.raise > 0.05 || (h.down && !h.rag.done)) && h.pos.distanceTo(P.pos) < 34) || (play && !P.dead && this.sunny(P)) || (play && (this.things.busy(P.pos) || this.doors.busy(P.pos))); if (this.frame < 4 || (busy && this.frame % this.q.shadowEvery === 0) || this.frame % 45 === 0) w.sun.shadow.needsUpdate = true;
    const eye = P.dead && (this.match?.watch ? this.match.lens : P.body.cam); if (eye) this.pipe.cover.set(eye.edge[0], eye.edge[1], eye.cover); else this.pipe.cover.z = 0; const mic = this.audio.mic; if (mic) { mic.cover = damp(mic.cover, Math.max(eye ? eye.cover * 0.85 : 0, !P.dead && play ? P.onCase ? 0.7 : P.wiping > 0 ? 0.8 : 0 : 0), 16, dt); mic.arm = P.dead ? 0 : P.busyArms || 0; } this.audio.update(dt, this.camera, zone.name, w.meta.lamps); this.voices.update(dt); this.pipe.glitch = damp(this.pipe.glitch, 0, 5, dt); this.pipe.flash = damp(this.pipe.flash, 0, 26, dt); this.pipe.dazed = damp(this.pipe.dazed, 0, 4.6, dt); this.mosaic(); this.ground();
  }
  /** Whether the officer stands where the sun can see any of them, and does something their shadow would do too. */
  sunny(P) { if (this.frame % 12 === 0) { const w = this.world; this.inSun = [0.3, 1.0, 1.6].some((y) => !w.raycast(a.set(P.pos.x, y, P.pos.z), w.sunDir, 60)); } return this.inSun && (P.speed > 0.1 || Math.abs(P.camVY || 0) > 0.05 || P.act || P.sinceShot < 0.4); }
  /** Materials of a kit are shared between rounds and must outlive the body that wore them. */
  keeps(h) { return Object.values(this.slots).some((l) => l.includes(h.skin)); }
  /** Every face is covered at all times, standing or down, like footage cleared for release. */
  mosaic() {
    const c = this.camera, F = this.pipe.faces, list = []; for (const f of F) f.w = 0; for (const h of this.player.body?.down ? [...this.hostiles, this.player.body] : this.hostiles) { if (h.own ? !this.match?.watch : !h.root.visible) continue; h.face(this.faceV); const d = this.faceV.distanceTo(c.position); if (d > 60) continue; if (this.faceShows(c.position, this.faceV, h)) h.seenFace = this.time; else if (!(this.time - h.seenFace < 0.3)) continue; /* any part in view counts, and the blur lets go late */ a.copy(this.faceV).applyMatrix4(c.matrixWorldInverse); if (a.z > -0.1) continue; list.push([d, this.faceV.clone().project(c), -a.z]); }
    list.sort((x, y) => x[0] - y[0]); list.slice(0, F.length).forEach(([, p, z], i) => { if (Math.abs(p.x) < 1.3 && Math.abs(p.y) < 1.3) F[i].set(p.x * 0.5 + 0.5, p.y * 0.5 + 0.5, 0.156 / z * (1 + 0.13 / z) * c.projectionMatrix.elements[5] * 0.5 + 0.0018, 1); });
  }
  /** Soft shadows where people stand or lie, nearest first. */
  ground() {
    const O = this.pipe.occ, c = this.camera.position, L = this.hostiles.filter((h) => h.root.visible && h.pos.distanceTo(c) < 26).sort((x, y) => x.pos.distanceToSquared(c) - y.pos.distanceToSquared(c)); let n = 0;
    const me = this.player.body; if (me?.root.visible && me.uOwn.value) for (const [k, r] of SOFT) if (/Foot|Calf|Pelvis|Thigh/.test(k) && n < O.length) { const e = me.rig.bones[k].matrixWorld.elements; O[n++].set(e[12], e[13], e[14], r); }
    for (const h of L) { if (n + SOFT.length > O.length) break; const B = h.rig.bones; for (const [k, r] of SOFT) { const e = B[k]?.matrixWorld.elements; if (e) O[n++].set(e[12], e[13], e[14], r); } } this.pipe.occN = n;
  }
  /** Whether any part of a face can be seen: the middle, the brow, the chin and both cheeks. */
  faceShows(from, f, h) {
    const w = this.world; if (w.clear(from, f) || w.clear(from, h.eye)) return true; const l = Math.hypot(f.x - from.x, f.z - from.z) || 1, x = -(f.z - from.z) / l, z = (f.x - from.x) / l;
    for (const [s, y] of FACE) if (w.clear(from, b.set(f.x + x * s, f.y + y, f.z + z * s))) return true; return false;
  }
  /** Trade pixels for frame rate, slowly, and only when it is clearly needed. */
  adapt(ms) { this.avg = damp(this.avg ?? ms, ms, 1.2, ms / 1000); this.adaptT = (this.adaptT || 0) + ms / 1000; if (this.adaptT < 2.5 || window.__shots) return; this.adaptT = 0; const old = this.scale; if (this.avg > 27) { this.scale = Math.max(0.5, this.scale * 0.86); this.retry = this.time + 20; } else if (this.avg < 18 && this.scale < 1 && this.time > (this.retry || 0)) { this.scale = Math.min(1, this.scale * 1.08); this.retry = this.time + 12; } if (old !== this.scale) this.size(); }
  loop(now) {
    requestAnimationFrame((t) => this.loop(t)); const raw = now - (this.lastT ?? now); this.lastT = now; if (this.mode === 'load' || this.mode === 'pause') return; const dt = clamp(raw / 1000, 0.001, 0.05); if (raw > 0 && raw < 400 && this.mode === 'play') this.adapt(raw);
    if (this.mode === 'end' && this.froze) return; this.froze = this.mode === 'end'; this.step(dt); this.draw(dt);
  }
  draw(dt) { this.r.info.reset(); this.pipe.render(this.world.scene, this.camera, dt, this.time); const d = new Date(), p = (n) => String(n).padStart(2, '0'); if (d.getSeconds() !== this.sec) { this.sec = d.getSeconds(); $('clock').textContent = `${d.getFullYear()}-${p(d.getMonth() + 1)}-${p(d.getDate())} ${p(d.getHours())}:${p(d.getMinutes())}:${p(this.sec)}`; } }
}

// ------------------------------------------------------------------ page
const $solo = () => document.querySelector('[name=mode]:checked')?.value === 'solo';
const keysNow = () => TOUCH ? [['Left thumb', 'move, push past the ring to run'], ...($('o-gyro').checked ? [['Turn the phone', 'look and aim'], ['Tilt it sideways', 'lean'], ['Right thumb', 'turn further']] : [['Right thumb', 'look']]), ['Hold still', 'to steady your aim'], ['Voice button', $solo() ? 'order them down, or cuff' : 'call out, hold to plant or defuse']] : [['WASD', 'move'], ['Shift', 'run'], ['Mouse', 'aim'], ['Left / right button', 'fire / raise sights'], ['R', 'reload'], ['G', 'check magazine'], ['Q E', 'lean'], ['C', 'crouch'], ['F', 'torch'], ['T', $solo() ? 'shout, or cuff' : 'call out, hold to plant or defuse'], ...($solo() ? [] : [['Tab', 'show the score and names, hold for the full table']])];
const showKeys = () => $('keys').replaceChildren(...keysNow().map(([k, v]) => { const d = document.createElement('div'), t = document.createElement('dt'), x = document.createElement('dd'); t.textContent = k; x.textContent = v; d.append(t, x); return d; }));
$('unit').textContent = 'X60' + Array.from({ length: 5 }, () => '0123456789ABCDEF'[(Math.random() * 16) | 0]).join('');
for (const [id, k] of [['o-count', 'count'], ['o-size', 'size'], ['o-target', 'target'], ['o-level', 'level'], ['o-hud', 'hud'], ['o-blood', 'blood'], ['o-flash', 'flash'], ['o-sens', 'sens'], ['o-vol', 'vol'], ['o-subs', 'subs'], ['o-q', 'q']]) { const e = $(id), v = store.get(k); if (v != null) e.value = v; if (!e.value && e.tagName === 'SELECT') e.selectedIndex = 0; e.addEventListener('change', () => { store.set(k, e.value); if (k === 'q') location.reload(); if (k === 'blood' && window.game?.fx) { const B = window.game.fx.blood; B.on = e.value !== 'off'; if (!B.on) B.clear(); } if (k === 'flash' && window.game?.fx) window.game.fx.soft = e.value === 'soft'; if (k === 'subs' && window.game) window.game.voices.subs = e.value !== 'off'; }); }

const modeNow = () => { const solo = $solo(); $('team-row').hidden = solo; $('solo-row').hidden = !solo; showKeys(); };
for (const m of document.querySelectorAll('[name=mode]')) { if (m.value === store.get('mode', 'elim')) m.checked = true; m.addEventListener('change', () => { store.set('mode', m.value); modeNow(); if (m.value === 'solo') window.game?.people?.().catch(() => { window.game.crowd = null; }); }); }
$('peek').addEventListener('click', () => window.game?.tapHud?.());
$('gyro').hidden = !(TOUCH && 'DeviceOrientationEvent' in window); $('o-gyro').checked = !$('gyro').hidden && store.get('gyro') === '1'; modeNow();

const fail = (m) => { $('load').hidden = false; $('load').querySelector('b').hidden = true; $('load').querySelector('span').textContent = m; };
try {
  const g = (window.game = new Game()); $('go').addEventListener('click', () => g.start()); $('quit').addEventListener('click', () => g.quit()); $('o-gyro').addEventListener('click', (e) => g.gyro(e.target.checked));
  g.load().then(() => { $('load').hidden = true; $('setup').hidden = false; window.ready = 1; }).catch((e) => { console.error(e); fail(e.file ? `A file could not be downloaded (${String(e.file).split('/').pop()}). Reload the page to try again.` : 'The footage could not be read. Reload the page to try again.'); }); requestAnimationFrame((t) => g.loop(t));
} catch (e) { console.error(e); fail('This browser cannot run WebGL 2, which the camera needs.'); }
