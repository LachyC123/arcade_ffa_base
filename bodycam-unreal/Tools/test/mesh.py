# Takes a soldier out of the web game's .glb and writes it so film.cpp can draw it: python mesh.py <soldier.glb> <out.bin>
import io, json, struct, sys
import numpy as np
b = open(sys.argv[1], 'rb').read(); n = struct.unpack('<I', b[12:16])[0]; G = json.loads(b[20:20 + n]); B = b[20 + n + 8:]
def acc(i):
    a = G['accessors'][i]; v = G['bufferViews'][a['bufferView']]; t = {5121: np.uint8, 5123: np.uint16, 5125: np.uint32, 5126: np.float32, 5120: np.int8, 5122: np.int16}[a['componentType']]; k = {'SCALAR': 1, 'VEC2': 2, 'VEC3': 3, 'VEC4': 4, 'MAT4': 16}[a['type']]; o = v.get('byteOffset', 0) + a.get('byteOffset', 0); st = v.get('byteStride') or 0; z = np.dtype(t).itemsize * k
    raw = np.frombuffer(B, np.uint8, count=(a['count'] - 1) * (st or z) + z, offset=o); x = np.lib.stride_tricks.as_strided(raw, (a['count'], z), (st or z, 1)).copy().view(t).reshape(a['count'], k)
    return x.astype(np.float64) / np.iinfo(t).max if a.get('normalized') else x
def pic(mat):
    try:
        from PIL import Image
        t = G['materials'][mat]['pbrMetallicRoughness']['baseColorTexture']['index']; T = G['textures'][t]; s = T.get('source', next((e['source'] for e in T.get('extensions', {}).values()), None)); v = G['bufferViews'][G['images'][s]['bufferView']]; o = v.get('byteOffset', 0)
        return np.asarray(Image.open(io.BytesIO(B[o:o + v['byteLength']])).convert('RGB').resize((1024, 1024)))
    except Exception as e: print('no picture for', mat, repr(e)[:80]); return None
S = G['skins'][0]; names = [G['nodes'][j]['name'] for j in S['joints']]; ib = acc(S['inverseBindMatrices']).astype('<f4'); P, J, W, C, F = [], [], [], [], []; at = 0
for m in G['meshes']:
    for p in m['primitives']:
        A = p['attributes']; v = acc(A['POSITION']).astype('<f4'); w = acc(A['WEIGHTS_0']).astype('<f4'); w /= w.sum(1, keepdims=True); im = pic(p['material']) if 'material' in p else None
        c = np.full((len(v), 3), 110, np.uint8)
        if im is not None and 'TEXCOORD_0' in A: u = acc(A['TEXCOORD_0']).astype(float) % 1; c = im[np.minimum((u[:, 1] * 1024).astype(int), 1023), np.minimum((u[:, 0] * 1024).astype(int), 1023)]
        P.append(v); J.append(acc(A['JOINTS_0']).astype('<u2')); W.append(w); C.append(c); F.append(acc(p['indices']).reshape(-1, 3).astype('<u4') + at); at += len(v)
P, J, W, C, F = map(np.concatenate, (P, J, W, C, F))
with open(sys.argv[2], 'wb') as f:
    f.write(struct.pack('<3I', len(names), len(P), len(F)))
    for i, s in enumerate(names): f.write(s.encode().ljust(32, b'\0')[:32]); f.write(ib[i].tobytes())
    for x in (P.astype('<f4'), J.astype('<u2'), W.astype('<f4'), C.astype(np.uint8), F.astype('<u4')): f.write(x.tobytes())
print(len(names), 'bones', len(P), 'points', len(F), 'faces')
