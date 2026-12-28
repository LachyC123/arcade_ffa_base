"""Small things that only exist while a match is on: what is wired to the ammunition box to make it a bomb, a fired case, a chip of concrete.
Blender's Python: python extras.py   Writes Import/extras/SM_*.fbx, drawn in metres with z up. The slots take the names of materials from tables.json."""
import bpy, bmesh, math, os, random
from mathutils import Matrix, Vector
from mathutils.geometry import interpolate_bezier
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../Import/extras/'); os.makedirs(OUT, exist_ok=True); bpy.ops.wm.read_factory_settings(use_empty=True)
def mat(n): return bpy.data.materials.get(n) or bpy.data.materials.new(n)
def obj(name, bm, *slots):
    me = bpy.data.meshes.new(name); bm.to_mesh(me); bm.free(); o = bpy.data.objects.new(name, me); bpy.context.collection.objects.link(o)
    for s in slots: me.materials.append(mat(s))
    if not me.uv_layers: me.uv_layers.new(name='UVMap')
    return o
def block(bm, c, s, slot=0, soft=.0016):
    b = bmesh.new(); bmesh.ops.create_cube(b, size=1, matrix=Matrix.Translation(c) @ Matrix.Diagonal((*s, 1)))
    if soft: bmesh.ops.bevel(b, geom=b.edges[:], offset=soft, segments=2, affect='EDGES', profile=.6)
    for f in b.faces: f.material_index = slot; f.smooth = True
    me = bpy.data.meshes.new('t'); b.to_mesh(me); b.free(); bm.from_mesh(me); bpy.data.meshes.remove(me)
def tube(bm, pts, r, slot, n=8, step=9):
    P = [Vector(p) for p in pts]; path = []
    for i in range(len(P) - 1):  # through every point, smooth (Catmull-Rom as Bezier)
        a, b = P[i], P[i + 1]; ta = (b - P[i - 1]) / 6 if i else (b - a) / 6; tb = (P[i + 2] - a) / 6 if i + 2 < len(P) else (b - a) / 6; path += interpolate_bezier(a, a + ta, b - tb, b, step)[:-1 if i + 2 < len(P) else None]
    side = Vector((1, 0, 0)); rings = []
    for i, p in enumerate(path):
        d = (path[min(i + 1, len(path) - 1)] - path[max(i - 1, 0)]).normalized(); u = (side - d * side.dot(d)).normalized(); v = d.cross(u); side = u; rings.append([bm.verts.new(p + (u * math.cos(k * math.tau / n) + v * math.sin(k * math.tau / n)) * r) for k in range(n)])
    for a, b in zip(rings, rings[1:]):
        for k in range(n): f = bm.faces.new((a[k], a[(k + 1) % n], b[(k + 1) % n], b[k])); f.material_index = slot; f.smooth = True
def lathe(bm, prof, n=24, slot=0):
    rings = [[bm.verts.new((r * math.cos(k * math.tau / n), r * math.sin(k * math.tau / n), z)) for k in range(n)] if r > 1e-5 else [bm.verts.new((0, 0, z))] for r, z in prof]
    for a, b in zip(rings, rings[1:]):
        for k in range(n):
            q = [a[k % len(a)], a[(k + 1) % len(a)], b[(k + 1) % len(b)], b[k % len(b)]]; q = list(dict.fromkeys(q))
            if len(q) > 2: f = bm.faces.new(q); f.material_index = slot; f.smooth = True
def save(o):
    bpy.ops.object.select_all(action='DESELECT'); o.select_set(True); bpy.context.view_layer.objects.active = o; bm = bmesh.new(); bm.from_mesh(o.data); bmesh.ops.recalc_face_normals(bm, faces=bm.faces); bm.to_mesh(o.data); bm.free()
    o.data.set_sharp_from_angle(angle=math.radians(38)); bpy.ops.export_scene.fbx(filepath=OUT + o.name + '.fbx', use_selection=True, object_types={'MESH'}, mesh_smooth_type='FACE', add_leaf_bones=False, bake_anim=False, path_mode='STRIP'); print(o.name, len(o.data.polygons), [round(x, 4) for x in o.dimensions])

# ---- what is wired to the box: a timer with four keys, tape round the box, three wires that go in under the lid. The box is 8.6 x 25.8 x 17.7 cm.
T = .177; bm = bmesh.new(); block(bm, (0, 0, T + .011), (.062, .118, .022)); block(bm, (0, .030, T + .0225), (.044, .036, .002), 1, .0005)
for i in range(4): block(bm, (-.018 + .012 * i, -.008, T + .0235), (.008, .010, .004), 4, .0008)
for y in (-.040, .046): block(bm, (0, y, T * .5 + .0004), (.0885, .019, T + .0022), 5, .0008); block(bm, (0, y, T + .0118), (.0635, .019, .0232), 5, .0012)
for slot, dx in ((2, .020), (3, -.020), (4, .008)): tube(bm, [(dx, -.056, T + .012), (dx * 1.6, -.090, T + .050), (dx * 2.1, -.126, T + .020), (dx * 1.3, -.1335, T - .040), (dx, -.128, T - .062)], .0021, slot)
save(obj('SM_BombTop', bm, 'MP_dark', 'MP_blk', 'MP_red', 'MP_blk', 'MP_yel', 'MP_tape'))
bm = bmesh.new(); bmesh.ops.create_uvsphere(bm, u_segments=12, v_segments=8, radius=.0050, matrix=Matrix.Translation((.022, .052, T + .0245)))
for f in bm.faces: f.smooth = True
save(obj('SM_BombLamp', bm, 'MP_lamp'))
# ---- 9 x 19 mm, fired: open at the mouth, rim and groove, a struck primer. Along x like the gun, the mouth forward.
bm = bmesh.new(); lathe(bm, [(0, .00035), (.0004, .0004), (.0011, .00005), (.0022, 0), (.00228, .0003), (.0024, .0001), (.0046, 0), (.00498, .0004), (.00498, .0012), (.0044, .0016), (.0044, .0024), (.00497, .0032), (.00484, .0186), (.00482, .01915), (.00452, .01915), (.00448, .0040), (.0008, .0036)], 20); bmesh.ops.transform(bm, matrix=Matrix.Rotation(math.pi / 2, 4, 'Y') @ Matrix.Translation((0, 0, -.0096)), verts=bm.verts); save(obj('SM_Case', bm, 'MP_brass'))
# ---- a chip of plaster or concrete, two centimetres; every one is turned and scaled differently
random.seed(5); bm = bmesh.new()
for _ in range(14): bm.verts.new(Vector((random.gauss(0, 1), random.gauss(0, .8), random.gauss(0, .45))).normalized() * random.uniform(.007, .0105))
bmesh.ops.convex_hull(bm, input=bm.verts); [bm.verts.remove(v) for v in [v for v in bm.verts if not v.link_faces]]; save(obj('SM_Chip', bm, 'MP_chip'))
