"""Full-detail originals of every prop (Poly Haven, CC0) as FBX for Unreal, standing exactly where the web game's lighter copies stand.
Blender's Python: python props.py <folder with the downloaded glTF models>[:<another>] <part> <parts>   Writes Import/props/SM_<name>.fbx and Import/data/props_<part>.json"""
import bpy, glob, json, os, sys
import numpy as np
H = os.path.dirname(os.path.abspath(__file__)); WEB = os.path.join(H, '../../../bodycam/assets/props/'); OUT = os.path.join(H, '../../Import/'); DIRS = sys.argv[1].split(':'); PART, PARTS = int(sys.argv[2]), int(sys.argv[3])
L = json.load(open(OUT + 'data/layout.json')); T = json.load(open(OUT + 'data/tables.json')); names = list(dict.fromkeys(p['n'] for p in L['props'])); os.makedirs(OUT + 'props', exist_ok=True)
def load(path):
    bpy.ops.wm.read_factory_settings(use_empty=True); bpy.ops.import_scene.gltf(filepath=path); bpy.context.view_layer.update(); return [o for o in bpy.data.objects if o.type == 'MESH' and not o.name.startswith('Icosphere')]  # that ball is only how Blender draws a bone
def box(objs):
    P = []
    for o in objs:
        a = np.empty(len(o.data.vertices) * 3); o.data.vertices.foreach_get('co', a); m = np.array(o.matrix_world); P.append(a.reshape(-1, 3) @ m[:3, :3].T + m[:3, 3])
    P = np.concatenate(P); return P.min(0), P.max(0)
out = {}
for k, n in enumerate(names):
    if k % PARTS != PART: continue
    src = [f for d in DIRS for f in glob.glob(f'{d}/{n}/*.gltf')]
    if not src: print('MISSING', n); continue
    a0, a1 = box(load(WEB + n + '.glb')); objs = load(src[0]); b0, b1 = box(objs); shift = (a0 + a1) / 2 - (b0 + b1) / 2; shift[np.abs(shift) < 0.003] = 0; grow = (a1 - a0) / np.maximum(b1 - b0, 1e-6)
    g = json.load(open(src[0])); img = [i.get('uri') for i in g.get('images', [])]; pic = lambda t: img[g['textures'][t['index']]['source']].split('/')[-1].replace('_1k.', '_{res}.') if t else None; mats = []
    for m in g['materials']:
        p = m.get('pbrMetallicRoughness', {}); x = {'name': m['name'], 'alpha': m.get('alphaMode', 'OPAQUE'), 'two': bool(m.get('doubleSided')), 'glass': 'glass' in m['name'], 'd': pic(p.get('baseColorTexture')), 'n': pic(m.get('normalTexture')), 'arm': pic(p.get('metallicRoughnessTexture')), 'col': p.get('baseColorFactor', [1, 1, 1, 1])}
        if x['name'] not in [y['name'] for y in mats]: mats.append(x)
    # one object, one slot per material, colours and pictures left to Unreal
    for o in objs: o.select_set(True); o.data.transform(o.matrix_world); o.parent = None; o.matrix_world.identity(); o.modifiers.clear()
    for o in [o for o in bpy.data.objects if o not in objs]: bpy.data.objects.remove(o)
    bpy.context.view_layer.objects.active = objs[0]
    if len(objs) > 1: bpy.ops.object.join()
    o = bpy.context.view_layer.objects.active; o.name = o.data.name = 'SM_' + n; o.data.transform(__import__('mathutils').Matrix.Translation(shift.tolist())); o.select_set(True)
    while len(o.data.uv_layers) > 1: o.data.uv_layers.remove(o.data.uv_layers[-1])
    if o.data.color_attributes:
        for c in list(o.data.color_attributes): o.data.color_attributes.remove(c)
    slots = []; me = o.data; first = {}; to = []
    for i, m in enumerate(me.materials):
        b = m.name.split('.')[0]
        if b not in first: first[b] = len(slots); slots.append(b)
        to.append(first[b])
    ix = np.empty(len(me.polygons), np.int32); me.polygons.foreach_get('material_index', ix); me.materials.clear()
    for b in slots: me.materials.append(bpy.data.materials.get('MP_' + b) or bpy.data.materials.new('MP_' + b))
    me.polygons.foreach_set('material_index', np.array(to, np.int32)[ix]); me.update()
    bpy.ops.export_scene.fbx(filepath=f'{OUT}props/SM_{n}.fbx', use_selection=True, object_types={'MESH'}, mesh_smooth_type='OFF', use_tspace=False, add_leaf_bones=False, bake_anim=False, path_mode='STRIP')
    c0, c1 = box([o]); out[n] = {'shift': [round(float(v), 4) for v in shift], 'min': [round(float(v), 3) for v in c0], 'max': [round(float(v), 3) for v in c1], 'tris': sum(len(p.vertices) - 2 for p in me.polygons), 'loose': n in T['loose'], 'count': sum(p['n'] == n for p in L['props']), 'slots': slots, 'mats': [m for m in mats if m['name'] in slots]}
    if abs(grow - 1).max() > 0.03: print('SIZE', n, grow.round(3))
json.dump(out, open(f'{OUT}data/props_{PART}.json', 'w'))
