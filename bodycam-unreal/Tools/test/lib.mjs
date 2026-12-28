// The web game's modules with a known dice and people without skins, so that the same scene can be played here and in the C++ core.
import { readFileSync } from 'node:fs';
import * as THREE from 'three';
export { THREE };
let s = 1; export const seed = (n) => { s = n; }, dice = () => s >>> 0; Math.random = () => { s = (s + 0x6D2B79F5) | 0; let t = Math.imul(s ^ (s >>> 15), 1 | s); t = (t + Math.imul(t ^ (t >>> 7), 61 | t)) ^ t; return ((t ^ (t >>> 14)) >>> 0) / 4294967296; };
const f = readFileSync(new URL('../../Import/data/people.hwb', import.meta.url)), n = f.readUInt32LE(4), head = JSON.parse(f.subarray(8, 8 + n)), num = (r) => { const o = new Float32Array(r[1]); for (let i = 0; i < r[1]; i++) o[i] = f.readFloatLE(8 + n + (r[0] + i) * 4); return o; };
export function body(nick) {
  const root = new THREE.Object3D(), L = []; for (const [name, p, ...v] of head.bodies[nick]) { const b = new THREE.Bone(); b.name = name; b.position.fromArray(v); b.quaternion.fromArray(v, 3); b.scale.fromArray(v, 7); (p < 0 ? root : L[p]).add(b); L.push(b); }
  const g = new THREE.BufferGeometry(); g.setAttribute('position', new THREE.BufferAttribute(new Float32Array(9), 3)); const m = new THREE.SkinnedMesh(g, new THREE.MeshStandardMaterial()); m.material.name = 'kit'; root.add(m); root.updateMatrixWorld(true); m.bind(new THREE.Skeleton(L)); return { scene: root, userData: { helmet: true, visor: nick === 'Soldier3' } };
}
export const clips = Object.fromEntries(Object.entries(head.clips).map(([k, c]) => [k, new THREE.AnimationClip(k, c.dur, c.tracks.map(([b, kind, t, v]) => (kind === 'q' ? new THREE.QuaternionKeyframeTrack(b + '.quaternion', num(t), num(v)) : new THREE.VectorKeyframeTrack(b + '.position', num(t), num(v)))))]));
export const layout = JSON.parse(readFileSync(new URL('../../Import/data/layout.json', import.meta.url)));
const out = []; export const put = (name, ...v) => out.push(name + ' ' + v.flatMap((x) => (typeof x === 'object' ? (x.isQuaternion ? [x.x, x.y, x.z, x.w] : x.isVector3 ? [x.x, x.y, x.z] : x) : [+x])).map((x) => (+x).toPrecision(12)).join(' ')); export const done = () => { process.stdout.write(out.join('\n') + '\n'); };
