"""Unpacks the web game's two sound files into WAV files with an index. python3 sounds.py"""
import json, struct, wave, os
import numpy as np
H = os.path.dirname(os.path.abspath(__file__)); WEB = os.path.join(H, '../../../bodycam/assets/audio/'); OUT = os.path.join(H, '../../Import/audio/')
IDX = [-1, -1, -1, -1, 2, 4, 6, 8]
STEPS = [7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,73,80,88,97,107,118,130,143,157,173,190,209,230,253,279,307,337,371,408,449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,1552,1707,1878,2066,2272,2499,2749,3024,3327,3660,4026,4428,4871,5358,5894,6484,7132,7845,8630,9493,10442,11487,12635,13899,15289,16818,18500,20350,22385,24623,27086,29794,32767]
def head(f):
    b = open(WEB + f, 'rb').read(); n = struct.unpack('<I', b[:4])[0]; return json.loads(b[4:4 + n]), b[4 + n:]
def unpack(b, at, n):
    y = np.empty(n, np.float32); p = i = 0
    for k in range(n):
        c = (b[at + (k >> 1)] >> ((k & 1) << 2)) & 15; s = STEPS[i]; d = s >> 3
        if c & 4: d += s
        if c & 2: d += s >> 1
        if c & 1: d += s >> 2
        p = max(-32768, min(32767, p - d if c & 8 else p + d)); i = max(0, min(88, i + IDX[c & 7])); y[k] = p
    return y
def save(path, y, rate):
    """Loudest sample at -1 dB; the level it had in the web game goes into the index as `gain`."""
    top = float(np.abs(y).max()) or 1.0; z = (y / top * 0.891 * 32767).astype('<i2'); os.makedirs(os.path.dirname(path), exist_ok=True)
    with wave.open(path, 'wb') as w: w.setnchannels(1); w.setsampwidth(2); w.setframerate(rate); w.writeframes(z.tobytes())
    return top / 0.891
def main():
    index = {'sounds': {}, 'voices': {}}
    h, b = head('bank.bin')
    for name, takes in h['s'].items():
        for i, (at, n, gain) in enumerate(takes):
            f = f'sfx/S_{name}_{i + 1:02d}'; g = save(OUT + f + '.wav', unpack(b, at, n), h['rate']); index['sounds'].setdefault(name, []).append({'f': f, 'gain': round(g * gain / 32000, 4), 's': round(n / h['rate'], 3)})
    h, b = head('voice.bin')
    for who, lines in h['v'].items():
        for line, takes in lines.items():
            for i, (at, n, gain, t) in enumerate(takes):
                f = f'voice/{who}/V_{who}_{line}_{i + 1:02d}'; g = save(OUT + f + '.wav', unpack(b, at, n), h['rate']); index['voices'].setdefault(who, {}).setdefault(line, []).append({'f': f, 'gain': round(g * gain / 32000, 4), 's': round(n / h['rate'], 3), 'en': h['en'][t]})
    json.dump(index, open(OUT + 'index.json', 'w'), ensure_ascii=False, indent=0)
    print(sum(map(len, index['sounds'].values())), 'sounds,', sum(len(t) for v in index['voices'].values() for t in v.values()), 'voice lines')
main()
