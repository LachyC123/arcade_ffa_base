"""Third step of the shotgun: paints it from what shotgun_bake.py measured. python3 -I shotgun_paint.py <work folder> <folder with walnut_veneer_02_diff.jpg and _rough.jpg (Poly Haven, CC0)> [out folder]
Every colour here is what the thing would be in daylight: blued steel gone thin where hands, holsters and the sliding fore-end rub it, oiled walnut with dents and dirt in its pores, soot on the bolt."""
import sys, os, numpy as np
from PIL import Image, ImageDraw, ImageFont
from scipy import ndimage as nd
WORK, SRC = sys.argv[1:3]; H = os.path.dirname(os.path.abspath(__file__)); OUT = sys.argv[3] if len(sys.argv) > 3 else os.path.join(H, '../../Import/gun'); rng = np.random.default_rng(12)
KIND = {k: i + 1 for i, k in enumerate(['steel', 'bright', 'wood', 'rubber', 'alloy', 'plastic', 'brass', 'red', 'white', 'dark', 'orange'])}
load = lambda n: np.load(f'{WORK}/{n}.npy'); kind = load('kind'); RES = kind.shape[0]; ON = kind > 0; pos = load('pos')[ON][:, :3]; way = load('way')[ON].astype(np.float32); deep = load('deep')[ON].astype(np.float32); edge = load('edge')[ON].astype(np.float32); K = kind[ON]; N = len(K); print(RES, 'dots painted', N, 'of', RES * RES)
x, y, z = pos.T; ang = lambda cz: np.arctan2(z - cz, y)
# ---------------------------------------------------------------- noise in space, so that no seam shows
LAT = rng.random((48, 48, 48)).astype(np.float32)
def noise(f, s=0, ax=(1, 1, 1)):
    q = pos * (np.array(ax, np.float32) * f) + np.array([13.7, 5.1, 9.3], np.float32) * (s + 1); return nd.map_coordinates(LAT, q.T, order=1, mode='grid-wrap', prefilter=False)
def cloud(f, n=4, s=0, ax=(1, 1, 1)):
    o = np.zeros(N, np.float32); a = 1; t = 0
    for i in range(n): o += a * noise(f * 2.03 ** i, s + i * 3, ax); t += a; a *= .55
    return np.clip((o / t - .5) * 1.9 + .5, 0, 1)
st = lambda a, b, v: (lambda t: t * t * (3 - 2 * t))(np.clip((v - a) / (b - a), 0, 1)); mix = lambda a, b, k: a + (b - a) * k; is_ = lambda *n: np.isin(K, [KIND[i] for i in n]); lin = lambda c: np.where(c <= .04045, c / 12.92, ((c + .055) / 1.055) ** 2.4); srgb = lambda c: np.where(c <= .0031308, c * 12.92, 1.055 * np.clip(c, 1e-9, None) ** (1 / 2.4) - .055)
# ---------------------------------------------------------------- scratches, drawn straight onto the unwrapped picture
def strokes(n, l0, l1, w, lo, seed, bend=.06):
    r = np.random.default_rng(seed); k = RES / 4096; im = Image.new('L', (RES, RES)); d = ImageDraw.Draw(im)
    for _ in range(n):
        a = r.uniform(0, np.pi); l = r.uniform(l0, l1) * k * r.uniform(.3, 1); p = r.uniform(0, RES, 2); c = r.uniform(-bend, bend); P = []
        for t in np.linspace(-.5, .5, 7): P.append((p[0] + np.cos(a + c * t * 6) * l * t, p[1] + np.sin(a + c * t * 6) * l * t))
        d.line(P, fill=int(r.uniform(lo, 255)), width=max(1, int(round(w * k))))
    return np.asarray(nd.gaussian_filter(np.asarray(im, np.float32), .55), np.float32)[ON] / 255
