"""The echo of each kind of room, from sound followed through the real building (rooms.cpp). Writes Import/data/echo.bin.   python3 rooms.py [rays]"""
import json, os, subprocess, sys, tempfile
import numpy as np
HERE = os.path.dirname(os.path.abspath(__file__)); RATE = 48000; BANDS = [125, 250, 500, 1000, 2000, 4000, 8000]; SECONDS = {'hall': 3.0, 'bay': 2.0, 'corr': 1.4, 'room': 1.3}
tmp = tempfile.mkdtemp(); core = os.path.join(HERE, '../../Source/HaldenWorks/Core/HwMath.cpp'); os.chdir(HERE)
subprocess.run([os.environ.get('CXX', 'clang++'), '-std=c++20', '-O3', '-march=native', '-w', 'rooms.cpp', core, '-pthread', '-o', tmp + '/rooms'], check=True); subprocess.run([tmp + '/rooms', tmp + '/raw', sys.argv[1] if len(sys.argv) > 1 else '24000'], check=True)
F = open(tmp + '/raw', 'rb').read(); at = 0; dice = np.random.default_rng(1961); parts, lines, pos = [], {}, 0

def bands(n):
    """Octaves that add up to one, softly overlapping."""
    f = np.log2(np.maximum(np.fft.rfftfreq(n, 1 / RATE), 1) / BANDS[0]); w = np.zeros((7, len(f)))
    for b in range(7):
        d = np.abs(f - b); w[b] = np.where(d < 1, np.cos(np.minimum(d, 1) * np.pi / 2) ** 2, 0)
    w[0][f < 0] = 1; w[6][f > 6] = np.maximum(0, 1 - (f[f > 6] - 6) * 0.8); return np.sqrt(w)

while at < len(F):
    name = F[at:at + 4].decode().strip('\0 '); ms, b, count = np.frombuffer(F, '<u4', 3, at + 4); at += 16; E = []
    for _ in 'LR': E.append(np.frombuffer(F, '<f4', ms * b, at).reshape(ms, b).astype(float)); at += ms * b * 4
    clear = np.frombuffer(F, '<f4', count * (b + 2), at).reshape(count, b + 2).astype(float); at += count * (b + 2) * 4
    n = int(SECONDS[name] * RATE); N = 2 ** int(np.ceil(np.log2(n))) * 2; W = bands(N); both = dice.standard_normal(N); out = []
    for ear, e in enumerate(E):
        # the further back, the fewer paths were followed: smoothed over a longer and longer while
        t = np.arange(ms); soft = np.empty_like(e); c = np.vstack([np.zeros(b), np.cumsum(e, 0)])
        for i in t: h = int(1 + i * 0.045); lo, hi = max(0, i - h), min(ms, i + h + 1); soft[i] = (c[hi] - c[lo]) / (hi - lo)
        soft[:6] = e[:6]; noise = 0.45 * both + np.sqrt(1 - 0.45 ** 2) * dice.standard_normal(N); X = np.fft.rfft(noise); y = np.zeros(N); T = np.arange(n) / RATE * 1000 - 0.5
        for k in range(b): v = np.fft.irfft(X * W[k], N)[:n]; y[:n] += v * np.sqrt(np.interp(T, t, soft[:, k]) / 48)
        # the clear ones: one hard click each, coloured by what it touched, reaching the far ear a little later and duller
        Y = np.zeros(N // 2 + 1, complex); w = 2 * np.pi * np.fft.rfftfreq(N, 1 / RATE); keep = clear[clear[:, 0] < 0.25]; sign = 1 if ear else -1
        for row in keep:
            near = 0.5 * (1 + 0.75 * sign * row[1]); g = np.sqrt((W ** 2 * (row[2:] * near)[:, None]).sum(0)); Y += g * np.exp(-1j * w * (row[0] - 0.00027 * sign * row[1]))
        y += np.fft.irfft(Y, N) ; y = y[:n]; y[:256] = 0; y[-2400:] *= np.linspace(1, 0, 2400) ** 2; y -= np.convolve(y, np.ones(961) / 961, 'same'); y[:256] = 0; out.append(y)
    lines['echo_' + name] = []; level = 10 * np.log10(sum((y ** 2).sum() for y in out) * 4 * np.pi)
    for y in out: top = np.abs(y).max(); parts.append(np.round(y / top * 32000).astype('<i2').tobytes()); lines['echo_' + name].append([pos, len(y), round(float(top), 6)]); pos += len(y)
    d = np.cumsum((out[0] ** 2 + out[1] ** 2)[::-1])[::-1]; d = 10 * np.log10(d / d[0] + 1e-12); print(f"{name}: {len(clear)} clear echoes, rings for {(np.argmax(d < -25) - np.argmax(d < -5)) * 3 / RATE:.2f} s, {level:.1f} dB against the shot itself at a metre")
head = json.dumps({'rate': RATE, 's': lines}).encode(); head += b' ' * (-len(head) % 4); open(os.path.join(HERE, '../../Import/data/echo.bin'), 'wb').write(len(head).to_bytes(4, 'little') + head + b''.join(parts))
