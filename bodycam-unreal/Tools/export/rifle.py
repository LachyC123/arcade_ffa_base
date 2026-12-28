"""The bolt-action rifle in separate moving parts. Run with Blender's Python: python rifle.py <bolt_action_rifle_7_62.gltf>
Gun space: +X muzzle, -Y right, +Z up (Blender), its trigger where the pistol's trigger is, so the finger finds it in the same place."""
import bpy, bmesh, sys, os, json, collections
from mathutils import Matrix, Vector
H = os.path.dirname(os.path.abspath(__file__)); OUT = os.path.join(H, '../../Import/gun/'); N = 'bolt_action_rifle_7_62'; ZERO = Vector((-33.5, 0, -3.8)) / 100
bpy.ops.wm.read_factory_settings(use_empty=True); bpy.ops.import_scene.gltf(filepath=sys.argv[-1]); bpy.context.view_layer.update(); info = {}
def mesh(name):
    """A copy of one object as a loose mesh in gun space, centimetres kept as metres."""
    o = bpy.data.objects[N + name]; bm = bmesh.new(); bm.from_mesh(o.data); bm.transform(Matrix.Translation(-ZERO) @ o.matrix_world); return bm, [m.name for m in o.data.materials]
def islands(bm):
    """Pieces that hang together, seams in the picture mapping notwithstanding."""
    key = lambda v: tuple(round(c * 2e5) for c in v.co); up = {}
    def find(a):
        while up[a] != a: up[a] = up[up[a]]; a = up[a]
        return a
    for v in bm.verts: up.setdefault(key(v), key(v))
    for e in bm.edges: up[find(key(e.verts[0]))] = find(key(e.verts[1]))
    G = collections.defaultdict(list)
    for v in bm.verts: G[find(key(v))].append(v)
    return list(G.values())
box = lambda g: ([min(v.co[i] for v in g) * 100 for i in range(3)], [max(v.co[i] for v in g) * 100 for i in range(3)])
def keep(bm, test):
    """Only the pieces that pass."""
    bm = bm.copy(); kill = [v for g in islands(bm) if not test(*box(g), {f.material_index for v in g for f in v.link_faces}) for v in g]; bmesh.ops.delete(bm, geom=kill, context='VERTS'); return bm
def out(k, bm, home, mats):
    home = Vector(home) / 100; bm.transform(Matrix.Translation(-home)); me = bpy.data.meshes.new('SM_Rifle_' + k); used = sorted({f.material_index for f in bm.faces}); nrm = None
    for f in bm.faces: f.material_index = used.index(f.material_index)
    bm.to_mesh(me); o = bpy.data.objects.new(me.name, me); bpy.context.collection.objects.link(o)
    for i in used: me.materials.append(bpy.data.materials.get(mats[i]) or bpy.data.materials.new(mats[i]))
    bpy.ops.object.select_all(action='DESELECT'); o.select_set(True); bpy.context.view_layer.objects.active = o
    bpy.ops.export_scene.fbx(filepath=OUT + o.name + '.fbx', use_selection=True, object_types={'MESH'}, mesh_smooth_type='FACE', add_leaf_bones=False, bake_anim=False, path_mode='STRIP')
    b = [v.co * 100 for v in me.vertices]; info[k] = {'home_cm': [round(home.x * 100, 3), round(-home.y * 100, 3), round(home.z * 100, 3)], 'min_cm': [round(min(v[i] for v in b), 2) for i in range(3)], 'max_cm': [round(max(v[i] for v in b), 2) for i in range(3)], 'tris': sum(len(p.vertices) - 2 for p in me.polygons)}; print(k, info[k])
R, K = ['M_Rifle'], ['M_RifleKit', 'M_ScopeGlass']; BORE = 5.07 + 3.8; X = 33.5
body, _ = mesh(''); magazine = lambda a, b, m: a[0] > X - 24.3 and b[0] < X - 15.8 and a[2] < 3.8 - 3 and b[2] < 3.8 + 1.2 and a[2] > 3.8 - 4.3
MAG = (X - 20.07, 0, 3.8 - 1.5); out('Mag', keep(body, magazine), MAG, R); out('Body', keep(body, lambda *a: not magazine(*a)), (0, 0, 0), R)
BOLT = (X - 23.71, 0, BORE); out('Bolt', mesh('_bolt_a')[0], BOLT, R); out('Cock', mesh('_bolt_b')[0], BOLT, R); out('Trigger', mesh('_trigger')[0], (X - 28.6, 0, 3.8 + .55), R); out('Wrap', mesh('_wrap')[0], (0, 0, 0), K)

