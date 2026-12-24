// Legs that belong to a person rather than to a clip. The stride comes from motion
// capture; this decides where the feet really go. A foot that is on the ground stays
// where it was put, walking sideways moves the feet sideways, and turning on the spot
// takes steps. The pelvis then sinks as far as the legs need it to.
import * as THREE from 'three';
import { angDiff, clamp, damp, lerp, rand, smoother } from './util.js';

const V = (x = 0, y = 0, z = 0) => new THREE.Vector3(x, y, z), Q = () => new THREE.Quaternion(), UP = V(0, 1, 0);
const a = V(), b = V(), c = V(), d = V(), e = V(), h = V(), q = Q(), q2 = Q();
const inside = (t, w) => { t = ((t % 1) + 1) % 1; return (t >= w[0] && t <= w[1]) || (t + 1 >= w[0] && t + 1 <= w[1]); };
const turnBy = (v, yaw) => { const s = Math.sin(yaw), k = Math.cos(yaw), x = v.x * k + v.z * s; v.z = -v.x * s + v.z * k; v.x = x; return v; };

export class Legs {
  constructor(rig) {
    this.rig = rig; const B = rig.bones, r = rig.rest;
    this.feet = ['L', 'R'].map((s) => ({ s, g: s === 'L' ? 1 : -1, T: B[s + '_Thigh'], C: B[s + '_Calf'], F: B[s + '_Foot'], toe: B[s + '_Toe0'], a: r[s + '_Thigh'].p.distanceTo(r[s + '_Calf'].p), b: r[s + '_Calf'].p.distanceTo(r[s + '_Foot'].p),
      // the clip, in the body's own frame
      tq: Q(), cq: Q(), fq: Q(), d0: V(), d1: V(), bend: V(), ank: V(), ball: V(),
      // the world
      on: false, was: false, P: V(), yaw: 0, off: V(), offYaw: 0, D: V(), dYaw: 0, out: V(), outYaw: 0, lift: 0, step: null, skip: false }));
    this.fresh = true; this.sag = 0; this.lean = V(); this.wait = 0;
  }

  /** Takes the pose out of the clip before anything else bends the spine: the thighs hang from it. */
  read(pos, yaw) {
    q.setFromAxisAngle(UP, -yaw); const wq = q2;
    for (const f of this.feet) {
      const H = a.setFromMatrixPosition(f.T.matrixWorld), K = b.setFromMatrixPosition(f.C.matrixWorld), A = c.setFromMatrixPosition(f.F.matrixWorld), T = d.setFromMatrixPosition(f.toe.matrixWorld);
      f.d0.copy(K).sub(H).applyQuaternion(q); f.d1.copy(A).sub(K).applyQuaternion(q); f.ball.copy(T).sub(A).applyQuaternion(q); f.ank.copy(A).sub(pos).applyQuaternion(q); f.ank.y = A.y;
      e.copy(A).sub(H).normalize(); h.copy(K).sub(H); h.addScaledVector(e, -h.dot(e)).applyQuaternion(q); f.bend.copy(h);
      f.T.matrixWorld.decompose(e, wq, h); f.tq.copy(q).multiply(wq); f.C.matrixWorld.decompose(e, wq, h); f.cq.copy(q).multiply(wq); f.F.matrixWorld.decompose(e, wq, h); f.fq.copy(q).multiply(wq);
    }
  }

  /** The feet are where a fall or a stumble left them: start from there. */
  adopt(yaw) { for (const f of this.feet) { f.out.setFromMatrixPosition(f.toe.matrixWorld); f.outYaw = yaw; f.P.copy(f.out); f.yaw = yaw; f.on = true; f.step = null; f.off.set(0, 0, 0); f.offYaw = 0; } this.fresh = false; }

