"""One person to FBX plus textures at full size: soldiers get their field or black clothing and the coloured tape on the arms (red side, blue side).
Run with Blender's Python: python people.py <folder with char/> <Rocketbox name>"""
import bpy, sys, os, math
import numpy as np
from PIL import Image, ImageFilter
SRC, name = sys.argv[-2], sys.argv[-1]; H = os.path.dirname(os.path.abspath(__file__)); OUT = os.path.join(H, '../../Import/people/'); sys.path.insert(0, H)
from person import person, with_root, scene_cm, save_skeletal
nick = {'Military_Male_01': 'Soldier1', 'Military_Male_03': 'Soldier2', 'Military_Male_04': 'Soldier3', 'Police_Male_02': 'Officer', 'Male_Adult_05': 'Suspect1', 'Male_Adult_07': 'Suspect2', 'Male_Adult_11': 'Suspect3', 'Male_Adult_20': 'Suspect4'}[name]
arm, me, d = person(SRC, name); pre = me.data.materials[0].name.split('.')[0].split('_', 1)[0]; rng = np.random.default_rng(5); parts = [m.name.split('.')[0].split('_', 1)[1] for m in me.data.materials]
civil = name.startswith('Male_Adult'); SIZE = {} if civil else {'body': 2048, 'helmet': 2048, 'equipment': 2048, 'combat_knife': 1024, 'pistol': 1024}
def smooth(x,a,b): t=np.clip((x-a)/(b-a),0,1); return t*t*(3-2*t)
def lum(a): return a@np.array([.299,.587,.114],np.float32)
def skin(a):
    mx=a.max(-1); mn=a.min(-1); sat=(mx-mn)/np.maximum(mx,1e-3); r=(a[...,0]>a[...,1])&(a[...,1]>a[...,2]); return smooth(sat*r,0.36,0.46)*smooth(mx,0.25,0.4)
def ramp(L,stops):
    o=np.zeros(L.shape+(3,),np.float32)
    for c in range(3): o[...,c]=np.interp(L,[s[0] for s in stops],[s[1][c]/255 for s in stops])
    return o
CAMO=[(0,(9,9,8)),(.2,(30,28,22)),(.34,(54,52,38)),(.48,(82,82,60)),(.62,(114,104,78)),(.78,(142,130,102)),(1,(184,172,146))]
BLACK=[(0,(4,4,5)),(.2,(15,16,17)),(.4,(27,29,31)),(.6,(43,46,48)),(.8,(62,65,67)),(1,(120,122,124))]
def patch_out(a,boxes): # x0,y0,x1,y1 in 640-space; copied from dx,dy away with a soft edge
    k=a.shape[0]/640
    for x0,y0,x1,y1,dx,dy in boxes:
        x0,y0,x1,y1,dx,dy=[int(v*k) for v in (x0,y0,x1,y1,dx,dy)]; h,w=y1-y0,x1-x0
        yy,xx=np.mgrid[0:h,0:w]; f=5*k; m=np.minimum.reduce([smooth(xx,0,f),smooth(w-1-xx,0,f),smooth(yy,0,f),smooth(h-1-yy,0,f)])[...,None]
        src=a[y0+dy:y1+dy,x0+dx:x1+dx].copy(); a[y0:y1,x0:x1]=a[y0:y1,x0:x1]*(1-m)+src*m
PATCH={('Military_Male_04','body'):[(84,334,136,404,-2,84),(503,336,560,408,2,82),(296,224,336,242,0,-14),(352,592,376,612,-40,-60)],
 ('Military_Male_03','body'):[(92,318,146,396-28,-70,-2),(500,320,556,380,-2+60,0),(300,220,336,240,0,-14),(352,592,376,612,-40,-60)],
 ('Military_Male_01','body'):[(84,334,136,404,-2,84),(503,336,560,408,2,82),(296,224,336,242,0,-14),(352,592,376,612,-40,-60)],
 ('*','helmet'):[(384,350,432,384,-62,16)]}
