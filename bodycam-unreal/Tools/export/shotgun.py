"""The pump-action shotgun, modelled from measurements: 12 gauge, 18.5 inch barrel, six in the tube, an open ring to aim through and six more shells on its left side.
Run with Blender's Python: python shotgun.py [folder for a .blend to look at]      Then shotgun_paint.py, which bakes and paints its pictures.
Everything below is in centimetres. Gun space: +X muzzle, -Y right, +Z up (Blender), its trigger where the pistol's trigger is, so the finger finds it in the same place."""
import bpy, bmesh, sys, os, json, math
from mathutils import Matrix, Vector
H = os.path.dirname(os.path.abspath(__file__)); GUN = os.path.normpath(os.path.join(H, '../../Import/gun')) + '/'; pi = math.pi
BORE, TUBE = 7.90, 5.02  # heights of the two tubes over the grip
FACE, MUZZLE = 19.90, 66.90  # where the bolt meets the barrel, and where the barrel ends
FRONT, REAR = 20.95, .85  # the receiver
TRAVEL = 8.9; SIGHT = 11.35  # how far the fore-end comes back; the line of sight
bpy.ops.wm.read_factory_settings(use_empty=True); SC = bpy.context.scene
MATS = {k: bpy.data.materials.new(k) for k in ('steel', 'bright', 'wood', 'rubber', 'alloy', 'plastic', 'brass', 'red', 'white', 'dark', 'orange', 'M_LightBody', 'M_LightLens')}

# ---------------------------------------------------------------- small tools
def obj(name, bm, mat, smooth=32):
    me = bpy.data.meshes.new(name); bmesh.ops.recalc_face_normals(bm, faces=bm.faces); bm.to_mesh(me); bm.free(); o = bpy.data.objects.new(name, me); SC.collection.objects.link(o); me.materials.append(MATS[mat]); o['smooth'] = smooth; return o
def lathe(name, P, mat, at=(0, 0), n=48, smooth=32, closed=True):
    """Turned on an axis along X at (y, z): P is (x, r) from one end to the other."""
    bm = bmesh.new(); rows = []
    for x, r in P: rows.append([bm.verts.new((x, at[0], at[1]))] if r < 1e-6 else [bm.verts.new((x, at[0] + r * math.cos(a * 2 * pi / n), at[1] + r * math.sin(a * 2 * pi / n))) for a in range(n)])
    for a, b in zip(rows, rows[1:]):
        for i in range(n):
            j = (i + 1) % n; q = [a[0], b[i], b[j]] if len(a) == 1 else [a[i], a[j], b[0]] if len(b) == 1 else [a[i], a[j], b[j], b[i]]; bm.faces.new(q)
    if closed:
        for r in (rows[0], rows[-1]):
            if len(r) > 1: bm.faces.new(r)
    return obj(name, bm, mat, smooth)
def plate(name, P, y0, y1, mat, bev=0, seg=3, flat='y', smooth=32, only=None):
    """An outline drawn from the side (x, z) with a thickness from y0 to y1; flat='z' draws it from above (x, y)."""
    bm = bmesh.new(); put = (lambda p, t: (p[0], t, p[1])) if flat == 'y' else (lambda p, t: (p[0], p[1], t)) if flat == 'z' else (lambda p, t: (t, p[0], p[1])); A = [bm.verts.new(put(p, y0)) for p in P]; B = [bm.verts.new(put(p, y1)) for p in P]; bm.faces.new(A); bm.faces.new(B[::-1])
    for i in range(len(P)): j = (i + 1) % len(P); bm.faces.new([A[i], B[i], B[j], A[j]])
    if bev: bmesh.ops.recalc_face_normals(bm, faces=bm.faces); E = [e for e in bm.edges if e.calc_face_angle(0) > .5 and (only is None or only(e))]; bmesh.ops.bevel(bm, geom=E, offset=bev, segments=seg, profile=.5, affect='EDGES', clamp_overlap=True)
    return obj(name, bm, mat, smooth)
def box(name, a, b, mat='steel', bev=0, seg=2): return plate(name, [(a[0], a[2]), (b[0], a[2]), (b[0], b[2]), (a[0], b[2])], a[1], b[1], mat, bev, seg)
def fresh(o):
    """The mesh with everything done to it."""
    bpy.context.view_layer.update(); d = bpy.context.evaluated_depsgraph_get(); me = bpy.data.meshes.new_from_object(o.evaluated_get(d), depsgraph=d); o.modifiers.clear(); o.data = me; return o
