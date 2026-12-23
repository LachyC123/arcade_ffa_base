// Boot, menu, the main loop and the rules of the job.
import * as THREE from 'three';
import { World, ASSETS } from './world.js';
import { BodycamPipeline } from './bodycam.js';
import { PRESETS, TOUCH, pickQuality } from './quality.js';
import { Audio } from './audio.js';
import { FX } from './fx.js';
import { Player } from './player.js';
import { Hostile, raySeg } from './hostile.js';
import { cuff } from './hands.js';
import { Input } from './input.js';
import { clamp, damp, pick, rand } from './util.js';

const $ = (id) => document.getElementById(id), V = (x = 0, y = 0, z = 0) => new THREE.Vector3(x, y, z);
const CHARS = ['Male_Adult_05', 'Male_Adult_07', 'Male_Adult_11', 'Male_Adult_20'], ROOMS = [['hall', 5], ['offA', 1], ['offB', 1.4], ['offC', 1.4], ['offD', 1.4], ['wash', 1.5], ['bay', 2], ['corr', 1.1]];
const store = { get(k, d) { try { return localStorage.getItem('halden.' + k) ?? d; } catch { return d; } }, set(k, v) { try { localStorage.setItem('halden.' + k, v); } catch { /* private mode */ } } };
const a = V(), b = V();

class Game {
  constructor() {
    const saved = store.get('q', 'auto'); this.q = saved !== 'auto' && PRESETS[saved] ? { name: saved, ...PRESETS[saved] } : pickQuality();
    const r = (this.r = new THREE.WebGLRenderer({ canvas: $('view'), antialias: false, powerPreference: 'high-performance', preserveDrawingBuffer: !!window.__shots })); r.setPixelRatio(1); r.shadowMap.enabled = true; r.shadowMap.type = THREE.PCFShadowMap; r.info.autoReset = false;
    this.camera = new THREE.PerspectiveCamera(86, 1, 0.035, 900); this.audio = new Audio(); this.pipe = new BodycamPipeline(r, { bloomLevels: this.q.bloom, samples: this.q.samples });
    this.input = new Input($('view'), $('touch'), TOUCH); this.input.onPause = () => this.pause(); this.hostiles = []; this.timers = []; this.time = 0; this.frame = 0; this.mode = 'load'; this.scale = 1; this.distance = 0; this.shots = 0; this.score = this.blank(); this.faceV = V();
    addEventListener('resize', () => this.size()); this.size(); document.addEventListener('visibilitychange', () => { if (document.hidden && this.mode === 'play') this.pause(); });
  }
  blank() { return { hits: 0, down: 0, held: 0, wounded: 0, bad: 0, t: 0 }; }
  size() {
    const W = innerWidth, H = innerHeight, dpr = Math.min(devicePixelRatio || 1, 2); let s = this.q.scale * this.scale * dpr; const px = W * H * s * s, cap = this.q.maxPixels * this.scale * this.scale; if (px > cap) s *= Math.sqrt(cap / px); const w = Math.max(2, Math.round(W * s)), h = Math.max(2, Math.round(H * s));
    this.r.setSize(w, h, false); this.pipe.setSize(w, h); this.camera.aspect = W / H; const v = 80 * Math.PI / 180, maxH = 118 * Math.PI / 180; this.camera.fov = Math.min(80, 2 * Math.atan(Math.tan(maxH / 2) / this.camera.aspect) * 180 / Math.PI, v * 58); this.camera.updateProjectionMatrix(); if (this.fx) this.fx.pxHeight = h;
  }

