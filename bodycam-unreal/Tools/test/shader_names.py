"""Unreal finds a shader's settings by reading the text, and only sees one name per declaration: `float A, B;` leaves B out and stops the editor at start.
python Tools/test/shader_names.py [--fix]   lists such lines in Shaders/ (or splits them)"""
import glob, os, re, sys
here = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'Shaders'); bad = 0
DECL = re.compile(r'\b((?:float|int|uint|half)[1-4]?|Texture2D|Texture3D|SamplerState)[ \t]+([A-Za-z_]\w*(?:[ \t]*\[[^\]]*\])?(?:[ \t]*,[ \t]*[A-Za-z_]\w*(?:[ \t]*\[[^\]]*\])?)+)[ \t]*;')
for path in sorted(glob.glob(os.path.join(here, '*.us?'))):
    text = open(path, encoding='utf-8', newline='').read(); deep, at = [0] * (len(text) + 1), 0; blank = re.sub(r'//[^\n]*|/\*.*?\*/', lambda m: ' ' * len(m[0]), text, flags=re.S)
    for i, c in enumerate(blank): at += (c in '{(') - (c in ')}'); deep[i + 1] = at
    def split(m):
        global bad
        if deep[m.start()] or '#define' in blank[blank.rfind('\n', 0, m.start()) + 1:m.start()]: return m[0]
        bad += 1; print(f'{os.path.basename(path)}:{text.count(chr(10), 0, m.start()) + 1}: {m[0]}'); return ' '.join(f'{m[1]} {n.strip()};' for n in m[2].split(','))
    out, last = [], 0
    for m in DECL.finditer(blank): out += [text[last:m.start()], split(m)]; last = m.end()
    out.append(text[last:])
    if '--fix' in sys.argv and ''.join(out) != text: open(path, 'w', encoding='utf-8', newline='').write(''.join(out))
sys.exit(1 if bad and '--fix' not in sys.argv else 0)
