"""Two pictures for the loose things: the cracks around a bullet hole in window glass, and a job card that has been lying on a factory floor for years.
usage: python3 -I card.py      Writes Import/extras/T_Cracks.png (white, how solid it is in alpha) and T_JobCard.png. Needs numpy, scipy and Pillow."""
import math, os
import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont
from scipy.ndimage import gaussian_filter, zoom
HERE = os.path.dirname(os.path.abspath(__file__)); OUT = os.path.join(HERE, '../../Import/extras'); FONTS = os.path.join(HERE, '../../Import/fonts')
R = np.random.default_rng(41)
def cloud(w, h, cell, deep=4):
    """Soft noise, 0 to 1."""
    a = np.zeros((h, w)); k = 1.0
    for i in range(deep):
        c = max(cell / 2 ** i, 1.5); g = R.random((int(h / c) + 4, int(w / c) + 4)); a += zoom(g, (h / (g.shape[0] - 3), w / (g.shape[1] - 3)), order=3)[:h, :w] * k; k *= .5
    a -= a.min(); return a / a.max()

def cracks(n=1024, up=3):
    s = n * up; im = Image.new('L', (s, s)); d = ImageDraw.Draw(im); c = s / 2; hole = 9.5 * up; m = 23; ways = np.sort((np.arange(m) + R.uniform(-.36, .36, m)) / m * 2 * math.pi); runs = []
    def run(x, y, a, far, strong, twig):
        """One crack: nearly straight, with small sudden turns, thinner the further it gets."""
        p = [(x, y)]; gone = 0; turn = 0
        while gone < far:
            step = R.uniform(9, 46) * up; turn = turn * .5 + R.normal(0, .055); a += turn; x += math.cos(a) * step; y += math.sin(a) * step; gone += step; p.append((x, y))
            if twig and gone > 40 * up and R.random() < .13: run(x, y, a + R.choice([-1, 1]) * R.uniform(.25, .7), far * R.uniform(.12, .45), strong * .7, False)
        for i in range(len(p) - 1):
            k = i / len(p); d.line([p[i], p[i + 1]], fill=int(255 * strong * (1 - k) ** .6), width=max(1, round((2.1 - 1.3 * k) * up * (.6 + .4 * strong))))
        return p
    for a in ways: runs.append(run(c + math.cos(a) * hole * .9, c + math.sin(a) * hole * .9, a, min(R.lognormal(5.15, .5), 470) * up, R.uniform(.5, 1), True))
    def along(p, r):
        for q in p:
            if math.hypot(q[0] - c, q[1] - c) >= r: return q
    for r0 in (17, 27, 41, 66, 104, 160):  # broken rings, straight from one long crack to the next
        for i in range(m):
            if R.random() > (.9 if r0 < 30 else .62 if r0 < 70 else .34): continue
            r = r0 * up * R.uniform(.86, 1.16); a, b = along(runs[i], r), along(runs[(i + 1) % m], r * R.uniform(.9, 1.1))
            if a and b and math.dist(a, b) < r * 1.1: d.line([a, ((a[0] + b[0]) / 2 + R.normal(0, r * .03), (a[1] + b[1]) / 2 + R.normal(0, r * .03)), b], fill=int(255 * R.uniform(.35, .85)), width=max(1, round(1.3 * up)))
    a = np.asarray(im.resize((n, n), Image.LANCZOS), float) / 255; y, x = np.mgrid[0:n, 0:n] - n / 2 + .5; r, an = np.hypot(x, y), np.arctan2(y, x); flakes = cloud(n, n, 7, 3); rays = np.interp(an, np.linspace(-math.pi, math.pi, 97), np.r_[(v := R.random(96)), v[0]])
    edge = 15 + 13 * rays; crushed = np.clip((edge - r) / 5, 0, 1) * (.55 + .75 * flakes); a = np.maximum(a, np.clip(crushed, 0, 1)); a = np.maximum(a, gaussian_filter(a, 2.2) * .55)  # glass ground to powder round the hole
    ragged = 9.5 * (.84 + .34 * np.interp(an, np.linspace(-math.pi, math.pi, 23), np.r_[(v := R.random(22)), v[0]])); a *= np.clip(r - ragged, 0, 1) * np.clip((n / 2 - 8 - r) / 60, 0, 1); tone = np.clip(.62 + .38 * flakes + .2 * (r < 30), 0, 1)
    Image.fromarray((np.dstack([tone, tone, tone, np.clip(a, 0, 1)]) * 255).astype('uint8'), 'RGBA').save(OUT + '/T_Cracks.png')