def band(size): # where cloth tape goes round each upper arm: 0..1 mask plus a coordinate along it
    M=np.zeros((size,size),np.float32); mesh=me.data; uv=mesh.uv_layers.active.data; mesh.calc_loop_triangles(); B=arm.data.bones; P=np.array([v.co[:] for v in mesh.vertices])
    for s in 'LR':
        A=np.array(B[f'{s}_UpperArm'].head_local[:]); F=np.array(B[f'{s}_Forearm'].head_local[:]); ax=F-A; ln=np.linalg.norm(ax); ax/=ln; t=(P-A)@ax/ln; r=np.linalg.norm((P-A)-np.outer((P-A)@ax,ax),axis=1)
        for tri in mesh.loop_triangles:
            if not mesh.materials[tri.material_index].name.split('.')[0].endswith('body'): continue
            vi=tri.vertices; tt=t[list(vi)]
            if tt.max()<.3 or tt.min()>.75 or r[list(vi)].max()>.13: continue
            q=np.array([[uv[l].uv[0]%1*size,(1-uv[l].uv[1]%1)*size] for l in tri.loops]); lo=np.floor(q.min(0)-1).astype(int); hi=np.ceil(q.max(0)+1).astype(int); lo=np.maximum(lo,0); hi=np.minimum(hi,size)
            if (hi<=lo).any(): continue
            yy,xx=np.mgrid[lo[1]:hi[1],lo[0]:hi[0]]+.5; e1=q[1]-q[0]; e2=q[2]-q[0]; D=e1[0]*e2[1]-e1[1]*e2[0]
            if abs(D)<1e-6: continue
            u=((xx-q[0][0])*e2[1]-(yy-q[0][1])*e2[0])/D; v=((yy-q[0][1])*e1[0]-(xx-q[0][0])*e1[1])/D; ins=(u>-.04)&(v>-.04)&(u+v<1.04); T=tt[0]+u*(tt[1]-tt[0])+v*(tt[2]-tt[0])
            m=smooth(T,.485,.495)*(1-smooth(T,.675,.685))*ins; sub=M[lo[1]:hi[1],lo[0]:hi[0]]; np.maximum(sub,m,out=sub)
    return M
