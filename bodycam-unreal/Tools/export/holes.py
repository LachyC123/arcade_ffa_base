"""Draws Import/extras/T_Marks.png: what a pistol bullet leaves behind, four of each. Rows: plaster and concrete, steel, wood, brick.
Red: how deep (1 = the deepest that kind gets, see hwHole in Shaders/Air.ush). Green: fresh material showing. Blue: how much light still gets in. Alpha: powder, lead and soot around it.
    python3 Tools/export/holes.py
"""
import os
import numpy as np
from PIL import Image
from scipy.ndimage import gaussian_filter, zoom, map_coordinates
from scipy.spatial import cKDTree
N, OUT = 1024, 512  # worked out at twice the size
HERE = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'Import', 'extras')
Y, X = (np.mgrid[0:N, 0:N] + .5) / N - .5; R, A = np.hypot(X, Y), np.arctan2(Y, X)
step = lambda a, b, x: (lambda t: t * t * (3 - 2 * t))(np.clip((x - a) / (b - a), 0, 1))

def noise(g, cells, octaves=4, aspect=1.0):
    """Soft noise, 0 to 1, with about this many lumps across."""
    o = np.zeros((N, N)); k = 1.0
    for i in range(octaves):
        c = cells * 2 ** i; n = g.random((int(c * aspect) + 3, int(c) + 3)); o += k * zoom(n, ((N + 8) / n.shape[0], (N + 8) / n.shape[1]), order=3)[:N, :N]; k *= .5
    o -= o.min(); return o / o.max()
def around(g, waves=9, rough=.75):
    """How far something reaches in every direction, 1 on average."""
    r = np.ones_like(A)
    for k in range(1, waves): r += np.cos(A * k + g.random() * 6.28) * g.normal() * .19 / k ** rough
    return np.clip(r, .45, 1.75)
def torn(g, much=1.0):
    """Paint and plaster do not tear along soft curves: corners and small teeth."""
    return 1 + ((facets(g, 900, 0) - .5) * .34 + (noise(g, 34, 4) - .5) * .50) * much
def facets(g, count, tilt):
    """Broken faces: every spot belongs to the nearest of some points and lies on that point's slanted plane."""
    p = g.random((count, 2)) * 1.1 - .55; q = np.stack([X + (noise(g, 14, 3) - .5) * .035, Y + (noise(g, 14, 3) - .5) * .035], -1).reshape(-1, 2); _, i = cKDTree(p).query(q); s = g.normal(size=(count, 2)) * tilt; h = g.random(count)
    return (h[i] + ((q - p[i]) * s[i]).sum(1)).reshape(N, N)
def light(d, scale):
    """Darker where the ground rises all around."""
    o = np.ones_like(d)
    for s in (4, 10, 24, 50): o -= np.clip(d - gaussian_filter(d, s), 0, 1) * scale
    return np.clip(o, .12, 1)
def cracks(g, n, reach):
    o = np.zeros((N, N))
    for _ in range(n):
        a = g.random() * 6.28; r = .05; x, y = np.cos(a) * r, np.sin(a) * r; far = reach * g.uniform(.5, 1.1); wide = g.uniform(1.0, 1.7)
        while r < far:
            a += g.normal() * .22 + (np.arctan2(y, x) - a + 3.1416) % 6.2832 * .10 - .31416; x += np.cos(a) * .004; y += np.sin(a) * .004; r = np.hypot(x, y); i, j = int((y + .5) * N), int((x + .5) * N)
            if not (3 < i < N - 4 and 3 < j < N - 4): break
            w = wide * (1 - r / far) + .35; o[i - 3:i + 4, j - 3:j + 4] = np.maximum(o[i - 3:i + 4, j - 3:j + 4], np.exp(-((np.mgrid[-3:4, -3:4] ** 2).sum(0)) / (2 * w * w)))
    return o

