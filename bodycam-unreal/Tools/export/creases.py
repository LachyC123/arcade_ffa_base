"""Draws Import/gun/T_Creases_N.png: the small folds worn cotton keeps, 32 cm of cloth that repeats without a seam. usage: python creases.py [out.png] [preview.png]"""
import sys, numpy as np
from PIL import Image
S, M = 1024, 0.32; r = np.random.default_rng(7); H = np.zeros((S, S)); X, Y = np.meshgrid(np.arange(S) / S * M, np.arange(S) / S * M)
wrap = lambda d: (d + M / 2) % M - M / 2
def fold(cx, cy, an, length, width, high, bend):
    """One crease: sharp on one side, soft on the other, fading out at both ends, a little bent."""
    global H
    dx, dy = wrap(X - cx), wrap(Y - cy); u, v = dx * np.cos(an) + dy * np.sin(an), -dx * np.sin(an) + dy * np.cos(an); t = u / length; v = v - bend * length * (t * t - 0.15); m = np.abs(t) < 1; w = width * (0.55 + 0.45 * (1 - t * t))
    s = np.where(v > 0, v / w, -v / (w * 2.6)); H += np.where(m, high * (1 - t * t) ** 2 * np.exp(-s ** 1.35), 0)
for k in range(46): # knots where the cloth was pinched, with creases running out of them
    cx, cy = r.random(2) * M; a0 = r.random() * 6.28
    for j in range(r.integers(3, 6)): a = a0 + j * 6.28 / 4.5 + r.normal(0, 0.35); l = r.uniform(0.014, 0.042); fold(cx + np.cos(a) * l * 0.8, cy + np.sin(a) * l * 0.8, a, l, r.uniform(0.0011, 0.0026), r.uniform(0.0003, 0.0011) * r.choice([1, 1, -0.7]), r.normal(0, 0.16))
for k in range(170): fold(*r.random(2) * M, r.normal(1.57, 0.8), r.uniform(0.012, 0.05), r.uniform(0.0012, 0.0036), r.uniform(0.0002, 0.0009) * r.choice([1, 1, -0.8]), r.normal(0, 0.2))
F = np.fft.fft2(r.normal(size=(S, S))); K = np.hypot(*np.meshgrid(np.fft.fftfreq(S) * S, np.fft.fftfreq(S) * S)); P = np.real(np.fft.ifft2(F * np.exp(-((K - 16) / 12) ** 2))); H += P / P.std() * 0.00016 # never quite flat in between
e = M / S; gx, gy = (np.roll(H, -1, 1) - np.roll(H, 1, 1)) / (2 * e), (np.roll(H, -1, 0) - np.roll(H, 1, 0)) / (2 * e); N = np.stack([-gx, gy, np.ones_like(H)], -1); N /= np.linalg.norm(N, axis=-1, keepdims=True)
h = (H - H.min()) / (H.max() - H.min()); Image.fromarray(np.uint8(np.dstack([N[..., 0] * 127.5 + 128, N[..., 1] * 127.5 + 128, h * 255]))).save(sys.argv[1] if len(sys.argv) > 1 else 'T_Creases_N.png', optimize=True); print('slope', np.hypot(gx, gy).mean(), np.percentile(np.hypot(gx, gy), 99))
if len(sys.argv) > 2: L = np.array([0.75, 0.35, 0.55]); L /= np.linalg.norm(L); Image.fromarray(np.uint8((np.clip(N @ L, 0, 1) * 0.6) ** (1 / 2.2) * 255)).save(sys.argv[2])
