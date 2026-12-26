"""The steel windows of the factory, rolled bars instead of plain sticks. level.py hands over the welded sticks of the web game; what comes back are the same windows with the same panes:
a frame that ends exactly where the wall begins (the sticks ran three centimetres into the plaster and stood out where it has come off), T and I shaped glazing bars that end at the frame,
and in the bigger ones a light that opens, with its hinges and its handle on the side of the room."""
import numpy as np
def pieces(p, ix):
    """The triangles that hang together: [(lowest corner, highest corner, which triangles)]"""
    _, v = np.unique(np.round(p * 2000).astype(int), axis=0, return_inverse=True); v = v.ravel(); up = list(range(v.max() + 1))
    def top(a):
        while up[a] != a: up[a] = up[up[a]]; a = up[a]
        return a
    for a, b, c in v[ix]: up[top(b)] = top(a); up[top(c)] = top(a)
    r = np.array([top(i) for i in v]); t = r[ix[:, 0]]; return [(p[r == k].min(0), p[r == k].max(0), t == k) for k in np.unique(t)]
def windows(p, ix):
    """Which sticks make one window. A stick is five centimetres deep and four and a half or, round the outside, nearly seven wide."""
    out = []
    for lo, hi, t in pieces(p, ix):
        d = hi - lo; ax = next((k for k in (0, 1) if abs(d[k] - .05) < .004), None)
        if ax is None: continue
        w = min(d[1 - ax], d[2])
        if not (.040 < w < .072): continue
        for g in out:
            if g['ax'] == ax and abs(g['at'] - (lo[ax] + hi[ax]) / 2) < .01 and any((lo <= b + .06).all() and (hi >= a - .06).all() for a, b, _ in g['bars']): g['bars'].append((lo, hi, t)); break
        else: out.append({'ax': ax, 'at': (lo[ax] + hi[ax]) / 2, 'bars': [(lo, hi, t)]})
    return [g for g in out if len(g['bars']) >= 4]
def rolled(g, inside):
    """One window as bars (u0, u1, h0, h1, v0, v1): u along the wall, h up, v through it, the room at +v."""
    U = 1 - g['ax']; lo = np.min([a for a, _, _ in g['bars']], 0); hi = np.max([b for _, b, _ in g['bars']], 0); u0, u1, h0, h1 = lo[U] + .034, hi[U] - .034, lo[2] + .034, hi[2] - .034
    up = sorted({round(float(a[U] + b[U]) / 2, 3) for a, b, _ in g['bars'] if b[2] - a[2] > b[U] - a[U]}); across = sorted({round(float(a[2] + b[2]) / 2, 3) for a, b, _ in g['bars'] if b[2] - a[2] <= b[U] - a[U]})
    up = [x for x in up if u0 + .06 < x < u1 - .06]; across = [x for x in across if h0 + .06 < x < h1 - .06]; F, T, s = .034, .025, 1 if inside > 0 else -1; B = []
    B += [(u0, u0 + F, h0, h1, -T, T), (u1 - F, u1, h0, h1, -T, T), (u0 + F, u1 - F, h0, h0 + F, -T, T), (u0 + F, u1 - F, h1 - F, h1, -T, T)]  # round the outside
    B += [(u0 + F, u0 + F + .009, h0 + F, h1 - F, -.004, .004), (u1 - F - .009, u1 - F, h0 + F, h1 - F, -.004, .004), (u0 + F, u1 - F, h0 + F, h0 + F + .009, -.004, .004), (u0 + F, u1 - F, h1 - F - .009, h1 - F, -.004, .004)]  # the rib the panes lie against
    for x in up: B += [(x - .021, x + .021, h0 + F, h1 - F, .012, .0225), (x - .021, x + .021, h0 + F, h1 - F, -.0225, -.012), (x - .005, x + .005, h0 + F, h1 - F, -.012, .012)]
    for y in across: B += [(u0 + F, u1 - F, y - .021, y + .021, .0125, .0215), (u0 + F, u1 - F, y - .021, y + .021, -.0215, -.0125), (u0 + F, u1 - F, y - .005, y + .005, -.0125, .0125)]
    if inside and len(up) >= 3 and len(across) >= 1 and h1 - h0 > 1.2 and lo[2] < 1.4:  # the light that opens: two panes wide in the middle, everything above the lowest bar
        a, b, c, d = up[0], up[2] if len(up) == 3 else up[-1], across[0], h1 - F - .004; w = .016; K = [(a - w, a + w, c - w, d, .0225, .031), (b - w, b + w, c - w, d, .0225, .031), (a + w, b - w, c - w, c + w, .0225, .031), (a + w, b - w, d - 2 * w, d, .0225, .031)]
        for y in (c + .16, d - .16): K += [(a - .030, a - .008, y - .035, y + .035, .031, .037), (a - .024, a - .014, y - .042, y + .042, .034, .046)]
        m = (c + d) / 2; K += [(b - .015, b + .015, m - .045, m + .045, .031, .036), (b - .008, b + .008, m - .008, m + .008, .036, .056), (b - .0065, b + .0065, m - .115, m + .012, .054, .064), (b - .009, b + .009, m - .126, m - .112, .052, .066)]; B += K
    return [(a, b, c, d, *sorted((e * s, f * s))) for a, b, c, d, e, f in B]
def better(geo, rooms, boxes_of):
    """geo as level.py keeps it (points, normals, uv, second uv, triangles, wear), the windows in it made anew."""
    p, n, uv, u2, ix, wr = geo; found = windows(p, ix)
    if not found: return geo, 0
    gone = np.any([t for g in found for _, _, t in g['bars']], 0); P, N, U, I, R = [p], [n], [uv], [ix[~gone]], [wr]; k = len(p)
    for g in found:
        lo = np.min([a for a, _, _ in g['bars']], 0); hi = np.max([b for _, b, _ in g['bars']], 0); mid = (lo + hi) / 2; ax = g['ax']; side = 0
        for s in (1, -1):
            q = mid.copy(); q[ax] += .6 * s
            if any(r[0] <= q[0] <= r[2] and r[1] <= q[1] <= r[3] for r in rooms.values()): side = side + s
        place = (lambda u, v, h, at=g['at']: (at + v, u, h)) if ax == 0 else (lambda u, v, h, at=g['at']: (u, at + v, h))
        a, b, c, _, i, w = boxes_of(rolled(g, side), place); flip = np.einsum('ij,ij->i', np.cross(a[i[:, 1]] - a[i[:, 0]], a[i[:, 2]] - a[i[:, 0]]), b[i[:, 0]]) < 0; i[flip] = i[flip][:, ::-1]; P.append(a); N.append(b); U.append(c); I.append(i + k); R.append(w); k += len(a)
    return [np.concatenate(P), np.concatenate(N), np.concatenate(U), None, np.concatenate(I), np.concatenate(R)], len(found)
