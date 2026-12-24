// Lets node load the web game's own modules: 'three' points at the copy the game ships with.
import { registerHooks } from 'node:module';
const T = new URL('../../../bodycam/vendor/three/', import.meta.url);
registerHooks({ resolve: (s, c, next) => (s === 'three' ? { url: new URL('three.module.js', T).href, shortCircuit: true } : s.startsWith('three/addons/') ? { url: new URL('addons/' + s.slice(13), T).href, shortCircuit: true } : next(s, c)) });
