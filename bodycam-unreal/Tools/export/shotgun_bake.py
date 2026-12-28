"""Second step of the shotgun: unwraps it, writes its parts as .fbx and measures what the paint needs to know (where each point is, how it lies, how deep in a corner, how near an edge).
Run with Blender's Python: python shotgun_bake.py <work folder> [size of the picture, 4096]      Then: python3 shotgun_paint.py <work folder> <folder with the walnut>"""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); WORK, RES = sys.argv[1], int(sys.argv[2]) if len(sys.argv) > 2 else 4096; sys.argv = sys.argv[:1]
from shotgun import *
import numpy as np
from bpy_extras.mesh_utils import mesh_linked_uv_islands
os.makedirs(WORK, exist_ok=True); PARTS = ['Body', 'Pump', 'Bolt', 'Lifter', 'Trigger', 'Shell', 'Hull', 'Wad']; OB = [bpy.data.objects[n] for n in PARTS]; KINDS = ['steel', 'bright', 'wood', 'rubber', 'alloy', 'plastic', 'brass', 'red', 'white', 'dark', 'orange']; bpy.context.preferences.filepaths.use_scripts_auto_execute = False
# ---- one picture for all of it; what is seen from close by gets more of it
bpy.ops.object.select_all(action='DESELECT')
for o in OB:
    o.select_set(True)
    for l in list(o.data.uv_layers): o.data.uv_layers.remove(l)
    o.data.uv_layers.new(name='UVMap')
bpy.context.view_layer.objects.active = OB[0]; bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.select_all(action='SELECT'); bpy.ops.uv.smart_project(angle_limit=math.radians(58), island_margin=0, area_weight=0, correct_aspect=False, scale_to_bounds=False); bpy.ops.uv.select_all(action='SELECT'); bpy.ops.uv.average_islands_scale(); bpy.ops.object.mode_set(mode='OBJECT')
MORE = {'Shell': 1.45, 'Hull': 1.0, 'Wad': .55, 'Bolt': 1.1, 'Lifter': .7}
for o in OB:
    k = MORE.get(o.name, 1); uv = np.empty(len(o.data.loops) * 2, np.float32); L = o.data.uv_layers[0].data; L.foreach_get('uv', uv); uv = uv.reshape(-1, 2) * k; P = o.data.polygons
    for isl in mesh_linked_uv_islands(o.data): # nobody looks into the milled-out inside for long
        if sum(P[f].area for f in isl if o.data.materials[P[f].material_index].name == 'dark') > .6 * sum(P[f].area for f in isl):
            for f in isl: r = P[f].loop_indices; uv[r.start:r.stop] *= .40
    L.foreach_set('uv', uv.ravel())
bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.select_all(action='SELECT'); bpy.ops.uv.select_all(action='SELECT'); bpy.ops.uv.pack_islands(udim_source='CLOSEST_UDIM', rotate=True, rotate_method='ANY', scale=True, margin_method='FRACTION', margin=5 / RES, shape_method='CONCAVE'); bpy.ops.object.mode_set(mode='OBJECT')
A = area = 0
for o in OB:
    uv = np.empty(len(o.data.loops) * 2, np.float32); o.data.uv_layers[0].data.foreach_get('uv', uv); uv = uv.reshape(-1, 2); o.data.calc_loop_triangles(); T = np.array([t.loops for t in o.data.loop_triangles]); V = np.array([v.co for v in o.data.vertices]); I = np.array([t.vertices for t in o.data.loop_triangles]); a, b, c = (uv[T[:, i]] for i in range(3)); au = np.abs(np.cross(np.append(b - a, 0 * a[:, :1], 1), np.append(c - a, 0 * a[:, :1], 1))[:, 2]).sum() / 2; p, q, r = (V[I[:, i]] for i in range(3)); as_ = np.linalg.norm(np.cross(q - p, r - p), axis=1).sum() / 2; print('%-8s %6.0f cm2, %.0f dots a centimetre, uv %.2f..%.2f' % (o.name, as_, RES * math.sqrt(au / as_), uv.min(), uv.max())); A += au
