"""The debris as it really looks. The browser could only afford smooth blocks; here every loose piece of concrete and brick from Import/level/Level.fbx is cut finer and then
broken: edges crumble, corners are gone, broken sides are rough and stony, the sides that were once wall are flat and still carry paint, bricks still carry mortar. The big mound gets
the height of the scanned debris that is already its picture. Same places, same outlines to within a centimetre or two, so everything that hides behind them still does.
    blender -b --factory-startup -P Tools/export/rubble.py [-- out.fbx only]          writes Import/level/Rubble.fbx, one mesh for each it replaces, with the same name
Colour of a corner: red = paint or mortar left on it, green = broken stone, blue = the piece's own tone, alpha = how open it lies (hollows are dark)."""
import bpy, numpy as np, os, sys, time, urllib.request
HERE = os.path.dirname(os.path.abspath(__file__)); IMP = os.path.normpath(os.path.join(HERE, '..', '..', 'Import')); ARG = sys.argv[sys.argv.index('--') + 1:] if '--' in sys.argv else []
OUT = ARG[0] if ARG else f'{IMP}/level/Rubble.fbx'; ONLY = ARG[1] if len(ARG) > 1 else ''; T0 = time.time()
def say(*a): print('RUBBLE', f'{time.time() - T0:5.1f}s', *a, flush=True)

# ---------------------------------------------------------------- noise
def rnd(x, y, z, s):
    h = (x.astype(np.int64) * 73856093 ^ y.astype(np.int64) * 19349663 ^ z.astype(np.int64) * 83492791 ^ s * 2654435761) & 0xffffffff; h = (h ^ h >> 15) * 2246822519 & 0xffffffff; h = (h ^ h >> 13) * 3266489917 & 0xffffffff; return ((h ^ h >> 16) & 0xffffff) / 16777215.0
def noise(p, s=0):
    """Smooth lumps, one to the unit, from 0 to 1."""
    i = np.floor(p).astype(np.int64); f = p - i; f = f * f * f * (f * (f * 6 - 15) + 10); r = 0
    for k in range(8):
        a = np.array([k & 1, k >> 1 & 1, k >> 2]); w = np.prod(np.where(a, f, 1 - f), axis=1); q = i + a; r = r + w * rnd(q[:, 0], q[:, 1], q[:, 2], s)
    return r
def rough(p, s=0, n=3): return sum(noise(p * 2.03 ** k, s + k) * .5 ** k for k in range(n)) / sum(.5 ** k for k in range(n))
def pebbles(p, s=0):
    """Stones in the concrete: 1 on top of one, 0 between them."""
    i = np.floor(p).astype(np.int64); best = np.full(len(p), 9.)
    for x in (-1, 0, 1):
        for y in (-1, 0, 1):
            for z in (-1, 0, 1): q = i + np.array([x, y, z]); c = q + np.stack([rnd(q[:, 0], q[:, 1], q[:, 2], s + k) for k in range(3)], 1); r = .38 + .5 * rnd(q[:, 0], q[:, 1], q[:, 2], s + 7); best = np.minimum(best, ((c - p) ** 2).sum(1) / r ** 2)
    return np.sqrt(np.clip(1 - best, 0, 1))

TURN = np.linalg.qr(np.random.default_rng(4).normal(size=(3, 3)))[0]
def facets(p, s=0):
    """How stone snaps: small flat faces at all angles that meet in sharp creases. From 0 to 1, straight between the corners of a crooked grid."""
    p = p @ TURN + (s % 7) * 1.37; i = np.floor(p).astype(np.int64); f = p - i; o = np.argsort(-f, axis=1); g = np.take_along_axis(f, o, 1); q = i.copy(); r = np.arange(len(p)); v = lambda: rnd(q[:, 0], q[:, 1], q[:, 2], s); h = v() * (1 - g[:, 0])
    for k in range(3): q[r, o[:, k]] += 1; h += v() * (g[:, k] - (g[:, k + 1] if k < 2 else 0))
    return h

# ---------------------------------------------------------------- shapes
def normals(P, F, w=None):
    n = np.cross(P[F[:, 1]] - P[F[:, 0]], P[F[:, 2]] - P[F[:, 0]]); r = np.zeros_like(P)
    for k in range(3):
        for a in range(3): r[:, a] += np.bincount(F[:, k], n[:, a], len(P))
    return r / np.maximum(np.linalg.norm(r, axis=1), 1e-12)[:, None]
