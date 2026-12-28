# Draws the lines of rifle.cpp: your arms and the rifle or the shotgun as the lens sees them. usage (Blender's Python): python rifle.py <lines.txt> <folder> [width] [samples] [cam|side|left|bolt|rr|rl|rt|rb|ll|lr|lb|lt]
import bpy, json, math, os, struct, sys
import numpy as np
from mathutils import Matrix, Vector
HERE = os.path.dirname(os.path.abspath(__file__)); GUN = os.path.join(HERE, '../../Import/gun/'); src, out = sys.argv[1:3]; WHO = json.loads(open(src).readline()[1:]).get('who', 'arms'); ARMS = os.path.join(HERE, '../../../bodycam/assets/chars/%s.glb' % WHO); W = int(sys.argv[3]) if len(sys.argv) > 3 else 640; N = int(sys.argv[4]) if len(sys.argv) > 4 else 16; VIEW = sys.argv[5] if len(sys.argv) > 5 else 'cam'; os.makedirs(out, exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True); sc = bpy.context.scene; C = Matrix(((1, 0, 0, 0), (0, 0, -1, 0), (0, 1, 0, 0), (0, 0, 0, 1))); D = C.inverted()
def m4(a): return Matrix([[a[c * 4 + r] for c in range(4)] for r in range(4)])
def plain(name, col, rough, metal=0.0):
    m = bpy.data.materials.new(name); m.use_nodes = True; b = next(n for n in m.node_tree.nodes if n.type == 'BSDF_PRINCIPLED'); b.inputs['Base Color'].default_value = (*col, 1); b.inputs['Roughness'].default_value = rough; b.inputs['Metallic'].default_value = metal; return m
MAT = {'M_Rifle': None, 'M_RifleKit': None, 'M_ScopeEye': plain('eye', (.02, .02, .03), .1), 'M_LightBody': plain('lb', (.012, .012, .014), .42, .75), 'M_LightLens': plain('ll', (.02, .02, .03), .15), 'M_RifleTape': plain('tp', (.014, .014, .015), .85), 'M_ScopeGlass': plain('glass', (.03, .02, .05), .05)}
PICS = os.environ.get('RIFLE_PICS')
def dressed(name, base):
    m = plain(name, (.08, .08, .08), .4, 1 if name == 'M_Rifle' else 0)
    if PICS:
        T = m.node_tree; b = next(n for n in T.nodes if n.type == 'BSDF_PRINCIPLED')
        def pic(k, cs):
            i = bpy.data.images.load(os.path.join(PICS, base + k + '_4k.jpg'), check_existing=True); i.colorspace_settings.name = cs; i.scale(1024, 1024); n = T.nodes.new('ShaderNodeTexImage'); n.image = i; return n
        s = T.nodes.new('ShaderNodeSeparateColor'); T.links.new(pic('arm', 'Non-Color').outputs[0], s.inputs[0]); T.links.new(pic('diff', 'sRGB').outputs[0], b.inputs['Base Color']); T.links.new(s.outputs[1], b.inputs['Roughness']); T.links.new(s.outputs[2], b.inputs['Metallic'])
    return m
MAT['M_Rifle'] = dressed('M_Rifle', 'bolt_action_rifle_7_62_'); MAT['M_RifleKit'] = dressed('M_RifleKit', 'bolt_action_rifle_7_62_accesories_')
def load(prefix, js, mats):
    J = json.load(open(GUN + js)); O = {}
    for k, v in J['parts'].items():
        have = set(bpy.data.objects); bpy.ops.import_scene.fbx(filepath=GUN + prefix + k + '.fbx'); o = (set(bpy.data.objects) - have).pop(); o.data.transform(o.matrix_world); o.parent = None; h = v['home_cm']; O[k] = (o, Matrix.Translation(Vector((h[0], h[2], h[1])) / 100))
        for s in o.material_slots: s.material = mats.get(s.material.name.split('.')[0]) or plain(k, (.05, .05, .055), .35, 1)
    return O
def cover(name):
    m = plain(name, (.08, .08, .08), .4); T = m.node_tree; b = next(n for n in T.nodes if n.type == 'BSDF_PRINCIPLED')
    def pic(k, cs):
        i = bpy.data.images.load(GUN + 'T_Shotgun_%s.jpg' % k, check_existing=True); i.colorspace_settings.name = cs; i.scale(2048, 2048); n = T.nodes.new('ShaderNodeTexImage'); n.image = i; return n
    s = T.nodes.new('ShaderNodeSeparateColor'); T.links.new(pic('ARM', 'Non-Color').outputs[0], s.inputs[0]); T.links.new(pic('D', 'sRGB').outputs[0], b.inputs['Base Color']); T.links.new(s.outputs[1], b.inputs['Roughness']); T.links.new(s.outputs[2], b.inputs['Metallic']); return m