fine, long_, gouge = strokes(15000, 20, 170, 1, 20, 1, .02), strokes(900, 80, 420, 1, 40, 2, .015), strokes(170, 30, 190, 3, 90, 3, .02)
big, mid_, small, grit = cloud(.09, 4, 1), cloud(.35, 4, 2), cloud(1.7, 4, 3), cloud(9, 3, 4); along = cloud(.5, 3, 7, (.10, 3.2, 3.2)); brushed = cloud(1.0, 3, 8, (.35, 26, 26)); bump = cloud(24, 2, 9)
col = np.zeros((N, 3), np.float32); rough = np.full(N, .5, np.float32); metal = np.zeros(N, np.float32); high = np.zeros(N, np.float32) # high: what the surface does in hundredths of a millimetre
near = 1 - edge; near = st(.18, .62, near) # 1 on a sharp outer edge
near = near * np.where((x > 17) & (x < 20.8) & (np.abs(way[:, 1]) > .97) & (z < 6.2) & (z > 4.7), 0, 1) * np.where((x > 49.6) & (z < 6.5) & (np.abs(way[:, 0]) < .5), .45, 1) # thin walls are no edges; knurling is not worn through
corner = 1 - st(.25, .85, deep); BARE = np.array([.46, .445, .42], np.float32)
def put(m, c, r, me): col[m] = c if np.ndim(c) == 1 else c[m]; rough[m] = r if np.ndim(r) == 0 else r[m]; metal[m] = me if np.ndim(me) == 0 else me[m]
C = lambda *c: np.array(c, np.float32)
# ---------------------------------------------------------------- blued steel
m = is_('steel', 'dark'); base = C(.040, .043, .050) * (.80 + .55 * mid_[:, None]) + C(.010, .006, .001) * small[:, None]; ro = .36 + .16 * mid_ + .06 * bump
rec = (x > .8) & (x < 21); tube = (np.abs(np.hypot(y, z - 5.02) - 1.30) < .06) & (x > 21) & (x < 49.6); brl = (x > 21) & (z > 6.3)
wear = near * st(.34, .74, .55 * mid_ + .45 * small + .25 * near) # edges first
wear = np.maximum(wear, tube * st(.52, .78, along) * .85 * st(21, 25, x) * (1 - .6 * st(44, 49, x))) # where the fore-end runs up and down
wear = np.maximum(wear, rec * (np.abs(way[:, 1]) > .9) * st(.60, .92, .5 * big + .3 * mid_ + .2 * along) * .30) # where it is carried against a leg
wear = np.maximum(wear, brl * st(62.5, 66.6, x) * st(.35, .75, small * .5 + mid_ * .5) * .55); wear = np.maximum(wear, long_ * st(.3, .7, mid_) * .55); wear = np.maximum(wear, gouge * .75); wear = np.maximum(wear, fine * .16); wear *= 1 - .8 * corner
brown = st(.62, .84, .6 * cloud(.8, 4, 21) + .4 * small) * st(.45, .8, small) * (1 - wear) * (.35 + .65 * near + .5 * corner) # the first freckles of rust
c = mix(base, BARE * (.86 + .22 * brushed[:, None]), wear[:, None]); r = mix(ro, .30 + .12 * small, wear); me = np.ones(N, np.float32); b = np.clip(brown, 0, 1) * .8; c = mix(c, C(.135, .060, .026) * (.7 + .6 * grit[:, None]), b[:, None]); r = mix(r, .82, b); me = me * (1 - .85 * b)
g = corner * (.5 + .5 * small) * .75; c = mix(c, C(.022, .019, .016), g[:, None]); r = mix(r, .74, g); me *= 1 - .55 * g; d = st(.45, .85, big * .5 + mid_ * .5) * st(.2, .9, way[:, 2]) * .10; c = mix(c, C(.23, .205, .17), d[:, None]); r = mix(r, .85, d); me *= 1 - d; put(m, c, r, me); high[m] = (-.9 * long_ - .25 * fine - 3.2 * gouge + .45 * bump - 1.0 * brown * grit)[m]
k = is_('dark'); col[k] *= .55; rough[k] = np.maximum(rough[k], .55)
# ---------------------------------------------------------------- steel left bright: bolt, bars, pins
m = is_('bright'); base = C(.52, .505, .475) * (.78 + .30 * brushed[:, None]); soot = st(.35, .8, .5 * mid_ + .3 * small + .45 * st(16.0, 20, x) * (z > 6)) * .75; c = mix(base, C(.045, .041, .037), soot[:, None]); r = .24 + .16 * brushed + .32 * soot; me = 1 - .55 * soot; g = corner * .8; c = mix(c, C(.03, .027, .023), g[:, None]); r = mix(r, .72, g); put(m, c, r, me * (1 - .5 * g)); high[m] = (-.6 * long_ - .3 * fine - 1.6 * gouge + .7 * brushed)[m]
# ---------------------------------------------------------------- alloy: black, silver where the black has gone
m = is_('alloy'); w = np.clip(near * st(.30, .66, small * .5 + mid_ * .5) + gouge * .7 + long_ * .3, 0, 1) * (1 - .8 * corner); c = mix(C(.022, .022, .024) * (.8 + .5 * small[:, None]), C(.56, .56, .55) * (.85 + .2 * small[:, None]), w[:, None]); d = st(.4, .9, big) * .10; c = mix(c, C(.2, .18, .15), d[:, None]); put(m, c, mix(.46 + .12 * small, .34, w), mix(.55, 1., w)); high[m] = (-.8 * long_ - 2.4 * gouge + .35 * bump)[m]
# ---------------------------------------------------------------- walnut, oiled by many hands. The grain runs along the gun; the scan covers 26 cm
im = lin(np.asarray(Image.open(f'{SRC}/walnut_veneer_02_diff.jpg').convert('RGB'), np.float32) / 255).astype(np.float32); G = im.mean(2); G = (G - G.mean()) / G.std(); T = G.shape[0]; S = T / 26.
def scan(u, v): return nd.map_coordinates(G, [(v * S) % T, (u * S) % T], order=1, mode='grid-wrap')
m = is_('wood'); X, Yy, Z, n = x[m], y[m], z[m], np.abs(way[m]) ** 4; warp = (mid_[m] - .5) * .5; sides = scan(X * .95 + 3, Z * 1.05 + warp + 7 + (Yy > 0) * 11); tops = scan(X * .95 + 9, Yy * 1.05 + warp + 2); ends = scan(Yy * .6, Z * .6 + 5) * .4; g = (sides * n[:, 1] + tops * n[:, 2] + ends * n[:, 0]) / n.sum(1); fig = np.tanh(g * .75) * .5 + .5
pore = st(.60, .80, cloud(1.0, 2, 31, (1.3, 34, 34))[m]) * st(.3, .7, cloud(2.2, 2, 32, (.5, 6, 6))[m]); tone = (.72 + .55 * big[m])[:, None]; c = mix(C(.060, .0215, .0085), C(.245, .108, .043), fig[:, None]) * tone; c = c * (1 - .55 * pore[:, None])
grip = np.exp(-((X + 4.5) / 4.6) ** 2) + np.exp(-((X - 41) / 7.5) ** 2) * .8; hand = grip * st(.25, .75, mid_[m] * .6 + small[m] * .4) # sweat and oil have made it darker and smoother there
c = c * (1 - .38 * hand[:, None]); cr = corner[m] * (.6 + .4 * small[m]); c = mix(c, C(.020, .013, .009), (cr * .85)[:, None]); worn = near[m] * st(.45, .8, small[m] * .6 + mid_[m] * .4); c = mix(c, C(.30, .165, .080) * (.8 + .4 * fig[:, None]), (worn * .55)[:, None]); s = np.clip(long_[m] * .45 + gouge[m] * .8 + fine[m] * .12, 0, 1); c = mix(c, C(.33, .20, .11), (s * .55)[:, None]); dirty = st(.55, .9, mid_[m] * .5 + big[m] * .5) * .13; c = mix(c, C(.17, .145, .115), dirty[:, None])
dent = st(.74, .92, cloud(.75, 2, 41)[m]); r = .47 + .10 * small[m] - .13 * hand + .22 * cr + .12 * pore + .20 * worn + .22 * s + .5 * dirty; col[m], rough[m], metal[m] = c, r, 0; high[m] = -2.2 * pore - 3.5 * gouge[m] - .9 * long_[m] - 9 * dent + .9 * g * .5
# ---------------------------------------------------------------- rubber, plastic, paint
m = is_('rubber', 'plastic'); d = np.clip(st(.35, .85, mid_ * .5 + big * .5) * .22 + near * .10 + gouge * .10, 0, 1) * (1 - .5 * corner); c = mix(C(.0125, .0122, .0120) * (.8 + .5 * small[:, None]), C(.17, .155, .13), d[:, None]); put(m, c, .74 + .14 * small, 0.); high[m] = (1.1 * bump - 1.5 * gouge + .8 * small)[m]
m = is_('orange'); put(m, C(.80, .105, .012) * (.75 + .35 * small[:, None]) * (1 - .5 * corner[:, None]), .5, 0.)
# ---------------------------------------------------------------- shells: they lie along X from 0, on their own axis
sh = is_('red', 'brass', 'white'); a = np.arctan2(z, y); rr = np.hypot(y, z)
m = is_('brass'); tar = st(.35, .8, .5 * mid_ + .5 * small); c = mix(C(.72, .475, .185), C(.30, .165, .062), (tar * .62)[:, None]) * (.88 + .2 * brushed[:, None]); w = near * .4 + fine * .3 + long_ * .3; c = mix(c, C(.86, .64, .32), np.clip(w, 0, 1)[:, None]); face = (x < .06) & (rr < .37); c = np.where(face[:, None], C(.66, .52, .34) * (.8 + .3 * small[:, None]), c); g = corner * .75; c = mix(c, C(.06, .035, .016), g[:, None]); put(m, c, .24 + .22 * tar + .25 * g, 1 - .4 * g); high[m] = (-.7 * long_ - .3 * fine + .3 * small)[m]
if True: # what is stamped into the base
    f = ImageFont.truetype(os.path.join(H, '../../Import/fonts/BarlowSemiCondensed_700Bold.ttf'), 88); im = Image.new('L', (1024, 1024))
    for i, t in enumerate('12 * GA * 12 * GA * '): q = Image.new('L', (1024, 1024)); ImageDraw.Draw(q).text((512, 150), t, 255, f, 'mm'); im = Image.fromarray(np.maximum(np.asarray(im), np.asarray(q.rotate(-i * 18, Image.BICUBIC))))
    base_ = m & (x < .06) & (rr > .36) & (rr < 1.08); v = nd.map_coordinates(np.asarray(nd.gaussian_filter(np.asarray(im, np.float32), 1.2)), [512 - z[base_] * 440, 512 + y[base_] * 440], order=1) / 255; col[base_] *= (1 - .45 * v)[:, None]; high[base_] -= 9 * v
