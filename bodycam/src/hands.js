// Left-hand choreography. Every action is a list of hand poses in gun space or
// body space with timing jitter, so no two reloads look the same. Which list is
// used depends on how stressed the operator is.
import * as THREE from 'three';
import { basis } from './ik.js';
import { OWN } from './weapon.js';
import { clamp, rand, smooth, smoother } from './util.js';

const V = (x, y, z) => new THREE.Vector3(x, y, z), { GRIP, CURL, THUMB } = OWN;
/** pose from wrist position, knuckle direction and palm direction (left hand). */
const pose = (space, p, f, palm, curl, thumb) => { const F = V(...f).normalize(), P = V(...palm); P.addScaledVector(F, -P.dot(F)).normalize(); return { space, p: V(...p), f: F, s: P.clone().cross(F).normalize(), curl, thumb }; };

const OPEN = [[14, 16, 8], [12, 16, 8], [14, 18, 10], [18, 22, 12]], LOOSE = [[26, 34, 18], [30, 38, 20], [34, 42, 22], [38, 46, 24]], MAGC = [[20, 26, 12], [52, 62, 30], [58, 68, 34], [60, 70, 36]], FIST = [[70, 90, 50], [72, 92, 50], [74, 92, 50], [76, 92, 50]];
const TH_OPEN = [[0.55, 0.75, 0.25], [0.7, 0.68, 0.1], [0.8, 0.58, 0.05]], TH_MAG = [[0.45, 0.55, 0.7], [0.72, 0.3, 0.62], [0.85, 0.1, 0.5]];

/** Flat on something, weight on the heel of the hand. */
export const FLAT = [[5, 9, 6], [3, 8, 5], [4, 9, 6], [7, 12, 8]], TH_WIDE = TH_OPEN;

export const POSE = {
  grip: { space: 'gun', p: GRIP.L.p.clone(), f: GRIP.L.f.clone().normalize(), s: GRIP.L.s.clone().normalize(), curl: CURL.L, thumb: THUMB.L },
  // magazine work (gun space). `in` is the hand position when the magazine is seated.
  in: pose('gun', [-0.052, -0.150, -0.048], [0.16, 0.92, 0.34], [-0.55, 0.25, 0.79], MAGC, TH_MAG),
  belt: pose('cam', [-0.205, -0.50, -0.06], [0.05, -0.92, -0.35], [0.95, 0, 0.25], LOOSE, TH_OPEN),
  // over the top, with the elbow up and out: the forearm comes in level instead of folding the wrist
  slide: { ...pose('gun', [-0.098, 0.100, -0.066], [0.66, -0.04, 0.75], [0.03, -1, 0.10], [[40, 56, 30], [44, 58, 30], [48, 60, 32], [50, 62, 32]], TH_OPEN), lift: 1 },
  // body business
  radio: pose('cam', [-0.215, -0.105, -0.045], [-0.15, 0.93, 0.32], [0.35, 0.2, 0.9], [[8, 10, 6], [62, 70, 38], [66, 74, 40], [70, 78, 42]], TH_MAG),
  // Holding the camera itself. `lens` space moves with the picture, so the fingers stay put in it while the world turns.
  clip: pose('lens', [-0.143, -0.114, -0.060], [0.65, 0.66, -0.37], [0.68, -0.38, 0.62], [[20, 26, 14], [24, 30, 16], [28, 34, 18], [34, 40, 20]], TH_OPEN),
  reach: pose('cam', [-0.185, -0.165, -0.165], [0.50, 0.70, -0.50], [0.70, -0.42, 0.58], LOOSE, TH_OPEN),
  flex: pose('cam', [-0.135, -0.150, -0.285], [0.10, 0.55, -0.83], [0.55, -0.70, -0.25], LOOSE, TH_OPEN),
  point: pose('cam', [-0.150, -0.060, -0.390], [0.12, 0.10, -0.98], [0.75, -0.62, 0], OPEN, TH_OPEN),
  low: pose('cam', [-0.23, -0.46, -0.20], [0.1, -0.75, -0.65], [0.95, 0, 0.1], LOOSE, TH_OPEN),
};
const off = (base, dx = 0, dy = 0, dz = 0, extra = {}) => ({ ...base, p: base.p.clone().add(V(dx, dy, dz)), ...extra });
export const MAG_AXIS = V(0.262, 0.965, 0).normalize();
const along = (d, dx = 0, dz = 0) => off(POSE.in, -MAG_AXIS.x * d + dx, -MAG_AXIS.y * d, dz);

