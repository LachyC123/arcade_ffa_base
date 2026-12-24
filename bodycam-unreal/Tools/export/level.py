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
    return sw(p), sw(nr), uv, u2, ix
mats = {}
def mat(name):
    if name not in mats: mats[name] = bpy.data.materials.new('M_' + name)
    return mats[name]
def add(name, parts):
    """parts: [(material, pos, normal, uv, uv2, triangles)] -> one object"""
    P, N, U, W, I, S = [], [], [], [], [], []; k = 0; me = bpy.data.meshes.new(name)
    for si, (mt, p, n, uv, u2, ix) in enumerate(parts):
        me.materials.append(mat(mt)); a, b, c = p[ix[:, 0]], p[ix[:, 1]], p[ix[:, 2]]; ok = np.linalg.norm(np.cross(b - a, c - a), axis=1) > 1e-10; ix = ix[ok]
        used, inv = np.unique(ix, return_inverse=True); inv = inv.reshape(-1, 3); P.append(p[used]); N.append(n[used]); U.append(uv[used]); W.append(u2[used] if u2 is not None else uv[used] * 0); I.append(inv + k); S += [si] * len(inv); k += len(used)
    P, N, U, W, I = map(np.concatenate, (P, N, U, W, I)); me.from_pydata(P.tolist(), [], I.tolist()); me.polygons.foreach_set('material_index', np.array(S, np.int32)); me.polygons.foreach_set('use_smooth', np.ones(len(me.polygons), bool))
    li = np.empty(len(me.loops), np.int32); me.loops.foreach_get('vertex_index', li); me.uv_layers.new(name='UV0').data.foreach_set('uv', U[li].astype(np.float32).ravel()); me.uv_layers.new(name='Lightmap').data.foreach_set('uv', W[li].astype(np.float32).ravel())
    ln = N[li]; ln /= np.maximum(np.linalg.norm(ln, axis=1, keepdims=True), 1e-6); me.normals_split_custom_set(ln.tolist()); o = bpy.data.objects.new(name, me); bpy.context.collection.objects.link(o); return o
def save(path, objs):
    for o in bpy.data.objects: o.select_set(o in objs)
    bpy.context.view_layer.objects.active = objs[0]
    bpy.ops.export_scene.fbx(filepath=path, use_selection=True, object_types={'MESH'}, mesh_smooth_type='OFF', use_tspace=False, add_leaf_bones=False, bake_anim=False, path_mode='STRIP', use_custom_props=False)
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
        part = key.split('/')[1].split('#')[0]; m, g = G[key]; p, n, uv, u2, ix = g; dx, dy = p[:, 0] - d['x'], p[:, 1] - d['y']; u = dx * co + dy * si; v = -dx * si + dy * co; h = p[:, 2]
        mine = (u > -0.03) & (u < d['w'] + 0.03) & (np.abs(v) < 0.12) & (h < d['h'] + 0.03); t = mine[ix].all(1)
        if not t.any(): continue
        q = np.stack([u * ku, v, h * kh], 1); r = np.stack([n[:, 0] * co + n[:, 1] * si, -n[:, 0] * si + n[:, 1] * co, n[:, 2]], 1); parts.append((part, q, r, uv, None, ix[t])); g[4] = ix[~t]
        if part == 'door': s = v[np.unique(ix[t])]; v0, v1 = min(v0, s.min()), max(v1, s.max())
    o = add('SM_Door_' + d['zone'], parts); save(OUT + f"level/SM_Door_{d['zone']}.fbx", [o]); o.hide_render = True
    # Opening side: from shut to where it stood open in the level.
    was = (d['as'] - d['shut'] + 540) % 360 - 180; hx, hy = d.get('to') or (d['x'], d['y'])
    doors.append({'mesh': o.name, 'zone': d['zone'], 'hinge': [round(hx, 4), round(hy, 4)], 'shut_deg': d['shut'], 'open_deg': round(was, 2), 'w': fw, 'h': fh, 'thick': round(float(v1 - v0), 4), 'mid': round(float(v0 + v1) / 2, 4), 'frame': d.get('frame')}); o['door'] = 1
walls = []; info = []
for key, (m, g) in G.items():
    p, n, uv, u2, ix = g
    if not len(ix): continue
    z, mt = key.split('/'); nm = f'SM_{z}_{mt}'.replace('#', '_'); mt = mt.split('#')[0]; o = add(nm, [(mt, p, n, uv, u2, ix)]); walls.append(o); info.append({'mesh': o.name, 'zone': z, 'mat': mt, 'kind': m['k'], 'tris': len(o.data.polygons)})
save(OUT + 'level/Level.fbx', walls)
# Layout: Blender metres (x, y, z up). Unreal: (x, -y, z) * 100, yaw turns the other way.
nav = L['nav']; props = [{'n': p['n'], 'p': [p['p'][0], -p['p'][2], p['p'][1]], 'yaw': p['r'], 'tilt': p['t'], 's': p['s'], 'zone': p['zone'], 'loose': p['n'] in T['loose']} for p in L['props']]
boxes = [({'c': [(c[0] + c[3]) / 2, (c[1] + c[4]) / 2], 'h': [(c[3] - c[0]) / 2, (c[4] - c[1]) / 2], 'a': 0, 'z': [c[2], c[5]]} if c[-1] == 0 and len(c) == 7 else {'c': c[:2], 'h': c[2:4], 'a': math.degrees(c[4]), 'z': c[5:7]}) for c in L['colliders']]
sun = L['sun']; json.dump({'note': 'metres, z up, right handed. Unreal = (x, -y, z) * 100, yaw = -yaw', 'meshes': info, 'props': props, 'lamps': L['lamps'], 'to_sun': [sun[0], -sun[2], sun[1]], 'sky': L['sky'], 'doors': doors, 'rooms': L['rooms'], 'boxes': boxes, 'nav': nav, 'spawn': T['spawn'], 'sites': [{'k': s['k'], 'p': [s['p'][0], -s['p'][2]], 'place': s['place']} for s in T['sites']]}, open(OUT + 'data/layout.json', 'w'), indent=0)
print('meshes', len(walls), 'doors', len(doors), 'tris', sum(i['tris'] for i in info), 'props', len(props), 'boxes', len(boxes)); bpy.ops.wm.save_as_mainfile(filepath=os.environ.get('BLEND', '/tmp/level_ue.blend'))