  async load() {
    const bar = $('load').querySelector('i'), txt = $('load').querySelector('span'), names = { STRUCTURE: 'Reading the building', LIGHTING: 'Reading the light', SURFACES: 'Reading surfaces', PROPS: 'Reading what was left behind' }; const step = (k, l) => { bar.style.width = clamp(k * 100, 2, 100) + '%'; if (l) txt.textContent = names[l] || l; };
    const w = (this.world = new World(this.r, this.q)), gl = w.gltf, get = (p) => gl.loadAsync(ASSETS + p); const people = Promise.all([get('chars/arms.glb'), get('chars/anims.glb'), get('props/service_pistol.glb'), ...CHARS.map((c) => get(`chars/${c}.glb`))]);
    await w.load(step); step(0.84, 'Reading people'); const [arms, anims, pistol, ...chars] = await people; this.pistol = pistol; this.chars = chars; this.clips = {};
    for (const c of anims.animations) { const n = c.clone(); n.tracks = n.tracks.filter((t) => !/Finger/.test(t.name)); this.clips[c.name] = n; }
    step(0.9, 'Setting exposure'); await new Promise((r) => setTimeout(r, 30)); this.r.shadowMap.needsUpdate = true; w.captureProbes(); this.pipe.sun = w.sun;
    this.fx = new FX(w, this.audio, this.q); this.fx.band = (y0, y1) => this.pipe.band.set(y0, y1, 1); this.size(); this.player = new Player(this, arms, pistol); this.populate(+$('o-count').value); step(0.96); this.placeTitle(); await new Promise((r) => setTimeout(r, 30));
    // Draw once with everything switched on so nothing has to compile mid-fight.
    this.fx.muzzle(V(0, 1, 4), new THREE.Quaternion(), true); this.player.setTorch(true, true); this.pipe.render(w.scene, this.camera, 1 / 60, 0); this.player.setTorch(false, true); step(1); this.mode = 'title';
  }

  populate(n) {
    for (const h of this.hostiles) h.dispose(); this.hostiles = []; const w = this.world, start = V(0, 1.5, 6), order = [...this.chars].sort(() => Math.random() - 0.5);
    for (let i = 0; i < n; i++) {
      let p = null; for (let k = 0; k < 60; k++) { let r = rand(ROOMS.reduce((s, x) => s + x[1], 0)), room = ROOMS[0]; for (const x of ROOMS) if ((r -= x[1]) < 0) { room = x; break; } const c = w.randomPoint(w.zones[room[0]].rect); if (c.distanceTo(start) < 10.5 || w.clear(a.set(c.x, 1.5, c.z), start) || this.hostiles.some((h) => h.pos.distanceTo(c) < 3.2)) continue; p = c; break; }
      if (!p) continue; const h = new Hostile(this, order[i % order.length], this.clips, this.pistol, p, rand(6.28)); h.id = i; this.hostiles.push(h);
    }
  }