R = load('SM_Rifle_', 'rifle.json', MAT); PI = load('SM_Pistol_', 'pistol.json', {}); SG = load('SM_Shotgun_', 'shotgun.json', {'M_Shotgun': cover('M_Shotgun'), 'M_LightBody': MAT['M_LightBody'], 'M_LightLens': MAT['M_LightLens']}); ROW = []
for i in range(6): o = SG['Shell'][0].copy(); sc.collection.objects.link(o); ROW.append(o)
RISE = SG['Shell'][0].copy(); sc.collection.objects.link(RISE)
# the arms, skinned by hand from the bones the game wrote down
b = open(ARMS, 'rb').read(); n = struct.unpack('<I', b[12:16])[0]; G = json.loads(b[20:20 + n]); B = b[20 + n + 8:]
def acc(i):
    a = G['accessors'][i]; v = G['bufferViews'][a['bufferView']]; t = {5121: np.uint8, 5123: np.uint16, 5125: np.uint32, 5126: np.float32, 5120: np.int8, 5122: np.int16}[a['componentType']]; k = {'SCALAR': 1, 'VEC2': 2, 'VEC3': 3, 'VEC4': 4, 'MAT4': 16}[a['type']]; o = v.get('byteOffset', 0) + a.get('byteOffset', 0); st = v.get('byteStride') or 0; z = np.dtype(t).itemsize * k
    raw = np.frombuffer(B, np.uint8, count=(a['count'] - 1) * (st or z) + z, offset=o); x = np.lib.stride_tricks.as_strided(raw, (a['count'], z), (st or z, 1)).copy().view(t).reshape(a['count'], k)
    return x.astype(np.float64) / np.iinfo(t).max if a.get('normalized') else x
SK = G['skins'][0]; JN = [G['nodes'][j]['name'] for j in SK['joints']]; IB = acc(SK['inverseBindMatrices']).reshape(-1, 4, 4).transpose(0, 2, 1).astype(np.float64); skins = []
for m in G['meshes']:
    p = m['primitives'][0]; A = p['attributes']; V = acc(A['POSITION']).astype(np.float64); F = acc(p['indices']).reshape(-1, 3); J = acc(A['JOINTS_0']).astype(int); Wt = acc(A['WEIGHTS_0']).astype(np.float64); Wt /= Wt.sum(1, keepdims=True); me = bpy.data.meshes.new(m['name']); me.from_pydata(V.tolist(), [], F.tolist()); me.shade_smooth(); o = bpy.data.objects.new(m['name'], me); sc.collection.objects.link(o); me.materials.append(plain(m['name'], (.06, .06, .06) if m['name'] == 'glove' else (.10, .13, .09) if WHO == 'arms' else (.16, .18, .22), .8)); skins.append((me, V, J, Wt))
def arms(bones):
    M = np.array([np.array(bones[j]).reshape(4, 4).T for j in JN]) @ IB
    for me, V, J, Wt in skins: H = np.concatenate([V, np.ones((len(V), 1))], 1); P = np.einsum('vk,vkij,vj->vi', Wt, M[J], H)[:, :3]; me.vertices.foreach_set('co', np.stack([P[:, 0], -P[:, 2], P[:, 1]], 1).ravel()); me.update()
CUFFS = []; KNIT = plain('knit', (.045, .045, .046), .9) # the glove's cuff, as in CUFF of HwGun.h
for i in range(4):
    a, b, c = ((.027, .0205, .0245), (.040, .0215, .0225))[i % 2]; bpy.ops.mesh.primitive_uv_sphere_add(segments=32, ring_count=16, radius=1); o = bpy.context.object; o.data.transform(Matrix.Diagonal((a, c, b, 1))); o.data.shade_smooth(); o.data.materials.append(KNIT); CUFFS.append(o)
