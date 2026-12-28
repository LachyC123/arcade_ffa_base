# Packs the sounds of the shotgun into Import/data/shotgun.bin. python3 -I shotgun_sound.py <folder>, which holds
#   pump/K_*, O_*, N_12.wav   "Master Tracks/Model 12", "Nova", "Mossberg" of the Free Firearm Sound Library (CC0): 12 gauge guns, every stroke of the fore-end by itself, shots from three distances
#   el/*.mp3                  an empty hull on concrete, a shell pulled out of its rubber loop: made with ElevenLabs for this game
import json, struct, subprocess, sys, os, numpy as np
from scipy.signal import butter, sosfilt
RATE = 48000; IN = sys.argv[1]; OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../Import/data/shotgun.bin')
def load(f, a, l):
    x = subprocess.run(['ffmpeg', '-v', 'error', '-ss', '%.4f' % max(0, a), '-t', '%.4f' % l, '-i', os.path.join(IN, f), '-ac', '2', '-ar', str(RATE), '-f', 'f32le', '-'], capture_output=True, check=True).stdout
    return np.frombuffer(x, np.float32).reshape(-1, 2).astype(float)[:, 0]
def cut(kind, f, x): return sosfilt(butter(2, f, kind, fs=RATE, output='sos'), x)
def edge(x, a, z): n, m = int(a * RATE), int(z * RATE); x = x.copy(); x[:n] *= np.linspace(0, 1, n); x[-m:] *= np.cos(np.linspace(0, np.pi / 2, m)) ** 2; return x
def start(x, k=.08): return int(np.argmax(np.abs(x) > k * np.abs(x).max()))
def shot(f, at, length, loud, low, drive, top=0):
    """A small microphone on a chest never sees the peak of a 12 gauge: it is driven flat for a moment, and what follows comes up while it recovers."""
    x = load(f, at - .08, length + .1); x = x[max(0, start(x) - 60):][:int(length * RATE)]; x = cut('high', 32, x) + low * cut('low', 150, x); t = np.arange(len(x)) / RATE; x = x / np.abs(x).max(); x = np.tanh(x * drive) / np.tanh(drive)
    x *= 1 + 2.6 * np.clip((t - .035) / .30, 0, 1); x = cut('low', top, x) if top else x; x = edge(x, .0004, length * .45); return x * loud / np.sqrt((x[:int(.1 * RATE)] ** 2).mean())
def piece(f, a, b, peak=1.0, rise=.004, fall=.05): x = cut('high', 90, load(f, a, b - a)); return edge(x * peak / np.abs(x).max(), rise, fall)
K = 'pump/%s.wav'
S = {
    # deeper and longer than the rifle: an ounce of lead at a quarter more than the speed of sound pushes a lot of slow gas in front of it
    'sshot': [shot(K % f, t, 1.35, .36, 7.0, 2.9) for f, t in (('K_20', .71), ('K_22', 7.45), ('K_19', .56), ('K_21', 4.22), ('O_19', 1.20), ('O_21', 1.69))],
    'sshotMid': [shot(K % f, t, 1.45, .43, 6.0, 2.4) for f, t in (('K_15', .61), ('K_17', 7.05), ('O_14', 1.23), ('O_16', 7.04))],
    'sshotFar': [shot(K % f, t, 1.8, .35, 5.0, 1.9, 5200) for f, t in (('K_16', 5.88), ('K_18', .77), ('O_15', 1.09), ('O_17', 6.77))],
    'pumpBack': [piece(K % f, a, b, 1.7) for f, a, b in (('K_2', .775, 1.02), ('K_2', 3.805, 4.03), ('K_0', 1.37, 1.60), ('O_2', .83, 1.13), ('O_6', 1.02, 1.265))],
    'pumpHome': [piece(K % f, a, b, 1.9, .002) for f, a, b in (('K_2', 1.02, 1.27), ('K_2', 4.03, 4.29), ('K_1', .945, 1.20), ('K_5', 1.09, 1.36), ('O_2', 1.15, 1.44))],
    'shellIn': [piece(K % f, a, b, 1.35) for f, a, b in (('K_3', 1.585, 1.96), ('K_3', 7.34, 7.75), ('O_3', 1.54, 1.95), ('O_3', 6.95, 7.45), ('O_3', 11.76, 12.27), ('O_3', 14.87, 15.35))],
    'shellPort': [piece(K % f, a, b, 1.2) for f, a, b in (('K_13', .50, .84), ('K_13', 3.05, 3.30), ('K_13', 5.40, 5.75), ('O_7', 1.57, 1.82))],
    'sdry': [piece(K % 'K_7', 1.085, 1.24, 1.5, .002), piece(K % 'K_7', 3.45, 3.60, 1.5, .002)],
    'pumpLock': [piece(K % 'K_12', .73, .86, .8), piece(K % 'K_14', .855, .97, .9), piece(K % 'K_14', 3.265, 3.40, .9)],
    'loop': [piece('el/' + f, a, b, .62, .003, .05) for f, a, b in (('pull2.mp3', 1.39, 1.56), ('pull2.mp3', 2.70, 2.86), ('pull2.mp3', 4.10, 4.27), ('pull1.mp3', 1.88, 2.05), ('pull1.mp3', 5.41, 5.58))],
    'hull': [piece('el/' + f, a, b, .9, .0015, .05) for f, a, b in (('hull1.mp3', .365, .56), ('hull1.mp3', .665, .85), ('hull2.mp3', .415, .60), ('hull2.mp3', .645, .78), ('hull3.mp3', .895, 1.08), ('hull3.mp3', 1.175, 1.28), ('hull4.mp3', 2.495, 2.68), ('hull4.mp3', 2.795, 2.92))],
}
head, parts, at = {'rate': RATE, 's': {}}, [], 0
for n, L in S.items():
    head['s'][n] = []
    for x in L: top = float(np.abs(x).max()); y = np.round(x / top * 32000).astype(np.int16); parts.append(y.tobytes()); head['s'][n].append([at, len(y), round(top, 5)]); at += len(y)
J = json.dumps(head, separators=(',', ':')).encode(); J += b' ' * (-len(J) % 4)
with open(OUT, 'wb') as f: f.write(struct.pack('<I', len(J)) + J + b''.join(parts))
print(' '.join('%s %d' % (n, len(L)) for n, L in S.items()), '%.1f MB' % (at * 2 / 1e6))