/** Builds one reload. stress 0..1, empty = slide locked, noMag = resuming after an interrupted reload. */
export function reload(stress, empty, noMag) {
  const k = [], ev = [], g = [], T = 1.12 - 0.46 * clamp(stress * 1.25, 0, 1), j = () => rand(0.92, 1.1);
  let kind = stress < 0.32 ? 'steady' : stress < 0.68 ? 'quick' : 'frantic', t = 0;
  const key = (dt, p, ease) => { t += dt * T * j(); k.push({ t, pose: p, ease }); return t; };
  const e = (at, name) => ev.push({ t: at, name });
  // How the gun is brought in: [x, y, z, pitch, yaw, roll]. Different every time.
  // Nobody frames a reload for a chest camera. It is done by feel, eyes on the threat: usually half
  // out of the bottom of the picture, often jammed up against the lens, now and then in plain view.
  const f = Math.random() + stress * 0.12, stage = f < 0.24 ? 'clear' : f < 0.70 ? 'low' : 'close';
  const tilt = stage === 'clear' ? [rand(-0.05, -0.022), rand(0.070, 0.115), rand(-0.095, -0.055), rand(0.26, 0.42), rand(0.12, 0.28), rand(0.36, 0.74)]
    : stage === 'low' ? [rand(-0.055, 0.035), rand(-0.045, 0.030), rand(0.01, 0.075), rand(0.08, 0.34), rand(0.08, 0.38), rand(0.25, 0.75)]
    : [rand(-0.045, 0.030), rand(0.045, 0.105), rand(0.065, 0.115), rand(0.18, 0.46), rand(0.05, 0.40), rand(0.25, 0.80)];
  // The chest turns towards the pouch and rocks with the work, and the picture goes with it.
  const bt = [rand(-0.055, 0.02), rand(0.02, 0.085), rand(-0.075, 0.03)].map((v) => v * (0.75 + stress * 0.7)), body = [{ t: 0, v: [0, 0, 0] }, { t: 0.32 * T, v: bt }];
  const hold = tilt.map((v, i) => v + rand(-0.02, 0.02) * (i > 2 ? 2 : 0.4));
  g.push({ t: 0, v: [0, 0, 0, 0, 0, 0] });
  key(0, POSE.grip);
  key(0.07, off(POSE.grip, -0.01, -0.03, -0.035, { curl: LOOSE }));
  if (!noMag) e(0.10 * T, 'release');
  g.push({ t: 0.24 * T, v: tilt });
  key(kind === 'steady' ? 0.40 : 0.30, POSE.belt); e(t - 0.02, 'grab');
  key(kind === 'steady' ? 0.13 : 0.06, off(POSE.belt, 0.01, -0.02, 0.01, { curl: MAGC }));
  const dropIt = kind === 'frantic' && Math.random() < 0.28;
  if (dropIt) { // the magazine slips on the way up
    key(0.22, { ...off(POSE.belt, 0.08, 0.20, -0.13), curl: MAGC }); e(t, 'slip');
    key(0.10, { ...off(POSE.belt, 0.07, 0.15, -0.12), curl: OPEN }); key(0.20, POSE.belt); e(t, 'grab'); key(0.06, off(POSE.belt, 0, 0, 0, { curl: MAGC }));
  }
  key(kind === 'steady' ? 0.40 : 0.29, along(0.125, rand(-0.012, 0.012), rand(-0.012, 0.006)));
  const fumble = !dropIt && ((kind === 'frantic' && Math.random() < 0.6) || (kind === 'quick' && Math.random() < 0.14));
  if (fumble) for (let n = Math.random() < 0.3 ? 2 : 1; n--;) { // misses the well, clacks off the lip
    key(0.09, along(0.088, rand(0.014, 0.024) * (Math.random() < 0.5 ? -1 : 1), rand(-0.012, 0.012))); e(t, 'clack');
    g.push({ t, v: hold.map((v, i) => v + rand(-1, 1) * (i > 2 ? 0.10 : 0.008)) });
    key(0.12, along(0.128, rand(-0.01, 0.01), rand(-0.01, 0.01))); key(0.05, along(0.118));
  }
  key(0.09, along(0.085)); g.push({ t, v: hold }); body.push({ t, v: bt.map((v) => v * rand(-0.35, 0.5)) });
  if (kind === 'frantic' || Math.random() < 0.35) { key(0.09, along(0.012)); key(0.06, along(0.034)); key(0.05, POSE.in); } else key(0.13, POSE.in, 'in');
  e(t, 'seat'); g.push({ t: t + 0.03, v: hold.map((v, i) => v + (i === 1 ? 0.016 : i === 3 ? 0.05 : 0)) });
  key(kind === 'steady' ? 0.10 : 0.05, off(POSE.in, 0, 0.002, 0));
  if (empty) {
    if (kind !== 'steady' && Math.random() < 0.5) { e(t + 0.07, 'drop'); key(0.10, along(0.02, 0, -0.03)); } // thumb on the slide stop
    else {
      g.push({ t: t + 0.16 * T, v: [hold[0] * 0.6, hold[1] - 0.060, hold[2] - 0.035, rand(0.06, 0.16), rand(0.04, 0.14), rand(0.12, 0.26)] });
      key(0.24, off(POSE.slide, 0, 0.012, 0)); key(0.05, POSE.slide); key(0.07, off(POSE.slide, -0.036, 0.004, 0)); e(t, 'drop'); key(0.07, off(POSE.slide, -0.075, 0.03, -0.02, { curl: OPEN }));
    }
  }
  g.push({ t: t + 0.05 * T, v: g[g.length - 1].v }); key(0.21, off(POSE.grip, 0.004, -0.012, -0.02, { curl: LOOSE })); key(0.08, POSE.grip);
  if (kind === 'frantic') { key(0.07, off(POSE.grip, 0, -0.006, -0.008)); key(0.07, POSE.grip); }
  g.push({ t, v: [0, 0, 0, 0, 0, 0] }); body.push({ t, v: [0, 0, 0] });
  return { name: 'reload', kind, stage, body, keys: k, events: ev, gun: g, dur: t, reload: true };
}