def cut(o, *tools, how='DIFFERENCE'):
    for t in tools:
        m = o.modifiers.new('b', 'BOOLEAN'); m.operation = how; m.solver = 'EXACT'; m.object = t; m.material_mode = 'TRANSFER'; fresh(o); bpy.data.objects.remove(t)
    return o
def join(name, L):
    bpy.ops.object.select_all(action='DESELECT')
    for o in L: shade(o); o.select_set(True)
    bpy.context.view_layer.objects.active = L[0]; bpy.ops.object.join(); L[0].name = name; L[0].data.name = name; return L[0]
def shade(o):
    me = o.data; a = math.radians(o.get('smooth', 32)); bm = bmesh.new(); bm.from_mesh(me); bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=.0008); bmesh.ops.dissolve_degenerate(bm, edges=bm.edges, dist=.0005)
    for f in bm.faces: f.smooth = True
    for e in bm.edges: e.smooth = e.calc_face_angle(0) < a and len({f.material_index for f in e.link_faces}) < 2
    bm.to_mesh(me); bm.free()
def smoothstep(a, b, x): t = min(1, max(0, (x - a) / (b - a))); return t * t * (3 - 2 * t)
def curve(P, x):
    """A smooth line through (x, y) points (monotone cubic), for the outlines of the wood."""
    P = sorted(P); n = len(P)
    if x <= P[0][0]: return P[0][1]
    if x >= P[-1][0]: return P[-1][1]
    d = [(P[i + 1][1] - P[i][1]) / (P[i + 1][0] - P[i][0]) for i in range(n - 1)]; m = [d[0]] + [0 if d[i - 1] * d[i] <= 0 else 2 * d[i - 1] * d[i] / (d[i - 1] + d[i]) for i in range(1, n - 1)] + [d[-1]]
    i = next(i for i in range(n - 1) if x <= P[i + 1][0]); h = P[i + 1][0] - P[i][0]; t = (x - P[i][0]) / h; return (2 * t ** 3 - 3 * t * t + 1) * P[i][1] + (t ** 3 - 2 * t * t + t) * h * m[i] + (-2 * t ** 3 + 3 * t * t) * P[i + 1][1] + (t ** 3 - t * t) * h * m[i + 1]
def loft(name, X, sect, mat, n=40, smooth=40):
    """Rounded sections along X: sect(x) gives bottom, top, half width at the widest, squareness, and how high the widest place is (0..1)."""
    bm = bmesh.new(); rows = []
    for x in X:
        lo, hi, w, sq, wide = sect(x); mid = lo + (hi - lo) * wide; ring = []
        for i in range(n):
            a = i * 2 * pi / n; c, s = math.cos(a), math.sin(a); p = 2 / sq; y = w * math.copysign(abs(c) ** p, c); z = (hi - mid if s > 0 else mid - lo) * math.copysign(abs(s) ** p, s); ring.append(bm.verts.new((x, y, mid + z)))
        rows.append(ring)
    for a, b in zip(rows, rows[1:]):
        for i in range(n): j = (i + 1) % n; bm.faces.new([a[i], a[j], b[j], b[i]])
    bm.faces.new(rows[0]); bm.faces.new(rows[-1]); return obj(name, bm, mat, smooth)
def pin(x, z, r, y0, y1, mat='bright', n=20): o = lathe('pin', [(y0, r * .86), (y0 + .03, r), (y1 - .03, r), (y1, r * .86)], mat, n=n); o.data.transform(Matrix(((0, 0, 1, x), (1, 0, 0, 0), (0, 1, 0, z), (0, 0, 0, 1)))); return o
def text(s, size, at, side, mat='steel', deep=.012):
    """Letters stamped into a flat side; side -1 is the right one."""
    c = bpy.data.curves.new('t', 'FONT'); c.body = s; c.size = size; c.extrude = deep; c.align_x = 'CENTER'; o = bpy.data.objects.new('t', c); SC.collection.objects.link(o); o.matrix_world = Matrix.Translation(at) @ (Matrix.Rotation(pi, 4, 'Z') if side > 0 else Matrix()) @ Matrix.Rotation(pi / 2, 4, 'X'); bpy.context.view_layer.update(); d = bpy.context.evaluated_depsgraph_get(); me = bpy.data.meshes.new_from_object(o.evaluated_get(d)); me.transform(o.matrix_world); bpy.data.objects.remove(o); q = bpy.data.objects.new('t', me); SC.collection.objects.link(q); me.materials.clear(); me.materials.append(MATS[mat]); return q