  /**
   * o: pos, yaw   the body; mv 0..1 walking; psi direction of travel seen from the hips; amp stride length against the clip's;
   *    phase, win when each foot is down; stance 0..1 a shooting stance; hot quicker steps; drop metres to sink; splay how far the knees point out; onFoot(foot, hard)
   */
  solve(dt, o) {
    const { pos, yaw, mv, psi, amp } = o, walking = mv > 0.4, F = this.feet, sp = Math.sin(psi), cp = Math.cos(psi); let worst = null, score = 1;
    for (const f of F) {
      // Where the clip, turned towards the way we are really going, wants this foot.
      const x = f.ank.x, z = f.ank.z, still = 1 - mv, ext = psi * 0.42 * mv + f.g * (f.g > 0 ? 0.06 : 0.34) * o.stance * still;
      a.set(lerp(x, x * (1 + 0.25 * Math.abs(sp)) + sp * z * amp, mv) + f.g * 0.045 * o.stance * still, 0, lerp(z, cp * z * amp, mv) + f.g * 0.085 * o.stance * still);
      b.copy(f.ball).setY(0); turnBy(b, ext); a.add(b); turnBy(a, yaw); f.D.copy(pos).add(a); f.D.y = 0; f.dYaw = yaw + ext; const raised = f.ank.y > 0.142;
      if (this.fresh) { f.P.copy(f.D); f.yaw = f.dYaw; f.on = true; f.step = null; f.off.set(0, 0, 0); f.offYaw = 0; f.out.copy(f.D); f.outYaw = f.dYaw; }
      if (walking) {
        const down = inside(o.phase, o.win[f.s]); f.step = null;
        if (f.on) { const er = f.P.distanceTo(f.D), far = er > (f.first ? 0.46 : 0.26) || Math.abs(angDiff(f.dYaw, f.yaw)) > 0.9; if (!down || far) { this.release(f); f.skip = far && down; f.first = false; } }
        else if (down) { if (!f.skip && f.off.lengthSq() < 0.0036) this.plant(f, o); } else f.skip = false;
      } else if (!f.step) {
        if (f.on && raised) this.release(f); else if (!f.on) { if (raised) f.free = true; else if (f.free) { f.free = false; this.plant(f, o); } else this.begin(f, o, 0.7); }
      }
      if (f.step) {
        const s = f.step; s.t += dt / s.dur; const u = clamp(s.t, 0, 1), k = smoother(u); f.out.lerpVectors(s.from, f.D, k); f.outYaw = s.yaw + angDiff(f.dYaw, s.yaw) * k; f.lift = Math.sin(Math.PI * u ** 0.8) * s.up; if (u >= 1) { f.step = null; this.plant(f, o); this.wait = rand(0.02, 0.09); }
      } else if (f.on) { f.out.copy(f.P); f.outYaw = f.yaw; f.lift = damp(f.lift, 0, 18, dt); }
      else { const k = Math.exp(-dt * (walking ? 9 : 6)); f.off.multiplyScalar(k); f.offYaw *= k; f.out.copy(f.D).add(f.off); f.outYaw = f.dYaw + f.offYaw; f.lift = damp(f.lift, 0, 12, dt); }
      if (!walking && f.on) { const er = f.P.distanceTo(f.D) / 0.11 + Math.abs(angDiff(f.dYaw, f.yaw)) / 0.42; if (er > score) { score = er; worst = f; } }
    }
    this.fresh = false; this.wait = Math.max(0, this.wait - dt);
    // Standing still: one foot at a time, the one that is furthest from where it should be.
    if (worst && !F[0].step && !F[1].step && (this.wait <= 0 || score > 3)) this.begin(worst, o, 1);
    const lift = F[0].step || F[1].step, other = lift && (F[0].step ? F[1] : F[0]); if (lift) { a.copy(other.out).sub(pos).setY(0); const l = a.length(); a.multiplyScalar(l > 0.16 ? 0.16 / l : 1).multiplyScalar(0.30 * Math.sin(Math.PI * clamp(lift.t, 0, 1))); } else a.set(0, 0, 0);
    if (o.shift) a.add(o.shift); // off the bad leg
    this.lean.x = damp(this.lean.x, a.x, 11, dt); this.lean.z = damp(this.lean.z, a.z, 11, dt); // weight over the leg that stays

    // The pelvis goes as low as asked, and lower when a leg would not reach.
    const P = this.rig.bones.Pelvis, up = P.parent; let need = 0;
    for (const f of F) {
      q.setFromAxisAngle(UP, f.outYaw); f.w ||= Q(); f.w.copy(q).multiply(this.strip(f, o)); b.copy(f.ball).applyQuaternion(q); f.A ||= V(); f.A.set(f.out.x - b.x, f.ank.y + f.lift, f.out.z - b.z);
      a.setFromMatrixPosition(f.T.matrixWorld).add(this.lean); a.y -= o.drop; const m = (f.a + f.b) * 0.992, dx = a.x - f.A.x, dz = a.z - f.A.z, h2 = m * m - dx * dx - dz * dz, top = f.A.y + Math.sqrt(Math.max(0.05, h2)); need = Math.max(need, a.y - top);
    }
    need = Math.min(need, 0.22); this.sag = need > this.sag ? damp(this.sag, need, 45, dt) : damp(this.sag, need, 9, dt);
    up.matrixWorld.decompose(e, q, h); a.copy(this.lean).setY(-o.drop - this.sag).applyQuaternion(q.invert()).divide(h); P.position.add(a); P.updateMatrixWorld(true);
    for (const f of F) this.leg(f, yaw, o.splay);
  }
  strip(f) { return f.fq; }

