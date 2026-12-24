// Takes the plain tables out of the web game (surfaces, small parts, loose things, doors, spawns, bomb sites) and writes them as JSON.
import fs from 'fs'; import path from 'path'; import { fileURLToPath } from 'url';
const here = path.dirname(fileURLToPath(import.meta.url)), web = path.resolve(here, '../../../bodycam/src'), out = path.resolve(here, '../../Import/data');
const read = (f) => fs.readFileSync(path.join(web, f), 'utf8');
const grab = (src, name, open) => { const i = src.search(new RegExp(`const ${name} = \\${open}`)); if (i < 0) throw new Error(name); let j = src.indexOf(open, i), d = 0, k = j; const close = open === '{' ? '}' : ']'; for (; k < src.length; k++) { if (src[k] === open) d++; else if (src[k] === close && !--d) break; } return src.slice(j, k + 1); };
const v = (x, y = x, z = x) => [x, y, z], at = (x, y) => [x, 0, -y], run = (s) => new Function('v', 'at', `return (${s})`)(v, at);
const M = read('materials.js'), D = read('doors.js'), L = read('loose.js'), T = read('match.js'), W = read('world.js');
const o = { surfaces: run(grab(M, 'SURFACES', '{')), details: run(grab(M, 'DETAILS', '{')), loose: run(grab(L, 'LOOSE', '{')), doors: run(grab(D, 'LEAVES', '[')), spawn: run(grab(T, 'SPAWN', '{')), sites: run(grab(T, 'SITES', '[')), names: run(grab(T, 'NAMES', '{')), sills: run(grab(W, 'SILLS', '[')) };
fs.writeFileSync(path.join(out, 'tables.json'), JSON.stringify(o, null, 1)); console.log(Object.entries(o).map(([k, x]) => `${k} ${Array.isArray(x) ? x.length : Object.keys(x).length}`).join(', '));
