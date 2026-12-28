"""How a dropped rifle, its magazine, a dropped shotgun and a shell stand on the floor: the corners they can rest on, for Core/HwLoose. Adds "rifle", "box", "shotgun" and "shell" to Import/data/loose.json.
Run with Blender's Python, after rifle.py and shotgun.py: python rifle_shape.py      Gun space of the core, metres: +X muzzle, +Y up, +Z right."""
import bpy, json, os, itertools, math
H = os.path.dirname(os.path.abspath(__file__)); IMP = os.path.normpath(os.path.join(H, '../../Import')); guns = {'Rifle': json.load(open(f'{IMP}/gun/rifle.json'))['parts'], 'Shotgun': json.load(open(f'{IMP}/gun/shotgun.json'))['parts']}
def points(names, at_home, gun='Rifle'):
    parts = guns[gun]
    out = []
    for n in names:
        bpy.ops.wm.read_factory_settings(use_empty=True); bpy.ops.import_scene.fbx(filepath=f'{IMP}/gun/SM_{gun}_{n}.fbx'); bpy.context.view_layer.update(); h = [c / 100 for c in parts[n]['home_cm']] if at_home else (0, 0, 0)
        for o in bpy.context.scene.objects:
            if o.type == 'MESH': out += [(p.x + h[0], p.z + h[2], -p.y + h[1]) for p in (o.matrix_world @ v.co for v in o.data.vertices)]
    return out
def shape(P, more=()):
    lo, hi = [min(p[i] for p in P) for i in range(3)], [max(p[i] for p in P) for i in range(3)]; mid = [(a + b) / 2 for a, b in zip(lo, hi)]; ways = [w for w in itertools.product((-1, 0, 1), repeat=3) if any(w)] + list(more); seen = []
    for w in ways:
        size = [max(1e-6, h - l) for l, h in zip(lo, hi)]; k = [w[i] / size[i] for i in range(3)]; p = max(P, key=lambda q: sum(q[i] * k[i] for i in range(3))); p = [round(p[i] - mid[i], 5) for i in range(3)]
        if all(math.dist(p, q) > .012 for q in seen): seen.append(p)
    return {'mid': [round(c, 5) for c in mid], 'pts': seen, 'h': [round((b - a) / 2, 5) for a, b in zip(lo, hi)], 'rad': round(max(math.hypot(*p) for p in seen), 5)}
path = f'{IMP}/data/loose.json'; L = json.load(open(path)); L['rifle'] = shape(points([n for n in guns['Rifle'] if n not in ('Round', 'Case', 'Light')], True), [(.4, 1, 0), (-.4, 1, 0), (0, 1, .4), (.35, -1, 0), (-.35, -1, 0), (.1, 0, 1)]); L['box'] = shape(points(['Mag'], False))
L['shotgun'] = shape(points(['Body', 'Pump', 'Bolt', 'Lifter', 'Trigger'], True, 'Shotgun') + [(.0535 + .0242 * i, y, -.0415) for i in range(6) for y in (.0362, .0932)], [(.4, 1, 0), (-.4, 1, 0), (0, 1, .4), (.35, -1, 0), (-.35, -1, 0), (.1, 0, 1), (.1, 0, -1)])  # with the shells on its side
L['shell'] = shape(points(['Shell'], False, 'Shotgun'))
json.dump(L, open(path, 'w'), separators=(',', ':')); print({k: (len(L[k]['pts']), L[k]['mid'], L[k]['h'], L[k]['rad']) for k in ('gun', 'mag', 'rifle', 'box', 'shotgun', 'shell')})