m = is_('red'); ink = np.zeros(N, np.float32); f = ImageFont.truetype(os.path.join(H, '../../Import/fonts/BarlowSemiCondensed_700Bold.ttf'), 150); g_ = ImageFont.truetype(os.path.join(H, '../../Import/fonts/BarlowSemiCondensed_600SemiBold.ttf'), 74); W, L_ = 2048, 1280 # round the hull, along it
im = Image.new('L', (W, L_)); d = ImageDraw.Draw(im)
for u in (512, 1536): d.text((u, 330), '00 BUCK', 255, f, 'mm'); d.text((u, 470), '9 PELLETS', 255, g_, 'mm'); d.text((u, 800), '12 GA', 255, f, 'mm'); d.text((u, 935), '2 3/4 IN. 70 MM', 255, g_, 'mm'); d.rectangle((u - 330, 590, u + 330, 602), fill=255)
q = m & (rr > .9) & (x > 1.5) & (x < 5.2); u = (a[q] / (2 * np.pi) % 1) * W; ink[q] = nd.map_coordinates(np.asarray(im, np.float32), [np.clip((5.2 - x[q]) / 3.7, 0, 1) * (L_ - 1), u], order=1, mode='nearest') / 255; ink *= st(.18, .42, small) * (1 - .7 * gouge)
c = C(.40, .0125, .0085) * (.82 + .30 * mid_[:, None]); c = mix(c, C(.02, .018, .018), (ink * .88)[:, None]); g = corner * .30; c = mix(c, C(.05, .006, .005), g[:, None]); s = fine * .25 + long_ * .3; c = mix(c, C(.55, .16, .13), np.clip(s, 0, 1)[:, None]); black = st(5.2, 7.1, x) * (x > 5.86) * (.45 + .5 * mid_); c = mix(c, C(.02, .014, .012), black[:, None]); put(m, c, .36 + .12 * small + .25 * g, 0.); high[m] = (-.5 * long_ + .5 * small)[m]
m = is_('white'); c = mix(C(.66, .64, .58), C(.10, .09, .08), (st(.3, .85, small * .5 + mid_ * .5) * .6)[:, None]); put(m, c, .55, 0.)
# ---------------------------------------------------------------- back onto the picture, with what lies between the pieces filled from the nearest piece
idx = nd.distance_transform_edt(~ON, return_distances=False, return_indices=True); idx = [i.astype(np.int32) for i in idx]
def full(v): o = np.zeros((RES, RES) + v.shape[1:], np.float32); o[ON] = v; return o[idx[0], idx[1]]
def save(a, n): Image.fromarray((np.clip(a, 0, 1) * 255 + .5).astype(np.uint8)).save(f'{OUT}/{n}.jpg', quality=93, subsampling=0); print(n, os.path.getsize(f'{OUT}/{n}.jpg') // 1000, 'kB', flush=True)
save(srgb(full(col)), 'T_Shotgun_D'); save(np.stack([full(np.clip(.25 + .75 * deep, 0, 1)), full(np.clip(rough, .12, 1)), full(np.clip(metal, 0, 1))], 2), 'T_Shotgun_ARM')
h = full(high); h = nd.gaussian_filter(h, .6 * RES / 4096); PX = 45 * RES / 4096 # dots a centimetre, near enough
gy, gx = np.gradient(h * 1e-3 * PX); t = full(load('tan')[ON].astype(np.float32)) * 2 - 1; t[..., 0] -= gx * 1.6; t[..., 1] += gy * 1.6; t /= np.linalg.norm(t, axis=2, keepdims=True); save(t * .5 + .5, 'T_Shotgun_N')
