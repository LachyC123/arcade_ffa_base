"""Turns the web game's level file into FBX meshes and a layout file for Unreal. Run with Blender's Python: python level.py
Blender units are metres, z up. Unreal reads the FBX as centimetres with y the other way round, so a web position (x, y, z) is (x, z, y) * 100 in Unreal."""
import bpy, json, math, os
import numpy as np
H = os.path.dirname(os.path.abspath(__file__)); WEB = os.path.join(H, '../../../bodycam/assets/'); OUT = os.path.join(H, '../../Import/')
L = json.load(open(WEB + 'level.json')); B = open(WEB + 'level.bin', 'rb').read(); T = json.load(open(OUT + 'data/tables.json'))
bpy.ops.wm.read_factory_settings(use_empty=True)
def arr(t, at, n): return np.frombuffer(B, t, n, at)
def geo(m):
    n = m['nv']
    def wide(at, s, q): a = arr('<u2', at, n * s).reshape(n, s).astype(np.float64); return a * q[s] + np.array(q[:s])
    p = wide(m['p'], 3, m['ps']) if m.get('ps') else arr('<f4', m['p'], n * 3).reshape(n, 3).astype(np.float64)
    nr = (arr('i1', m['n'], n * 3).reshape(n, 3) if m.get('ps') else arr('i1', m['n'], n * 4).reshape(n, 4)[:, :3]) / 127.0
    uv = wide(m['uv'], 2, m['us']) if m.get('us') else arr('<f4', m['uv'], n * 2).reshape(n, 2).astype(np.float64)
    u2 = arr('<f4', m['u2'], n * 2).reshape(n, 2).astype(np.float64) if 'u2' in m else None
    ix = arr('<u2' if m['w'] == 2 else '<u4', m['i'], m['ni']).astype(np.int64).reshape(-1, 3)
    sw = lambda a: np.stack([a[:, 0], -a[:, 2], a[:, 1]], 1)  # web (y up) to Blender (z up)
    wear = arr('u1', m['col'], n * 4).reshape(n, 4)[:, 3] / 255.0 if 'col' in m else np.zeros(n)
    return sw(p), sw(nr), uv, u2, ix, wear
CELL = 4.0
def cut(p, n, uv, u2, ix):
    """Big flat pieces in squares of 4 m: Unreal's light bounces much better off many small pieces than off one that is the whole room."""
    A = np.concatenate([p, n, uv, u2 if u2 is not None else uv * 0], 1); out = {}
    for t in ix:
        lo, hi = p[t, :2].min(0), p[t, :2].max(0)
        for i in range(int(np.floor(lo[0] / CELL)), max(int(np.floor(lo[0] / CELL)), int(np.floor(hi[0] / CELL - 1e-6))) + 1):
            for j in range(int(np.floor(lo[1] / CELL)), max(int(np.floor(lo[1] / CELL)), int(np.floor(hi[1] / CELL - 1e-6))) + 1):
                q = A[t]
                for ax, at, sg in ((0, i * CELL, 1), (0, (i + 1) * CELL, -1), (1, j * CELL, 1), (1, (j + 1) * CELL, -1)):
                    r = []
                    for k in range(len(q)):
                        a, b = q[k], q[(k + 1) % len(q)]; da, db = (a[ax] - at) * sg, (b[ax] - at) * sg
                        if da >= -1e-9: r.append(a)
                        if (da < -1e-9 and db > 1e-9) or (da > 1e-9 and db < -1e-9): r.append(a + (b - a) * (da / (da - db)))
                    q = np.array(r).reshape(-1, A.shape[1])
                    if len(q) < 3: break
                if len(q) < 3: continue
                P, I = out.setdefault((i, j), ([], [])); k = sum(len(x) for x in P); P.append(q); I += [(k, k + e, k + e + 1) for e in range(1, len(q) - 1)]
    area = lambda q, i: np.linalg.norm(np.cross(q[i[:, 1]] - q[i[:, 0]], q[i[:, 2]] - q[i[:, 0]]), axis=1).sum() / 2
    had, got = area(p, ix), sum(area(np.concatenate(P)[:, :3], np.array(I)) for P, I in out.values()); assert abs(had - got) < 1e-3 * had + 1e-6, f'cutting lost a part: {had:.2f} m2 became {got:.2f}'
    for key, (P, I) in out.items(): P = np.concatenate(P); yield key, (P[:, :3], P[:, 3:6], P[:, 6:8], P[:, 8:10] if u2 is not None else None, np.array(I))
