// Mouse and keyboard, or touch. Produces one plain object per frame.
const KEYS = { KeyW: 'f', ArrowUp: 'f', KeyS: 'b', ArrowDown: 'b', KeyA: 'l', ArrowLeft: 'l', KeyD: 'r', ArrowRight: 'r', KeyQ: 'leanL', KeyE: 'leanR', ShiftLeft: 'run', ShiftRight: 'run', KeyT: 'use', Space: 'use', Tab: 'board' };
const TAPS = { KeyR: 'reload', KeyG: 'check', KeyF: 'torch', KeyC: 'crouch', KeyT: 'shout', Space: 'shout' };

import { Motion } from './motion.js';

export class Input {
  constructor(canvas, touchRoot, touch) {
    this.c = canvas; this.touch = touch; this.sens = 1; this.k = {}; this.tap = {}; this.dx = this.dy = 0; this.on = false; this.mFire = this.mAim = false; this.fireTap = false; this.stick = { x: 0, y: 0 }; this.locked = false;
    this.mouse = !touch; addEventListener('pointerdown', (e) => { if (e.pointerType === 'mouse') this.mouse = true; }, true); // a mouse plugged into a tablet works too
    addEventListener('keydown', (e) => { if (!this.on) return; if (KEYS[e.code]) { this.k[KEYS[e.code]] = true; e.preventDefault(); } if (TAPS[e.code]) { if (!e.repeat) this.tap[TAPS[e.code]] = true; e.preventDefault(); } if (e.code === 'Escape' && !this.locked) this.onPause?.(); });
    addEventListener('keyup', (e) => { if (KEYS[e.code]) this.k[KEYS[e.code]] = false; }); addEventListener('blur', () => { this.k = {}; this.mFire = this.mAim = false; });
    document.addEventListener('pointerlockchange', () => { const was = this.locked; this.locked = document.pointerLockElement === canvas; if (was && !this.locked && this.on) this.onPause?.(); });
    addEventListener('mousemove', (e) => { if (!this.on || !this.mouse) return; let mx = e.movementX || 0, my = e.movementY || 0; if (Math.abs(mx) > 400 || Math.abs(my) > 400) return; this.dx += mx * 0.0019; this.dy += my * 0.0019; });
    canvas.addEventListener('mousedown', (e) => { if (!this.on || !this.mouse) return; if (!this.locked && !this.free) this.lock(); if (e.button === 0) { this.mFire = true; this.fireTap = true; } if (e.button === 2) this.mAim = true; e.preventDefault(); });
    addEventListener('mouseup', (e) => { if (e.button === 0) this.mFire = false; if (e.button === 2) this.mAim = false; }); addEventListener('contextmenu', (e) => { if (this.on) e.preventDefault(); });
    this.motion = touch ? new Motion() : null; if (touch) this.bindTouch(touchRoot);
  }
  /** Pointer lock can be refused inside an embedded frame; the mouse still works, it just stops at the edges. */
  lock() { if (!this.mouse) return; try { const p = this.c.requestPointerLock?.({ unadjustedMovement: true }); p?.catch?.(() => { try { this.c.requestPointerLock()?.catch?.(() => { this.free = true; }); } catch { this.free = true; } }); if (!this.c.requestPointerLock) this.free = true; } catch { this.free = true; } }
  unlock() { if (this.locked) document.exitPointerLock(); }
  enable(on) { this.on = on; if (this.motion) this.motion.fresh = true; this.k = {}; this.tap = {}; this.dx = this.dy = 0; this.mFire = this.mAim = this.fireTap = false; this.stick.x = this.stick.y = 0; if (!on) this.tAim = false; }