  // ---------------------------------------------------------------- flow
  placeTitle() { this.player.armsRoot.visible = this.player.gunRoot.visible = false; this.titleCam = [V(4.2, 1.5, -4.5), V(15, 1.9, -21)]; this.camera.position.copy(this.titleCam[0]); this.camera.lookAt(this.titleCam[1]); this.camera.updateMatrixWorld(); }
  start() {
    this.audio.start(); this.audio.volume = +$('o-vol').value; if (this.audio.master) this.audio.master.gain.value = 0.9 * this.audio.volume; this.input.sens = +$('o-sens').value;
    if (this.mode !== 'pause') { this.populate(+$('o-count').value); this.player.reset(V(0, 0, 6), 0); this.player.contact = undefined; this.player.calledIn = false; this.timers = []; this.score = this.blank(); this.shots = 0; this.distance = 0; this.over = false; this.pipe.hurt = this.pipe.glitch = 0; this.pipe._reset = true; $('say').replaceChildren(); this.audio.play('beep', { gain: 0.8, wet: 0, delay: 0.15 }); this.later(1.2, () => this.audio.play('beep', { gain: 0.55, wet: 0 })); this.later(2.2, () => { this.audio.play('radio', { gain: 0.7, wet: 0.03 }); this.say('Dispatch', 'Unit 12, Halden Works. Caller reports several armed males inside. Nearest backup is eight minutes away.', 5); }); this.later(8, () => this.say('You', 'Unit 12, going in.', 2)); }
    if ($('o-gyro').checked) this.gyro(true); this.mode = 'play'; $('say').hidden = false; $('menu').className = 'playing'; $('report').hidden = true; $('touch').hidden = !TOUCH; this.input.enable(true); this.input.lock(); $('view').focus?.();
  }
  /** Phone motion on or off. Has to run inside a tap, because iPhones ask for permission there. */
  async gyro(on) {
    const m = this.input.motion, note = $('gyro-note'), box = $('o-gyro'); if (!m) return; if (!on) { m.stop(); store.set('gyro', '0'); note.textContent = ''; showKeys(); return; }
    store.set('gyro', '1'); const ok = await m.start(); if (!ok && box.checked) { box.checked = false; store.set('gyro', '0'); this.input.motion.stop(); if (this.mode === 'play') this.say('Camera', 'This app does not share phone motion. Open the game in Safari or Chrome.', 4); } if (!box.checked && ok) m.stop();
    note.textContent = ok ? 'Hold the phone the way you want to play, then start. That angle becomes level.' : 'No motion from this phone. Open the game in Safari or Chrome and allow motion.'; showKeys();
  }
  pause() { if (this.mode !== 'play') return; this.mode = 'pause'; this.input.enable(false); this.input.unlock(); this.audio.ctx?.suspend(); $('menu').className = ''; $('go').querySelector('span').textContent = 'Resume'; $('touch').hidden = true; $('say').hidden = true; }
  finish(win) {
    if (this.over) return; this.over = true; this.later(win ? 5 : 6.5, () => {
      this.mode = 'end'; this.input.enable(false); this.input.unlock(); $('touch').hidden = true; const s = this.score, m = (s.t / 60) | 0, sec = String((s.t % 60) | 0).padStart(2, '0'), n = this.hostiles.length;
      $('r-title').textContent = win ? 'Building clear' : 'Officer down'; $('r-text').textContent = win ? (s.bad ? 'Force was used on someone who had surrendered. This footage is flagged for review.' : s.held > s.down ? 'Most of them walked out. That is the hard way to do it.' : s.held ? 'Every room checked.' : 'Nobody was taken alive.') : 'The camera kept recording until backup arrived.';
      const rows = [['Time inside', `${m}:${sec}`], ['Detained', `${s.held} of ${n}`], ['Down', `${s.down} of ${n}`], ['Rounds fired', this.shots], ['Rounds on target', this.shots ? `${s.hits}` : '0'], ['Distance walked', `${Math.round(this.distance)} m`]]; $('r-list').replaceChildren(...rows.map(([k, v]) => { const d = document.createElement('div'), t = document.createElement('dt'), x = document.createElement('dd'); t.textContent = k; x.textContent = v; d.append(t, x); return d; }));
      $('report').hidden = false; $('go').querySelector('span').textContent = 'Go in again'; $('menu').className = 'ended';
    });
  }
  later(t, fn) { this.timers.push({ t: this.time + t, fn }); }
  say(who, text, dur = 2.4) { const p = document.createElement('p'); p.textContent = who ? `${who}: ${text}` : text; const box = $('say'); while (box.children.length > 1) box.firstChild.remove(); box.append(p); this.later(dur, () => p.remove()); }

