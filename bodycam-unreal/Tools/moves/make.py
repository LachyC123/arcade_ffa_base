"""Step 2 of 2: puts the poses taken by take.py onto our skeleton, measures every step (speed, when each foot is down) and writes Import/data/moves.hwb.
Only plain Python, so the one inside Unreal will do.   python make.py raw.json people.hwb moves.hwb"""
import json, math, struct, sys
RAW, PEOPLE, OUT = sys.argv[1:4]; MODEL = 'Soldier1'
def add(a, b): return [a[i] + b[i] for i in range(3)]
def sub(a, b): return [a[i] - b[i] for i in range(3)]
def mul(a, k): return [v * k for v in a]
def dot(a, b): return sum(x * y for x, y in zip(a, b))
def cross(a, b): return [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]]
def norm(a): n = math.sqrt(dot(a, a)) or 1; return [v / n for v in a]
def qm(a, b): x, y, z, w = a; X, Y, Z, W = b; return [w * X + x * W + y * Z - z * Y, w * Y - x * Z + y * W + z * X, w * Z + x * Y - y * X + z * W, w * W - x * X - y * Y - z * Z]
def inv(q): return [-q[0], -q[1], -q[2], q[3]]
def rot(q, v): t = mul(cross(q[:3], v), 2); return add(add(v, mul(t, q[3])), cross(q[:3], t))
def between(a, b):
    c = cross(a, b); w = 1 + dot(a, b); return norm4([*c, w]) if w > 1e-6 else [1, 0, 0, 0]
def norm4(q): n = math.sqrt(sum(v * v for v in q)); return [v / n for v in q]
def basis(f, s):  # a rotation whose x is f and whose y leans to s
    x = norm(f); y = norm(sub(s, mul(x, dot(s, x)))); z = cross(x, y); m = [[x[0], y[0], z[0]], [x[1], y[1], z[1]], [x[2], y[2], z[2]]]; t = m[0][0] + m[1][1] + m[2][2]
    if t > 0: s1 = 2 * math.sqrt(t + 1); return [(m[2][1] - m[1][2]) / s1, (m[0][2] - m[2][0]) / s1, (m[1][0] - m[0][1]) / s1, s1 / 4]
    i = max(range(3), key=lambda k: m[k][k]); j, k = (i + 1) % 3, (i + 2) % 3; s1 = 2 * math.sqrt(max(1e-12, 1 + m[i][i] - m[j][j] - m[k][k])); q = [0, 0, 0, (m[k][j] - m[j][k]) / s1]; q[i] = s1 / 4; q[j] = (m[j][i] + m[i][j]) / s1; q[k] = (m[k][i] + m[i][k]) / s1; return q
# Unreal: x to the left of the mannequin, y ahead, z up, left handed. Ours: x left, y up, z ahead, right handed.
def pose(r): return [r[0] / 100, r[2] / 100, r[1] / 100], norm4([-r[3], -r[5], -r[4], r[6]])

f = open(PEOPLE, 'rb').read(); n = struct.unpack_from('<I', f, 4)[0]; rows = json.loads(f[8:8 + n])['bodies'][MODEL]; rest, parent, local = {}, {}, {}
for r in rows:
    p, q = r[2:5], norm4(r[5:9]); up = rows[r[1]][0] if r[1] >= 0 else None; local[r[0]] = p; parent[r[0]] = up
    if up: P, Q = rest[up]; rest[r[0]] = (add(P, rot(Q, p)), norm4(qm(Q, q)))
    else: rest[r[0]] = (p, q)
raw = json.load(open(RAW)); names = raw['bones']; ref = {k: pose(v) for k, v in raw['ref'].items()}
MAP = [('Pelvis', 'pelvis', None), ('Spine', 'spine_02', None), ('Spine1', 'spine_03', None), ('Spine2', 'spine_05', None), ('Neck', 'neck_01', None), ('Head', 'head', None)]
for s, S in (('l', 'L'), ('r', 'R')):
    MAP += [(f'{S}_Clavicle', f'clavicle_{s}', (f'upperarm_{s}', f'{S}_UpperArm')), (f'{S}_UpperArm', f'upperarm_{s}', (f'lowerarm_{s}', f'{S}_Forearm')), (f'{S}_Forearm', f'lowerarm_{s}', (f'hand_{s}', f'{S}_Hand')), (f'{S}_Hand', f'hand_{s}', 'palm'),
            (f'{S}_Thigh', f'thigh_{s}', (f'calf_{s}', f'{S}_Calf')), (f'{S}_Calf', f'calf_{s}', (f'foot_{s}', f'{S}_Foot')), (f'{S}_Foot', f'foot_{s}', None), (f'{S}_Toe0', f'ball_{s}', None)]