# ---------------------------------------------------------------- the receiver: one block of steel, milled out
Y = 1.65
side = [(REAR, 3.55), (FRONT, 3.55), (FRONT, 9.52), (5.6, 9.52), (4.2, 9.46), (3.0, 9.27), (2.0, 8.98), (REAR, 8.52)]
upper = lambda e: all(v.co.z > 8.4 for v in e.verts) and abs(e.verts[0].co.y - e.verts[1].co.y) < 1e-6
rec = plate('rec', side, -Y, Y, 'steel', .62, 7, only=upper)
hollow = box('h', (2.6, -1.16, 3.95), (FRONT - 1.1, 1.16, 9.05)); port = plate('p', [(12.35, 6.55), (19.75, 6.55), (19.75, 9.08), (12.35, 9.08)], -2.2, .6, 'dark', .34, 5, only=lambda e: abs(e.verts[0].co.y - e.verts[1].co.y) > 1); load = plate('l', [(9.3, -1.13), (FRONT - 1.45, -1.13), (FRONT - 1.45, 1.13), (9.3, 1.13)], 2.9, 4.4, 'steel', .30, 4, flat='z', only=lambda e: abs(e.verts[0].co.z - e.verts[1].co.z) > .5)
for t in (hollow, port, load): t.data.materials[0] = MATS['dark']
rec = cut(rec, hollow, port, load)
rec = cut(rec, lathe('c1', [(FRONT - 1.3, 1.31), (FRONT + 1, 1.31)], 'dark', (0, TUBE)), lathe('c2', [(FACE - .4, 1.40), (FRONT + 1, 1.40)], 'dark', (0, BORE)))
rec = cut(rec, *[box('slot', (FRONT - 2.2, s * 1.42 - .17, TUBE - .02), (FRONT + 1, s * 1.42 + .17, TUBE + .92), 'dark') for s in (-1, 1)])  # where the two bars of the fore-end run in
rec = cut(rec, text('12 GA. 2 3/4 IN. CHAMBER', .36, (12.6, -Y, 5.15), -1), text('HW 04417', .36, (6.0, -Y, 4.35), -1))
pins = [pin(3.35, 4.55, .24, -Y - .012, Y + .012), pin(9.75, 4.62, .24, -Y - .012, Y + .012), pin(2.2, 6.1, .16, Y - .1, Y + .010)]

# ---------------------------------------------------------------- barrel, tube, what holds them together
r0, r1 = 1.37, 1.085
barrel = lathe('barrel', [(FACE - .3, .98), (FACE - .3, 1.36), (FRONT + .02, 1.36), (FRONT + .10, r0), (FRONT + 5.5, 1.33), (FRONT + 10, 1.22), (FRONT + 18, 1.13), (MUZZLE - .10, r1), (MUZZLE - .02, r1 - .03), (MUZZLE, r1 - .09), (MUZZLE, .935), (MUZZLE - .06, .925), (MUZZLE - 9, .925), (MUZZLE - 9.01, 0)], 'steel', (0, BORE), 64, closed=False)
END = 63.6
tube = lathe('tube', [(FRONT - 1.0, 1.295), (49.6, 1.295), (49.62, 1.35), (52.6, 1.35), (52.64, 1.295), (END - 2.3, 1.295), (END - 2.28, 1.40), (END - .55, 1.40), (END - .22, 1.30), (END - .05, 1.08), (END, .8), (END, 0)], 'steel', (0, TUBE), 56, closed=False)
# a knurled ring round the extension and the end cap
for x0, x1 in ((49.75, 52.45), (END - 2.15, END - .7)):
    k = lathe('kn', [(x0, 1.34), (x0 + .05, 1.425), (x1 - .05, 1.425), (x1, 1.34)], 'steel', (0, TUBE), 72)
    for v in k.data.vertices:
        a = math.atan2(v.co.z - TUBE, v.co.y); q = 1 + .016 * (1 if round(a / (2 * pi / 72)) % 2 else -1); v.co.y *= q; v.co.z = TUBE + (v.co.z - TUBE) * q
    k['smooth'] = 5; tube = join('tube', [tube, k]); tube['smooth'] = 32