mats = {}
def mat(name):
    if name not in mats: mats[name] = bpy.data.materials.new('M_' + name)
    return mats[name]
def add(name, parts):
    """parts: [(material, pos, normal, uv, uv2, triangles, wear)] -> one object. The red vertex colour is how easily paint comes off there."""
    P, N, U, W, I, S, R = [], [], [], [], [], [], []; k = 0; me = bpy.data.meshes.new(name)
    for si, (mt, p, n, uv, u2, ix, wr) in enumerate(parts):
        me.materials.append(mat(mt)); a, b, c = p[ix[:, 0]], p[ix[:, 1]], p[ix[:, 2]]; ok = np.linalg.norm(np.cross(b - a, c - a), axis=1) > 1e-10; ix = ix[ok]
        used, inv = np.unique(ix, return_inverse=True); inv = inv.reshape(-1, 3); P.append(p[used]); N.append(n[used]); U.append(uv[used]); W.append(u2[used] if u2 is not None else uv[used] * 0); R.append(wr[used]); I.append(inv + k); S += [si] * len(inv); k += len(used)
    P, N, U, W, I, R = map(np.concatenate, (P, N, U, W, I, R)); me.from_pydata(P.tolist(), [], I.tolist()); me.polygons.foreach_set('material_index', np.array(S, np.int32)); me.polygons.foreach_set('use_smooth', np.ones(len(me.polygons), bool))
    li = np.empty(len(me.loops), np.int32); me.loops.foreach_get('vertex_index', li); me.uv_layers.new(name='UV0').data.foreach_set('uv', U[li].astype(np.float32).ravel()); me.uv_layers.new(name='Lightmap').data.foreach_set('uv', W[li].astype(np.float32).ravel())
    c = np.ones((len(li), 4), np.float32); c[:, :3] = R[li][:, None]; me.color_attributes.new('Wear', 'BYTE_COLOR', 'CORNER').data.foreach_set('color', c.ravel())
    ln = N[li]; ln /= np.maximum(np.linalg.norm(ln, axis=1, keepdims=True), 1e-6); me.normals_split_custom_set(ln.tolist()); o = bpy.data.objects.new(name, me); bpy.context.collection.objects.link(o); return o
def save(path, objs):
    for o in bpy.data.objects: o.select_set(o in objs)
    bpy.context.view_layer.objects.active = objs[0]
    bpy.ops.export_scene.fbx(filepath=path, use_selection=True, object_types={'MESH'}, mesh_smooth_type='OFF', use_tspace=False, add_leaf_bones=False, bake_anim=False, path_mode='STRIP', use_custom_props=False, colors_type='LINEAR')
G = {}
for m in L['meshes']:
    key = f"{m['zone']}/{m['mat']}"; k = key; i = 2
    while k in G: k = f'{key}#{i}'; i += 1
    G[k] = (m, list(geo(m)))
# Doors: take each leaf, its handle and its kick plate out of the welded meshes and put the origin on the hinge, x along the leaf.
doors = []
for d in T['doors']:
    an = math.radians(d['as']); co, si = math.cos(an), math.sin(an); fw, fh = d.get('fit') or (d['w'], d['h']); ku, kh = fw / d['w'], fh / d['h']; parts = []; v0, v1 = 9, -9
    for key in [k for k in G if k.split('#')[0] in [f"{d['zone']}/{x}" for x in ('door', 'steel', 'bright')]]:
        part = key.split('/')[1].split('#')[0]; m, g = G[key]; p, n, uv, u2, ix, wr = g; dx, dy = p[:, 0] - d['x'], p[:, 1] - d['y']; u = dx * co + dy * si; v = -dx * si + dy * co; h = p[:, 2]
        mine = (u > -0.03) & (u < d['w'] + 0.03) & (np.abs(v) < 0.12) & (h < d['h'] + 0.03); t = mine[ix].all(1)
        if not t.any(): continue
        q = np.stack([u * ku, v, h * kh], 1); r = np.stack([n[:, 0] * co + n[:, 1] * si, -n[:, 0] * si + n[:, 1] * co, n[:, 2]], 1); parts.append((part, q, r, uv, None, ix[t], wr)); g[4] = ix[~t]
        if part == 'door': s = v[np.unique(ix[t])]; v0, v1 = min(v0, s.min()), max(v1, s.max())
    o = add('SM_Door_' + d['zone'], parts); save(OUT + f"level/SM_Door_{d['zone']}.fbx", [o]); o.hide_render = True
    # Opening side: from shut to where it stood open in the level.
    was = (d['as'] - d['shut'] + 540) % 360 - 180; hx, hy = d.get('to') or (d['x'], d['y'])
    doors.append({'mesh': o.name, 'zone': d['zone'], 'hinge': [round(hx, 4), round(hy, 4)], 'shut_deg': d['shut'], 'open_deg': round(was, 2), 'w': fw, 'h': fh, 'thick': round(float(v1 - v0), 4), 'mid': round(float(v0 + v1) / 2, 4), 'frame': d.get('frame')}); o['door'] = 1
