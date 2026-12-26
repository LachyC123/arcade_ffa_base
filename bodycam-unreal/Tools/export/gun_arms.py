"""The pistol in separate moving parts, and your own arms. Run with Blender's Python: python gun_arms.py <service_pistol.gltf>"""
import bpy, sys, os, json
from mathutils import Matrix
from PIL import Image
import numpy as np
H = os.path.dirname(os.path.abspath(__file__)); OUT = os.path.join(H, '../../Import/gun/'); WEB = os.path.join(H, '../../../bodycam/assets/'); sys.path.insert(0, H); from person import with_root, scene_cm, save_skeletal
bpy.ops.wm.read_factory_settings(use_empty=True); bpy.ops.import_scene.gltf(filepath=sys.argv[-1]); bpy.context.view_layer.update()
pick = {'Body': 'pistol_a', 'Slide': 'slide_a', 'Hammer': 'hammer_a', 'Trigger': 'trigger_a', 'Mag': 'magazine_loaded', 'Round': 'bullet'}; info = {}; keep = []
print([o.name for o in bpy.data.objects])
for k, n in pick.items():
    o = next((o for o in bpy.data.objects if o.name == 'service_pistol_' + n), None)
    if o is None: print('missing', n); continue
    ms = [m for m in [o, *o.children_recursive] if m.type == 'MESH']; home = o.matrix_world.translation.copy(); inv = Matrix.Translation(-home); bpy.ops.object.select_all(action='DESELECT'); new = []
    for m in ms: c = m.copy(); c.data = m.data.copy(); bpy.context.collection.objects.link(c); c.parent = None; c.data.transform(inv @ m.matrix_world); c.matrix_world = Matrix.Identity(4); c.select_set(True); new.append(c)
    bpy.context.view_layer.objects.active = new[0]
    if len(new) > 1: bpy.ops.object.join()
    c = bpy.context.view_layer.objects.active; c.name = 'SM_Pistol_' + k; c.data.name = c.name
    for s in c.data.materials: s.name = 'M_Pistol'
    bpy.ops.object.select_all(action='DESELECT'); c.select_set(True); bpy.ops.export_scene.fbx(filepath=OUT + c.name + '.fbx', use_selection=True, object_types={'MESH'}, mesh_smooth_type='FACE', add_leaf_bones=False, bake_anim=False, path_mode='STRIP')
    if k == 'Mag': home.x += 0.1
    b = [c.data.vertices[0].co] + [v.co for v in c.data.vertices]; info[k] = {'home_cm': [round(home.x * 100, 3), round(-home.y * 100, 3), round(home.z * 100, 3)], 'min_cm': [round(min(v[i] for v in b) * 100, 2) for i in range(3)], 'max_cm': [round(max(v[i] for v in b) * 100, 2) for i in range(3)], 'tris': sum(len(p.vertices) - 2 for p in c.data.polygons)}
json.dump({'note': 'Unreal gun space, cm: +X muzzle, +Y right, +Z up. home = where the part sits on the gun', 'muzzle_cm': [17.2, 0, 6.65], 'eject_cm': [2.0, -0.6, 7.8], 'parts': info}, open(OUT + 'pistol.json', 'w'), indent=1); print(info)
bpy.ops.wm.read_factory_settings(use_empty=True); bpy.ops.import_scene.gltf(filepath=WEB + 'chars/arms.glb'); arm = next(o for o in bpy.data.objects if o.type == 'ARMATURE'); ms = [o for o in bpy.data.objects if o.type == 'MESH' and any(m.type == 'ARMATURE' for m in o.modifiers)]
for i in bpy.data.images: print('image', i.name, tuple(i.size))
for m in ms:
    for s in m.data.materials:
        for n in s.node_tree.nodes:
            if n.type != 'TEX_IMAGE' or not n.image: continue
            to = [l.to_node.type + ':' + l.to_socket.name for l in n.outputs[0].links]; kind = 'N' if any('NORMAL_MAP' in t for t in to) else 'D' if any('Base Color' in t or t.startswith('MIX') for t in to) else 'ORM'; w, h = n.image.size; px = (np.array(n.image.pixels[:]).reshape(h, w, -1)[::-1, :, :3] * 255 + .5).clip(0, 255).astype(np.uint8)
            if kind == 'N': px[..., 1] = 255 - px[..., 1]
            Image.fromarray(px).save(OUT + f"T_Arms_{s.name.split('.')[0]}_{kind}.jpg", quality=95, subsampling=0); print(s.name, kind, to)
        s.name = 'M_Arms_' + s.name.split('.')[0]
