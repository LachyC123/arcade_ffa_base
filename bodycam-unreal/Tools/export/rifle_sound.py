# Packs the sounds of the rifle into Import/data/rifle.bin. python3 -I rifle_sound.py <folder>, which holds
#   mosin/M_*.wav   "Master Tracks/Mosin Nagant" of the Free Firearm Sound Library (CC0): the same kind of rifle, every stroke of the bolt by itself, shots from three distances
#   el3/*.mp3       a case on concrete, a sling, a holster: made with ElevenLabs for this game
import json, struct, subprocess, sys, os, numpy as np
from scipy.signal import butter, sosfilt
RATE = 48000; IN = sys.argv[1]; OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../Import/data/rifle.bin')
def load(f, a, l):
    x = subprocess.run(['ffmpeg', '-v', 'error', '-ss', '%.4f' % max(0, a), '-t', '%.4f' % l, '-i', os.path.join(IN, f), '-ac', '2', '-ar', str(RATE), '-f', 'f32le', '-'], capture_output=True, check=True).stdout
    return np.frombuffer(x, np.float32).reshape(-1, 2).astype(float)[:, 0]
def cut(kind, f, x): return sosfilt(butter(2, f, kind, fs=RATE, output='sos'), x)
def edge(x, a, z): n, m = int(a * RATE), int(z * RATE); x = x.copy(); x[:n] *= np.linspace(0, 1, n); x[-m:] *= np.cos(np.linspace(0, np.pi / 2, m)) ** 2; return x
def start(x, k=.08): return int(np.argmax(np.abs(x) > k * np.abs(x).max()))
def shot(f, at, length, loud, low, drive, top=0):
    """A small microphone on a chest never sees the peak of a rifle: it is driven flat for a moment, and what follows comes up while it recovers."""
    x = load(f, at - .08, length + .1); x = x[max(0, start(x) - 60):][:int(length * RATE)]; x = cut('high', 32, x) + low * cut('low', 150, x); t = np.arange(len(x)) / RATE; x = x / np.abs(x).max(); x = np.tanh(x * drive) / np.tanh(drive)
    x *= 1 + 2.6 * np.clip((t - .035) / .30, 0, 1); x = cut('low', top, x) if top else x; x = edge(x, .0004, length * .45); return x * loud / np.sqrt((x[:int(.1 * RATE)] ** 2).mean())
def piece(f, a, b, peak=1.0, rise=.004, fall=.05): x = cut('high', 90, load(f, a, b - a)); return edge(x * peak / np.abs(x).max(), rise, fall)
S = {
    'rshot': [shot('mosin/M_%s.wav' % f, t, 1.25, .33, 1.5, 3.2) for f, t in (('22', 1.18), ('22', 8.25), ('22', 16.17), ('20', 1.83), ('20', 10.6), ('20', 18.73))],
    'rshotMid': [shot('mosin/M_%s.wav' % f, t, 1.35, .42, 1.0, 2.6) for f, t in (('24', .78), ('24', 9.7), ('26', 2.1), ('26', 10.39))],
    'rshotFar': [shot('mosin/M_%s.wav' % f, t, 1.7, .34, .8, 2.0, 7000) for f, t in (('23', 1.0), ('23', 9.91), ('25', 1.07), ('25', 9.38))],
    'boltUp': [piece('mosin/M_2.wav', .64, .90, 1.5), piece('mosin/M_14.wav', .60, .80, 1.4), piece('mosin/M_14.wav', 3.17, 3.37, 1.5), piece('mosin/M_13.wav', .56, .76, 1.4)],
    'boltBack': [piece('mosin/M_4.wav', .83, 1.16, 1.6), piece('mosin/M_14.wav', .86, 1.09, 1.4), piece('mosin/M_14.wav', 3.40, 3.64, 1.5), piece('mosin/M_13.wav', .83, 1.07, 1.4)],
    'boltFeed': [piece('mosin/M_6.wav', .77, .905, 1.0, .004, .02), piece('mosin/M_14.wav', 1.12, 1.275, .95, .004, .02), piece('mosin/M_14.wav', 3.68, 3.825, .95, .004, .02)],
    'boltHome': [piece('mosin/M_6.wav', .905, 1.12, 1.5, .002), piece('mosin/M_14.wav', 1.275, 1.44, 1.6, .002), piece('mosin/M_14.wav', 3.825, 4.0, 1.5, .002)],
    'boltDown': [piece('mosin/M_7.wav', .68, .98, 1.5), piece('mosin/M_14.wav', 1.46, 1.66, 1.4), piece('mosin/M_14.wav', 4.06, 4.26, 1.4), piece('mosin/M_13.wav', 1.43, 1.64, 1.4)],
    'rdry': [piece('mosin/M_10.wav', 1.19, 1.36, 1.5, .002), piece('mosin/M_10.wav', 1.19, 1.36, 1.3, .002)],
    'boxOut': [piece('mosin/M_8.wav', .58, .95, 1.4)], 'boxIn': [piece('mosin/M_9.wav', .86, 1.16, 1.7), piece('mosin/M_18.wav', 3.02, 3.30, 1.5)],
    'strap': [piece('el3/strap3.mp3', 0, .42, 1.0, .001, .2), piece('mosin/M_18.wav', .96, 1.2, .45)],
    'holster': [piece('el3/hol1.mp3', .13, .42, .9), piece('el3/hol2.mp3', .02, .34, .9), piece('el3/hol3.mp3', .08, .40, .9)],
    'casingBig': [piece('el3/' + f, a, b, .95, .0015, .06) for f, a, b in (('case1.mp3', .125, .27), ('case1.mp3', 1.585, 1.78), ('case2.mp3', .232, .42), ('case2.mp3', .43, .57), ('case3.mp3', .085, .28), ('case3.mp3', .295, .43), ('case4.mp3', .085, .25), ('case4.mp3', 1.745, 1.92))],
}
head, parts, at = {'rate': RATE, 's': {}}, [], 0
for n, L in S.items():
    head['s'][n] = []
    for x in L: top = float(np.abs(x).max()); y = np.round(x / top * 32000).astype(np.int16); parts.append(y.tobytes()); head['s'][n].append([at, len(y), round(top, 5)]); at += len(y)
J = json.dumps(head, separators=(',', ':')).encode(); J += b' ' * (-len(J) % 4)
with open(OUT, 'wb') as f: f.write(struct.pack('<I', len(J)) + J + b''.join(parts))
print(' '.join('%s %d' % (n, len(L)) for n, L in S.items()), '%.1f MB' % (at * 2 / 1e6))