w = bpy.data.worlds.new('w'); sc.world = w; w.use_nodes = True; bg = w.node_tree.nodes['Background']; bg.inputs[0].default_value = (.62, .68, .75, 1); bg.inputs[1].default_value = .9
su = bpy.data.objects.new('sun', bpy.data.lights.new('sun', 'SUN')); su.data.energy = 3; su.data.angle = .3; su.rotation_euler = (.7, .3, .5); sc.collection.objects.link(su)
cam = bpy.data.objects.new('c', bpy.data.cameras.new('c')); sc.collection.objects.link(cam); sc.camera = cam; cam.data.clip_start = .02; cam.data.sensor_fit = 'VERTICAL'; cam.data.angle = math.radians(80 if WHO == 'arms' else 46)
sc.render.engine = 'CYCLES'; sc.cycles.samples = N; sc.cycles.use_denoising = False; sc.cycles.max_bounces = 3; sc.render.resolution_x = W; sc.render.resolution_y = W * 9 // 16; sc.view_settings.view_transform = 'AgX'; sc.render.use_persistent_data = True
def T(x, y, z): return Matrix.Translation(Vector((x, y, z)))
def put(o, m, on=True): o.hide_render = not on; o.matrix_world = C @ m @ D
for i, line in enumerate(l[1:] for l in open(src) if l.startswith('@')):
    f = json.loads(line); g = m4(f['gun']); arms(f['bones']); long = f['arm'] == 1
    for k, (o, h) in R.items(): put(o, g @ h, long)
    for k, (o, h) in PI.items(): put(o, g @ h, f['arm'] == 0 and k != 'Round')
    for k, o in enumerate(CUFFS): put(o, m4(f['cuff%d' % k]) if 'cuff%d' % k in f else g, 'cuff%d' % k in f)
    gun2 = f['arm'] == 2; back = f.get('pump', 0)
    for k, (o, h) in SG.items(): put(o, g @ h, gun2 and k != 'Wad')
    for o in ROW + [RISE]: o.hide_render = True
    if long:
        put(R['Bolt'][0], g @ m4(f['bolt'])); put(R['Cock'][0], g @ m4(f['tail'])); put(R['Trigger'][0], g @ R['Trigger'][1] @ Matrix.Rotation(-.3 * f['trig'], 4, 'Z')); put(R['Mag'][0], m4(f['heldM']) if f['held'] else g @ R['Mag'][1], bool(f['mag'] or f['held']))
        put(R['Round'][0], g @ T(*f['coming'][:3]) @ Matrix.Rotation(f['coming'][3], 4, 'Z'), bool(f['round'])); put(R['Case'][0], g @ T(*f['spent']), bool(f['brass'] and f['back'] > .05))
    elif gun2:
        put(SG['Pump'][0], g @ T(-.089 * back, 0, 0)); put(SG['Bolt'][0], g @ T(m4(f['claw']).translation.x - .199, 0, 0)); put(SG['Lifter'][0], g @ SG['Lifter'][1] @ Matrix.Rotation(f['ramp'], 4, 'Z')); put(SG['Trigger'][0], g @ SG['Trigger'][1] @ Matrix.Rotation(-.3 * f['strig'], 4, 'Z'))
        for q, o in enumerate(ROW): put(o, g @ T(.0535 + .0242 * q, .0362, -.0311) @ Matrix.Rotation(math.pi / 2, 4, 'Z'), q < f['side'])
        put(SG['Hull'][0], g @ m4(f['claw']), bool(f['hull'])); put(RISE, g @ (m4(f['rise']) if f['riding'] else m4(f['claw'])), bool(f['riding'] or f['live'])); put(SG['Shell'][0], m4(f['heldM']), bool(f['held']))
    elif f['held']: put(PI['Mag'][0], m4(f['heldM']))
    c = m4(f['cam'])
    if VIEW == 'cam': cam.matrix_world = C @ c @ Matrix()
    else:
        # seen from beside the gun, in its own space: what to look at, and from where
        p, off = {'side': ((.05, .02, 0), (0, .25, .85)), 'left': ((.05, .02, 0), (0, .2, -.85)), 'rr': ((-.03, .01, 0), (-.05, .10, .34)), 'rl': ((-.03, .01, 0), (-.05, .10, -.34)), 'rt': ((-.03, .01, 0), (-.20, .32, .02)), 'rb': ((-.02, .0, 0), (.05, -.34, .08)), 'll': ((.20, .01, 0), (.05, .12, -.34)), 'lr': ((.20, .01, 0), (.05, .08, .34)), 'lb': ((.18, .0, 0), (.10, -.34, -.06)), 'lt': ((.20, .01, 0), (-.05, .34, -.06)), 'bolt': ((.05, .07, 0), (-.13, .20, .28)), 'fl': ((.78, .08, -.01), (.02, .06, -.24)), 'ft': ((.78, .08, -.01), (-.05, .24, -.05)), 'ff': ((.78, .08, -.01), (.24, .07, -.10)), 'fb': ((.78, .08, -.01), (.0, -.22, -.08))}[VIEW]
        a3 = C @ (g @ Vector(p)); e3 = C @ (g @ (Vector(p) + Vector(off))); cam.matrix_world = Matrix.Translation(e3) @ (a3 - e3).to_track_quat('-Z', 'Y').to_matrix().to_4x4(); cam.data.angle = math.radians(44)
    sc.render.filepath = os.path.join(out, '%02d_%s_%s.png' % (i, f['name'], VIEW)); bpy.ops.render.render(write_still=True); print('DREW', sc.render.filepath, round(f['t'], 2), f['act'], f['ammo'], f['in'])
