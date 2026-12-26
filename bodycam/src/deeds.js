// What people do for somebody who is down, and what they do to a camera that is
// still running.
//   haul   a friend lies in the open: run over, take the strap of the vest, and
//          walk backwards with the weight until there is something to be behind
//   shut   one of them comes to look at whoever they shot, sees the lens, and
//          puts a hand over it
// The strap is a real place on the vest. The body hangs from the hand by it, and
// the hand closes round it: neither is drawn near the other and left at that.
import * as THREE from 'three';
import { angDiff, clamp, damp, lerp, rand } from './util.js';

const V = (x = 0, y = 0, z = 0) => new THREE.Vector3(x, y, z), Q = () => new THREE.Quaternion(), a = V(), b = V(), c = V(), q = Q(), q2 = Q(), UP = V(0, 1, 0);
const flat = (p, o) => Math.hypot(p.x - o.x, p.z - o.z), ease = (x) => { const k = clamp(x, 0, 1); return k * k * (3 - 2 * k); };
const HD = 2, SL = 3, SR = 4, HL = 9, HR = 10;
/** Middle of a shoulder strap on the standing model: how far out, how high, how far forward. */
const STRAP = [0.112, 1.532, 0.012], REACH = 0.585;
export const FIST = [[64, 92, 54], [68, 94, 56], [72, 94, 58], [76, 92, 58]], TH_F = [[0.50, 0.42, 0.76], [0.74, -0.10, 0.66], [0.40, -0.62, 0.68]], HOOK = [[26, 40, 24], [28, 42, 24], [30, 44, 26], [32, 44, 28]], TH_O = [[0.55, 0.62, 0.45], [0.85, 0.30, 0.35], [0.95, 0.10, 0.25]];

// ------------------------------------------------------------------ the strap
/** Where the strap on that side is now, which way it runs (over the shoulder, back to front) and which way the head is. */
export function strapOf(o, side, p, run, head) {
  const S = o.rig.bones.Spine2, r = o.rig.rest.Spine2; q.copy(S.getWorldQuaternion(q)).multiply(q2.copy(r.q).invert()); p.set(STRAP[0] * side, STRAP[1], STRAP[2]).sub(r.p).applyQuaternion(q).add(c.setFromMatrixPosition(S.matrixWorld)); run?.set(0, 0, 1).applyQuaternion(q); head?.set(0, 1, 0).applyQuaternion(q); return p;
}
/** The same place, as a mix of the points the falling body is made of. */
export function hang(rag, side, from) {
  const at = from.clone(), p = rag.p, x = STRAP[0] * side / Math.max(0.2, p[SL].distanceTo(p[SR])), s = a.copy(p[SL]).add(p[SR]).sub(p[HL]).sub(p[HR]).length() / 2, y = 0.104 / Math.max(0.3, s); rag.held = { w: [[SL, 0.5 * (1 + y) + x], [SR, 0.5 * (1 + y) - x], [HL, -0.5 * y], [HR, -0.5 * y]], at: at.clone(), to: at.clone(), k: 0, off: 0 }; rag.done = false; rag.still = 0; return rag.held;
}
/** The left hand on the strap: thumb up, fingers through underneath, wrist in line with the pull. */
export function grip(me, G, k) {
  const p = V(), run = V(), head = V(), sh = V().setFromMatrixPosition(me.rig.bones.L_UpperArm.matrixWorld); strapOf(G.who, G.side, p, run, head); const f = p.clone().sub(sh).normalize().lerp(head.negate(), 0.34).normalize(), s = run.multiplyScalar(run.y < -0.05 ? -1 : 1).add(V(0, 0.55, 0)); s.addScaledVector(f, -s.dot(f)).normalize(); const palm = V().crossVectors(f, s), open = 1 - G.shut;
  p.addScaledVector(f, -0.080 - open * 0.07).addScaledVector(palm, -0.026 - open * 0.03).addScaledVector(s, open * 0.05); const side = V().crossVectors(UP, f).normalize(); return { p, q: me.rig.handQuat('L', f, s, Q()), k, pole: side.multiplyScalar(0.9).add(V(0, 0.25, 0)) };
}