def edges(F):
    e = np.sort(np.concatenate([F[:, [0, 1]], F[:, [1, 2]], F[:, [2, 0]]]), axis=1); u, i = np.unique(e[:, 0].astype(np.int64) << 32 | e[:, 1], return_inverse=True); return np.stack([u >> 32, u & 0xffffffff], 1), i.reshape(3, -1).T
def finer(P, F, U, G, want):
    """Halves every edge that is longer than wanted until none is. U: a place on the picture for every corner, G: which old face a triangle belongs to, want(face, middle of edge) = metres."""
    for _ in range(12):
        E, fe = edges(F); L = np.linalg.norm(P[E[:, 0]] - P[E[:, 1]], axis=1); t = np.full(len(E), 9.)
        for k in range(3): np.minimum.at(t, fe[:, k], want(G))
        mid = (P[E[:, 0]] + P[E[:, 1]]) / 2; t = np.where(np.maximum(P[E[:, 0], 2], P[E[:, 1], 2]) < .012, np.maximum(t, .05), t); cut = L > t
        if not cut.any(): break
        new = np.full(len(E), -1); new[cut] = len(P) + np.arange(cut.sum()); P = np.concatenate([P, mid[cut]]); m = new[fe]; has = m >= 0; n = has.sum(1); nf, nu, ng = [F[n == 0]], [U[n == 0]], [G[n == 0]]; um = (U + np.roll(U, -1, axis=1)) / 2
        def add(sel, *tri):
            for t3 in tri: nf.append(np.stack([a for a, _ in t3], 1)); nu.append(np.stack([b for _, b in t3], 1)); ng.append(G[sel])
        for k in range(3):  # turn every triangle so that there are only three cases left
            a, b, c = k, (k + 1) % 3, (k + 2) % 3; s = (n == 1) & has[:, a]; v = lambda j: (F[s, j], U[s, j]); w = lambda j: (m[s, j], um[s, j]); add(s, (v(a), w(a), v(c)), (w(a), v(b), v(c)))
            s = (n == 2) & ~has[:, c]; add(s, (w(a), v(b), w(b)), (v(a), w(a), w(b)), (v(a), w(b), v(c)))
        s = n == 3; add(s, (v(0), w(0), w(2)), (w(0), v(1), w(1)), (w(2), w(1), v(2)), (w(0), w(1), w(2))); F, U, G = np.concatenate(nf), np.concatenate(nu), np.concatenate(ng)
    return P, F, U, G
def spread(x, E, k):
    n = np.bincount(E.ravel(), minlength=len(x)); n = np.maximum(n, 1)
    for _ in range(k):
        y = np.zeros_like(x)
        for a in range(x.shape[1]): y[:, a] = np.bincount(E[:, 0], x[E[:, 1], a], len(x)) + np.bincount(E[:, 1], x[E[:, 0], a], len(x))
        x = x * .4 + y / n[:, None] * .6
    return x
def groups(P, F):
    """Triangles that lie in one plane and touch are one old face."""
    n = np.cross(P[F[:, 1]] - P[F[:, 0]], P[F[:, 2]] - P[F[:, 0]]); n /= np.maximum(np.linalg.norm(n, axis=1), 1e-12)[:, None]; E, fe = edges(F); g = np.arange(len(F)); by = [[] for _ in E]
    for f in range(len(F)):
        for e in fe[f]: by[e].append(f)
    def top(i):
        while g[i] != i: g[i] = g[g[i]]; i = g[i]
        return i
    sharp = []
    for e, fs in enumerate(by):
        if len(fs) == 2 and n[fs[0]] @ n[fs[1]] > .97: g[top(fs[0])] = top(fs[1])
        else: sharp.append(e)
    g = np.unique([top(i) for i in range(len(F))], return_inverse=True)[1]; N = np.stack([np.bincount(g, n[:, a]) for a in range(3)], 1); return g, N / np.maximum(np.linalg.norm(N, axis=1), 1e-9)[:, None], E[sharp]