def scrawl(d, x, y, wide, tall, ink, up):
    """Handwriting nobody can read from a chest camera: letters joined up, words apart."""
    end = x + wide; pen = []
    while x < end:
        for _ in range(R.integers(2, 8)):
            kind = R.integers(0, 5); w = tall * R.uniform(.42, .72); h = tall * R.uniform(.42, .6); t = np.linspace(0, 1, 14)
            if kind == 0: q = np.c_[x + w * t, y - h * np.sin(t * math.pi) ** .8]
            elif kind == 1: q = np.c_[x + w * (t + .28 * np.sin(t * 2 * math.pi)), y - h * .5 * (1 - np.cos(t * 2 * math.pi))]
            elif kind == 2: q = np.c_[x + w * (t + .22 * np.sin(t * 2 * math.pi)), y - tall * 1.05 * .5 * (1 - np.cos(t * 2 * math.pi))]
            elif kind == 3: q = np.c_[x + w * (t - .20 * np.sin(t * 2 * math.pi)), y + tall * .42 * .5 * (1 - np.cos(t * 2 * math.pi))]
            else: q = np.c_[x + w * t, y - h * np.abs(np.sin(t * 2 * math.pi))]
            pen += [tuple(p) for p in q]; x += w
        if len(pen) > 1: d.line(pen, fill=ink, width=max(1, round(R.uniform(.9, 1.35) * up)), joint='curve')
        if R.random() < .3: d.ellipse([x - 3 * up, y - tall * .9, x - 1.4 * up, y - tall * .9 + 1.6 * up], fill=ink)
        pen = []; x += tall * R.uniform(.5, .9)

