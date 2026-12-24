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
with_root(arm); scene_cm([arm, *ms])
for i, m in enumerate(ms): m.name = 'SK_Arms_' + str(i)
save_skeletal(OUT + 'SK_Arms.fbx', [arm, *ms]); print('arms', [(m.name, len(m.data.polygons)) for m in ms], 'bones', len(arm.data.bones))
