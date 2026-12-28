// Writes Import/data/people.hwb for the C++ core: the skeleton of every person as it stands at rest, and the filmed clips.
// Layout: 'HWB1', length of the JSON header (u32), the header, then 32 bit floats. Run: node core.mjs
import { readFileSync, writeFileSync } from 'node:fs';
const WEB = new URL('../../../bodycam/assets/', import.meta.url), OUT = new URL('../../Import/data/people.hwb', import.meta.url);
const NICK = { soldier1: 'Soldier1', soldier2: 'Soldier2', soldier3: 'Soldier3', entry1: 'Officer', arms: 'Arms', Male_Adult_05: 'Suspect1', Male_Adult_07: 'Suspect2', Male_Adult_11: 'Suspect3', Male_Adult_20: 'Suspect4' };
const glb = (name) => { const b = readFileSync(new URL(`chars/${name}.glb`, WEB)), n = b.readUInt32LE(12), j = JSON.parse(b.subarray(20, 20 + n)), bin = b.subarray(28 + n); return { j, get: (i) => { const a = j.accessors[i], v = j.bufferViews[a.bufferView], w = { SCALAR: 1, VEC3: 3, VEC4: 4 }[a.type], at = (v.byteOffset || 0) + (a.byteOffset || 0); if (a.componentType !== 5126 || (v.byteStride && v.byteStride !== w * 4)) throw new Error('unexpected layout'); const o = new Float32Array(a.count * w); for (let k = 0; k < o.length; k++) o[k] = bin.readFloatLE(at + k * 4); return o; } }; };
const blob = []; let at = 0; const put = (f) => { const r = [at, f.length]; blob.push(Buffer.from(f.buffer, f.byteOffset, f.byteLength)); at += f.length; return r; };
const head = { bodies: {}, clips: {} };
for (const [file, nick] of Object.entries(NICK)) {
  const { j } = glb(file), skin = new Set(j.skins.flatMap((s) => s.joints)), list = [], walk = (i, p) => { const n = j.nodes[i]; let me = p; if (skin.has(i)) { me = list.length; list.push([n.name, p, ...(n.translation || [0, 0, 0]), ...(n.rotation || [0, 0, 0, 1]), ...(n.scale || [1, 1, 1])]); } for (const c of n.children || []) walk(c, me); };
  j.scenes[0].nodes.forEach((i) => walk(i, -1)); head.bodies[nick] = list;
}
const { j, get } = glb('anims'); for (const a of j.animations) { const tr = []; let dur = 0; for (const c of a.channels) { const s = a.samplers[c.sampler], n = j.nodes[c.target.node].name; if (/Finger/.test(n)) continue; const t = get(s.input), v = get(s.output); dur = Math.max(dur, t[t.length - 1]); tr.push([n, c.target.path === 'rotation' ? 'q' : 'p', put(t), put(v)]); } head.clips[a.name] = { dur, tracks: tr }; }
const h = Buffer.from(JSON.stringify(head)), len = Buffer.alloc(8); len.write('HWB1', 0, 'latin1'); len.writeUInt32LE(h.length, 4); writeFileSync(OUT, Buffer.concat([len, h, ...blob])); console.log(Object.fromEntries(Object.entries(head.bodies).map(([k, v]) => [k, v.length])), Object.fromEntries(Object.entries(head.clips).map(([k, v]) => [k, [+v.dur.toFixed(3), v.tracks.length]])), at * 4 + h.length);