def card(w=1024, h=1448, up=2):
    W, H = w * up, h * up; f = lambda n, s: ImageFont.truetype(f'{FONTS}/{n}.ttf', int(s * up)); print_ = Image.new('L', (W, H)); d = ImageDraw.Draw(print_); box = lambda a, b, c, e, k=1.6: d.rectangle([a * up, b * up, c * up, e * up], outline=235, width=round(k * up)); put = lambda x, y, s, t, n='Barlow_500Medium': d.text((x * up, y * up), t, font=f(n, s), fill=235)
    put(70, 58, 54, 'HALDEN WORKS', 'BarlowSemiCondensed_700Bold'); put(72, 122, 25, 'Pressing and finishing, hall 2'); put(724, 62, 44, 'JOB CARD', 'BarlowSemiCondensed_700Bold'); put(724, 120, 25, 'Form 17 / B'); d.line([70 * up, 168 * up, 954 * up, 168 * up], fill=235, width=4 * up)
    for i, (a, b, t) in enumerate(((70, 430, 'Part no.'), (430, 700, 'Order'), (700, 954, 'Date'), (70, 430, 'Machine'), (430, 700, 'Shift'), (700, 954, 'Operator'))): y = 190 + 78 * (i // 3); box(a, y, b, y + 78); put(a + 10, y + 6, 19, t)
    cols = (70, 150, 470, 590, 710, 832, 954); top, row, n = 384, 50, 15
    for k, t in enumerate(('Op.', 'Work done', 'Pieces', 'Scrap', 'Hours', 'Signed')): put(cols[k] + 9, top + 12, 21, t, 'BarlowSemiCondensed_600SemiBold')
    for i in range(n + 1): d.line([70 * up, (top + 46 + i * row) * up, 954 * up, (top + 46 + i * row) * up], fill=200, width=round(1.3 * up))
    for x in cols: d.line([x * up, top * up, x * up, (top + 46 + n * row) * up], fill=215, width=round(1.5 * up))
    d.line([70 * up, top * up, 954 * up, top * up], fill=235, width=3 * up); put(70, 1204, 21, 'Remarks'); box(70, 1234, 700, 1360); put(724, 1204, 21, 'Checked by'); box(724, 1234, 954, 1360)
    ink = Image.new('L', (W, H)); d2 = ImageDraw.Draw(ink); hand = lambda x, y, wide, tall: scrawl(d2, x * up, y * up, wide * up, tall * up, 255, up)
    for x, y, wide in ((90, 256, 210), (450, 256, 130), (724, 256, 150), (90, 334, 170), (450, 334, 60), (720, 334, 150)): hand(x, y, wide, 24)
    for i in range(11):
        if R.random() < .12: continue
        y = top + 46 + i * row + 36; hand(84, y, 22, 20); hand(162, y, R.uniform(120, 265), 21); hand(486, y, 40, 20); hand(724, y, 34, 20); hand(846, y, 66, 23)
        if R.random() < .4: hand(606, y, 22, 20)
    hand(90, 1284, 520, 23); hand(90, 1330, 300, 23); hand(740, 1312, 150, 34)
    stamp = Image.new('L', (420 * up, 150 * up)); d3 = ImageDraw.Draw(stamp); d3.rounded_rectangle([8 * up, 8 * up, 412 * up, 142 * up], 14 * up, outline=255, width=6 * up); d3.text((38 * up, 30 * up), 'INSPECTED', font=f('BarlowSemiCondensed_700Bold', 74), fill=255); stamp = stamp.rotate(9, expand=True, resample=Image.BICUBIC); red = Image.new('L', (W, H)); red.paste(stamp, (470 * up, 985 * up))
    small = lambda im: np.asarray(im.resize((w, h), Image.LANCZOS), float) / 255; P, K, S = small(print_), small(ink), small(red); y, x = np.mgrid[0:h, 0:w].astype(float)
    big, mid, fine = cloud(w, h, 420), cloud(w, h, 60), cloud(w, h, 3, 2); fibre = gaussian_filter(R.normal(0, 1, (h, w)), (.6, 1.4)); c = np.array([.735, .675, .545])[None, None] * np.ones((h, w, 1))
    def dye(k, col): nonlocal c; c = c * (1 - k[..., None]) + c * np.array(col)[None, None] * k[..., None]
    c *= (1 + .035 * fibre + .10 * (mid - .5))[..., None]; near = np.minimum.reduce([x, w - x, y, h - y]); dye(np.clip(1 - (near + 60 * (mid - .5)) / 70, 0, 1) * .55, (.72, .58, .40)); worn = np.clip(.35 + 1.1 * mid + .35 * fine, 0, 1)
    dye(P * .80 * worn, (.16, .16, .17)); dye(K * .84 * np.clip(.55 + .7 * fine, 0, 1), (.17, .21, .46)); dye(S * .62 * np.clip(1.5 * cloud(w, h, 26) - .12, 0, 1) , (.74, .20, .18))
    dye(np.clip((big - .52) * 3.0, 0, 1) * .5, (.66, .56, .42)); tide = np.clip(1 - np.abs(big - .55) / .012, 0, 1); dye(tide * .38, (.55, .42, .28))  # it has been wet, and dried with an edge
    for cx, cy, r in ((790, 760, 112),): q = np.hypot(x - cx, (y - cy) * 1.03) + 7 * (mid - .5); dye(np.clip(1 - np.abs(q - r) / 6, 0, 1) * (.3 + .5 * mid) * (np.arctan2(y - cy, x - cx) > -2.2), (.46, .30, .16))  # a mug stood on it
    for _ in range(9): cx, cy, r, a = R.uniform(40, w - 40), R.uniform(40, h - 40), R.uniform(15, 30), R.uniform(0, 3); u, v = (x - cx) * math.cos(a) + (y - cy) * math.sin(a), (y - cy) * math.cos(a) - (x - cx) * math.sin(a); q = np.hypot(u / r, v / (r * 1.4)); ridge = .55 + .45 * np.sin(np.hypot(u, v * .8 + r) * 1.25); dye(np.clip((1 - q) * 3, 0, 1) * ridge * R.uniform(.2, .55), (.26, .23, .20))  # oily fingers
    a = math.radians(-24); u, v = (x - 380) * math.cos(a) + (y - 900) * math.sin(a), (y - 900) * math.cos(a) - (x - 380) * math.sin(a); wide = 190 - 46 * np.clip(np.abs(v + 60) / 420, 0, 1) - 40 * np.exp(-((v - 170) / 90) ** 2); sole = np.clip((wide - np.abs(u)) / 8, 0, 1) * np.clip((560 - np.abs(v)) / 14, 0, 1) * (np.abs(v - 205) > 34); bars = ((np.mod(v + np.abs(u) * .55, 62) > 22) & (np.abs(u) > 12)).astype(float); dye(gaussian_filter(sole * bars, 1.6) * np.clip(1.9 * cloud(w, h, 90) - .55, 0, 1) * .5, (.42, .37, .31))  # and a boot
    for line, along, q in ((h * .497, y, x), (w * .503, x, y)): e = along - line - 2.2 * np.sin(q * .011) - 5 * (mid - .5); c *= (1 - .20 * np.exp(-(e / 2.2) ** 2) + .10 * np.exp(-((e - 5) / 4) ** 2))[..., None]; dye(np.exp(-(e / 16) ** 2) * .22, (.6, .52, .42))  # folded in four once
    dye(np.clip((cloud(w, h, 9, 2) - .70) * 5, 0, 1) * .5, (.38, .33, .28)); c = np.clip(c, 0, 1); keep = slice(int(h * .945), int(h * .99)), slice(int(w * .03), int(w * .10)); assert P[keep].max() < .02 and K[keep].max() < .02  # the blank corner is also the back of the sheet
    Image.fromarray((c * 255).astype('uint8')).convert('RGBA').save(OUT + '/T_JobCard.png')
cracks(); card(); print('cracks and job card drawn')