def tape(a,M,rgb):
    L=lum(a); blur=np.asarray(Image.fromarray((L*255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(3*a.shape[0]/1024)),np.float32)/255; n=rng.normal(0,1,(a.shape[0]//8,)*2); n=np.asarray(Image.fromarray((n*30+128).clip(0,255).astype(np.uint8)).resize(a.shape[:2],Image.BICUBIC),np.float32)/255-.5
    ref=np.median(blur[M>.5]) if (M>.5).any() else .4; sh=np.clip(.45+.55*blur/max(ref,.05),.35,1.25)*(1+n*.25); col=np.array(rgb,np.float32)/255*sh[...,None]; m=(M*(.93+.07*np.sign(n)))[...,None]; return a*(1-m)+col*m
def recolour(a,part,stops,keepdark,gear):
    L=lum(a); s=skin(a)[...,None]; out=ramp(np.clip(L*1.06,0,1),stops)
    if keepdark: # optics, straps and rubber are already black and stay that way
        k=(1-smooth(L,.10,.17))[...,None]; out=out*(1-k)+a*k
    return out*(1-s)+a*s
maps={}
for part,size in SIZE.items():
    p=f'{d}/{pre}_{part}_color_acu.tga'; p=p if os.path.exists(p) else f'{d}/{pre}_{part}_color.tga'
    if not os.path.exists(p) or part in ('head','opacity'): continue
    im=Image.open(p).convert('RGB'); 
    if im.size[0]>size: im=im.resize((size,max(1,size*im.size[1]//im.size[0])),Image.LANCZOS)
    a=np.asarray(im,np.float32)/255; a=a.copy(); mil='Mil' in name
    if mil: patch_out(a,PATCH.get((name,part),[])+PATCH.get(('*',part),[]))
    M=band(size) if part=='body' else None
    save=lambda x,k: Image.fromarray((np.clip(x,0,1)*255).astype(np.uint8)).save(f'{OUT}T_{nick}_{part}_{k}_D.jpg',quality=93,subsampling=0)
    if mil:
        c=recolour(a,part,CAMO,True,0); b=recolour(a,part,BLACK,True,0)
        if M is not None: c=tape(c,M,(138,34,24)); b=tape(b,M,(34,84,150))
        save(c,'camo'); save(b,'black')
    else:
        b=a*.92
        if part=='body':
            for x0,y0,x1,y1 in ((272,158,364,206),(248,268,308,304)):
                k=a.shape[0]/640; r=b[int(y0*k):int(y1*k),int(x0*k):int(x1*k)]; yl=smooth(r[...,0]-r[...,2],.05,.14)[...,None]; r[:]=r*(1-yl)+np.array([.055,.055,.058])*yl
        if M is not None: b=tape(b,M,(34,84,150))
        save(b,'black')
    print(part,a.shape,'tape texels',0 if M is None else int((M>.5).sum()))


def crevices(mesh, reach=.14, rays=96):
    """How open the surface is at every vertex, as its colour: under straps, inside folds, between the legs and behind the pouches less light gets in."""
    from mathutils.bvhtree import BVHTree
    from mathutils import Vector
    mesh.calc_loop_triangles(); P = [v.co.copy() for v in mesh.vertices]; tree = BVHTree.FromPolygons(P, [tuple(t.vertices) for t in mesh.loop_triangles]); k = np.arange(rays) + .5; r, a = np.sqrt(k / rays), k * 2.39996323; dome = np.stack([r * np.cos(a), r * np.sin(a), np.sqrt(1 - k / rays)], 1); open_ = np.ones(len(P), np.float32)
    for i, v in enumerate(mesh.vertices):
        n = v.normal; t = n.orthogonal().normalized(); b = n.cross(t); o = v.co + n * .003; shut = 0.0
        for x, y, z in dome:
            d = tree.ray_cast(o, t * x + b * y + n * z, reach)[3]
            if d is not None: shut += (1 - d / reach) ** .7
        open_[i] = 1 - shut / rays
    lo = np.array([e.vertices[:] for e in mesh.edges]); soft = open_.copy(); n = np.ones(len(P), np.float32)
    for a, b in ((0, 1), (1, 0)): np.add.at(soft, lo[:, a], open_[lo[:, b]]); np.add.at(n, lo[:, a], 1)
    v = np.clip((soft / n - .25) / .65, 0, 1); L = np.zeros(len(mesh.loops), np.int32); mesh.loops.foreach_get('vertex_index', L)
    for c in list(mesh.color_attributes): mesh.color_attributes.remove(c)
    c = mesh.color_attributes.new('Open', 'BYTE_COLOR', 'CORNER'); q = np.ones((len(L), 4), np.float32); q[:, :3] = v[L, None]; c.data.foreach_set('color', q.ravel()); mesh.color_attributes.active_color = c; print('openness', round(float(v.mean()), 3), round(float(v.min()), 3))

def keep(im, f, size, q): im = im if max(im.size) <= size else im.resize((size, size * im.size[1] // im.size[0]), Image.LANCZOS); im.save(OUT + f, quality=q, subsampling=0)
done = []
for part in dict.fromkeys(parts):
    big = 1024 if part in ('head', 'combat_knife', 'pistol', 'opacity') else 2048; p = lambda k: f'{d}/{pre}_{part}_{k}.tga'
    if (civil or part in ('head', 'opacity')) and os.path.exists(p('color')):
        im = Image.open(p('color'))
        if part == 'opacity': im = im.convert('RGBA').resize((min(big, im.size[0]),) * 2, Image.LANCZOS); im.save(OUT + f'T_{nick}_{part}_D.png')
        else: keep(im.convert('RGB'), f'T_{nick}_{part}_D.jpg', big, 93)
    if os.path.exists(p('normal')):  # Unreal wants the green channel the other way up
        r, g, b = Image.open(p('normal')).convert('RGB').split(); keep(Image.merge('RGB', (r, g.point(lambda v: 255 - v), b)), f'T_{nick}_{part}_N.jpg', big, 95)
    if os.path.exists(p('specular')):
        sp = np.asarray(Image.open(p('specular')).convert('L')).astype(np.float32) / 255; keep(Image.fromarray((np.clip(.97 - .5 * np.sqrt(sp), .42, .97) * 255).astype(np.uint8)), f'T_{nick}_{part}_R.jpg', 1024, 90)
for m, part in zip(me.data.materials, parts): m.name = f'M_{nick}_{part}'
for o in list(bpy.data.objects):
    if o not in (arm, me): bpy.data.objects.remove(o)
crevices(me.data); me.name = me.data.name = 'SK_' + nick; with_root(arm); scene_cm([arm, me]); save_skeletal(OUT + f'SK_{nick}.fbx', [arm, me]); print(nick, 'tris', sum(len(p.vertices) - 2 for p in me.data.polygons), 'parts', parts, 'bones', len(arm.data.bones), 'height', round(max(v.co.z for v in me.data.vertices), 1))