  // ---------------------------------------------------------------- events
  noise(p, radius, kind, src) { for (const h of this.hostiles) { if (h === src || h.down) continue; const d = h.pos.distanceTo(p); if (d < radius * (kind === 'shot' || this.world.clear(a.set(p.x, 1.5, p.z), h.eye) ? 1 : 0.55)) h.hear(p, kind, d); } }
  bullet(o, d, from) {
    const w = this.world.raycast(o, d, 90), far = w ? w.distance : 90, P = this.player;
    if (from === P) {
      this.noise(P.pos, 45, 'shot'); let best = null, who = null; for (const h of this.hostiles) { const x = h.hitTest(o, d, far); if (x && (!best || x.t < best.t)) { best = x; who = h; } }
      for (const h of this.hostiles) if (h !== who && !h.down) { const [m, t] = raySeg(o, d, a.set(h.pos.x, 0.4, h.pos.z), b.set(h.pos.x, 1.7, h.pos.z)); if (m < 1.1 && t < far + 0.6) h.suppress(m); }
      if (best) { if (!who.down) { this.score.hits++; if (who.state === 'surrender' && !who.armed) this.score.bad++; } who.hit(best, o, d); return; }
    } else if (!P.dead) {
      const top = P.eye.y + 0.12, [m, t] = raySeg(o, d, a.set(P.pos.x, 0.25, P.pos.z), b.set(P.pos.x, top, P.pos.z)); if (t < far) { if (m < 0.215) { P.damage(rand(24, 40), o); return; } if (m < 1.7) P.nearMiss(m); }
    }
    if (w) this.fx.impact(w, d);
  }
  onDown(h) { this.score.down++; this.check(); if (!this.over && this.player.sinceDanger < 30 && Math.random() < 0.7) this.later(rand(1.2, 2.2), () => { if (!this.player.dead && this.mode === 'play') this.say('You', pick(['Suspect down.', 'One down.', 'He\'s down.']), 1.8); }); }
  check() { if (!this.over && this.hostiles.every((h) => h.down || h.cuffed)) { this.finish(true); this.later(1.8, () => { this.say('You', 'Building clear. Send the medics in.', 3); this.audio.play('radio', { gain: 0.7, wet: 0.03, delay: 2.4 }); }); } }
  near() { let best = null, bd = 1.9; for (const h of this.hostiles) if (h.state === 'surrender' && !h.cuffed && !h.armed && h.hands > 0.7) { const d = h.pos.distanceTo(this.player.pos); if (d < bd) { bd = d; best = h; } } return best; }
  shout() {
    const P = this.player; if (P.dead || (this.shoutT || 0) > this.time) return; const n = this.near(); if (n) { if (!P.act) { this.arrest = n; P.begin(cuff()); } return; } this.shoutT = this.time + 1.5;
    this.say('You', pick(['Police! Hands! Let me see your hands!', 'Drop the gun! Drop it!', 'Get on the ground! Now!', 'Don\'t move! Hands up!']), 2); this.audio.play('shoutOwn', { gain: 0.95, wet: 0.7 }); this.noise(P.pos, 16, 'voice');
    for (const h of this.hostiles) { if (h.down) continue; const [m] = raySeg(P.eye, P.aimDir, a.set(h.pos.x, 0.5, h.pos.z), b.set(h.pos.x, 1.7, h.pos.z)); this.later(rand(0.35, 0.9), () => h.command(m < 0.6)); }
  }
  cuffed() { const h = this.arrest; if (!h || h.down) return; h.arrest(); this.score.held++; this.say('You', pick(['Stay down. Don\'t move.', 'You\'re detained. Stay there.']), 2); this.check(); }
  /** Touch only: a light pull towards a visible target, so thumbs can keep up. */
  assist(dt) { const P = this.player; let best = null, bd = 0.13; for (const h of this.hostiles) { if (h.down || !h.armed) continue; a.setFromMatrixPosition(h.rig.bones.Spine2.matrixWorld).sub(P.eye); const d = a.length(); if (d > 24) continue; a.divideScalar(d); const an = Math.acos(clamp(a.dot(P.aimDir || a), -1, 1)); if (an < bd && this.world.clear(P.eye, h.eye)) { bd = an; best = a.clone(); } } if (best) { const y = Math.atan2(-best.x, -best.z), p = Math.asin(best.y); let dy = y - P.aimYaw; dy = Math.atan2(Math.sin(dy), Math.cos(dy)); const k = 1 - Math.exp(-dt * (P.ads > 0.5 ? 4.2 : 2.4)); P.aimYaw += dy * k; P.aimPitch += (p - P.aimPitch) * k; } }