/** Pulls the magazine out far enough to see the rounds, looks, and seats it again. */
export function magCheck() {
  const g = [{ t: 0, v: [0, 0, 0, 0, 0, 0] }, { t: 0.32, v: [-0.035, 0.055, 0.10, 0.30, 0.34, 0.74] }, { t: 1.55, v: [-0.030, 0.050, 0.10, 0.26, 0.30, 0.70] }, { t: 2.0, v: [0, 0, 0, 0, 0, 0] }];
  return { name: 'check', keys: [{ t: 0, pose: POSE.grip }, { t: 0.30, pose: along(0.004, 0, -0.012) }, { t: 0.40, pose: POSE.in }, { t: 0.62, pose: along(0.052) }, { t: 1.22, pose: along(0.050, 0.002, 0.002) }, { t: 1.40, pose: POSE.in }, { t: 1.52, pose: POSE.in }, { t: 1.90, pose: POSE.grip }], events: [{ t: 0.40, name: 'unseat' }, { t: 0.85, name: 'read' }, { t: 1.40, name: 'seatcheck' }], gun: g, dur: 1.95 };
}

const simple = (name, dur, keys, events = [], gun = null) => ({ name, dur, keys, events, gun: gun || [{ t: 0, v: [0, 0, 0, 0, 0, 0] }, { t: dur, v: [0, 0, 0, 0, 0, 0] }] });