def clamp_ring(x, w, mat='steel'):
    """Two halves bolted round both tubes."""
    out = [];
    P = [(-1.0, TUBE - 1.72), (1.0, TUBE - 1.72), (1.72, TUBE - .8), (1.72, TUBE + .9), (1.05, (TUBE + BORE) / 2), (1.55, BORE - .7), (1.55, BORE + .8), (.8, BORE + 1.52), (-.8, BORE + 1.52), (-1.55, BORE + .8), (-1.55, BORE - .7), (-1.05, (TUBE + BORE) / 2), (-1.72, TUBE + .9), (-1.72, TUBE - .8)]
    q = plate('clamp', P, x - w / 2, x + w / 2, mat, .10, 2, flat='x'); q = cut(q, lathe('a', [(x - w, 1.30), (x + w, 1.30)], mat, (0, TUBE), 56), lathe('b', [(x - w, 1.12), (x + w, 1.12)], mat, (0, BORE), 56)); return [q, pin(x, (TUBE + BORE) / 2, .27, -1.62, 1.62, 'bright', 6), pin(x, (TUBE + BORE) / 2, .16, -1.72, 1.72, 'steel', 14)]
lug = plate('lug', [(47.4, TUBE + 1.2), (49.5, TUBE + 1.2), (49.5, BORE - .9), (47.9, BORE - .9)], -.55, .55, 'steel', .12, 3)
ring = lathe('ring', [(47.35, 1.30), (47.35, 1.50), (47.42, 1.56), (49.45, 1.56), (49.52, 1.50), (49.52, 1.30)], 'steel', (0, TUBE), 56)
clampB = clamp_ring(58.6, 1.7)
swivel = [lathe('sw', [(END - .02, .42), (END + .32, .42), (END + .36, .36)], 'bright', (0, TUBE), 20)]

# ---------------------------------------------------------------- sights: a post on a ramp far out, an open ring close by
zt = BORE + 1.09
front = [plate('ramp', [(60.2, zt - .12), (66.2, zt - .12), (66.2, zt + .30), (65.6, SIGHT - .62), (63.9, SIGHT - .62), (60.9, zt + .16)], -.42, .42, 'steel', .07, 2), plate('post', [(64.1, SIGHT - .8), (65.45, SIGHT - .8), (65.45, SIGHT + .02), (64.75, SIGHT + .02)], -.12, .12, 'steel', .02, 1), plate('dot', [(64.05, SIGHT - .55), (64.16, SIGHT - .55), (64.70, SIGHT - .03), (64.60, SIGHT - .03)], -.095, .095, 'orange'),
    *[plate('wing', [(63.8, SIGHT - .72), (65.9, SIGHT - .72), (65.7, SIGHT + .20), (64.3, SIGHT + .20)], s * .42 - .07, s * .42 + .07, 'steel', .035, 2) for s in (-1, 1)]]
zr = 9.52
def aperture():
    n = 40; bm = bmesh.new(); L = [[], [], [], []]
    for i in range(n):
        a = i * 2 * pi / n; c, s = math.cos(a), math.sin(a)
        for k, (x, r) in enumerate(((2.86, .37), (2.86, .56), (3.14, .56), (3.14, .37))): L[k].append(bm.verts.new((x, r * c, SIGHT + r * s)))
    for i in range(n):
        j = (i + 1) % n
        for k in range(4): bm.faces.new([L[k][i], L[k][j], L[(k + 1) % 4][j], L[(k + 1) % 4][i]])
    return obj('ap', bm, 'steel', 40)
rear = [plate('base', [(1.75, 8.70), (2.4, 9.0), (3.4, 9.3), (6.2, 9.45), (6.2, zr + .30), (5.9, zr + .42), (2.0, zr + .42), (1.75, zr + .30)], -.78, .78, 'steel', .07, 2), aperture(), plate('stem', [(2.80, zr + .3), (3.20, zr + .3), (3.14, SIGHT - .48), (2.86, SIGHT - .48)], -.26, .26, 'steel', .03, 1), *[plate('guard', [(2.2, zr + .3), (4.1, zr + .3), (3.7, SIGHT + .52), (2.6, SIGHT + .52)], s * .82 - .085, s * .82 + .085, 'steel', .05, 2) for s in (-1, 1)], pin(5.3, zr + .20, .17, -.95, .95, 'bright', 16), pin(3.0, SIGHT - .62, .11, -1.02, 1.02, 'bright', 14)]