def reach(P, A, B):
    """How far every point is from the nearest of these edges."""
    r = np.full(len(P), 9.); d = B - A; l = np.maximum((d * d).sum(1), 1e-12)
    for i in range(0, len(P), 4096): q = P[i:i + 4096, None] - A; t = np.clip((q * d).sum(2) / l, 0, 1); r[i:i + 4096] = np.sqrt(((q - t[..., None] * d) ** 2).sum(2).min(1))
    return r
def laid(P, F, N, at, turn):
    """A picture laid on every old face from the side it faces, in metres."""
    a = np.abs(N).argmax(1); X = P[F] - at; u = np.where((a == 0)[:, None], X[..., 1], X[..., 0]); v = np.where((a == 2)[:, None], X[..., 1], X[..., 2]); c, s = np.cos(turn), np.sin(turn); o = turn * 7.3; return np.stack([u * c - v * s + o + a[:, None] * .37, u * s + v * c + o * 1.7], 2)

def broken(P, F, brick, seed):
    """One loose piece."""
    r = np.random.default_rng(seed); g, N, S = groups(P, F); lo, hi = P.min(0), P.max(0); mid = (lo + hi) / 2; big = np.linalg.norm(hi - lo); area = np.bincount(g, np.linalg.norm(np.cross(P[F[:, 1]] - P[F[:, 0]], P[F[:, 2]] - P[F[:, 0]]), axis=1) / 2)
    # The pair of sides that lie closest together were the wall's own faces: flat, one of them often painted. The rest is where it broke.
    thick = np.array([np.ptp(P @ n) for n in N]); thin = thick.argmin(); flat = (np.abs(N @ N[thin]) > .94) & ((thick < thick.max() * .55) | brick); painted = flat & (N @ N[thin] > 0) & (r.random() < (.75 if big > .3 else .4)) & (big > .05) & (not brick)
    if brick: flat = np.ones(len(N), bool); beds = np.abs(N @ N[thin]) > .94; end = area < area.max() * .3; flat &= ~(end & (r.random(len(N)) < .45))
    fine = np.clip(big * .05, .006, .0095) if brick else np.clip(big * .05, .0055, .0145); size = np.where(flat, fine * (1.2 if brick else 2.1), fine); A, B = P[S[:, 0]], P[S[:, 1]]
    P, F, U, G = finer(P, F, laid(P, F, N[g], mid, r.random() * 6.28), g, lambda G: size[G]); E, _ = edges(F); q = (P - mid) + r.random(3) * 90; d = reach(P, A, B); base = normals(P, F); soft = spread(base, E, 2); soft /= np.maximum(np.linalg.norm(soft, axis=1), 1e-9)[:, None]
    vf = np.zeros(len(P)); vn = np.zeros(len(P)); vm = np.zeros(len(P))
    for k in range(3): vf += np.bincount(F[:, k], ~flat[G], len(P)); vn += np.bincount(F[:, k], minlength=len(P)); vm += np.bincount(F[:, k], (beds if brick else painted)[G], len(P))
    stone, mark = vf / np.maximum(vn, 1), vm / np.maximum(vn, 1); k = min(1., big / .16)
    if brick: x = (rough(q * 60, 1) - .5) * .0022 + (noise(q * 14, 5) - .5) * .002 + stone * ((facets(q * 28, 9) - .55) * .020 + (facets(q * 75, 10) - .5) * .006); wear, deep = .0055, .016
    else: x = (rough(q * 45, 1) - .5) * .0014 + stone * ((facets(q * 12, 13) - .55) * .022 * k + (facets(q * 27 + noise(q * 9, 6)[:, None] * .4, 17) - .5) * .019 * min(1., big / .12) + (facets(q * 66, 19) - .5) * .0065 * min(1., big / .06) + pebbles(q * 62, 11) * .0014 * min(1., big / .1)); wear, deep = .0045 * k + .0008, .034 * k
    low = np.clip(rough(q * (24 if brick else 13), 21, 2) - .56, 0, 1) * 3.2; e = wear * (.35 + 1.5 * noise(q * 21, 31)); x -= np.clip(1 - d / np.maximum(e * 2.2, 1e-4), 0, 1) ** 2 * e  # worn edges, then whole bites out of them
    bite = np.clip(low, 0, 1) * deep * np.clip(1 - d / (deep * 2.4), 0, 1) ** 1.3; x -= bite * (.7 + .6 * facets(q * 30, 41)); gone = np.clip(bite / .004, 0, 1); stone = np.maximum(stone, gone); left = mark * (1 - gone)
    if brick: m = np.clip((rough(q * 19, 51, 4) - .5) * 7, 0, 1) * left; x += m * (.0022 + .003 * noise(q * 90, 53)); left = m
    else: left = left * np.clip((rough(q * 6, 51) - .33) * 6 + .3, 0, 1)
    x = np.clip(x, -.22 * thick.min(), .012); x = np.where(P[:, 2] < .012, np.minimum(x, 0), x); P = P + soft * x[:, None]; P[:, 2] = np.maximum(P[:, 2], min(lo[2], 0.0005)); around = spread(x[:, None], E, 6)[:, 0]; open_ = np.clip(.72 + (x - around) * 120, .3, 1)
    return P, F, U, np.stack([left, stone, np.full(len(P), r.random()), open_], 1)