/** Re-seats the support hand after a string of fire. */
export const regrip = () => { const a = rand(0.8, 1.3); return simple('regrip', 0.5, [{ t: 0, pose: POSE.grip }, { t: 0.13, pose: off(POSE.grip, -0.012 * a, -0.020 * a, -0.036 * a, { curl: OPEN, thumb: TH_OPEN }) }, { t: 0.24, pose: off(POSE.grip, 0.012, -0.008, -0.026, { curl: LOOSE }) }, { t: 0.40, pose: off(POSE.grip, 0.002, 0.002, 0.001) }, { t: 0.5, pose: POSE.grip }], [{ t: 0.08, name: 'cloth' }], [{ t: 0, v: [0, 0, 0, 0, 0, 0] }, { t: 0.2, v: [0.004, -0.008, 0.012, -0.03, 0.01, -0.05] }, { t: 0.5, v: [0, 0, 0, 0, 0, 0] }]); };
/** Takes hold of the camera and works it round on its clip. The picture goes with the hand and never comes back quite where it was. */
export const adjustCamera = (slip = { p: 0, r: 0 }) => {
  const s = Math.sign(-slip.r) || (Math.random() < 0.5 ? 1 : -1), n = Math.abs(slip.r) + Math.abs(slip.p) > 0.06 || Math.random() < 0.35 ? 2 : 1, hold = (x, y, z) => off(POSE.clip, x, y, z);
  const k = [{ t: 0, pose: POSE.grip }, { t: 0.12, pose: off(POSE.grip, -0.014, -0.034, 0.010, { curl: LOOSE }) }, { t: 0.46, pose: POSE.reach }, { t: 0.64, pose: hold(0, 0, 0) }], cam = [{ t: 0, v: [0, 0, 0, 0, 0, 0] }, { t: 0.62, v: [0, 0, 0, 0, 0, 0] }, { t: 0.70, v: [0.028, 0.018, 0.010 * s, 0, 0, 0.004] }], ev = [{ t: 0.62, name: 'lensGrab' }]; let t = 0.72;
  for (let i = 0; i < n; i++) { const a = rand(0.10, 0.16) * (i ? 0.45 : 1), up = rand(-0.05, 0.045); ev.push({ t: t + 0.03, name: 'lensCreak' }); t += rand(0.22, 0.30); k.push({ t, pose: hold(0.003 * s, 0.003, 0) }); cam.push({ t, v: [up, 0.022 * s, a * s, 0.003, 0.004, 0] }); t += rand(0.24, 0.36); k.push({ t, pose: hold(-0.002 * s, 0, 0) }); cam.push({ t, v: [up * -0.4, -0.014 * s, -a * 0.4 * s, -0.002, 0, 0] }); }
  t += 0.18; k.push({ t, pose: hold(0, 0, 0) }); cam.push({ t, v: [0.008, 0, 0, 0, -0.003, 0.005] }); ev.push({ t, name: 'lensPress' }); cam.push({ t: t + 0.16, v: [0, 0, 0, 0, 0, 0] }); k.push({ t: t + 0.24, pose: POSE.reach }, { t: t + 0.60, pose: off(POSE.grip, -0.010, -0.022, 0.004, { curl: LOOSE }) }, { t: t + 0.72, pose: POSE.grip });
  return { ...simple('adjust', t + 0.72, k, ev, [{ t: 0, v: [0, 0, 0, 0, 0, 0] }, { t: 0.45, v: [0.022, -0.045, 0.035, -0.26, -0.12, -0.10] }, { t, v: [0.018, -0.042, 0.035, -0.22, -0.08, -0.07] }, { t: t + 0.65, v: [0, 0, 0, 0, 0, 0] }]), cam };
};
/** Slide back a finger's width: is there one in the chamber? */
export const chamberCheck = () => simple('chamber', 1.75, [{ t: 0, pose: POSE.grip }, { t: 0.34, pose: off(POSE.grip, 0.066, 0.030, -0.014, { curl: LOOSE }) }, { t: 0.44, pose: off(POSE.grip, 0.066, 0.036, -0.004) }, { t: 0.60, pose: off(POSE.grip, 0.054, 0.036, -0.004) }, { t: 1.10, pose: off(POSE.grip, 0.054, 0.036, -0.004) }, { t: 1.20, pose: off(POSE.grip, 0.066, 0.036, -0.004) }, { t: 1.32, pose: off(POSE.grip, 0.050, 0.010, -0.022, { curl: OPEN }) }, { t: 1.75, pose: POSE.grip }], [{ t: 0.48, name: 'slideBack' }, { t: 1.14, name: 'slideHome' }], [{ t: 0, v: [0, 0, 0, 0, 0, 0] }, { t: 0.34, v: [-0.030, 0.036, 0.050, 0.10, 0.26, 0.50] }, { t: 1.10, v: [-0.034, 0.044, 0.058, 0.06, 0.24, 0.58] }, { t: 1.75, v: [0, 0, 0, 0, 0, 0] }]);
/** Pats the spare magazines without looking down. */
export const patPouch = () => ({ ...simple('pat', 1.45, [{ t: 0, pose: POSE.grip }, { t: 0.36, pose: off(POSE.belt, 0.02, 0.04, -0.03, { curl: OPEN }) }, { t: 0.46, pose: off(POSE.belt, 0, 0, 0, { curl: OPEN }) }, { t: 0.60, pose: off(POSE.belt, 0.03, 0.035, -0.02, { curl: OPEN }) }, { t: 0.72, pose: off(POSE.belt, 0.035, -0.005, 0, { curl: LOOSE }) }, { t: 0.92, pose: off(POSE.belt, 0.03, 0, 0, { curl: LOOSE }) }, { t: 1.45, pose: POSE.grip }], [{ t: 0.45, name: 'pat' }, { t: 0.71, name: 'pat' }], [{ t: 0, v: [0, 0, 0, 0, 0, 0] }, { t: 0.4, v: [0.006, -0.022, 0.02, -0.12, -0.04, -0.05] }, { t: 0.92, v: [0.006, -0.02, 0.02, -0.10, -0.04, -0.05] }, { t: 1.45, v: [0, 0, 0, 0, 0, 0] }]), body: [{ t: 0, v: [0, 0, 0] }, { t: 0.45, v: [-0.05, 0.045, -0.03] }, { t: 0.95, v: [-0.035, 0.035, -0.02] }, { t: 1.45, v: [0, 0, 0] }] });
/** Lets go, opens and closes the cold hand, takes hold again. */
export const flexHand = () => { const p = (c, dx = 0, dy = 0) => off(POSE.flex, dx, dy, 0, { curl: c, thumb: TH_OPEN }); return simple('flex', 1.6, [{ t: 0, pose: POSE.grip }, { t: 0.30, pose: p(LOOSE) }, { t: 0.48, pose: p(OPEN, -0.01, 0.01) }, { t: 0.66, pose: p(FIST, 0, -0.006) }, { t: 0.84, pose: p(OPEN, -0.012, 0.012) }, { t: 1.02, pose: p(FIST) }, { t: 1.16, pose: p(LOOSE) }, { t: 1.45, pose: off(POSE.grip, -0.008, -0.014, -0.02, { curl: LOOSE }) }, { t: 1.6, pose: POSE.grip }], [{ t: 0.25, name: 'cloth' }, { t: 0.66, name: 'glove' }, { t: 1.02, name: 'glove' }]); };
/** Shoulders under a heavy vest: hitch it up, let it settle. */
export const hitchVest = () => ({ name: 'hitch', dur: 1.35, stay: true, keys: [{ t: 0, pose: POSE.grip }, { t: 1.35, pose: POSE.grip }], events: [{ t: 0.12, name: 'cloth' }, { t: 0.62, name: 'pat' }, { t: 0.75, name: 'sigh' }], gun: [{ t: 0, v: [0, 0, 0, 0, 0, 0] }, { t: 0.35, v: [0, 0.018, 0.012, 0.03, 0.02, 0.03] }, { t: 0.7, v: [0, -0.012, 0.004, -0.03, -0.01, -0.02] }, { t: 1.35, v: [0, 0, 0, 0, 0, 0] }], body: [{ t: 0, v: [0, 0, 0] }, { t: 0.30, v: [0.035, 0.02, 0.055] }, { t: 0.52, v: [0.045, -0.02, -0.050] }, { t: 0.74, v: [-0.030, 0, 0.008] }, { t: 1.35, v: [0, 0, 0] }], cam: [{ t: 0, v: [0, 0, 0, 0, 0, 0] }, { t: 0.42, v: [0, 0, 0, 0, 0.022, 0] }, { t: 0.74, v: [0, 0, 0, 0, -0.010, 0] }, { t: 1.35, v: [0, 0, 0, 0, 0, 0] }] });
/** Two fingers forward: that way. */
export const signal = () => { const F = (dx, dy, dz, c) => off(POSE.point, dx, dy, dz, { curl: c }), TWO = [[8, 8, 4], [8, 8, 4], [72, 88, 48], [74, 88, 48]]; return simple('signal', 1.35, [{ t: 0, pose: POSE.grip }, { t: 0.30, pose: F(-0.02, 0.03, 0.09, LOOSE) }, { t: 0.46, pose: F(0, 0, 0, TWO) }, { t: 0.62, pose: F(-0.006, 0.012, 0.05, TWO) }, { t: 0.76, pose: F(0.004, 0, -0.01, TWO) }, { t: 0.92, pose: F(0, 0.004, 0.02, TWO) }, { t: 1.35, pose: POSE.grip }], [{ t: 0.28, name: 'cloth' }]); };
export const radioCall = (len = 1.7) => simple('radio', len + 0.75, [{ t: 0, pose: POSE.grip }, { t: 0.42, pose: POSE.radio }, { t: 0.42 + len, pose: off(POSE.radio, 0.006, -0.004, 0) }, { t: 0.75 + len, pose: POSE.grip }], [{ t: 0.40, name: 'radioKey' }, { t: 0.42 + len, name: 'radioEnd' }], [{ t: 0, v: [0, 0, 0, 0, 0, 0] }, { t: 0.4, v: [0.01, -0.03, 0.03, -0.12, -0.06, -0.08] }, { t: 0.42 + len, v: [0.01, -0.03, 0.03, -0.10, -0.05, -0.06] }, { t: 0.75 + len, v: [0, 0, 0, 0, 0, 0] }]);
/** One-handed work: reaching out to cuff someone. */
/** A stoppage: slap the magazine home, tip the gun over, rip the slide back and let it go. */
export const clearJam = (stress = 0) => {
  const f = 1 - stress * 0.12, k = (t) => t * f, tip = [-0.040, 0.030, 0.045, 0.16, 0.20, 0.62], two = Math.random() < 0.25 + stress * 0.25, K = [{ t: 0, pose: POSE.grip }, { t: k(0.15), pose: { ...along(0.085, 0, -0.01), curl: OPEN } }, { t: k(0.23), pose: { ...along(0.006, 0, 0), curl: OPEN } }, { t: k(0.28), pose: { ...along(0.012, 0, 0), curl: OPEN } }, { t: k(0.52), pose: off(POSE.slide, 0.006, 0.018, 0) }, { t: k(0.59), pose: POSE.slide }], ev = [{ t: k(0.22), name: 'tap' }]; let t = 0.59;
  for (let i = 0; i < (two ? 2 : 1); i++) { ev.push({ t: k(t + 0.03), name: 'rack' }); K.push({ t: k(t + 0.09), pose: off(POSE.slide, -0.046, 0.004, 0) }, { t: k(t + 0.12), pose: off(POSE.slide, -0.066, 0.016, -0.010, { curl: OPEN }) }); ev.push({ t: k(t + 0.10), name: i === 0 && two ? 'rackShort' : 'rackHome' }); t += 0.12; if (i === 0 && two) { K.push({ t: k(t + 0.16), pose: POSE.slide }); t += 0.16; } }
  return simple('jam', k(t + 0.46), [...K, { t: k(t + 0.12), pose: off(POSE.slide, -0.070, 0.004, -0.03, { curl: OPEN }) }, { t: k(t + 0.36), pose: off(POSE.grip, -0.004, -0.010, -0.018, { curl: LOOSE }) }, { t: k(t + 0.46), pose: POSE.grip }], ev, [{ t: 0, v: [0, 0, 0, 0, 0, 0] }, { t: k(0.14), v: [-0.02, 0.014, 0.012, 0.10, 0.04, 0.14] }, { t: k(0.42), v: tip }, { t: k(t), v: tip }, { t: k(t + 0.40), v: [0, 0, 0, 0, 0, 0] }]);
};
export const cuff = () => simple('cuff', 2.3, [{ t: 0, pose: POSE.grip }, { t: 0.4, pose: POSE.low }, { t: 0.8, pose: pose('cam', [-0.06, -0.24, -0.36], [0.2, -0.35, -0.9], [0.5, -0.8, 0], LOOSE, TH_OPEN) }, { t: 1.2, pose: pose('cam', [-0.02, -0.26, -0.42], [0.3, -0.3, -0.9], [0.6, -0.8, 0], FIST, TH_MAG) }, { t: 1.75, pose: pose('cam', [-0.05, -0.24, -0.38], [0.1, -0.35, -0.9], [0.5, -0.8, 0], FIST, TH_MAG) }, { t: 2.3, pose: POSE.grip }], [{ t: 0.75, name: 'cloth' }, { t: 1.2, name: 'zip' }], [{ t: 0, v: [0, 0, 0, 0, 0, 0] }, { t: 0.4, v: [0.05, -0.04, 0.10, 0.25, -0.35, 0.1] }, { t: 1.8, v: [0.05, -0.04, 0.10, 0.25, -0.35, 0.1] }, { t: 2.3, v: [0, 0, 0, 0, 0, 0] }]);

