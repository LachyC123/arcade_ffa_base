"""Fetches the scanned surfaces and the pictures of the props from Poly Haven (free for any use, CC0) into Import/polyhaven. Only needs plain Python 3.
Files that are already there are left alone, so it can be stopped and started again.   python fetch.py [--surfaces 4k] [--props 2k] [--gun 4k]"""
import concurrent.futures, json, os, sys, time, urllib.request
HERE = os.path.dirname(os.path.abspath(__file__)); IMPORT = os.path.normpath(os.path.join(HERE, '..', '..', 'Import')); OUT = os.path.join(IMPORT, 'polyhaven')
arg = lambda k, d: sys.argv[sys.argv.index(k) + 1] if k in sys.argv else d
SURF, PROP, GUN = arg('--surfaces', '4k'), arg('--props', '2k'), arg('--gun', '4k'); RIFLE = 'bolt_action_rifle_7_62'; AGENT = {'User-Agent': 'Mozilla/5.0 (texture download)'}
def read(url, tries=5):
    for i in range(tries):
        try: return urllib.request.urlopen(urllib.request.Request(url, headers=AGENT), timeout=60).read()
        except Exception:
            if i == tries - 1: raise
            time.sleep(2 ** i)
def best(sizes, want): return want if want in sizes else sorted(sizes, key=lambda k: abs(int(k[:-1]) - int(want[:-1])))[0]
def files(job):
    kind, name, wanted = job; f = json.loads(read('https://api.polyhaven.com/files/' + name)); out = []
    if kind == 'surface':
        for m, end in (('Diffuse', 'd'), ('nor_dx', 'n'), ('arm', 'r')): x = f[m][best(f[m], SURF)]['jpg']; out.append((x['url'], f'{name}_{end}.jpg', x['size']))
    else:
        res = best(f['gltf'], GUN if name in ('service_pistol', RIFLE) else PROP); have = {k.split('/')[-1]: x for k, x in f['gltf'][res]['gltf']['include'].items()}
        for w in wanted:
            x = have.get(w.replace('{res}', res))
            if x: out.append((x['url'], w.replace('_{res}', ''), x['size']))
            else: print('  not offered:', name, w)
        if 'Alpha' in f: x = f['Alpha'][best(f['Alpha'], PROP)]['jpg']; out.append((x['url'], name + '_alpha.jpg', x['size']))  # leaves are cut out properly here
        if name == 'exterior_aircon_unit': out += [(f[k][best(f[k], PROP)]['jpg']['url'], f'{name}_{k}.jpg', f[k][best(f[k], PROP)]['jpg']['size']) for k in ('02_diff', 'rusted_02_diff')]
    return out
def save(job):
    url, name, size = job; path = os.path.join(OUT, name)
    if os.path.exists(path) and os.path.getsize(path) == size: return 0
    data = read(url)
    if len(data) != size: raise IOError(f'{name}: {len(data)} bytes instead of {size}')
    with open(path + '.part', 'wb') as f: f.write(data)
    os.replace(path + '.part', path); return size
def main():
    T = json.load(open(os.path.join(IMPORT, 'data', 'tables.json'))); P = json.load(open(os.path.join(IMPORT, 'data', 'props.json'))); os.makedirs(OUT, exist_ok=True)
    names = sorted({s[k] for s in T['surfaces'].values() for k in ('a', 'b', 'c') if s.get(k)} | {d['t'] for d in T['details'].values() if d.get('t')})
    jobs = [('surface', n, None) for n in names] + [('prop', n, sorted({m[k] for m in v['mats'] for k in ('d', 'n', 'arm') if m[k]})) for n, v in P.items()] + [('prop', 'service_pistol', [f'service_pistol_{k}_{{res}}.jpg' for k in ('diff', 'nor_gl', 'arm')]), ('prop', RIFLE, [f'{RIFLE}{more}_{k}_{{res}}.jpg' for more in ('', '_accesories') for k in ('diff', 'nor_gl', 'arm')])]
    with concurrent.futures.ThreadPoolExecutor(8) as ex:
        todo = sorted({f for fs in ex.map(files, jobs) for f in fs}, key=lambda f: f[1]); total = sum(f[2] for f in todo); done = 0; k = 0; print(f'{len(todo)} pictures, {total / 1e6:.0f} MB', flush=True)
        for f, r in zip(todo, ex.map(save, todo)):
            done += f[2]; k += 1
            if k % 20 == 0 or k == len(todo): print(f'  {k}/{len(todo)}  {done / 1e6:.0f} MB', flush=True)
    print('Everything is there:', OUT)
if __name__ == '__main__': main()