# ---------------------------------------------------------------- trigger group
GX = [(1.15, 3.55), (1.35, 2.7), (1.75, 1.75), (2.5, .92), (3.6, .52), (5.4, .42), (7.2, .56), (8.45, 1.10), (9.0, 1.95), (9.25, 2.9), (9.3, 3.55)]
def bow():
    X = []; N = 44
    for i in range(N + 1):
        t = i / N * (len(GX) - 1); k = min(int(t), len(GX) - 2); f = t - k; P = [GX[max(0, min(len(GX) - 1, k + d))] for d in (-1, 0, 1, 2)]; X.append(tuple(.5 * (2 * P[1][a] + (P[2][a] - P[0][a]) * f + (2 * P[0][a] - 5 * P[1][a] + 4 * P[2][a] - P[3][a]) * f * f + (3 * P[1][a] - P[0][a] - 3 * P[2][a] + P[3][a]) * f ** 3) for a in (0, 1)))
    bm = bmesh.new(); rows = []
    for i, p in enumerate(X):
        a, b = X[max(0, i - 1)], X[min(N, i + 1)]; dx, dz = b[0] - a[0], b[1] - a[1]; l = math.hypot(dx, dz); nx, nz = dz / l, -dx / l; e = abs(i / N - .5) * 2; w = .60 + .42 * smoothstep(.72, 1, e); h = .115 + .05 * smoothstep(.8, 1, e); rows.append([bm.verts.new((p[0] + nx * u * h, v * w, p[1] + nz * u * h)) for u, v in ((-1, -.86), (-.4, -1), (.4, -1), (1, -.86), (1.12, 0), (1, .86), (.4, 1), (-.4, 1), (-1, .86), (-1.12, 0))])
    for a, b in zip(rows, rows[1:]):
        for i in range(10): j = (i + 1) % 10; bm.faces.new([a[i], a[j], b[j], b[i]])
    bm.faces.new(rows[0]); bm.faces.new(rows[-1]); return obj('bow', bm, 'alloy', 40)
group = [bow(), box('tp', (1.1, -1.02, 3.28), (9.35, 1.02, 3.75), 'alloy', .10, 2), pin(1.95, 2.75, .30, -1.28, 1.28, 'bright', 18), plate('rel', [(8.55, 3.2), (9.6, 3.2), (9.8, 2.55), (9.45, 2.35), (8.95, 2.6)], 1.02, 1.26, 'steel', .05, 2)]
T = [(4.95, 3.7), (5.65, 3.7), (5.72, 3.1), (5.92, 2.5), (6.02, 1.85), (5.98, 1.30), (5.74, 1.12), (5.55, 1.28), (5.58, 1.85), (5.46, 2.45), (5.20, 3.1)]
trigger = plate('Trigger', T, -.34, .34, 'steel', .13, 3)

# ---------------------------------------------------------------- the wood
def stock(x):
    top = curve([(-30.2, 4.95), (-20, 5.95), (-13, 6.62), (-8.5, 6.70), (-6.2, 6.62), (-4, 6.92), (-1.5, 7.72), (.0, 8.25), (.85, 8.46)], x); lo = curve([(-30.2, -7.35), (-22, -4.55), (-14, -1.85), (-10.6, -.90), (-8.8, -1.05), (-7.2, -1.55), (-5.4, -1.15), (-3.4, .35), (-1.6, 1.95), (0, 3.05), (.85, 3.50)], x)
    w = curve([(-30.2, 1.95), (-24, 2.02), (-16, 1.92), (-10, 1.72), (-6, 1.56), (-3, 1.52), (.85, 1.62)], x); sq = curve([(-30.2, 2.5), (-15, 2.25), (-7, 2.15), (-1, 2.7), (.85, 4.2)], x); return lo, top, w, sq, curve([(-30.2, .52), (-12, .55), (-6, .50), (.85, .5)], x)
