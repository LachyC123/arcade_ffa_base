// Picks a rendering budget. ?q=low|medium|high|ultra overrides the guess.
const PRESETS = {
  low:    { scale: 0.62, maxPixels: 0.75e6, samples: 0, sunShadow: 2048, torchShadow: 512, probeSize: 64, anisotropy: 2, bloom: 5, shadowEvery: 4, lod: 1.9, codec: false, bodies: 12, mirror: false, shadowTaps: 5 },
  medium: { scale: 0.8, maxPixels: 1.3e6, samples: 2, sunShadow: 2048, torchShadow: 1024, probeSize: 128, anisotropy: 4, bloom: 5, shadowEvery: 2, lod: 1.3, codec: true, bodies: 20, mirror: true, shadowTaps: 10 },
  high:   { scale: 1.0, maxPixels: 2.4e6, samples: 4, sunShadow: 4096, torchShadow: 1024, probeSize: 128, anisotropy: 8, bloom: 6, shadowEvery: 1, codec: true, bodies: 30, mirror: true, shadowTaps: 14 },
  ultra:  { scale: 1.25, maxPixels: 5.0e6, samples: 4, sunShadow: 4096, torchShadow: 2048, probeSize: 256, anisotropy: 16, bloom: 6, shadowEvery: 1, codec: true, bodies: 30, mirror: true, shadowTaps: 18 },
};
// Touch controls belong to phones and tablets. A laptop with a touch screen still has a mouse.
export const TOUCH = matchMedia('(pointer: coarse)').matches || ('ontouchstart' in window && !matchMedia('(any-pointer: fine)').matches);
export function pickQuality() {
  const q = new URLSearchParams(location.search).get('q') || (TOUCH ? 'low' : 'high');
  const name = PRESETS[q] ? q : 'high';
  return { name, ...PRESETS[name] };
}
export { PRESETS };