/** The camera as it really hangs, shake and all. */
export const LENS = { m: new THREE.Matrix4(), q: new THREE.Quaternion() };
const hA = { p: V(), q: new THREE.Quaternion() }, hB = { p: V(), q: new THREE.Quaternion() }, f = V(), s = V();
/** Turns a named-space pose into a world wrist position and hand rotation. */
export function resolve(rig, P, gunM, gunQ, camM, camQ, out) {
  const S = P.space, q = S === 'gun' ? gunQ : S === 'lens' ? LENS.q : camQ;
  out.p.copy(P.p).applyMatrix4(S === 'gun' ? gunM : S === 'lens' ? LENS.m : camM); if (P.q) { out.q.copy(q).multiply(P.q); return out; } f.copy(P.f).applyQuaternion(q); s.copy(P.s).applyQuaternion(q); rig.handQuat('L', f, s, out.q); return out;
}
/** Samples an action at time t. Writes the wrist target to `out` and the finger pose to the rig. */
export function sample(rig, act, t, gunM, gunQ, camM, camQ, out) {
  const K = act.keys; let i = 0; while (i < K.length - 1 && K[i + 1].t <= t) i++;
  const a = K[i], b = K[Math.min(i + 1, K.length - 1)], span = Math.max(1e-4, b.t - a.t), u = a === b ? 0 : clamp((t - a.t) / span, 0, 1), e = b.ease === 'in' ? u * u : span > 0.16 ? smoother(u) : smooth(u);
  resolve(rig, a.pose, gunM, gunQ, camM, camQ, hA); resolve(rig, b.pose, gunM, gunQ, camM, camQ, hB);
  out.p.lerpVectors(hA.p, hB.p, e); out.q.slerpQuaternions(hA.q, hB.q, e);
  // Long reaches travel in an arc rather than a straight line.
  const d = hA.p.distanceTo(hB.p); if (d > 0.12) { f.set(-0.35, 0.1, -0.5).applyQuaternion(camQ); out.p.addScaledVector(f, Math.sin(e * Math.PI) * d * 0.16); }
  const cu = a.pose.curl.map((r, j) => r.map((x, m) => x + (b.pose.curl[j][m] - x) * e)), th = a.pose.thumb.map((r, j) => r.map((x, m) => x + (b.pose.thumb[j][m] - x) * e));
  out.lift = (a.pose.lift || 0) + ((b.pose.lift || 0) - (a.pose.lift || 0)) * e; out.curl = cu; out.thumb = th; rig.fingers('L', cu, th); return out;
}
/** The hand exactly as it is now, seen from the gun: where a movement that is cut short starts its way back. */
export const now = (hold, gunM, gunQ) => ({ space: 'gun', p: hold.p.clone().applyMatrix4(new THREE.Matrix4().copy(gunM).invert()), q: gunQ.clone().invert().multiply(hold.q), f: V(0, 0, -1), s: V(1, 0, 0), curl: hold.curl, thumb: hold.thumb, lift: hold.lift || 0 });
export { basis };
