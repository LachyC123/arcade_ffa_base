// Lets node load the web game's own modules: 'three' points at the copy the game ships with, and naming its objects does not use up the dice.
import { registerHooks } from 'node:module';
const T = new URL('../../../bodycam/vendor/three/', import.meta.url), real = Math.random; globalThis.nameDice = real;
registerHooks({ resolve: (s, c, next) => (s === 'three' ? { url: new URL('three.module.js', T).href, shortCircuit: true } : s.startsWith('three/addons/') ? { url: new URL('addons/' + s.slice(13), T).href, shortCircuit: true } : next(s, c)), load: (u, c, next) => { const r = next(u, c); return u.includes('/vendor/three/') ? { ...r, source: String(Buffer.from(r.source)).replaceAll('Math.random()', 'nameDice()') } : r; } });
