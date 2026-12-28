// Two-bone arm IK and finger posing for the Rocketbox skeleton.
// Works in world space from the bind pose, so it can run on top of any animation.
import * as THREE from 'three';

const v0 = new THREE.Vector3(), v1 = new THREE.Vector3(), v2 = new THREE.Vector3(), v3 = new THREE.Vector3(), v4 = new THREE.Vector3();
const q0 = new THREE.Quaternion(), q1 = new THREE.Quaternion(), q2 = new THREE.Quaternion();
const m0 = new THREE.Matrix4();

/** Rotation whose X axis is `x` and whose Z axis is `z` made perpendicular to it. */
export function basis(x, z, out = new THREE.Quaternion()) {
  const X = v0.copy(x).normalize(), Z = v1.copy(z).addScaledVector(X, -z.dot(X)).normalize(), Y = v2.crossVectors(Z, X);
  return out.setFromRotationMatrix(m0.makeBasis(X, Y, Z));
}

export class Rig {
  constructor(root) {
    this.root = root;
    this.bones = {};
    root.traverse((o) => { if (o.isBone) this.bones[o.name] = o; });
    root.updateMatrixWorld(true);
    const inv = new THREE.Matrix4().copy(root.matrixWorld).invert(), m = new THREE.Matrix4(), s = new THREE.Vector3();
    this.rest = {};
    for (const [n, b] of Object.entries(this.bones)) {
      const p = new THREE.Vector3(), q = new THREE.Quaternion();
      m.multiplyMatrices(inv, b.matrixWorld).decompose(p, q, s);
      this.rest[n] = { p, q, local: b.quaternion.clone() };
    }
    this.arms = { R: this.#arm('R'), L: this.#arm('L') };
  }

  #arm(side) {
    const r = this.rest, B = this.bones, k = side + '_';
    const U = r[k + 'UpperArm'].p, F = r[k + 'Forearm'].p, H = r[k + 'Hand'].p;
    const dU = F.clone().sub(U), dF = H.clone().sub(F), n = dU.clone().cross(dF).normalize();
    // Hand frame: f wrist->knuckles, s little->index finger, palm out of the palm.
    const f = r[k + 'Finger2'].p.clone().sub(H).normalize();
    const s = r[k + 'Finger1'].p.clone().sub(r[k + 'Finger4'].p); s.addScaledVector(f, -s.dot(f)).normalize();
    return {
      side, U: B[k + 'UpperArm'], F: B[k + 'Forearm'], H: B[k + 'Hand'],
      a: dU.length(), b: dF.length(),
      iU: basis(dU, n).invert().multiply(r[k + 'UpperArm'].q), iF: basis(dF, n).invert().multiply(r[k + 'Forearm'].q),
      handRest: r[k + 'Hand'].q, iHand: basis(f, s).invert().multiply(r[k + 'Hand'].q), f, s,
    };
  }

  /** Hand rotation that points the knuckles along f with the index side towards s. */
  handQuat(side, f, s, out) { return basis(f, s, out).multiply(this.arms[side].iHand); }

  solve(side, target, handQ, pole) {
    const A = this.arms[side];
    A.U.parent.updateWorldMatrix(true, false);
    const S = v3.setFromMatrixPosition(A.U.matrixWorld.multiplyMatrices(A.U.parent.matrixWorld, A.U.matrix)).clone();
    const D = target.clone().sub(S), L = Math.min(D.length(), (A.a + A.b) * 0.998), d = D.normalize();
    const c = THREE.MathUtils.clamp((A.a * A.a + L * L - A.b * A.b) / (2 * A.a * L), -1, 1);
    const p = pole.clone().addScaledVector(d, -pole.dot(d)).normalize();
    const E = S.clone().addScaledVector(d, A.a * c).addScaledVector(p, A.a * Math.sqrt(1 - c * c));
    const T = S.clone().addScaledVector(d, L);
    const dirU = E.clone().sub(S).normalize(), dirF = T.clone().sub(E).normalize();
    const n = dirU.clone().cross(dirF).normalize();
    const qU = basis(dirU, n, new THREE.Quaternion()).multiply(A.iU);
    const qF = basis(dirF, n, new THREE.Quaternion()).multiply(A.iF);
    // Share the wrist's roll with the forearm so the sleeve does not candy-wrap.
    const natural = q0.copy(qF).multiply(q1.copy(this.rest[side + '_Forearm'].q).invert()).multiply(A.handRest);
    const dl = q2.copy(handQ).multiply(natural.invert());
    let tw = 2 * Math.atan2(dl.x * dirF.x + dl.y * dirF.y + dl.z * dirF.z, dl.w);
    if (tw > Math.PI) tw -= 2 * Math.PI; if (tw < -Math.PI) tw += 2 * Math.PI;
    qF.premultiply(q0.setFromAxisAngle(dirF, tw * 0.45));
    this.setWorld(A.U, qU); this.setWorld(A.F, qF); this.setWorld(A.H, handQ);
    return E;
  }

  setWorld(b, q) {
    b.parent.matrixWorld.decompose(v4, q1, v2);
    b.quaternion.copy(q1.invert().multiply(q));
    b.updateMatrix(); b.matrixWorld.multiplyMatrices(b.parent.matrixWorld, b.matrix);
  }

  /**
   * curls: [index, middle, ring, little], each [base, mid, tip] degrees towards the palm.
   * splay: degrees the index finger spreads away from the others.
   * thumb: three directions as [forward, indexwards, palmwards] in the hand's own frame.
   */
  fingers(side, curls, thumb, splay = 0) {
    const A = this.arms[side], sg = side === 'R' ? 1 : -1, r = this.rest, B = this.bones, rad = Math.PI / 180;
    const axis = A.s.clone().multiplyScalar(sg), palm = axis.clone().cross(A.f);
    for (let i = 0; i < 5; i++) {
      let parentNew = r[`${side}_Hand`].q.clone();
      const acc = new THREE.Quaternion(), names = [`${side}_Finger${i}`, `${side}_Finger${i}1`, `${side}_Finger${i}2`];
      names.forEach((n, j) => {
        if (!B[n]) return;
        if (i === 0) {
          const a = r[names[Math.min(j, 1)]].p, b = r[names[Math.min(j, 1) + 1]].p, t = thumb[j];
          const want = A.f.clone().multiplyScalar(t[0]).addScaledVector(A.s, t[1]).addScaledVector(palm, t[2]).normalize();
          acc.setFromUnitVectors(b.clone().sub(a).normalize(), want);
        } else {
          acc.premultiply(q0.setFromAxisAngle(axis, curls[i - 1][j] * rad));
          if (i === 1 && j === 0 && splay) acc.premultiply(q0.setFromAxisAngle(v3.crossVectors(A.f, A.s), splay * rad));
        }
        const nw = acc.clone().multiply(r[n].q);
        B[n].quaternion.copy(parentNew.clone().invert().multiply(nw));
        parentNew = nw;
      });
    }
  }
}