def stone(g, brick):
    big = (.165 if brick else .150) * g.uniform(.8, 1.2); rr = R * torn(g, .55) / (big * around(g, 6, .8)); f = facets(g, 420 if brick else 300, 7.0); fine = noise(g, 60, 3)
    bowl = np.clip(1 - rr, 0, 1); d = bowl ** .75 * (.50 + .42 * f) + (fine - .5) * .10 * step(0, .12, bowl); d = np.clip(d, 0, 1) * step(0, .05, bowl)
    pit = step(.052, .018, R * (1 + (noise(g, 20, 2) - .5) * .7)); d = np.maximum(d, pit * (.80 + .2 * f))  # where the bullet itself struck
    skin = step(1.0, .965, R * torn(g) / (big * 1.38 * around(g, 6, .9))) * step(.30, .42, noise(g, 9, 4) + .30 * bowl + .06)  # paint and the top of the plaster, blown off in a thin sheet
    crack = cracks(g, g.integers(1, 4), .34); d = np.maximum(np.maximum(d, skin * .055), crack * .10 * (1 - step(0, .1, bowl)))
    fresh = np.maximum(step(0, .04, bowl), skin * .85); shade = light(d, 1.5) * (1 - crack * .65 * (1 - step(0, .05, bowl))) * (1 - .55 * pit)
    rays = noise(g, 5, 2); swirl = map_coordinates(rays, [np.clip((A / 6.2832 + .5) * N, 0, N - 1), np.clip(R * N * .5, 0, N - 1)], order=1); dust = np.exp(-(R / .19) ** 1.7) * (.35 + .9 * swirl) * (.55 + .7 * noise(g, 26, 3))
    return d, fresh, shade, np.clip(dust, 0, 1)
def steel(g):
    hole = R * (1 + (around(g, 7, .3) - 1) * .16) / .040; core = step(1.03, .93, hole); lip = np.exp(-((hole - 1.18) / .16) ** 2) * (.75 + .5 * noise(g, 24, 2)); dent = np.exp(-(R / .085) ** 2) * .55
    d = np.clip(dent - lip * .30, 0, 1); d = np.maximum(d, core); chip = step(1.0, .94, R * torn(g, .8) / (.080 * around(g, 6, .8) * g.uniform(.85, 1.2))) * (1 - core); chip = np.maximum(chip, step(.80, .86, noise(g, 30, 2)) * step(.19, .10, R))
    return d, chip * (.75 + .25 * noise(g, 40, 2)), np.clip(1 - core, 0, 1) * (1 - .35 * np.exp(-((hole - 1.55) / .3) ** 2)), np.clip(np.exp(-(R / .10) ** 2) * (.3 + .6 * noise(g, 18, 3)), 0, 1)
def wood(g):
    grain = noise(g, 70, 2, .035); x = X + (noise(g, 5, 2, .3) - .5) * .02; hole = np.hypot(x, Y * .86) / .037; core = step(1.10, .90, hole + (grain - .5) * .5)
    reach = .055 + .15 * grain ** 2.2 * g.uniform(.8, 1.2); split = step(1.0, .72, np.abs(Y) / reach) * step(.052, .030, np.abs(x) * (1 + 1.4 * np.abs(Y) / .2)); d = np.maximum(split * (.22 + .45 * grain) * step(.24, 0, np.abs(Y)), core)
    line = np.exp(-((x - .006 * np.sin(Y * 30)) / .0030) ** 2) * step(.30, .06, np.abs(Y)); d = np.maximum(d, line * .30); return d, np.maximum(split, core * .5), np.clip(light(d, .9) * (1 - .55 * line) * (1 - core * .93), 0, 1), np.exp(-(R / .075) ** 2) * .5 * grain

sheet = np.zeros((4 * N, 4 * N, 4))
for row, make in enumerate((lambda g: stone(g, False), steel, wood, lambda g: stone(g, True))):
    for col in range(4):
        g = np.random.default_rng(row * 10 + col + 3); edge = step(.495, .44, np.maximum(abs(X), abs(Y))); d, f, s, p = make(g)
        sheet[row * N:(row + 1) * N, col * N:(col + 1) * N] = np.stack([d * edge, f * edge, 1 - (1 - s) * edge, p * edge], -1)
k = N // OUT; small = sheet.reshape(4 * OUT, k, 4 * OUT, k, 4).mean((1, 3)); Image.fromarray((np.clip(small, 0, 1) * 255 + .5).astype(np.uint8), 'RGBA').save(os.path.join(HERE, 'T_Marks.png'), optimize=True)
print('T_Marks.png', os.path.getsize(os.path.join(HERE, 'T_Marks.png')) // 1024, 'KB')
