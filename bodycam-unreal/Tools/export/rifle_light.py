"""The weapon light on the rifle: there is no rail, so two bands of cloth tape hold it to the left of the fore-end, right behind the end of the wood.
Run with Blender's Python after rifle.py and gun_arms.py: python rifle_light.py      Writes SM_Rifle_Light.fbx and its line in rifle.json. Gun space: +X muzzle, -Y right, +Z up."""
import bpy, bmesh, json, math, os, random
from mathutils import Matrix, Vector
H = os.path.dirname(os.path.abspath(__file__)); GUN = os.path.normpath(os.path.join(H, '../../Import/gun')); random.seed(5)
LENS = Vector((.826, .0316, .0835)) # the middle of its glass; Core/HwRifle.h LAMP says the same as (x, z, -y)
bpy.ops.wm.read_factory_settings(use_empty=True)
def load(n):
    have = set(bpy.data.objects); bpy.ops.import_scene.fbx(filepath=f'{GUN}/{n}.fbx'); o = (set(bpy.data.objects) - have).pop(); o.data.transform(o.matrix_world); o.matrix_world = Matrix(); return o
wood, light = load('SM_Rifle_Body'), load('SM_WeaponLight')
light.data.transform(Matrix.Translation(LENS) @ Matrix.Rotation(math.pi / 2, 4, 'X') @ Matrix.Translation((-.1652, 0, -.0245))) # its foot, made for the rail over it, now lies against the wood
def cut(o, x):
    """Where a plane across the gun meets the edges of a mesh: (y, z)."""
    V = o.data.vertices; out = []
    for e in o.data.edges:
        a, b = V[e.vertices[0]].co, V[e.vertices[1]].co
        if (a.x - x) * (b.x - x) < 0: out.append((a.lerp(b, (x - a.x) / (b.x - a.x)))[1:])
    return out
def hull(P):
    P = sorted(set((round(a, 6), round(b, 6)) for a, b in P)); turn = lambda o, a, b: (a[0] - o[0]) * (b[1] - o[1]) - (a[1] - o[1]) * (b[0] - o[0]); L = []
    for Q in (P, P[::-1]):
        h = []
        for p in Q:
            while len(h) > 1 and turn(h[-2], h[-1], p) <= 0: h.pop()
            h.append(p)
        L += h[:-1]
    return [Vector(p) for p in L]
def ring(P, n):
    """n points at even distances round an outline, starting on the right."""
    k = max(range(len(P)), key=lambda i: -P[i].x); P = P[k:] + P[:k]; d = [0.0]
    for i in range(len(P)): d.append(d[-1] + (P[(i + 1) % len(P)] - P[i]).length)
    out = []
    for j in range(n):
        s = d[-1] * j / n; i = max(i for i in range(len(P)) if d[i] <= s); out.append(P[i].lerp(P[(i + 1) % len(P)], (s - d[i]) / max(1e-9, d[i + 1] - d[i])))
    return out, d[-1]
# Tape pulled tight goes straight from the one to the other. Three turns, none exactly over the last, and a torn end.
tape = bpy.data.materials.new('M_RifleTape'); bm = bmesh.new(); uv = bm.loops.layers.uv.new('UVMap'); N, W = 72, 6
for x0 in (.771, .803):
    for turn, (off, wide) in enumerate(((0, .019), (.0022, .019), (-.0016, .0185))):
        rows = []; a, b = x0 + off - wide / 2, x0 + off + wide / 2; up = .00035 + .00032 * turn; last = N if turn < 2 else int(N * .72)
        for w in range(W + 1):
            x = a + (b - a) * w / W; P, long = ring(hull(cut(wood, x) + cut(light, x)), N); mid = sum(P, Vector((0, 0))) / N; row = []
            for j in range(last + (turn == 2)):
                p = P[j % N]; q = (P[(j + 1) % N] - P[j - 1]).normalized(); n = Vector((q.y, -q.x)); n = n if n.dot(p - mid) > 0 else -n; crease = .00022 * math.sin(j * .9 + turn * 2 + w * .5) * math.sin(j * .23 + turn) + random.uniform(-.00005, .00005); torn = random.uniform(-.0012, .0012) if turn == 2 and j == last else 0; edge = -.00025 if w in (0, W) else 0
                p = p + n * (up + max(0, crease) + edge) + q * torn; row.append(bm.verts.new((x + .0004 * math.sin(j * .31 + turn * 1.7), p.x, p.y)))
            rows.append(row)
        for w in range(W):
            m = len(rows[0]); 
            for j in range(m if turn < 2 else m - 1):
                k = (j + 1) % m; f = bm.faces.new((rows[w][j], rows[w][k], rows[w + 1][k], rows[w + 1][j])); f.smooth = True
                for l, (u, v) in zip(f.loops, ((j, w), (j + 1, w), (j + 1, w + 1), (j, w + 1))): l[uv].uv = (u / N * long / .1, (w0 := v / W) * wide / .1)
bm.normal_update()
for f in bm.faces: # outwards, away from the middle of the bundle
    c = f.calc_center_median()
    if f.normal.dot(c - Vector((c.x, .012, .0835))) < 0: f.normal_flip()
me = bpy.data.meshes.new('tape'); bm.to_mesh(me); me.materials.append(tape); band = bpy.data.objects.new('tape', me); bpy.context.collection.objects.link(band)
if not light.data.uv_layers: light.data.uv_layers.new(name='UVMap')
light.data.uv_layers.active.name = 'UVMap'
bpy.ops.object.select_all(action='DESELECT'); light.select_set(True); band.select_set(True); bpy.context.view_layer.objects.active = light; bpy.ops.object.join(); light.name = light.data.name = 'SM_Rifle_Light'
bpy.ops.export_scene.fbx(filepath=f'{GUN}/SM_Rifle_Light.fbx', use_selection=True, object_types={'MESH'}, mesh_smooth_type='FACE', add_leaf_bones=False, bake_anim=False, path_mode='STRIP')
J = json.load(open(f'{GUN}/rifle.json')); b = [v.co * 100 for v in light.data.vertices]; J['parts']['Light'] = {'home_cm': [0.0, 0.0, 0.0], 'min_cm': [round(min(v[i] for v in b), 2) for i in range(3)], 'max_cm': [round(max(v[i] for v in b), 2) for i in range(3)], 'tris': sum(len(p.vertices) - 2 for p in light.data.polygons)}
json.dump(J, open(f'{GUN}/rifle.json', 'w'), indent=1); print('Light', J['parts']['Light'], [m.name for m in light.data.materials])