// ------------------------------------------------------------------ behind what?
/** Somewhere near that none of `eyes` can see, for the one who pulls and for the one who is pulled. */
export function shelter(w, body, head, eyes, tail) {
  tail ||= { x: body.x - Math.sin(head) * 1.1, z: body.z - Math.cos(head) * 1.1 };
  const L = []; for (let i = 0; i < 34; i++) {
    const an = rand(6.283), d = rand(1.7, 6.4), x = body.x + Math.sin(an) * d, z = body.z + Math.cos(an) * d; if (!w.walkable(x, z)) continue; if (eyes.some((e) => w.clear(a.set(x, 0.45, z), e) || w.clear(a.setY(1.15), e))) continue;
    L.push({ x, z, s: d + Math.abs(angDiff(an, head)) * 1.1 + rand(0.6) });
  } L.sort((m, n) => m.s - n.s);
  for (const o of L.slice(0, 4)) { const to = V(o.x, 0, o.z), P = w.path(body, to); if (!P || P.length < 2) continue; let l = 0; for (let i = 1; i < P.length; i++) l += flat(P[i], P[i - 1]); if (l > 8 || l > o.s * 1.7 + 1) continue;
    if (l < 1.5) continue; let tx = tail.x, tz = tail.z, x = P[0].x, z = P[0].z; for (let i = 1; i < P.length; i++) { const n = Math.max(1, Math.ceil(flat(P[i], P[i - 1]) / 0.2)); for (let k = 1; k <= n; k++) { x = lerp(P[i - 1].x, P[i].x, k / n); z = lerp(P[i - 1].z, P[i].z, k / n); const g = Math.hypot(tx - x, tz - z) || 1; if (g > 1.1) { tx = x + (tx - x) / g * 1.1; tz = z + (tz - z) / g * 1.1; } } } // where the one who is pulled ends up, trailing behind
    if (eyes.some((y) => w.clear(a.set(tx, 0.35, tz), y) || w.clear(a.set((tx + x) / 2, 0.4, (tz + z) / 2), y))) continue; return { to, l }; }
  return null;
}
/** Where to stand to take hold: at the head, or a little round to one side of it when there is a wall. */
function stand(w, o) {
  const p = o.rag.p, m = a.copy(p[SL]).add(p[SR]).multiplyScalar(0.5), h = Math.atan2(m.x - (p[HL].x + p[HR].x) / 2, m.z - (p[HL].z + p[HR].z) / 2); for (const t of [0, 0.5, -0.5, 0.95, -0.95]) { const x = m.x + Math.sin(h + t) * 0.60, z = m.z + Math.cos(h + t) * 0.60; if (w.walkable(x, z)) return { p: V(x, 0, z), h }; } return null;
}