PAD = -28.3
wood = loft('stock', [PAD + (REAR - .02 - PAD) * i / 74 for i in range(75)], stock, 'wood', 44)
def padsect(x): lo, hi, w, sq, m = stock(x); k = .06 * smoothstep(PAD - 1.3, PAD - 1.95, x) * 10; return lo + k * .5, hi - k * .5, w - k * .45 + .015, sq, m
pad = loft('pad', [PAD - .02 - .1 * i for i in range(20)], padsect, 'rubber', 44)
pad = cut(pad, *[box('vent', (PAD - 1.05, -3, z), (PAD - .35, 3, z + .55), 'rubber', .12, 2) for z in (-5.2, -4.2, -3.2, -2.2, -1.2, -.2, .8, 1.8, 2.8)])
spacer = loft('spacer', [PAD - .03, PAD + .22], lambda x: tuple(q + d for q, d in zip(stock(x), (-.012, .012, .012, 0, 0))), 'plastic', 44)
eye = [lathe('stud', [(0, .28), (.5, .28), (.55, .5), (1.2, .5), (1.25, .42)], 'bright', n=18)]; eye[0].data.transform(Matrix.Translation((-23.5, 0, stock(-23.5)[0] + .15)) @ Matrix.Rotation(pi / 2, 4, 'Y'))
# the fore-end, turned with deep grooves and flattened a little at the sides
A0, A1 = 32.0, 50.2; AW = 18.0
def forend():
    P = [(0, 1.36), (0, 1.72), (.10, 1.86), (.45, 1.98), (1.6, 2.14)]; x = 1.9
    while x + 1.02 < AW - 1.7: P += [(x, 2.16), (x + .52, 2.18), (x + .62, 2.13), (x + .74, 1.88), (x + .90, 1.86), (x + 1.02, 2.12)]; x += 1.16
    P += [(AW - 1.5, 2.14), (AW - .5, 2.0), (AW - .12, 1.86), (AW, 1.70), (AW, 1.36)]; o = lathe('fore', [(A0 + x, r) for x, r in P], 'wood', (0, 0), 64, 35)
    for v in o.data.vertices: y, z = v.co.y, v.co.z; r = math.hypot(y, z); q = 1.0 if r < 1.5 else .93 + .07 * abs(z) / r; v.co.y = y * q; v.co.z = TUBE - .10 * (0 if r < 1.5 else 1) + z
    return cut(o, lathe('fb', [(A0 - 1, 1.36), (A0 + AW + 1, 1.36)], 'dark', (0, TUBE), 48), box('fs', (A0 - 1, -1.25, TUBE + 1.55), (A0 + AW + 1, 1.25, 9), 'wood'))
fore = forend(); bars = [box('bar', (13.4, s * 1.42 - .13, TUBE + .06), (A0 + .6, s * 1.42 + .13, TUBE + .84), 'bright', .03, 1) for s in (-1, 1)]; nut = lathe('nut', [(A0 + AW - .02, 1.32), (A0 + AW - .02, 1.62), (A0 + AW + .28, 1.62), (A0 + AW + .34, 1.55), (A0 + AW + .34, 1.32)], 'steel', (0, TUBE), 40, closed=False); collar = lathe('col', [(A0 - .30, 1.32), (A0 - .30, 1.60), (A0 - .24, 1.66), (A0 + .02, 1.66), (A0 + .02, 1.32)], 'steel', (0, TUBE), 40, closed=False)

# ---------------------------------------------------------------- bolt, and the tongue that lifts the shells
bolt = plate('bolt', [(11.85, 6.62), (FACE - .12, 6.62), (FACE - .12, 9.00), (11.85, 9.00)], -1.12, 1.12, 'bright', .34, 5, only=lambda e: abs(e.verts[0].co.x - e.verts[1].co.x) > 3)
bolt = cut(bolt, lathe('fc', [(FACE - .40, 1.06), (FACE + 1, 1.06)], 'bright', (0, BORE), 40), box('lk', (13.6, -.62, 8.55), (16.2, .62, 9.6), 'dark', .08, 2), box('ex', (16.2, -1.5, 7.62), (FACE + .5, -.86, 8.10), 'dark', .04, 1))
bolt = [bolt, box('lock', (13.75, -.55, 8.35), (16.05, .55, 8.97), 'steel', .10, 2), box('claw', (16.5, -1.16, 7.68), (FACE + .02, -.94, 8.03), 'steel', .05, 2), pin(17.2, 7.86, .11, -1.19, -1.0, 'steel', 14), box('slide', (12.1, -1.0, 6.0), (15.6, 1.0, 6.68), 'steel', .08, 2)]
lift = plate('Lifter', [(4.1, 5.05), (9.3, 4.62), (18.9, 3.86), (19.15, 3.72), (19.0, 3.62), (9.2, 4.22), (4.1, 4.55)], -.86, .86, 'bright', .08, 2)
follower = lathe('follower', [(FRONT - 1.6, 0), (FRONT - 1.6, .95), (FRONT - 1.5, 1.05), (FRONT + 2, 1.05)], 'orange', (0, TUBE), 32, closed=False)