FIX = {}
for t, s, d in MAP:
    a = [0, 0, 0, 1]
    if d == 'palm':
        k = s[-1]; S = t[0]; a = qm(basis(sub(rest[f'{S}_Finger2'][0], rest[t][0]), sub(rest[f'{S}_Finger1'][0], rest[f'{S}_Finger4'][0])), inv(basis(sub(ref[f'middle_01_{k}'][0], ref[s][0]), sub(ref[f'index_01_{k}'][0], ref[f'pinky_01_{k}'][0]))))
    elif d: a = between(norm(sub(ref[d[0]][0], ref[s][0])), norm(sub(rest[d[1]][0], rest[t][0])))
    FIX[t] = qm(inv(ref[s][1]), qm(inv(a), rest[t][1]))  # source now -> ours now
SCALE = rest['Pelvis'][0][1] / ref['pelvis'][0][1]; IX = {b: i for i, b in enumerate(names)}
order = [r[0] for r in rows if any(r[0] == t for t, _, _ in MAP)]; src = {t: s for t, s, _ in MAP}
print('hips', round(rest['Pelvis'][0][1], 3), 'theirs', round(ref['pelvis'][0][1], 3), 'scale', round(SCALE, 3), ' ahead of the ankle, ours', [round(v, 3) for v in sub(rest['L_Toe0'][0], rest['L_Foot'][0])], 'theirs', [round(v, 3) for v in sub(ref['ball_l'][0], ref['foot_l'][0])])

def solve(fr):
    """One picture: rotation of each of our bones to its parent, and where the hips are, seen from the root."""
    R, Q = pose(fr[IX['root']]) if fr[IX['root']] else ([0, 0, 0], [0, 0, 0, 1]); Q0 = ref['root'][1] if 'root' in ref else [0, 0, 0, 1]; turn = qm(Q0, inv(Q)); W = {}
    for t in order: _, q = pose(fr[IX[src[t]]]); W[t] = norm4(qm(turn, qm(q, FIX[t])))
    p = rot(turn, sub(pose(fr[IX['pelvis']])[0], R)); hip = add(rest['Pelvis'][0], mul(sub(p, ref['pelvis'][0]), SCALE)); at = {}
    for t in order:
        up = parent[t]; at[t] = hip if up is None else add(at[up], rot(W[up], local[t]))
    L = {t: norm4(qm(inv(W[parent[t]]), W[t])) if parent[t] else W[t] for t in order}; return L, hip, at, R

SOLE = min(rest['L_Toe0'][0][1], rest['R_Toe0'][0][1]); DIRS = {'Fwd': 0, 'Fwd_Left': 45, 'Left': 90, 'Bwd_Left': 135, 'Bwd': 180, 'Bwd_Right': -135, 'Right': -90, 'Fwd_Right': -45}
floats, at0, clips = [], 0, {}
def put(v):
    global at0; r = [at0, len(v)]; floats.append(struct.pack(f'<{len(v)}f', *v)); at0 += len(v); return r