print('picture used: %.0f %%' % (A * 100))
# ---- measurements
SC.render.engine = 'CYCLES'; SC.cycles.device = 'CPU'; SC.cycles.use_denoising = False; SC.render.bake.margin = 0; SC.render.bake.use_clear = False; SC.render.threads_mode = 'FIXED'; SC.render.threads = 4
def bake(name, build, samples, normal=False):
    img = bpy.data.images.new(name, RES, RES, alpha=True, float_buffer=True); img.colorspace_settings.name = 'Non-Color'; img.generated_color = (0, 0, 0, 0); SC.cycles.samples = samples
    for i, k in enumerate(KINDS):
        m = MATS[k]; m.use_nodes = True; T = m.node_tree; T.nodes.clear(); out = T.nodes.new('ShaderNodeOutputMaterial'); s = build(T, i); T.links.new(s, out.inputs[0]); t = T.nodes.new('ShaderNodeTexImage'); t.image = img; T.nodes.active = t
    for o in OB:
        for p in bpy.data.objects: p.hide_render = p is not o
        bpy.ops.object.select_all(action='DESELECT'); o.select_set(True); bpy.context.view_layer.objects.active = o; bpy.ops.object.bake(type='NORMAL' if normal else 'EMIT', **({'normal_space': 'TANGENT'} if normal else {}))
    a = np.empty(RES * RES * 4, np.float32); img.pixels.foreach_get(a); a = a.reshape(RES, RES, 4)[::-1]; bpy.data.images.remove(img); print('baked', name, flush=True); return a
def emit(T, sock): e = T.nodes.new('ShaderNodeEmission'); T.links.new(sock, e.inputs[0]); return e.outputs[0]
def geo(what): return lambda T, i: emit(T, T.nodes.new('ShaderNodeNewGeometry').outputs[what])
def ident(T, i): e = T.nodes.new('ShaderNodeEmission'); e.inputs[0].default_value = ((i + 1) / 32, 0, 0, 1); return e.outputs[0]
def ao(dist, inside):
    def f(T, i): n = T.nodes.new('ShaderNodeAmbientOcclusion'); n.samples = 16; n.inside = inside; n.only_local = True; n.inputs['Distance'].default_value = dist; return emit(T, n.outputs['AO'])
    return f
def round_(T, i): b = T.nodes.new('ShaderNodeBevel'); b.samples = 8; b.inputs['Radius'].default_value = .045 if KINDS[i] not in ('wood', 'rubber') else .09; d = T.nodes.new('ShaderNodeBsdfDiffuse'); T.links.new(b.outputs[0], d.inputs['Normal']); return d.outputs[0]
pos = bake('pos', geo('Position'), 1); np.save(f'{WORK}/pos.npy', pos.astype(np.float32)); del pos
np.save(f'{WORK}/way.npy', bake('way', geo('Normal'), 1)[..., :3].astype(np.float16)); np.save(f'{WORK}/kind.npy', np.round(bake('kind', ident, 1)[..., 0] * 32).astype(np.uint8)); np.save(f'{WORK}/deep.npy', bake('deep', ao(2.6, False), 6)[..., 0].astype(np.float16)); np.save(f'{WORK}/edge.npy', bake('edge', ao(.16, True), 6)[..., 0].astype(np.float16)); np.save(f'{WORK}/tan.npy', bake('tan', round_, 10, True)[..., :3].astype(np.float16))
part = np.zeros((RES, RES), np.uint8)
# ---- the parts, in metres, all with the one material
one = bpy.data.materials.new('M_Shotgun')
for o in bpy.data.objects: o.hide_render = False
for n, h in HOME.items():
    o = bpy.data.objects[n]; me = o.data; me.transform(Matrix.Scale(.01, 4) @ Matrix.Translation(-Vector(h)))
    if n != 'Light':
        for p in me.polygons: p.material_index = 0
        me.materials.clear(); me.materials.append(one)
    o.name = me.name = 'SM_Shotgun_' + n; bpy.ops.object.select_all(action='DESELECT'); o.select_set(True); bpy.context.view_layer.objects.active = o; b = [v.co * 100 for v in me.vertices]
    INFO['parts'][n] = {'home_cm': [round(h[0], 3), round(-h[1], 3), round(h[2], 3)], 'min_cm': [round(min(v[i] for v in b), 2) for i in range(3)], 'max_cm': [round(max(v[i] for v in b), 2) for i in range(3)], 'tris': sum(len(p.vertices) - 2 for p in me.polygons)}
    m = o.modifiers.new('t', 'TRIANGULATE'); m.keep_custom_normals = True; bpy.ops.export_scene.fbx(filepath=GUN + o.name + '.fbx', use_selection=True, object_types={'MESH'}, mesh_smooth_type='FACE', use_mesh_modifiers=True, add_leaf_bones=False, bake_anim=False, path_mode='STRIP')
json.dump(INFO, open(GUN + 'shotgun.json', 'w'), indent=1); bpy.ops.wm.save_as_mainfile(filepath=os.path.join(WORK, 'dressed.blend'))