// ------------------------------------------------------------------ haul
/** Is there anything to be done for this one, and is it worth it? Fills `me.haul`. */
export function consider(me, o) {
  const M = me.m, w = me.world, R = o.rag, now = me.g.time; if (!R || o.helper || me.hurts.aL > 0.4 || Math.max(me.hurts.L, me.hurts.R) > 0.75 || me.rl > 0 || M.mates(me).some((x) => x.haul)) return false; const d = flat(me.pos, o.mid); if (d > 12 || o.mid.y > 0.6) return false;
  const eyes = o.openTo ? [o.openTo] : []; for (const [e, i] of M.intel[me.team]) if (!e.dead && now - i.t < 6 && eyes.length < 4) { if (flat(i.p, o.mid) < 5.5) return false; eyes.push(i.p.clone().setY(1.5)); }
  if (!eyes.length || !eyes.some((e) => w.clear(a.copy(o.mid).setY(0.5), e))) return false; // out of sight already, or nobody to be out of sight of
  const S = stand(w, o); if (!S) return false; const C = shelter(w, S.p, S.h, eyes, { x: (o.rag.p[HL].x + o.rag.p[HR].x) / 2, z: (o.rag.p[HL].z + o.rag.p[HR].z) / 2 }); if (!C) return false; me.go(S.p.clone()); if (!me.goal) return false;
  me.haul = { who: o, ph: 'go', t: 0, to: C.to, side: 1, ph0: 0, beat: 0, way: null, gone: 0, slow: 0, eyes }; o.helper = me; Object.assign(me, { job: null, chase: null, hold: null, nest: null, friend: null, creep: false, running: true, arrived: false, ears: 0, kneel: 0 }); M.count('haul'); me.g.voices.say(me, 'drag', { rank: 2 }); return true;
}
/** Hands off, for whatever reason. */
export function letGo(me) {
  if (me.shut) unhand(me); const H = me.haul; if (!H) return; me.haul = null; me.goal = null; me.way = null; const o = H.who; if (o.helper === me) o.helper = null; if (o.rag?.held) { o.rag.held = null; o.rag.wedge = null; o.rag.cap = o.rag.t + 5; o.rag.still = 0; } if (me.gest?.what === 'haul') { const G = me.gest; G.dur = G.t; G.off = true; me.rig.fingers('L', HOOK, TH_O); }
}
/** Every frame of it. Returns what the legs, the eyes and the gun should do, or null when it is over. */
export function rescue(me, dt) {
  const H = me.haul, o = H.who, R = o.rag, w = me.world, T = me.target; H.t += dt; if (!R || !o.down || me.hurts.aL > 0.4) { letGo(me); return null; }
  const face = Math.atan2(o.mid.x - me.pos.x, o.mid.z - me.pos.z); let look = c.copy(o.mid).setY(0).clone(), aim = true;
  if (T && me.seen) { // they are here. Close, or somewhere the gun cannot be while the other hand is busy: let go and fight
    const y = angDiff(Math.atan2(T.pos.x - me.pos.x, T.pos.z - me.pos.z), face); if (me.dist < 6 || H.ph === 'go' && me.dist < 14 || Math.abs(y) > 1.0 || me.mag < 2) { letGo(me); return null; } if (H.ph !== 'grab') look = T.pos;
    if (me.react <= 0 && me.shotT <= 0 && me.raise > 0.86 && Math.abs(angDiff(Math.atan2(T.pos.x - me.pos.x, T.pos.z - me.pos.z), me.aimYaw)) < 0.10 + 0.5 / Math.max(1, me.dist) && me.lane(T)) me.shoot();
  } else { const e = H.eyes[0], y = angDiff(Math.atan2(e.x - me.pos.x, e.z - me.pos.z), face); if (H.ph !== 'grab' && Math.abs(y) < 1.0) { const h = face + clamp(y, -0.62, 0.62); look = V(me.pos.x + Math.sin(h) * 6, 0, me.pos.z + Math.cos(h) * 6); } }
  if (H.ph === 'go') {
    me.running = true; me.way = null; me.low = damp(me.low, 0.55, 3, dt); const S = stand(w, o); if (!S || H.t > 7) { letGo(me); return null; } if (!me.goal || flat(me.goal, S.p) > 0.35) me.go(S.p); if (!me.goal && flat(me.pos, S.p) > 0.4) { letGo(me); return null; }
    if (flat(me.pos, S.p) < 0.24 || me.follow()) { me.goal = null; H.ph = 'grab'; H.t = 0; me.running = false; return [0, look, false]; } const d = flat(me.pos, S.p); return [d > 1.6 ? 2.9 : lerp(1.1, 2.2, clamp(d / 1.6, 0, 1)), d < 1.4 ? look : null, false];
  }
  me.low = damp(me.low, 1, 9, dt); const G = me.gest;
  if (H.ph === 'grab') {
    if (H.t > 3.2 || (G && G.what !== 'haul' && H.t > 1.2)) { letGo(me); return null; }
    if (!G && me.low > 0.55 && Math.abs(angDiff(face, me.yaw)) < 0.7) { let best = 0, bs = 1e9; for (const s of [1, -1]) { strapOf(o, s, a); const d = a.distanceTo(b.setFromMatrixPosition(me.rig.bones.L_UpperArm.matrixWorld)) - a.y * 0.6; if (d < bs) { bs = d; best = s; } } H.side = best; me.gest = { what: 'haul', t: 0, dur: 1e9, who: o, side: best, shut: 0 }; me.fid = null; me.rig.fingers('L', HOOK, TH_O); }
    const gap = G?.what === 'haul' ? strapOf(o, H.side, a).distanceTo(b.setFromMatrixPosition(me.rig.bones.L_UpperArm.matrixWorld)) : 0; me.way = null; if (gap > 0.60 + Math.min(0.08, me.speed * 0.25) && G.t > 0.3 && !G.fist && H.t < 2.0) { me.way = V(a.x - b.x, 0, a.z - b.z).normalize(); return [0.75, look, aim]; } // half a step closer, until the arm is long enough
    if (G?.what === 'haul' && G.t > 0.34) { G.shut = Math.min(1, G.shut + dt * 7); if (!G.fist && G.shut > 0.3) { G.fist = true; me.rig.fingers('L', FIST, TH_F); me.g.audio.play('cloth', { gain: 0.9, pos: o.mid, wet: 0.5, rate: 0.8 }); me.g.audio.play('gear', { gain: 0.5, pos: o.mid, wet: 0.5 }); } if (G.shut >= 1 && G.t > 0.6) { strapOf(o, H.side, a); hang(R, H.side, a); H.ph = 'pull'; H.t = 0; H.ph0 = 0.6; me.go(H.to.clone()); if (!me.goal) { letGo(me); return null; } H.from = me.pos.clone(); } }
    return [0, look, aim];
  }
  const h = R.held; if (!h) { letGo(me); return null; } const p = R.p;
  if (H.ph === 'pull') {
    // A trailer: the weight can only follow the way it is lying, so the one in front goes round in a curve.
    if (!me.goal && flat(me.pos, H.to) > 0.6 && (H.again = (H.again || 0) + 1) < 6) me.go(H.to.clone()); // something else made them forget the way
    if (!me.goal || me.follow()) { me.goal = null; H.ph = 'drop'; H.t = 0; } else {
      const P = me.path[Math.min(me.pi, me.path.length - 1)], out = Math.atan2(me.pos.x - (p[HL].x + p[HR].x) / 2, me.pos.z - (p[HL].z + p[HR].z) / 2), want = Math.atan2(P.x - me.pos.x, P.z - me.pos.z), go = out + clamp(angDiff(want, out), -1.05, 1.05); H.way = H.way === null ? out : H.way + clamp(angDiff(go, H.way), -dt * 2.2, dt * 2.2); (me.way ||= V()).set(Math.sin(H.way), 0, Math.cos(H.way));
      // Not a steady tow: set the feet, heave, set the feet again.
      H.beat += dt * lerp(1.0, 1.35, me.nerve) * (R.linger > 0 ? 1 : 0.94); if (H.beat >= 1) { H.beat -= 1; heave(me, H); } const e = Math.max(0, Math.sin(H.beat * Math.PI * 1.55)); H.pull = damp(H.pull || 0, H.beat < 0.645 ? e : 0, 14, dt);
    }
    const s = flat(me.pos, H.last || (H.last = me.pos.clone())); H.gone += s; H.last.copy(me.pos); H.slow = s < dt * 0.10 ? H.slow + dt : 0; if (H.slow > 1.6 || H.t > 14 || h.off > 0.62) { letGo(me); return null; }
  } else H.pull = damp(H.pull || 0, 0, 8, dt);
  const f = Math.atan2(p[HL].x + p[HR].x - 2 * me.pos.x, p[HL].z + p[HR].z - 2 * me.pos.z), low = H.ph === 'drop' ? ease(H.t / 0.55) : 0;
  h.to.set(me.pos.x + Math.sin(f) * (0.57 - H.pull * 0.05) + Math.cos(f) * 0.07, lerp(0.36 + H.pull * 0.06, 0.14, low), me.pos.z + Math.cos(f) * (0.57 - H.pull * 0.05) - Math.sin(f) * 0.07); b.setFromMatrixPosition(me.rig.bones.L_UpperArm.matrixWorld).addScaledVector(me.vel, dt); a.copy(h.to).sub(b); if (a.length() > REACH) h.to.copy(b).add(a.setLength(REACH)); h.k = Math.min(1, h.k + dt * 3.5);
  R.update(dt); o.g.things.fall(R, dt); o.pos.set(p[0].x, 0, p[0].z); me.g.fx.blood.smear(o);
  if (H.ph === 'drop') { if (H.t > 0.6) { letGo(me); me.m?.count('hauled'); me.job = { p: me.pos.clone(), look: o.mid, near: 9, hold: rand(2.6, 3.6), check: o, safe: true }; me.arrived = true; me.holdT = me.job.hold; me.kneel = 0; } return [0, look, aim]; }
  return [(0.34 + H.pull * 0.95) * clamp(1.35 - h.off * 5, 0.15, 1), look, aim];
}
/** One heave: breath, cloth, grit under the back. */
function heave(me, H) {
  const o = H.who, A = me.g.audio, k = rand(0.8, 1.1); A.play('drag', { gain: 0.85 * k, pos: o.mid, wet: 0.6, rate: rand(0.92, 1.08) }); if (Math.random() < 0.5) A.play('gear', { gain: 0.4, pos: o.mid, wet: 0.5, rate: rand(0.8, 1) }); H.n = (H.n || 0) + 1;
  if (H.n === 2 && Math.random() < 0.6) me.g.voices.say(me, 'pull', { rank: 1 }); else if (Math.random() < 0.45) me.g.voices.say(me, 'haul'); me.sp.p.kick(-0.9); me.sp.s.kick(-0.5);
}