# ---------------------------------------------------------------- shells: brass, ribbed plastic, a folded star; and one that has been fired; and the cup the lead rode in
RH, RB = 1.015, 1.035; LIVE, FIRED = 5.85, 6.95
def head(): return lathe('head', [(0, 0), (.0, .30), (.02, .31), (.02, .33), (0, .34), (0, 1.06), (.03, 1.11), (.13, 1.115), (.17, 1.08), (.20, RB), (1.28, RB), (1.36, RB - .02), (1.40, RH - .02)], 'brass', (0, 0), 48, closed=False)
def ribbed(o, x0, x1, n=48):
    for v in o.data.vertices:
        if x0 < v.co.x < x1: a = math.atan2(v.co.z, v.co.y); q = 1 + (.012 if round(a / (2 * pi / n)) % 2 else -.004); v.co.y *= q; v.co.z *= q
    o['smooth'] = 40; return o
def star(o, x):
    """Six folds that meet in the middle."""
    for v in o.data.vertices:
        r = math.hypot(v.co.y, v.co.z)
        if v.co.x > x - .02 and r < .80: a = math.atan2(v.co.z, v.co.y); k = abs(((a / (pi / 3)) % 1) - .5) * 2; v.co.x -= (.10 + .20 * (1 - r / .8)) * (.35 + .65 * (1 - k) ** .7) * min(1, (.80 - r) / .2 + .2)
    return o
live = star(ribbed(lathe('hull', [(1.38, RH), (1.6, RH), (LIVE - .45, RH), (LIVE - .22, RH - .01), (LIVE - .07, RH - .07), (LIVE, RH - .20), (LIVE, .66), (LIVE, .52), (LIVE, .38), (LIVE, .24), (LIVE, .10), (LIVE, 0)], 'red', (0, 0), 96, closed=False), 1.7, LIVE - .5, 96), LIVE)
SHELL = join('Shell', [head(), live])
def spent():
    P = [(1.38, RH), (1.6, RH), (5.5, RH), (5.9, RH * .995), (6.3, RH * .985), (FIRED, RH * .97), (FIRED + .005, RH * .97 - .05), (6.3, RH - .08), (5.5, RH - .09), (2.0, RH - .10), (1.9, 0)]; o = ribbed(lathe('hull', P, 'red', (0, 0), 96, closed=False), 1.7, 5.4, 96)
    for v in o.data.vertices: # the star has blown open and never quite straightens
        k = smoothstep(5.7, FIRED, v.co.x); a = math.atan2(v.co.z, v.co.y); w = math.cos(a * 6 + .5); v.co.x += k * (.10 * w + .05 * math.sin(a * 5)); q = 1 - k * (.10 + .055 * w); v.co.y *= q; v.co.z *= q
    for f in o.data.polygons: pass
    return o
HULL = join('Hull', [head(), spent()])
def cup():
    o = lathe('wad', [(0, 0), (0, .80), (.08, .88), (.35, .88), (.42, .70), (.5, .35), (1.1, .32), (1.25, .55), (1.32, .86), (1.5, .90), (3.9, .90), (3.92, .82), (1.6, .80), (1.55, 0)], 'white', (0, 0), 40, closed=False); P = 4
    for v in o.data.vertices: # its four leaves stand out like petals once the air has got hold of them
        k = smoothstep(1.6, 3.95, v.co.x)
        if k > 0: a = math.atan2(v.co.z, v.co.y); c = round(a / (pi / 2)) * pi / 2; d = Vector((0, math.cos(c), math.sin(c))); r = Vector((0, v.co.y, v.co.z)); s = r - d * r.dot(d); q = d * r.dot(d) + s * (1 - .30 * k) + d * 1.5 * k ** 1.6; v.co.y, v.co.z = q.y, q.z; v.co.x -= .75 * k ** 2
    return o
WAD = join('Wad', [cup()])

