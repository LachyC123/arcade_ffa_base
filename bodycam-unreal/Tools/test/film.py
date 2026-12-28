"""Draws what film.cpp wrote: python film.py film.json picture.png [names, comma separated]"""
import json, sys
import matplotlib; matplotlib.use('Agg'); import matplotlib.pyplot as plt
d = json.load(open(sys.argv[1])); J = {n: i for i, n in enumerate(d['joints'])}; C = d['cases']; only = sys.argv[3].split(',') if len(sys.argv) > 3 else None
for c in C: print(f"{c['name']:18s} speed {c['speed']:.2f}  foot slides {c['slide'] * 100:5.1f} cm/s  sharpest {c['kink']:5.0f} m/s2  hand off {c['hand'] * 100:4.1f} cm  film {c['film']:.2f}  yaw {c['yaw']:.2f}")
print('chest and gun in one stride, there and back: right up on (cm), yaw pitch roll (degrees)')
for n, v in d['ride'].items(): print(f'{n:24s}', ' '.join(f'{x * 100:5.1f}' for x in v[:3]), ' ', ' '.join(f'{x * 57.3:5.1f}' for x in v[3:6]), '   gun', ' '.join(f'{x * 100:5.1f}' for x in v[6:9]), ' ', ' '.join(f'{x * 57.3:5.1f}' for x in v[9:]))
if only: C = [c for c in C if c['name'] in only]
LINES = [(['Pelvis', 'Spine', 'Spine1', 'Spine2', 'Neck', 'Head'], 'k'), (['Spine2', 'L_Clavicle', 'L_UpperArm', 'L_Forearm', 'L_Hand'], '#c33'), (['Spine2', 'R_Clavicle', 'R_UpperArm', 'R_Forearm', 'R_Hand'], '#36c'), (['Pelvis', 'L_Thigh', 'L_Calf', 'L_Foot', 'L_Toe0'], '#e77'), (['Pelvis', 'R_Thigh', 'R_Calf', 'R_Foot', 'R_Toe0'], '#7ae')]
n = 10; fig, ax = plt.subplots(len(C), 2, figsize=(22, 2.6 * len(C)), squeeze=False)
for r, c in enumerate(C):
    for v in range(2):  # from their left side, and from the front
        a = ax[r][v]; a.set_aspect('equal'); a.axis('off'); a.set_xlim(-0.7, n * 1.15); a.set_ylim(-0.05, 1.9); a.set_title(c['name'] + (' (from their left)' if v == 0 else ' (from the front)'), fontsize=9, loc='left')
        for k in range(n):
            f = c['frames'][k]; x0 = k * 1.15; P = lambda p: ((-p[2] if v == 0 else -p[0]) * (-1 if v == 0 else -1) + x0, p[1])
            for L, col in LINES: q = [P(f[J[j]]) for j in L]; a.plot([p[0] for p in q], [p[1] for p in q], color=col, lw=2)
            h = P(f[J['Head']]); a.add_patch(plt.Circle((h[0], h[1] + 0.09), 0.10, fill=False, color='k')); g = [P(f[-2]), P(f[-1])]; a.plot([g[0][0], g[1][0]], [g[0][1], g[1][1]], color='g', lw=3)
        a.plot([-0.7, n * 1.15], [0, 0], color='#aaa', lw=0.6)
plt.tight_layout(); plt.savefig(sys.argv[2], dpi=70)