// ------------------------------------------------------------------ shut
const OPEN = [[8, 14, 8], [6, 12, 8], [8, 14, 8], [13, 18, 10]], CUP = [[20, 26, 14], [18, 24, 14], [20, 26, 14], [24, 30, 16]], AHEAD = V(0, 0, -1);
/** Somewhere to crouch beside the lens, in front of it if it can be done, and not on top of whoever wears it. */
function beside(w, B, from) {
  const L = B.cam.p, F = V().copy(AHEAD).applyQuaternion(B.cam.q), p = B.rag.p, h = Math.atan2(from.x - L.x, from.z - L.z); let best = null, bs = 0.05;
  for (let i = 0; i < 20; i++) {
    const an = i / 20 * 6.283, sx = Math.sin(an), sz = Math.cos(an), x = L.x + sx * 0.56, z = L.z + sz * 0.56, see = sx * F.x + sz * F.z; if (F.y < 0.45 && see < 0.25) continue; if (!w.walkable(x, z)) continue; let d = 9; for (const o of p) d = Math.min(d, Math.hypot(o.x - x, o.z - z)); if (d < 0.20 || !w.clear(a.set(x, 0.8, z), b.set(L.x, L.y + 0.14, L.z))) continue;
    const s = 1 + see * 1.1 + Math.cos(angDiff(an, h)) * 0.3 + Math.min(d, 0.4) * 1.2; if (s > bs) { bs = s; best = V(x, 0, z); }
  } return best;
}
/**
 * After the player has gone down and the picture lies still: does anybody come over to look? Asked every frame.
 * Returns null, or how far it has got: 'near' while somebody is on their way, 'dark' once there is nothing left to see.
 */