for name, c in raw['clips'].items():
    S = [solve(fr) for fr in c['frames']]; n = len(S); dur = c['dur']; dt = dur / (n - 1); meta = {'dur': dur}; walk = '_Walk_' in name or '_Jog_' in name or name.startswith('Crouch_Walk')
    low = sorted(min(s[2]['L_Toe0'][1], s[2]['R_Toe0'][1]) for s in S)[n // 8]; lift = SOLE - low  # the ball of a planted foot is as high as when we stand
    if walk:
        m = n - 1; D = name.split('Walk_')[-1].split('Jog_')[-1]; a = math.radians(DIRS[D]); go = [math.sin(a), 0, math.cos(a)]; far = sub(S[-1][3], S[0][3]); V = math.hypot(far[0], far[2]) / dur * SCALE; turned = math.degrees(math.atan2(far[0], far[2])) if V > 0.3 else None; win = []
        def step(foot, i): p, q = S[(i + 1) % m if i + 1 < n else 1][2][foot], S[(i - 1) % m][2][foot]; return [(p[k] - q[k]) / (2 * dt) for k in range(3)]
        def slide():  # the foot on the floor slides back as fast as the body would go on
            v = []
            for foot in ('L_Toe0', 'R_Toe0'):
                h = sorted(S[i][2][foot][1] for i in range(m)); v += [-dot(step(foot, i), go) for i in range(m) if S[i][2][foot][1] < h[0] + 0.02]
            v.sort(); return v[len(v) // 2] if v else 0
        F = slide()
        if V < 0.3 or abs(V - F) > 0.3 * F: V = F
        for foot in ('L_Toe0', 'R_Toe0'):
            h = min(S[i][2][foot][1] for i in range(m)); down = []
            for i in range(m): u = step(foot, i); down.append(S[i][2][foot][1] < h + 0.035 and math.hypot(u[0] + go[0] * V, u[2] + go[2] * V) < 0.45 * V + 0.15)
            for i in range(m):  # one or two pictures in between are where the film was joined, not a step
                if not down[i] and down[i - 1] and (down[(i + 1) % m] or down[(i + 2) % m]): down[i] = True
            runs = []; i0 = next((i for i in range(m) if not down[i]), 0); i = 0
            while i < m:
                j = i
                while j < m and down[(i0 + j) % m]: j += 1
                if j - i >= 2: runs.append((i0 + i, i0 + j - 1))
                i = max(j, i + 1)
            win.append(runs)
        meta.update(speed=V, dir=DIRS[D], strides=max(1, min(len(win[0]), len(win[1]))))
        if win[0] and win[1]:
            k = meta['strides']; typical = lambda R: sorted(R, key=lambda w: w[1] - w[0])[len(R) // 2]; win[0].insert(0, typical(win[0])); mid = (win[0][0][0] + win[0][0][1]) / 2 / m; off = mid * k  # in strides; the middle of the left foot's time on the floor is phase 0
            l = (win[0][0][1] - win[0][0][0] + 1) / m * k / 2; ph = [(a1 + b1) / 2 / m * k - off for a1, b1 in win[1]]; w = typical(win[1]); r = ph[win[1].index(w)] % 1; r1 = (w[1] - w[0] + 1) / m * k / 2
            meta.update(off=off % k, down=[[1 - l, 1 + l], [r - r1, r + r1]])
        print(f"{name:24s} {dur:5.2f}s x{meta['strides']}  {V:5.2f} m/s  dir {DIRS[D]:4d} measured {turned if turned is None else round(turned)}  off {meta.get('off', -1):.2f} down {[[round(x, 2) for x in w] for w in meta.get('down', [])]}  runs {win}  hips {min(s[1][1] + lift for s in S):.3f}-{max(s[1][1] + lift for s in S):.3f}  lift {lift * 100:.1f} cm")
    else: print(f"{name:24s} {dur:5.2f}s  hips {min(s[1][1] + lift for s in S):.3f}-{max(s[1][1] + lift for s in S):.3f}  lift {lift * 100:.1f} cm  {c.get('additive', '')}")
    T = put([i * dt for i in range(n)]); tr = []
    for t in order:
        v = []; last = None
        for s in S:
            q = s[0][t]
            if last and dot(last, q) < 0: q = [-x for x in q]
            last = q; v += q
        tr.append([t, 'q', T, put(v)])
    tr.append(['Pelvis', 'p', T, put([x for s in S for x in (s[1][0], s[1][1] + lift, s[1][2])])]); clips[name] = {**meta, 'tracks': tr}
h = json.dumps({'clips': clips}).encode(); open(OUT, 'wb').write(b'HWB1' + struct.pack('<I', len(h)) + h + b''.join(floats)); print(len(clips), 'clips', 8 + len(h) + at0 * 4, 'bytes')