  bindTouch(root) {
    const ptr = new Map(), stickEl = root.querySelector('#stick'), nub = stickEl.firstElementChild, btn = (n) => root.querySelector(`[data-b=${n}]`);
    const look = (p, e) => { const x = e.clientX - p.x, y = e.clientY - p.y, sp = Math.hypot(x, y), k = 0.0046 * (0.75 + Math.min(1.5, sp / 14)); this.dx += x * k; this.dy += y * k; p.x = e.clientX; p.y = e.clientY; };
    this.c.addEventListener('pointerdown', (e) => { if (!this.on || e.pointerType === 'mouse') return; this.next = true; this.c.setPointerCapture?.(e.pointerId); const left = e.clientX < innerWidth * 0.42 && ![...ptr.values()].some((p) => p.stick); ptr.set(e.pointerId, { stick: left, x: e.clientX, y: e.clientY, ox: e.clientX, oy: e.clientY }); if (left) { stickEl.style.left = e.clientX - 58 + 'px'; stickEl.style.top = e.clientY - 58 + 'px'; stickEl.style.bottom = 'auto'; } e.preventDefault(); });
    const move = (e) => { const p = ptr.get(e.pointerId); if (!p) return; if (p.stick) { const x = (e.clientX - p.ox) / 52, y = (e.clientY - p.oy) / 52, l = Math.hypot(x, y), k = l > 1 ? 1 / l : 1; this.stick.x = x * k; this.stick.y = -y * k; this.stick.run = l > 1.25 && y < -0.8; nub.style.transform = `translate(${x * k * 30}px,${y * k * 30}px)`; } else look(p, e); };
    const up = (e) => { const p = ptr.get(e.pointerId); if (!p) return; ptr.delete(e.pointerId); if (p.stick) { this.stick.x = this.stick.y = 0; this.stick.run = false; nub.style.transform = ''; } };
    this.c.addEventListener('pointermove', move); this.c.addEventListener('pointerup', up); this.c.addEventListener('pointercancel', up);
    for (const b of root.querySelectorAll('button')) {
      const n = b.dataset.b; b.addEventListener('pointerdown', (e) => { e.preventDefault(); b.setPointerCapture?.(e.pointerId); if (n === 'fire') { this.mFire = true; this.fireTap = true; b.classList.add('on'); ptr.set(e.pointerId, { x: e.clientX, y: e.clientY }); } else if (n === 'aim') { this.tAim = !this.tAim; b.classList.toggle('on', this.tAim); } else { this.tap[n] = true; b.classList.add('on'); if (n === 'shout') this.useBtn = true; } });
      b.addEventListener('pointermove', (e) => { const p = ptr.get(e.pointerId); if (p && !p.stick) look(p, e); }); const end = (e) => { if (n === 'fire') { this.mFire = false; ptr.delete(e.pointerId); } if (n === 'shout') this.useBtn = false; if (n !== 'aim') b.classList.remove('on'); }; b.addEventListener('pointerup', end); b.addEventListener('pointercancel', end);
    }
    this.syncAim = () => btn('aim').classList.toggle('on', !!this.tAim);
  }

  poll(dt = 1 / 60) {
    const k = this.k, t = this.tap, s = this.stick, o = { touch: this.touch, moveX: (k.r ? 1 : 0) - (k.l ? 1 : 0) + s.x, moveY: (k.f ? 1 : 0) - (k.b ? 1 : 0) + s.y, sprint: !!k.run || !!s.run, lean: (k.leanR ? 1 : 0) - (k.leanL ? 1 : 0), lookX: this.dx * this.sens, lookY: this.dy * this.sens, fire: this.mFire || this.fireTap, aim: this.mAim || !!this.tAim, reload: !!t.reload, check: !!t.check, torch: !!t.torch, crouch: !!t.crouch, shout: !!t.shout, use: !!k.use || !!this.useBtn, board: !!k.board, next: this.fireTap || !!this.next, phone: this.motion?.poll(dt) || null };
    if (o.phone) { o.phone.yaw *= this.sens; o.phone.pitch *= this.sens; o.phone.level *= this.sens; if (!o.lean) o.lean = -Math.sign(o.phone.roll) * Math.max(0, Math.min(1, (Math.abs(o.phone.roll) - 0.24) / 0.22)); } // a clear sideways tilt leans round a corner
    this.dx = this.dy = 0; this.tap = {}; this.fireTap = this.next = false; return o;
  }
}