aw = arm.matrix_world.copy()
for m in ms: mw = m.matrix_world.copy(); m.parent = None; m.data.transform(mw); m.matrix_world = Matrix.Identity(4)
arm.parent = None; arm.data.transform(aw); arm.matrix_world = Matrix.Identity(4)
for m in ms: m.parent = arm
# A jacket sleeve on a grown man is about 12 cm across the thick of the forearm: let the cloth out around its own middle, the way player.js does when it loads (fill).
SLEEVE = [(0, 1.10), (.55, 1.13), (.85, 1.20), (1.0, 1.24), (1.28, 1.30), (1.55, 1.28), (1.8, 1.21), (1.94, 1.17), (2.1, 1.14)]; WRIST = [(0, 1.16), (1.7, 1.16), (1.96, 1.15), (2.13, 1)]
def fill(me, girth, N=30):
    P = np.array([v.co[:] for v in me.vertices]); nrm = [tuple(c.vector) for c in me.corner_normals]; B = arm.data.bones; line = {k: [np.array(B[f'{k}_{n}'].head_local[:]) for n in ('UpperArm', 'Forearm', 'Hand')] for k in 'RL'}; right = P[:, 0] * line['R'][1][0] > 0; out = P.copy()
    for k in 'RL':
        ix = np.where(right if k == 'R' else ~right)[0]; A, F, H = line[k]; p = P[ix]; a = (p - A) @ (F - A) / ((F - A) @ (F - A)); b = (p - F) @ (H - F) / ((H - F) @ (H - F)); s = np.clip(np.where((a < 1) & (b < 0), a, np.where((a >= 1) & (b <= 0), 1, 1 + b)), 0, 2.2); slot = np.minimum(N - 1, np.floor(s / 2.2 * N).astype(int)); m = []
        for i in range(N):
            t = (i + .5) / N * 2.2; q = A + (F - A) * t if t < 1 else F + (H - F) * (t - 1); d = (F - A) if t < 1 else (H - F); d = d / np.linalg.norm(d); g = p[slot == i]
            if len(g): c = (g.min(0) + g.max(0)) / 2 - q; q = q + c - d * (c @ d)
            m.append(q)
        m = np.array([(m[i] + m[max(0, i - 1)] + m[min(N - 1, i + 1)]) / 3 for i in range(N)])
        for j, v, t in zip(ix, p, s):
            d = (F - A) if t < 1 else (H - F); d = d / np.linalg.norm(d); g = 1
            while g < len(girth) - 1 and girth[g][0] < t: g += 1
            (t0, g0), (t1, g1) = girth[g - 1], girth[g]; u = min(1, max(0, (t - t0) / (t1 - t0))); w = g0 + (g1 - g0) * u * u * (3 - 2 * u) - 1; e = min(max(t / 2.2 * N - .5, 0), N - 1.001); i = int(e); r = v - (m[i] + (m[i + 1] - m[i]) * (e - i)); out[j] = v + (r - d * (r @ d)) * w
    me.vertices.foreach_set('co', out.ravel()); me.update(); me.normals_split_custom_set(nrm); return np.abs(out - P).max()
for m in ms: print('let out', m.name, [s.name for s in m.data.materials], round(float(fill(m.data, SLEEVE if any('sleeve' in s.name for s in m.data.materials) else WRIST)) * 1000, 1), 'mm; colours', [(c.name, c.data_type, c.domain) for c in m.data.color_attributes])
with_root(arm); scene_cm([arm, *ms])
for i, m in enumerate(ms): m.name = 'SK_Arms_' + str(i)
save_skeletal(OUT + 'SK_Arms.fbx', [arm, *ms]); print('arms', [(m.name, len(m.data.polygons)) for m in ms], 'bones', len(arm.data.bones))

# The light under the barrel, from the same simple shapes the web game builds it from. Gun space: x forward, -y right, z up.
bpy.ops.wm.read_factory_settings(use_empty=True); from math import pi; parts = []; met, lens = bpy.data.materials.new('M_LightBody'), bpy.data.materials.new('M_LightLens')
def add(kind, at, mat, **k):
    getattr(bpy.ops.mesh, 'primitive_' + kind + '_add')(location=at, **k); o = bpy.context.object; o.data.materials.append(mat); parts.append(o); return o
add('cylinder', (.128, 0, .0245), met, radius=.0125, depth=.042, vertices=24, rotation=(0, pi / 2, 0)); add('cone', (.156, 0, .0245), met, radius1=.014, radius2=.0155, depth=.017, vertices=24, rotation=(0, pi / 2, 0))
for at, size in (((.122, 0, .0405), (.052, .019, .009)), ((.101, 0, .027), (.014, .027, .013))): add('cube', at, met, size=1).scale = size
add('circle', (.1652, 0, .0245), lens, radius=.0135, vertices=24, fill_type='NGON', rotation=(0, pi / 2, 0))
bpy.ops.object.select_all(action='SELECT'); bpy.context.view_layer.objects.active = parts[0]; bpy.ops.object.transform_apply(location=True, rotation=True, scale=True); bpy.ops.object.join(); o = bpy.context.object; o.name = o.data.name = 'SM_WeaponLight'; bpy.ops.object.shade_smooth_by_angle(angle=.7)
bpy.ops.export_scene.fbx(filepath=OUT + 'SM_WeaponLight.fbx', use_selection=True, object_types={'MESH'}, mesh_smooth_type='FACE', add_leaf_bones=False, bake_anim=False, path_mode='STRIP'); print('light', o.dimensions[:])