walls = []; info = []
def put(nm, z, mt, kind, lm, geo):
    o = add(nm, [(mt, *geo)]); walls.append(o); info.append({'mesh': o.name, 'zone': z, 'mat': mt, 'kind': kind, 'lm': lm, 'tris': len(o.data.polygons)})
def boxes_of(bars, place):
    """Plain bars given as (u0, u1, h0, h1, v0, v1), set down by place(u, v, h)."""
    P, N, U, I = [], [], [], []
    for u0, u1, h0, h1, v0, v1 in bars:
        for ax in range(3):
            for sg in (-1, 1):
                a, b = [k for k in range(3) if k != ax]; lo, hi = np.array([u0, v0, h0]), np.array([u1, v1, h1]); q = []
                for x, y in ((0, 0), (1, 0), (1, 1), (0, 1)): v = np.zeros(3); v[ax] = (hi if sg > 0 else lo)[ax]; v[a] = (hi if x else lo)[a]; v[b] = (hi if y else lo)[b]; q.append(v)
                nr = np.zeros(3); nr[ax] = sg; k = len(P)
                if np.dot(np.cross(q[1] - q[0], q[2] - q[0]), nr) < 0: q = q[::-1]
                for v in q: P.append(place(*v)); N.append(np.subtract(place(*(v + nr)), place(*v))); U.append((v[b if ax == 0 else 0] / 1.2, v[b if ax == 0 else (2 if ax == 1 else 1)] / 1.2))
                I += [(k, k + 1, k + 2), (k, k + 2, k + 3)]
    return np.array(P), np.array(N), np.array(U), None, np.array(I), np.full(len(P), 0.40)
import sys; sys.path.insert(0, H); import windows
for key, (m, g) in G.items():  # windows.py: rolled steel instead of plain sticks
    if key.split('/')[1].split('#')[0] == 'frame': new, k = windows.better(g, L['rooms'], boxes_of); G[key] = (m, new); print(key, k, 'windows,', len(g[4]), '->', len(new[4]), 'triangles')
for key, (m, g) in G.items():
    p, n, uv, u2, ix, wr = g
    if not len(ix): continue
    z, mt = key.split('/'); nm = f'SM_{z}_{mt}'.replace('#', '_'); mt = mt.split('#')[0]
    if m['k'] == 'lm':
        for (i, j), c in cut(p, n, uv, u2, ix): put(f'{nm}_{i}_{j}'.replace('-', 'm'), z, mt, m['k'], m.get('lm'), (*c, np.zeros(len(c[0]))))
    else:  # dressing: whole pieces, sorted by where they stand
        mid = np.floor(p[ix].mean(1)[:, :2] / 8).astype(int); cells = np.unique(mid, axis=0) if m['k'] != 'ext' and np.ptp(p[ix][:, :, :2], axis=(0, 1)).max() > 12 else None
        for c in ([None] if cells is None else cells): put(nm if c is None else f'{nm}_{c[0]}_{c[1]}'.replace('-', 'm'), z, mt, m['k'], None, (p, n, uv, None, ix if c is None else ix[(mid == c).all(1)], wr))
for d in doors:  # doors.js, frame(): the steel round two of the doors
    if not d['frame']: continue
    lo, hi, top = d['frame']; C = math.radians(d['shut_deg']); S_ = math.copysign(1, d['open_deg']); H_ = d['h'] + 0.008; W_ = d['w']; bars = [(lo - 0.02, -0.004, 0, H_ + 0.055, -0.115, 0.014), (W_ + 0.004, hi + 0.02, 0, H_ + 0.055, -0.115, 0.014), (-0.004, W_ + 0.004, H_, H_ + 0.055, -0.115, 0.014)] + ([(lo - 0.02, hi + 0.02, H_ + 0.05, top + 0.02, -0.075, -0.045)] if top - H_ > 0.06 else [])
    bars = [(a, b, c, e, *sorted((f * S_, g_ * S_))) for a, b, c, e, f, g_ in bars]; hx, hy = d['hinge']; put('SM_Frame_' + d['zone'], d['zone'], 'steel', 'vl', None, boxes_of(bars, lambda u, v, h: (hx + math.cos(C) * u - math.sin(C) * v, hy + math.sin(C) * u + math.cos(C) * v, h)))