export function visit(g, dt) {
  const P = g.player, B = P.body, C = B.cam, M = g.match; if (!P.dead || !B.rag) { g.guest = null; return null; } let G = g.guest; if (!G || G.of !== B.rag) G = g.guest = { of: B.rag, will: !g.shutOnce || Math.random() < 0.6, who: null, t: 0, state: null };
  if (G.who) { if (G.state === 'near' && G.who.shut?.g !== G) { G.state = null; G.will = false; G.who = null; } return G.state; }
  if (!G.will || G.state || M?.watch || B.helper || P.deadT < 0.9 || (C.still < 0.12 && P.deadT < 1.8) || (G.t -= dt) > 0) return null; G.t = 0.3; const F = a.copy(AHEAD).applyQuaternion(C.q); if (F.y < -0.12 || C.cover > 0.3 || C.p.y > 0.7) return null;
  const by = B.openBy, L = (M ? M.up[P.team === 'blue' ? 'red' : 'blue'] : g.hostiles).filter((h) => !h.down && !h.cuffed && h.armed && h.state !== 'surrender' && !h.haul && !h.target && !h.phys && h.hurts.aL < 0.4 && Math.max(h.hurts.L, h.hurts.R) < 0.6 && !h.job?.work && flat(h.pos, C.p) < (M?.phase === 'post' ? 12 : 16)).sort((x, y) => flat(x.pos, C.p) - (x === by ? 4 : 0) - flat(y.pos, C.p) + (y === by ? 4 : 0));
  for (const h of L.slice(0, 3)) { const S = beside(g.world, B, h.pos); if (!S) return null; h.go(S.clone()); if (!h.goal) continue; let l = 0; for (let i = 1; i < h.path.length; i++) l += flat(h.path[i], h.path[i - 1]); if (l > 18) { h.goal = null; continue; }
    h.shut = { g: G, S, L: C.p.clone(), ph: 'go', t: 0, far: l }; Object.assign(h, { job: null, chase: null, hold: null, nest: null, friend: null, creep: false, running: false, arrived: false, kneel: 0 }); G.who = h; G.state = 'near'; g.shutOnce = true; M?.count('visit'); return 'near'; }
  return null;
}
function unhand(me) { const U = me.shut; me.shut = null; me.goal = null; if (me.gest?.what === 'shut') { me.gest.dur = me.gest.t; me.gest.off = true; } if (U.g.state === 'near') U.g.state = null; }
/** The one who comes. Same answer as `rescue`: legs, eyes, gun. */
export function smother(me, dt) {
  const U = me.shut, g = me.g, P = g.player, B = P.body, C = B.cam, w = me.world, M = g.match; U.t += dt; if (!P.dead || B.rag !== U.g.of || (me.target && me.seen) || me.hurts.aL > 0.4 || B.helper || (M?.watch && U.ph !== 'hold')) { unhand(me); return null; }
  const look = c.copy(C.p).setY(0).clone(), d = flat(me.pos, U.S);
  if (U.ph === 'go') {
    if (U.L.distanceToSquared(C.p) > 0.012 && (C.still > 0.1 || d < 1)) { U.L.copy(C.p); const S = a.copy(AHEAD).applyQuaternion(C.q).y > -0.15 && C.cover < 0.4 && beside(w, B, me.pos); if (!S) { unhand(me); return null; } U.S.copy(S); me.go(S.clone()); }
    if (U.t > 13) { unhand(me); return null; } if (d < 0.16 || (!me.goal && d < 0.45) || (me.goal && me.follow())) { me.goal = null; U.ph = 'bend'; U.t = 0; return [0, look, false]; } if (!me.goal) { me.go(U.S); if (!me.goal) { unhand(me); return null; } }
    me.running = d > 7; return [d > 7 ? 2.9 : d > 4.5 ? 2.0 : lerp(0.7, 1.55, clamp(d / 3, 0, 1)), d < 4.5 ? look : null, d < 7 || me.alertT > 0]; // gun on the one who is down, all the way in
  }
  me.low = U.low = damp(U.low ?? me.low, 1, 3.6, dt); const G = me.gest;
  if (U.ph === 'bend') { // down on the haunches, a look at the little light
    if (!U.said && U.t > 0.35) { U.said = true; g.voices.say(me, 'lens', { rank: 3, sub: true }); } if (U.t > 0.55 && !G && me.low > 0.8 && !(me.rl > 0)) { me.gest = { what: 'shut', t: 0, dur: 1e9, gap: 0.27 }; me.fid = null; me.rig.fingers('L', OPEN, TH_O); U.ph = 'reach'; U.t = 0; } if (U.t > 3) { unhand(me); return null; } return [0, look, false];
  }
  if (!G || G.what !== 'shut') { unhand(me); return null; }
  G.gap = lerp(0.27, 0.034, ease((U.t - 0.30) / 0.72)); C.hand = clamp((0.135 - G.gap) / 0.085, 0, 1);
  if (U.ph === 'reach' && G.gap < 0.062) { U.ph = 'hold'; U.k = 0; me.rig.fingers('L', CUP, TH_O); g.audio.knock('palm', 1.5, rand(0.9, 1.05)); g.audio.knock('cloth', 0.9, 0.8, 0.12); C.sp.p.kick(rand(-2.2, -1.2)); C.sp.y.kick(rand(-1.2, 1.2)); C.sp.r.kick(rand(-1.4, 1.4)); }
  if (U.ph === 'hold') { U.k += dt; C.hand = 1; if ((U.n = (U.n || 0) - dt) < 0) { U.n = rand(0.14, 0.4); C.sp.r.kick(rand(-0.7, 0.7)); g.audio.knock(Math.random() < 0.6 ? 'cloth' : 'tick', rand(0.3, 0.7), rand(0.7, 1)); } if (U.k > 1.25) U.g.state = 'dark'; if (U.k > 1.6 && M?.phase === 'live') { unhand(me); return null; } }
  return [0, look, false];
}
/** The left hand over the lens: palm to the glass, fingers across it. */
export function press(me, G, k) {
  const C = me.g.player.body.cam, F = V().copy(AHEAD).applyQuaternion(C.q), f = V().copy(C.p).sub(b.setFromMatrixPosition(me.rig.bones.L_UpperArm.matrixWorld)); f.addScaledVector(F, -f.dot(F)); if (f.lengthSq() < 0.004) f.set(-Math.sin(me.yaw), 0, -Math.cos(me.yaw)).addScaledVector(F, -f.dot(F)); f.normalize(); const s = V().crossVectors(f, F);
  return { p: C.p.clone().addScaledVector(F, G.gap).addScaledVector(f, -0.088 - (G.gap - 0.034) * 0.35), q: me.rig.handQuat('L', f, s, Q()), k, pole: V().crossVectors(UP, V(Math.sin(me.yaw), 0, Math.cos(me.yaw))).multiplyScalar(0.8).add(V(0, 0.45, 0)) };
}