  plant(f, o) { f.on = true; f.P.copy(f.out); f.yaw = f.outYaw; f.off.set(0, 0, 0); f.offYaw = 0; o.onFoot?.(f); }
  release(f) { f.on = false; f.off.copy(f.out).sub(f.D); f.offYaw = angDiff(f.outYaw, f.dYaw); }
  begin(f, o, k) { const er = f.out.distanceTo(f.D); f.on = false; f.free = false; f.step = { t: 0, dur: (o.hot ? 0.23 : 0.33) * k * rand(0.92, 1.12) * (1 + Math.min(0.35, er * 0.5)), up: 0.035 + Math.min(0.06, er * 0.16), from: f.out.clone(), yaw: f.outYaw }; }

  /** Two bones from the hip to the ankle, keeping the knee and the twist the clip had. */
  leg(f, yaw, splay = 0) {
    const yl = yaw + angDiff(f.outYaw, yaw) * 0.55, H = a.setFromMatrixPosition(f.T.matrixWorld), D = b.copy(f.A).sub(H), L = clamp(D.length(), 0.25, (f.a + f.b) * 0.9985); D.normalize(); q.setFromAxisAngle(UP, yl);
    const k = clamp((f.a * f.a + L * L - f.b * f.b) / (2 * f.a * L), -1, 1), pole = c.set(f.g * splay, 0, 0.05).add(f.bend).applyQuaternion(q); pole.addScaledVector(D, -pole.dot(D)).normalize();
    const K = d.copy(H).addScaledVector(D, f.a * k).addScaledVector(pole, f.a * Math.sqrt(Math.max(0, 1 - k * k)));
    const o0 = e.copy(f.d0).normalize().applyQuaternion(q), n0 = h.copy(K).sub(H).normalize(), tq = f.nt || (f.nt = Q()), cq = f.nc || (f.nc = Q()); tq.setFromUnitVectors(o0, n0).multiply(q).multiply(f.tq);
    e.copy(f.d1).normalize().applyQuaternion(q); h.copy(H).addScaledVector(D, L).sub(K).normalize(); cq.setFromUnitVectors(e, h).multiply(q).multiply(f.cq);
    this.rig.setWorld(f.T, tq); this.rig.setWorld(f.C, cq); this.rig.setWorld(f.F, f.w); f.F.updateMatrixWorld(true);
  }
}
