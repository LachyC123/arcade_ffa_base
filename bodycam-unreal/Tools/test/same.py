"""Compares two lists of named numbers line by line. python same.py web.txt core.txt [tolerance]"""
import sys
a, b = ([l.split() for l in open(p)] for p in sys.argv[1:3]); tol = float(sys.argv[3]) if len(sys.argv) > 3 else 1e-5; worst = {}; bad = []
if len(a) != len(b): print('different number of lines:', len(a), len(b))
for x, y in zip(a, b):
    g = x[0].rstrip('0123456789').split('.')[0].rstrip('0123456789')
    if 'nan' in ' '.join(x + y).lower(): bad.append((x[0], 'not a number')); continue
    if x[0] != y[0] or len(x) != len(y): bad.append((x[0], y[0], len(x), len(y))); continue
    d = max([abs(float(p) - float(q)) for p, q in zip(x[1:], y[1:])], default=0)
    if '.' in x[0] and len(x) == 8: q = [float(v) for v in x[4:]]; r = [float(v) for v in y[4:]]; d = max(max(abs(float(p) - float(s)) for p, s in zip(x[1:4], y[1:4])), min(max(abs(i - j) for i, j in zip(q, r)), max(abs(i + j) for i, j in zip(q, r))))
    worst[g] = max(worst.get(g, 0), d); d > tol and bad.append((x[0], d))
print('lines', len(a), 'largest difference per scene', {k: f'{v:.1e}' for k, v in worst.items()}); print('OVER' if bad else 'SAME', bad[:12]); sys.exit(bool(bad))