# ---------------------------------------------------------------- six more shells on the left side, in a strip of rubber on an alloy plate
SX = [5.35 + 2.42 * i for i in range(6)]; SY = Y + .30 + 1.16; SZ = 3.62  # where each stands, brass down
saddle = [plate('sp', [(3.95, 4.05), (18.75, 4.05), (18.75, 9.05), (3.95, 9.05)], Y + .012, Y + .26, 'alloy', .09, 2)]
strip = plate('strip', [(3.95, Y + .24), (18.75, Y + .24)] + [(18.75, SY + .50), (18.05, SY + 1.24)] + [(4.65, SY + 1.24), (3.95, SY + .50)], 5.35, 7.45, 'rubber', .16, 3, flat='z')
def upright(x, r, z0=3, z1=11): o = lathe('u', [(z0, r), (z1, r)], 'rubber', n=36); o.data.transform(Matrix(((0, 1, 0, x), (0, 0, 1, SY), (1, 0, 0, 0), (0, 0, 0, 1)))); return o
def upright2(x): o = plate('v', [(x - .30, SY + 1.5), (x + .30, SY + 1.5), (x, SY + .92)], 3, 9, 'rubber', flat='z'); return o  # the strip dips between one shell and the next
strip = cut(strip, *[upright(x, RH + .035) for x in SX], *[upright2(x) for x in [(a + b) / 2 for a, b in zip(SX, SX[1:])]]); saddle += [strip, pin(4.6, 8.3, .20, Y + .2, Y + .34, 'bright', 6), pin(18.1, 8.3, .20, Y + .2, Y + .34, 'bright', 6)]

BODY = join('Body', [rec, *pins, barrel, tube, lug, ring, *clampB, *swivel, *front, *rear, *group, wood, pad, spacer, *eye, *saddle, follower]); PUMP = join('Pump', [fore, *bars, nut, collar]); BOLT = join('Bolt', bolt); LIFT = join('Lifter', [lift]); TRIG = join('Trigger', [trigger])

# ---------------------------------------------------------------- the light: the same one as under the pistol, screwed to the clamp on the left
have = set(bpy.data.objects); bpy.ops.import_scene.fbx(filepath=GUN + 'SM_WeaponLight.fbx'); LAMP = (set(bpy.data.objects) - have).pop(); LAMP.data.transform(LAMP.matrix_world); LAMP.matrix_world = Matrix(); LAMP.parent = None; GLASS = Vector((64.4, 3.05, TUBE + 1.28))
LAMP.data.transform(Matrix.Translation(GLASS) @ Matrix.Scale(100, 4) @ Matrix.Rotation(pi / 2, 4, 'X') @ Matrix.Translation((-.1652, 0, -.0245)))
for s in LAMP.material_slots: s.material = MATS[s.material.name.split('.')[0]] if s.material and s.material.name.split('.')[0] in MATS else MATS['M_LightBody']
LAMP.name = LAMP.data.name = 'Light'

HOME = {'Body': (0, 0, 0), 'Pump': (0, 0, 0), 'Bolt': (0, 0, 0), 'Lifter': (4.4, 0, 4.8), 'Trigger': (5.3, 0, 3.4), 'Shell': (0, 0, 0), 'Hull': (0, 0, 0), 'Wad': (0, 0, 0), 'Light': (0, 0, 0)}
INFO = {'note': 'Unreal gun space, cm: +X muzzle, +Y right, +Z up. home = where the part sits on the gun, shut', 'bore_cm': BORE, 'tube_cm': TUBE, 'face_cm': FACE, 'muzzle_cm': [MUZZLE, 0, BORE], 'travel_cm': TRAVEL, 'sight_cm': [3.0, 0, SIGHT], 'post_cm': [64.75, 0, SIGHT], 'light_cm': [GLASS.x, -GLASS.y, GLASS.z], 'saddle_cm': {'x': [round(x, 3) for x in SX], 'y': -round(SY, 3), 'z': SZ}, 'shell_cm': {'live': LIVE, 'fired': FIRED}, 'parts': {}}
if __name__ == '__main__':
    for n, h in HOME.items():
        o = bpy.data.objects[n]; me = o.data; b = [v.co for v in me.vertices]; bad = 0; bm = bmesh.new(); bm.from_mesh(me); bad = sum(1 for e in bm.edges if not e.is_manifold); bm.free()
        INFO['parts'][n] = {'home_cm': [round(h[0], 3), round(-h[1], 3), round(h[2], 3)], 'min_cm': [round(min(v[i] for v in b), 2) for i in range(3)], 'max_cm': [round(max(v[i] for v in b), 2) for i in range(3)], 'tris': sum(len(p.vertices) - 2 for p in me.polygons)}; print(n, INFO['parts'][n], 'open edges', bad)
    json.dump(INFO, open(GUN + 'shotgun.json', 'w'), indent=1); out = sys.argv[-1]
    if os.path.isdir(out): bpy.ops.wm.save_as_mainfile(filepath=os.path.join(out, 'shotgun.blend'))
