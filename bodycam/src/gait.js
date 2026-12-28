// Measured from the motion-capture clips, not tuned by hand: how fast each gait
// really travels, when each foot is on the ground, and how the chest of the person
// who was filmed moves over one stride. The camera sits on that chest.
/** speed m/s, stride seconds, and the part of the stride each foot is down for. `off` lines the clip up with the plain walk. */
export const GAIT = {
  walk: { speed: 1.012, dur: 1.2, off: 0, L: [0.694, 1.333], R: [0.25, 0.833] },
  walkfast: { speed: 1.495, dur: 1.067, off: 0, L: [0.781, 1.312], R: [0.219, 0.75] },
  run: { speed: 2.88, dur: 0.733, off: 0, L: [0.864, 1.182], R: [0.409, 0.636] },
  sprint: { speed: 5.839, dur: 0.6, off: 0.965, L: [0.868, 1.166], R: [0.368, 0.682] },
  limp: { speed: 0.713, dur: 1.267, off: 0.457, strides: 2, L: [0.743, 1.283], R: [0.223, 0.753] },
};

/** Fourier series over a stride that starts when the left heel lands: right, up, forward in metres, then yaw left, pitch up, right side up in radians. Pairs are cosine, sine. */
export const CHEST = {
  walk: [
    [-0.006, -0.0023, 0.0008, 0.001, -0.0019, 0.001, -0.0001, -0.0003],
    [-0.0021, -0.0006, -0.0078, -0.0096, -0.0002, 0.0001, 0.0008, 0.0025],
    [0.0225, -0.0135, 0.0085, 0.0021, 0.0019, -0.001, 0.0005, -0.0019],
    [0.0432, -0.0096, -0.0058, -0.0132, 0.0017, -0.0007, 0.0016, 0.0024],
    [-0.0097, -0.0026, 0.0108, 0.0084, 0.0015, -0.0008, -0.0005, -0.0028],
    [-0.0054, 0.0351, 0.005, -0.006, -0.0007, 0.0006, 0.0017, -0.0],
  ],
  walkfast: [
    [-0.0274, -0.0002, 0.0011, 0.0029, -0.0001, 0.0015, 0.0006, 0.0007],
    [-0.0088, -0.0039, -0.0169, 0.0045, -0.0007, -0.0005, 0.0011, -0.0018],
    [0.0032, -0.0031, 0.0105, -0.0089, 0.004, -0.0029, 0.0015, -0.0016],
    [0.0819, -0.0173, 0.0051, -0.0109, 0.0011, -0.0053, -0.0024, -0.0008],
    [-0.0212, 0.0017, -0.0013, -0.0077, -0.0028, -0.003, -0.0017, -0.0009],
    [0.028, 0.0206, -0.0025, 0.0072, 0.0034, 0.0051, 0.0016, 0.0008],
  ],
  run: [
    [-0.0372, 0.0243, 0.003, -0.0032, 0.0015, 0.0021, 0.0006, -0.0004],
    [0.0024, -0.0029, 0.0048, -0.0418, -0.0022, 0.0014, 0.0033, 0.001],
    [0.0042, 0.0088, -0.0239, -0.0146, 0.0022, 0.0012, 0.0021, -0.001],
    [0.1497, -0.1047, -0.0123, 0.0122, -0.0065, -0.0094, -0.0023, 0.0019],
    [0.0105, -0.0216, -0.0044, -0.0051, -0.0001, -0.0009, 0.0007, 0.0004],
    [0.0745, 0.0701, 0.0003, -0.0107, -0.0093, 0.0061, -0.0024, -0.0006],
  ],
};

/** The chest at one point of the stride: writes six numbers, scaled by k. */
export function chest(row, t, k, out) {
  const c1 = Math.cos(t * Math.PI * 2), s1 = Math.sin(t * Math.PI * 2);
  for (let i = 0; i < 6; i++) { const r = row[i]; let c = c1, s = s1, v = 0; for (let h = 0; h < r.length; h += 2) { v += r[h] * c + r[h + 1] * s; const n = c * c1 - s * s1; s = s * c1 + c * s1; c = n; } out[i] += v * k; }
  return out;
}