def height():
    """The scanned height of the debris the mound's picture shows."""
    d = f'{IMP}/polyhaven'; os.makedirs(d, exist_ok=True); f = f'{d}/concrete_debris_h.png'
    if not os.path.exists(f):
        with open(f + '.part', 'wb') as o: o.write(urllib.request.urlopen(urllib.request.Request('https://dl.polyhaven.org/file/ph-assets/Textures/png/2k/concrete_debris/concrete_debris_disp_2k.png', headers={'User-Agent': 'Mozilla/5.0 (texture download)'}), timeout=90).read())
        os.replace(f + '.part', f)
    im = bpy.data.images.load(f); im.colorspace_settings.name = 'Non-Color'; w, h = im.size; a = np.empty(w * h * 4, np.float32); im.pixels.foreach_get(a); a = a.reshape(h, w, 4)[..., 0]; return (a - a.mean()) / (np.percentile(a, 99) - np.percentile(a, 1))
def look(H, u):
    h, w = H.shape; x, y = u[:, 0] * w - .5, u[:, 1] * h - .5; i, j = np.floor(x).astype(int), np.floor(y).astype(int); fx, fy = x - i, y - j; at = lambda a, b: H[b % h, a % w]; return (at(i, j) * (1 - fx) + at(i + 1, j) * fx) * (1 - fy) + (at(i, j + 1) * (1 - fx) + at(i + 1, j + 1) * fx) * fy
def mound(P, F, U, H):
    """The big heap: two metres of picture hold a real thickness of about five centimetres."""
    E, fe = edges(F); rim = np.bincount(fe.ravel(), minlength=len(E)) == 1; A, B = P[E[rim, 0]], P[E[rim, 1]]; P, F, U, G = finer(P, F, U, np.zeros(len(F), int), lambda G: np.full(len(G), .017)); E, _ = edges(F); N = spread(normals(P, F), E, 4); N /= np.linalg.norm(N, axis=1)[:, None]
    uv = np.zeros((len(P), 2)); uv[F.ravel()] = U.reshape(-1, 2); fade = np.clip(reach(P, A, B) / .25, 0, 1) if len(A) else np.ones(len(P)); x = look(H, uv / TILE) * .062 + (look(H, uv / (TILE * .37)) * .014); x = x * fade; x += (rough(P * 5, 3) - .5) * .05 * fade; around = spread(x[:, None], E, 8)[:, 0]
    return P + N * x[:, None], F, U, np.stack([np.zeros(len(P)), np.ones(len(P)), noise(P * 1.3, 5), np.clip(.7 + (x - around) * 55, .1, 1)], 1)