# The telescope is modelled small for what it is (17 cm and an eyepiece of 3 in real life): let the tube and its rings out, but leave the foot where it is screwed to the receiver.
S = lambda a, b, x: (lambda t: t * t * (3 - 2 * t))(min(1, max(0, (x - a) / (b - a)))); tube, names = mesh('_scope'); G = 1.35; X0, Z0, YC = X - 20.3, 7.61 + 3.8, -.05
ZC = 8.59 + 3.8; ZN = Z0 + (ZC - Z0) * G
for v in tube.verts:
    x, y, z = v.co * 100; k = S(5.7 + 3.8, 7.4 + 3.8, z); bell = 1 + .26 * S(X - 24.35, X - 24.75, x); y = y + (G - 1) * k * (y + YC); z = z if z < Z0 else Z0 + (z - Z0) * G
    if bell > 1: y, z = -YC + (y + YC) * bell, ZN + (z - ZN) * bell
    v.co = Vector((X0 + (x - X0) * G, y + YC, z)) / 100
glass = lambda a, b, m: m == {1}; out('Scope', keep(tube, lambda *a: not glass(*a)), (0, 0, 0), K); G2 = [box(g) for g in islands(tube) if {f.material_index for v in g for f in v.link_faces} == {1}]; G2.sort(); print('glass', G2)
eye, far = G2[0], G2[-1]; mid = lambda b: [(b[0][i] + b[1][i]) / 2 for i in range(3)]; RE = (eye[1][2] - eye[0][2]) / 2; RF = (far[1][2] - far[0][2]) / 2; AX = mid(eye)[2]; print('axis', AX, 'eye glass r', RE, 'at', mid(eye), 'front r', RF, mid(far))
def disc(k, at, r, mat, bulge, way, n=48, rings=8):
    """A lens: a shallow dome with the picture mapping running from 0 to 1 across it."""
    bm = bmesh.new(); uv = bm.loops.layers.uv.new('UVMap'); P = [[bm.verts.new(Vector((way * bulge, 0, 0)) / 100)]]; from math import sin, cos, pi
    for i in range(1, rings + 1): q = i / rings; P.append([bm.verts.new(Vector((way * bulge * (1 - q * q), cos(j / n * 2 * pi) * r * q, sin(j / n * 2 * pi) * r * q)) / 100) for j in range(n)])
    for i in range(rings):
        for j in range(n): a = P[i + 1][j], P[i + 1][(j + 1) % n]; f = bm.faces.new(([P[0][0], *a] if i == 0 else [P[i][j], *a, P[i][(j + 1) % n]])[::1 if way > 0 else -1]); f.smooth = True
    for f in bm.faces:
        for l in f.loops: l[uv].uv = (.5 - l.vert.co.y * 50 / r, .5 + l.vert.co.z * 50 / r)
    bm.transform(Matrix.Translation(Vector(at) / 100)); bm.normal_update(); out(k, bm, at, [mat])
disc('Eye', (eye[0][0] + .05, 0, AX), RE * 1.03, 'M_ScopeEye', .08, -1); disc('Front', (far[1][0] - .05, 0, AX), RF * 1.03, 'M_ScopeGlass', .12, 1)

# A cartridge, and what is left of it: the same case without its bullet, open at the neck.
RND = (X - 20.07, 0, 3.8 - 5.47); full = mesh('_bullet_54mm')[0]; case = full.copy(); a, b = box(full.verts); neck = a[0] + 5.36; bmesh.ops.bisect_plane(case, geom=[*case.verts, *case.edges, *case.faces], plane_co=Vector((neck, 0, 0)) / 100, plane_no=(1, 0, 0), clear_outer=True)
uv = case.loops.layers.uv.active; ring = [e for e in case.edges if e.is_boundary and all(abs(v.co.x * 100 - neck) < .02 for v in e.verts)]; cy, cz = -RND[1] / 100, RND[2] / 100; dark = None
for dx, k in ((0, .86), (-1.3, .80), (-1.35, .05)):
    g = bmesh.ops.extrude_edge_only(case, edges=ring)['geom']; vs = [q for q in g if isinstance(q, bmesh.types.BMVert)]; ring = [q for q in g if isinstance(q, bmesh.types.BMEdge)]
    for v in vs: rr = Vector((0, v.co.y - cy, v.co.z - cz)); rr = rr.normalized() * .39 / 100 * k if rr.length > 1e-9 else rr; v.co = Vector(((neck + dx) / 100, cy + rr.y, cz + rr.z))
    for f in [q for q in g if isinstance(q, bmesh.types.BMFace)]:
        for l in f.loops: src = next(l2 for e in f.edges for f2 in e.link_faces if f2 is not f for l2 in f2.loops); l[uv].uv = src[uv].uv
bmesh.ops.recalc_face_normals(case, faces=case.faces); out('Round', full, RND, R); out('Case', case, RND, R)
json.dump({'note': 'Unreal gun space, cm: +X muzzle, +Y right, +Z up. home = where the part sits on the gun, closed and cocked', 'muzzle_cm': [59.59 + X, 0, BORE], 'eject_cm': [X - 20.3, 1.2, BORE + .3], 'bolt_travel_cm': 8.1, 'cock_cm': 1.0,
    'scope': {'axis_cm': round(AX, 3), 'eye_x_cm': round(eye[0][0], 3), 'eye_r_cm': round(RE, 3), 'front_x_cm': round(far[1][0], 3), 'front_r_cm': round(RF, 3)}, 'parts': info}, open(OUT + 'rifle.json', 'w'), indent=1)