  // ---------------------------------------------------------------- frame
  step(dt) {
    this.time += dt; this.frame++; const play = this.mode === 'play' || (this.mode === 'end' && false); for (let i = this.timers.length - 1; i >= 0; i--) if (this.timers[i].t <= this.time) this.timers.splice(i, 1)[0].fn();
    const P = this.player, w = this.world;
    if (this.mode === 'title') { const t = this.time; this.camera.position.copy(this.titleCam[0]).add(a.set(Math.sin(t * 0.23) * 0.05, Math.sin(t * 1.4) * 0.006, Math.sin(t * 0.17) * 0.05)); this.camera.lookAt(b.copy(this.titleCam[1]).add(a.set(Math.sin(t * 0.13) * 1.1, Math.sin(t * 0.31) * 0.12, 0))); this.camera.updateMatrixWorld(); } else if (play) {
      if (!this.over) this.score.t += dt; const i = this.input.poll(dt); if (TOUCH) this.assist(dt); if (i.shout) this.shout(); P.update(dt, i); for (const h of this.hostiles) h.update(dt); if (P.dead && !this.over) { $('touch').hidden = true; this.finish(false); }
      const n = !P.dead && !P.act && this.near(), el = $('hint'); el.classList.toggle('on', !!n); if (n) el.textContent = TOUCH ? 'Tap the voice button to cuff' : 'T  Cuff';
    }
    if (this.mode !== 'end') this.fx.update(dt, this.camera, w.sun, P.torchState); const zone = w.zoneAt(this.camera.position, this.lastZone); this.lastZone = zone; this.audio.update(dt, this.camera, zone.name, w.meta.lamps);
    const busy = play && this.hostiles.some((h) => (h.speed > 0.15 || h.raise > 0.05 || (h.down && !h.rag.done)) && h.pos.distanceTo(P.pos) < 34); if (this.frame < 4 || (busy && this.frame % this.q.shadowEvery === 0) || this.frame % 45 === 0) w.sun.shadow.needsUpdate = true;
    this.pipe.hurt = P.hurt; this.pipe.glitch = damp(this.pipe.glitch, 0, 5, dt); this.pipe.flash = damp(this.pipe.flash, 0, 22, dt); this.mosaic();
  }
  /** Every face is covered at all times, standing or down, like footage cleared for release. */
  mosaic() {
    const c = this.camera, F = this.pipe.faces, list = []; for (const f of F) f.w = 0; for (const h of this.hostiles) { h.face(this.faceV); const d = this.faceV.distanceTo(c.position); if (d > 60) continue; if (this.world.clear(c.position, this.faceV) || this.world.clear(c.position, b.copy(this.faceV).setY(this.faceV.y + 0.13)) || this.world.clear(c.position, h.eye)) h.seenFace = this.time; else if (!(this.time - h.seenFace < 0.3)) continue; /* any part in view counts, and the blur lets go late */ a.copy(this.faceV).applyMatrix4(c.matrixWorldInverse); if (a.z > -0.1) continue; list.push([d, this.faceV.clone().project(c), -a.z]); }
    list.sort((x, y) => x[0] - y[0]); list.slice(0, 8).forEach(([, p, z], i) => { if (Math.abs(p.x) < 1.3 && Math.abs(p.y) < 1.3) F[i].set(p.x * 0.5 + 0.5, p.y * 0.5 + 0.5, 0.150 / z * c.projectionMatrix.elements[5] * 0.5, 1); });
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
const keysNow = () => TOUCH ? [['Left thumb', 'move, push past the ring to run'], ...($('o-gyro').checked ? [['Turn the phone', 'look and aim'], ['Tilt it sideways', 'lean'], ['Right thumb', 'turn further']] : [['Right thumb', 'look']]), ['Hold still', 'to steady your aim'], ['Voice button', 'order them down, or cuff']] : [['WASD', 'move'], ['Shift', 'run'], ['Mouse', 'aim'], ['Left / right button', 'fire / raise sights'], ['R', 'reload'], ['G', 'check magazine'], ['Q E', 'lean'], ['C', 'crouch'], ['F', 'torch'], ['T', 'shout, or cuff']];
const showKeys = () => $('keys').replaceChildren(...keysNow().map(([k, v]) => { const d = document.createElement('div'), t = document.createElement('dt'), x = document.createElement('dd'); t.textContent = k; x.textContent = v; d.append(t, x); return d; }));
$('unit').textContent = 'X60' + Array.from({ length: 5 }, () => '0123456789ABCDEF'[(Math.random() * 16) | 0]).join('');
for (const [id, k] of [['o-count', 'count'], ['o-sens', 'sens'], ['o-vol', 'vol'], ['o-q', 'q']]) { const e = $(id), v = store.get(k); if (v != null) e.value = v; if (!e.value && e.tagName === 'SELECT') e.selectedIndex = 0; e.addEventListener('change', () => { store.set(k, e.value); if (k === 'q') location.reload(); }); }

$('gyro').hidden = !(TOUCH && 'DeviceOrientationEvent' in window); $('o-gyro').checked = !$('gyro').hidden && store.get('gyro') === '1'; showKeys();

const fail = (m) => { $('load').hidden = false; $('load').querySelector('b').hidden = true; $('load').querySelector('span').textContent = m; };
try {
  const g = (window.game = new Game()); $('go').addEventListener('click', () => g.start()); $('o-gyro').addEventListener('click', (e) => g.gyro(e.target.checked));
  g.load().then(() => { $('load').hidden = true; $('setup').hidden = false; window.ready = 1; }).catch((e) => { console.error(e); fail('The footage could not be read. Reload the page to try again.'); }); requestAnimationFrame((t) => g.loop(t));
} catch (e) { console.error(e); fail('This browser cannot run WebGL 2, which the camera needs.'); }