TILE = 1.5
def main():
    bpy.ops.wm.read_factory_settings(use_empty=True); bpy.ops.import_scene.fbx(filepath=f'{IMP}/level/Level.fbx'); out = []; total = pieces = 0
    for kind in ('M_chunk', 'M_brick', 'M_rubble'):
        old = [o for o in bpy.data.objects if o.type == 'MESH' and o.data.materials[0].name.split('.')[0] == kind and ONLY in o.name]; got = []; c = 0
        for i, o in enumerate(old):  # the level is cut into squares, and some pieces with it: put them together again first
            me = o.data; me.calc_loop_triangles(); W = np.array(o.matrix_world); n = len(me.vertices); P = np.empty(n * 3); me.vertices.foreach_get('co', P); P = P.reshape(-1, 3) @ W[:3, :3].T + W[:3, 3]; t = len(me.loop_triangles); F = np.empty(t * 3, int); me.loop_triangles.foreach_get('vertices', F); C = np.empty(t * 3, int); me.loop_triangles.foreach_get('loops', C)
            u = np.empty(len(me.loops) * 2); me.uv_layers[0].data.foreach_get('uv', u); got.append((P, F.reshape(-1, 3) + c, u.reshape(-1, 2)[C].reshape(-1, 3, 2), np.full(t, i))); c += n
        if not got: continue
        P, F, U, I = (np.concatenate([g[k] for g in got]) for k in range(4)); _, first, back = np.unique(np.round(P / 2e-5).astype(np.int64), axis=0, return_index=True, return_inverse=True); P = P[first]; F = back.ravel()[F]; ok = (F[:, 0] != F[:, 1]) & (F[:, 1] != F[:, 2]) & (F[:, 2] != F[:, 0]); F, U, I = F[ok], U[ok], I[ok]; into = [[] for _ in old]
        if kind == 'M_rubble':
            H = height(); say('mound: picture runs', np.round(np.ptp(U.reshape(-1, 2), axis=0), 2), 'over', np.round(np.ptp(P, axis=0), 2), 'm'); into[0].append(mound(P, F, U, H))
        else:
            lab = np.arange(len(P))
            while True:  # what hangs together
                m = lab[F].min(1); new = lab.copy(); [np.minimum.at(new, F[:, k], m) for k in range(3)]; new = new[new]
                if (new == lab).all(): break
                lab = new
            by = np.argsort(lab[F[:, 0]], kind='stable'); cuts = np.flatnonzero(np.diff(lab[F[by, 0]])) + 1; loose = 0
            for sel in np.split(by, cuts):
                f = F[sel]; v, i = np.unique(f, return_inverse=True); p = P[v]; i = i.reshape(-1, 3); pieces += 1; loose += np.bincount(edges(i)[1].ravel()).min() < 2; into[np.bincount(I[sel]).argmax()].append(broken(p, i, kind == 'M_brick', abs(int(p.mean(0) @ np.array([1e4, 3.7e6, 1.9e5]))) + 1))
            say(kind, len(cuts) + 1, 'pieces,', loose, 'of them with an open side')
        for o, parts in zip(old, into):
            if not parts: say('nothing left for', o.name); continue
            k = np.cumsum([0] + [len(p[0]) for p in parts]); P = np.concatenate([p[0] for p in parts]); F = np.concatenate([p[1] + a for p, a in zip(parts, k)]); U = np.concatenate([p[2] for p in parts]); V = np.concatenate([p[3] for p in parts]); total += len(F)
            name = o.name; me2 = bpy.data.meshes.new(name); me2.vertices.add(len(P)); me2.vertices.foreach_set('co', P.astype(np.float32).ravel()); me2.loops.add(len(F) * 3); me2.loops.foreach_set('vertex_index', F.ravel().astype(np.int32)); me2.polygons.add(len(F)); me2.polygons.foreach_set('loop_start', np.arange(0, len(F) * 3, 3, dtype=np.int32)); me2.update(calc_edges=True)
            me2.uv_layers.new(name='UV0').data.foreach_set('uv', U.astype(np.float32).ravel()); me2.color_attributes.new('Broken', 'BYTE_COLOR', 'CORNER').data.foreach_set('color', V[F.ravel()].astype(np.float32).ravel()); me2.polygons.foreach_set('use_smooth', np.ones(len(F), bool)); me2.materials.append(o.data.materials[0]); o.name = 'old'; b = bpy.data.objects.new(name, me2); bpy.context.scene.collection.objects.link(b); out.append(b)
    say(pieces, 'pieces in', len(out), 'meshes,', total, 'triangles')
    for o in list(bpy.data.objects):
        if o not in out: bpy.data.objects.remove(o)
        else: o.select_set(True)
    if OUT.endswith('.blend'): bpy.ops.wm.save_as_mainfile(filepath=OUT)
    else: bpy.ops.export_scene.fbx(filepath=OUT, use_selection=True, object_types={'MESH'}, mesh_smooth_type='OFF', use_tspace=False, add_leaf_bones=False, bake_anim=False, path_mode='STRIP', use_custom_props=False, colors_type='LINEAR')
    say('wrote', OUT, f'{os.path.getsize(OUT) / 1e6:.0f} MB')
main()
