"""Finds code that a remark on the same line has swallowed: python3 -I Tools/test/hidden_code.py
The lines here are long, so a // put into the middle of one switches the rest of it off without a word from the compiler."""
import glob, os, re, sys
os.chdir(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..')); bad = 0
for f in sorted(glob.glob('Source/**/*.*', recursive=True) + glob.glob('Shaders/*')):
    for n, l in enumerate(open(f, encoding='utf-8', errors='replace'), 1):
        i = l.find('//')
        while i > 0 and l[i - 1] == ':': i = l.find('//', i + 2)
        if i > 0 and re.search(r'(\)\s*;|\}\s*$|\w\s*=\s*[\w.(-]+;|(\+\+|--);|\breturn\b[^.]*;)', l[i:]): bad += 1; print(f'{f}:{n}: {l[i:].strip()[:160]}')
print('hidden code: %d' % bad); sys.exit(bad > 0)