for i, (x0, y0, x1, y1) in enumerate(T['sills']):  # world.js, sills(): a worn plate in every doorway
    if x1 - x0 > y1 - y0: x0 -= .5; x1 += .5
    else: y0 -= .5; y1 += .5
    al = x1 - x0 > y1 - y0; Ln = max(x1 - x0, y1 - y0); u = (np.array([[0, 0], [1, 0], [1, 1], [0, 1]], float) if al else np.array([[0, 0], [0, 1], [1, 1], [1, 0]], float)) * [Ln * 0.9, 1]
    put(f'SM_Sill_{i}', next((z for z, r in L['rooms'].items() if r[0] <= (x0 + x1) / 2 <= r[2] and r[1] <= (y0 + y1) / 2 <= r[3]), 'hall'), 'sill', 'vl', None, (np.array([[x0, y0, .003], [x1, y0, .003], [x1, y1, .003], [x0, y1, .003]]), np.tile([0., 0, 1], (4, 1)), u, None, np.array([[0, 1, 2], [0, 2, 3]]), np.zeros(4)))
# The light of the web game, for "baked light" in Unreal: ambient cubes on a grid, in the order +x -x up down -north +north of the web (x, y, z)
pb = L['probes']; q = np.frombuffer(B, '<f4', pb['nx'] * pb['ny'] * 18, pb['off']).reshape(-1, 6, 3)[:, [0, 1, 4, 5, 3, 2]]; q.astype('<f4').tofile(OUT + 'data/probes.bin')
try: from PIL import Image
except ImportError: Image = None; print('no Pillow in this Python: the pictures of the building stay as they are')
if Image:
  for a, b in (('lm_hall', 'T_LM_hall'), ('lm_rest', 'T_LM_rest'), ('sky', 'T_Sky')): Image.open(WEB + a + '.webp').convert('RGB').save(OUT + f'level/{b}.jpg', quality=96, subsampling=0)
  for a, b in (('floormask', 'T_FloorMask'), ('floorpaint', 'T_FloorPaint'), ('signs', 'T_Signs')): Image.open(WEB + a + '.webp').save(OUT + f'level/{b}.png', optimize=True)
save(OUT + 'level/Level.fbx', walls); save(OUT + 'level/Frames.fbx', [o for o, i in zip(walls, info) if i['mat'] == 'frame'])  # the second one on its own, so that new windows do not need the whole building brought in again
# Layout: Blender metres (x, y, z up). Unreal: (x, -y, z) * 100, yaw turns the other way.
nav = L['nav']; props = [{'n': p['n'], 'p': [p['p'][0], -p['p'][2], p['p'][1]], 'yaw': p['r'], 'tilt': p['t'], 's': p['s'], 'zone': p['zone'], 'loose': p['n'] in T['loose']} for p in L['props']]
boxes = [({'c': [(c[0] + c[3]) / 2, (c[1] + c[4]) / 2], 'h': [(c[3] - c[0]) / 2, (c[4] - c[1]) / 2], 'a': 0, 'z': [c[2], c[5]]} if c[-1] == 0 and len(c) == 7 else {'c': c[:2], 'h': c[2:4], 'a': math.degrees(c[4]), 'z': c[5:7]}) for c in L['colliders']]
sun = L['sun']; json.dump({'note': 'metres, z up, right handed. Unreal = (x, -y, z) * 100, yaw = -yaw', 'meshes': info, 'props': props, 'lamps': L['lamps'], 'to_sun': [sun[0], -sun[2], sun[1]], 'sky': L['sky'], 'doors': doors, 'rooms': L['rooms'], 'boxes': boxes, 'nav': nav, 'mask': L['mask'], 'probes': {k: pb[k] for k in ('x0', 'y0', 'dx', 'dy', 'nx', 'ny')}, 'spawn': T['spawn'], 'sites': [{'k': s['k'], 'p': [s['p'][0], -s['p'][2]], 'place': s['place']} for s in T['sites']]}, open(OUT + 'data/layout.json', 'w'), indent=0)
print('meshes', len(walls), 'doors', len(doors), 'tris', sum(i['tris'] for i in info), 'props', len(props), 'boxes', len(boxes)); bpy.ops.wm.save_as_mainfile(filepath=os.environ.get('BLEND', '/tmp/level_ue.blend'))
