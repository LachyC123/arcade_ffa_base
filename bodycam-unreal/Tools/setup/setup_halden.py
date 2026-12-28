"""Builds the whole of /Game/Halden inside the Unreal editor from the files in Import/: pictures, materials, building, props, gun, lights, sky and the map.
Run by Tools/setup/setup.ps1, or by hand in the editor:  Tools > Execute Python Script.  Set the environment variable HALDEN_REDO=1 to import again what is already there.
Every problem is written to Saved/halden_setup.txt; the last line says whether it got to the end."""
import hashlib, json, math, os, shutil, struct, time, traceback
import unreal

ROOT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()); IMP = os.path.join(ROOT, 'Import'); PH = os.path.join(IMP, 'polyhaven'); GAME = '/Game/Halden'; REDO = os.environ.get('HALDEN_REDO') == '1'
MEL, EAL = unreal.MaterialEditingLibrary, unreal.EditorAssetLibrary; TOOLS = unreal.AssetToolsHelpers.get_asset_tools(); START = time.time(); LOG, BAD = [], []
os.makedirs(os.path.join(ROOT, 'Saved'), exist_ok=True); REPORT = os.path.join(ROOT, 'Saved', 'halden_setup.txt')
def say(t):
    LOG.append(f'{time.time() - START:7.1f}  {t}'); unreal.log('[Halden] ' + t); open(REPORT, 'w', encoding='utf-8').write('\n'.join(LOG))
def bad(t):
    if t not in BAD: BAD.append(t); say('PROBLEM  ' + t)
def put(o, **kw):
    """Set properties one at a time. Names move between versions of Unreal, so one that is gone is written down and passed over."""
    for k, v in kw.items():
        try: o.set_editor_property(k, v)
        except Exception as e: bad(f'{type(o).__name__}.{k}: {str(e)[:160]}')
    return o
def enum(cls, name): return getattr(getattr(unreal, cls), name)
def load(path): return EAL.load_asset(path) if EAL.does_asset_exist(path) else None
def table(name): return json.load(open(os.path.join(IMP, name), encoding='utf-8'))
L, T, P = table('data/layout.json'), table('data/tables.json'), table('data/props.json')

# ---------------------------------------------------------------- bringing files in
def bring(files, dest, options=None, factory=None):
    """files: [(path, asset name)]. Gives back every asset that came out of them."""
    tasks = []
    for path, name in files:
        if not os.path.exists(path): bad('missing file ' + os.path.relpath(path, ROOT)); continue
        t = unreal.AssetImportTask(); put(t, filename=path, destination_path=dest, destination_name=name or '', automated=True, replace_existing=True, save=False)
        if options: put(t, options=options)
        if factory: put(t, factory=factory())
        tasks.append(t)
    if tasks: TOOLS.import_asset_tasks(tasks)
    return [p for t in tasks for p in t.get_editor_property('imported_object_paths')]

LOOK = {  # how each kind of picture is kept: compression, sRGB, sampler, group
    'color': ('TC_DEFAULT', True, 'SAMPLERTYPE_COLOR', 'TEXTUREGROUP_WORLD'), 'cutout': ('TC_BC7', True, 'SAMPLERTYPE_COLOR', 'TEXTUREGROUP_WORLD'), 'normal': ('TC_NORMALMAP', False, 'SAMPLERTYPE_NORMAL', 'TEXTUREGROUP_WORLD_NORMAL_MAP'),
    'masks': ('TC_MASKS', False, 'SAMPLERTYPE_MASKS', 'TEXTUREGROUP_WORLD'), 'data': ('TC_BC7', False, 'SAMPLERTYPE_LINEAR_COLOR', 'TEXTUREGROUP_WORLD')}
KIND = {}
# Small things of a match (Tools/export/extras.py): colour, roughness, metal, light of its own
LOOSE = {'dark': ((.0106, .0123, .0137), .6, 0, 0), 'blk': ((.014, .014, .014), .45, 0, 0), 'red': ((.266, .004, .006), .45, 0, 0), 'yel': ((.323, .231, .014), .45, 0, 0), 'tape': ((.030, .031, .032), .38, 0, 0), 'lamp': ((1, .04, .02), .4, 0, 60), 'bulb': ((1, .62, .27), .4, 0, 260), 'brass': ((.578, .328, .068), .28, 1, 0), 'chip': ((.266, .238, .198), .95, 0, 0)}
RIFLE = 'bolt_action_rifle_7_62'  # its pictures: the rifle itself, and what is strapped to it (their spelling)
# Who is in the building, what they wear, and in which cloths it comes: black with blue tape, camouflage with red.
WORN = [(n, p, [''] if p in ('head', 'opacity') else ['_black'] if n == 'Officer' else ['_black', '_camo']) for n, parts in (('Officer', 'body head helmet equipment pistol opacity'), ('Soldier1', 'body head helmet equipment combat_knife'), ('Soldier2', 'body head helmet equipment pistol'), ('Soldier3', 'body head helmet equipment')) for p in parts.split()]
def wide(path):
    """How many pixels a JPEG is across, read from its head; 0 for anything else."""
    if not path.endswith('.jpg') or not os.path.exists(path): return 0
    with open(path, 'rb') as f:
        f.read(2)
        while True:
            h = f.read(4)
            if len(h) < 4 or h[0] != 0xFF: return 0
            if 0xC0 <= h[1] <= 0xCF and h[1] not in (0xC4, 0xC8, 0xCC): b = f.read(5); return b[3] * 256 + b[4]
            f.seek(h[2] * 256 + h[3] - 2, 1)
def pictures(jobs):
    """jobs: [(path, name, kind, green the other way)]. What is there already stays, unless the file has become a bigger picture since."""
    todo = []
    for path, name, kind, flip in jobs:
        KIND[name] = kind
        t = None if REDO else load(f'{GAME}/Tex/{name}')
        if not t or wide(path) > t.blueprint_get_size_x(): todo.append((path, name, kind, flip))
    for i in range(0, len(todo), 24):
        part = todo[i:i + 24]; bring([(p, n) for p, n, _, _ in part], GAME + '/Tex')
        for path, name, kind, flip in part:
            t = load(f'{GAME}/Tex/{name}')
            if not t: bad('picture did not come in: ' + name); continue
            comp, srgb, _, group = LOOK[kind]; put(t, compression_settings=enum('TextureCompressionSettings', comp), srgb=srgb, lod_group=enum('TextureGroup', group), flip_green_channel=flip)
            if name.startswith('T_LM_'): put(t, mip_gen_settings=enum('TextureMipGenSettings', 'TMGS_NO_MIPMAPS'))
            if name in ('T_FloorMask', 'T_FloorPaint'): put(t, address_x=enum('TextureAddress', 'TA_CLAMP'), address_y=enum('TextureAddress', 'TA_CLAMP'))
        say(f'pictures {min(i + 24, len(todo))}/{len(todo)}'); EAL.save_directory(GAME + '/Tex', only_if_is_dirty=True); unreal.SystemLibrary.collect_garbage()
def tex(name): return load(f'{GAME}/Tex/{name}')

def meshes(files, dest, split=False, nanite=False, skeletal=False):
    ui = unreal.FbxImportUI(); kind = 'FBXIT_SKELETAL_MESH' if skeletal else 'FBXIT_STATIC_MESH'
    put(ui, automated_import_should_detect_type=False, mesh_type_to_import=enum('FBXImportType', kind), original_import_type=enum('FBXImportType', kind), import_mesh=True, import_as_skeletal=skeletal, import_materials=False, import_textures=False, import_animations=False, create_physics_asset=False)
    if skeletal: put(ui.get_editor_property('skeletal_mesh_import_data'), vertex_color_import_option=enum('VertexColorImportOption', 'REPLACE'), normal_import_method=enum('FBXNormalImportMethod', 'FBXNIM_IMPORT_NORMALS'), import_morph_targets=False, use_t0_as_ref_pose=False, preserve_smoothing_groups=True)
    else: put(ui.get_editor_property('static_mesh_import_data'), combine_meshes=not split, auto_generate_collision=False, generate_lightmap_u_vs=False, remove_degenerates=False, build_nanite=nanite, vertex_color_import_option=enum('VertexColorImportOption', 'REPLACE'), normal_import_method=enum('FBXNormalImportMethod', 'FBXNIM_IMPORT_NORMALS'))
    return bring(files, dest, ui, unreal.FbxFactory)

# ---------------------------------------------------------------- building materials
class Graph:
    def __init__(s, name, **kw):
        s.name, s.n = name, 0; path = f'{GAME}/Mat/{name}'; s.m = load(path) or TOOLS.create_asset(name, GAME + '/Mat', unreal.Material, unreal.MaterialFactoryNew()); MEL.delete_all_material_expressions(s.m); put(s.m, **kw)
    def node(s, cls, **kw): s.n += 1; return put(MEL.create_material_expression(s.m, getattr(unreal, 'MaterialExpression' + cls), -400 - 300 * (s.n % 6), 60 * s.n - 600), **kw)
    def wire(s, a, b, pin=''):
        a, out = a if isinstance(a, tuple) else (a, '')
        if not MEL.connect_material_expressions(a, out, b, pin): bad(f'{s.name}: cannot connect {type(a).__name__}.{out} to {type(b).__name__}.{pin}')
    def out(s, a, prop):
        a, o = a if isinstance(a, tuple) else (a, '')
        if not MEL.connect_material_property(a, o, enum('MaterialProperty', prop)): bad(f'{s.name}: cannot connect {type(a).__name__}.{o} to {prop}')
    def scalar(s, name, v): return s.node('ScalarParameter', parameter_name=name, default_value=float(v))
    def vector(s, name, v, slot=None):
        n = s.node('VectorParameter', parameter_name=name, default_value=unreal.LinearColor(*v))
        if slot is not None: put(n, use_custom_primitive_data=True, primitive_data_index=slot)
        return n
    def picture(s, name, default, kind): return s.node('TextureObjectParameter', parameter_name=name, texture=tex(default), sampler_type=enum('MaterialSamplerType', LOOK[kind][2]))
    def sample(s, name, default, kind, uv=None):
        n = s.node('TextureSampleParameter2D', parameter_name=name, texture=tex(default), sampler_type=enum('MaterialSamplerType', LOOK[kind][2]))
        if uv: s.wire(uv, n, 'UVs')
        return n
    def shared(s, name): return s.node('CollectionParameter', collection=MPC, parameter_name=name)
    def code(s, text, kind, pins):
        n = s.node('Custom', code=text, output_type=enum('CustomMaterialOutputType', kind), include_file_paths=[getattr(s, 'book', '/Halden/Surface.ush')], description=s.name)
        put(n, inputs=[put(unreal.CustomInput(), input_name=k) for k in pins])
        for k, a in pins.items(): s.wire(a, n, k)
        return n
    def part(s, a, which):
        n = s.node('ComponentMask', r='r' in which, g='g' in which, b='b' in which, a='a' in which); s.wire(a, n); return n
    def room(s):
        """The baked light where this object stands, for the "baked light" setting."""
        r = {}
        for i in range(5): v = s.vector(f'Room{i}', (0, 0, 0, 0), i * 4); r[f'K{i}'] = v; r[f'K{i}w'] = (v, 'A')
        return r
    def look(s, work, pins, glow='0', shade=True, extra=None):
        """Everything a Look holds, out of one piece of work."""
        head = 'if (!hwKnown) { ' + work + ' hwKnown = 1; }\n'; full = {**pins, 'Baked': s.shared('Baked'), **(extra or {})}
        a = s.code(head + 'return float4(hwKept.color, hwKept.rough);', 'CMOT_FLOAT4', pins); b = s.code(head + 'return float4(hwKept.normal, hwKept.metal);', 'CMOT_FLOAT4', pins); c = s.code(head + 'return float4(hwKept.spec, hwKept.shade, 0, 0);', 'CMOT_FLOAT4', pins)
        s.out(s.part(b, 'rgb'), 'MP_NORMAL'); s.out(s.part(a, 'rgb'), 'MP_BASE_COLOR'); s.out(s.part(a, 'a'), 'MP_ROUGHNESS'); s.out(s.part(b, 'a'), 'MP_METALLIC'); s.out(s.part(c, 'r'), 'MP_SPECULAR')
        if shade: s.out(s.part(c, 'g'), 'MP_AMBIENT_OCCLUSION')
        s.out(s.code(head + f'return {glow};', 'CMOT_FLOAT3', full), 'MP_EMISSIVE_COLOR')
    def done(s, *usage):
        for u in usage: put(s.m, **{u: True})
        MEL.recompile_material(s.m); return s.m

ROOM = 'hwRoom(hwKept.normal, float4(K0, K0w), float4(K1, K1w), float4(K2, K2w), float4(K3, K3w), float4(K4, K4w))'
def make_collection():
    global MPC
    path = GAME + '/Mat/MPC_Halden'; MPC = load(path) or TOOLS.create_asset('MPC_Halden', GAME + '/Mat', unreal.MaterialParameterCollection, unreal.MaterialParameterCollectionFactoryNew())
    for prop, cls, want in (('scalar_parameters', unreal.CollectionScalarParameter, ('Baked', 'Now')), ('vector_parameters', unreal.CollectionVectorParameter, tuple(f'Ring{i}' for i in range(8)) + ('Torch', 'Way', 'Burst', 'SunX', 'SunY', 'SunZ', 'Eye', 'Look') + tuple(f'{n}{i}' for n in ('Blast', 'Jet') for i in range(4)))):
        have = list(MPC.get_editor_property(prop)); names = {str(p.get_editor_property('parameter_name')) for p in have}; more = [put(cls(), parameter_name=n, default_value=0.0 if prop[0] == 's' else unreal.LinearColor(0, 0, 0, 99 if n.startswith('Blast') else 0)) for n in want if n not in names]
        if more: put(MPC, **{prop: have + more})
def split(name, node): return {name: node, name + 'w': (node, 'A')}

def make_layers():
    """Walls, floors and ceilings: two scanned surfaces with a worn border, paint, damp, dirt, cracks and water."""
    g = Graph('M_Layers', tangent_space_normal=False, two_sided=False); pins = {'UV0': g.node('TextureCoordinate', coordinate_index=0), 'Far': g.node('PixelDepth')}
    for k, d, kind in (('A', 'T_One', 'color'), ('An', 'T_Flat', 'normal'), ('Ar', 'T_OneData', 'masks'), ('B', 'T_One', 'color'), ('Bn', 'T_Flat', 'normal'), ('Br', 'T_OneData', 'masks'), ('C', 'T_One', 'color'), ('Noise', 'T_Noise', 'data'), ('Mask', 'T_FloorMask', 'data'), ('Paint', 'T_FloorPaint', 'data')): pins[k] = g.picture(k, d, kind)
    for k, v in (('Scale', (1, 1, 1, 1)), ('TintA', (1, 1, 1, 1)), ('TintB', (1, 1, 1, 1)), ('TintC', (1, 1, 1, 1)), ('Blend', (.6, .05, .06, .8)), ('Extra', (0, 0, 0, .8)), ('Rect', L['mask'])): pins.update(split(k, g.vector(k, v)))
    pins['AntiTile'] = g.scalar('AntiTile', 1); pins['Joints'] = g.scalar('Joints', 0); pins['Backs'] = g.scalar('Backs', 0)
    for i in range(8): pins[f'R{i}'] = g.shared(f'Ring{i}')
    tx = ', '.join(f'{k}, {k}Sampler' for k in ('A', 'An', 'Ar', 'B', 'Bn', 'Br', 'C', 'Noise', 'Mask', 'Paint'))
    work = 'float4 rings[8] = { ' + ', '.join(f'R{i}' for i in range(8)) + ' }; ' + f'hwKept = hwLayers(Parameters, hwPlace(Parameters), UV0, Far * 0.01, {tx}, float4(Scale, Scalew), TintA, TintB, TintC, float4(Blend, Blendw), float4(Extra, Extraw), AntiTile, Joints, float4(Rect, Rectw), rings);' + ' if (Parameters.TwoSidedSign < 0 && Backs < 0.5) { hwKept.color = 0; hwKept.rough = 1; hwKept.spec = 0; }'
    g.look(work, pins, f'hwKept.color * Baked * lerp({ROOM}, hwBaked(Texture2DSample(LM, LMSampler, UV1).rgb), UseLM)', shade=False, extra={'UV1': g.node('TextureCoordinate', coordinate_index=1), 'LM': g.picture('LM', 'T_LM_hall', 'data'), 'UseLM': g.scalar('UseLM', 0), **g.room()}); g.done()

def make_thing(name, moves=False, slats=False, **kw):
    """Painted metal, pipes, doors, wood, rubble: one picture or none, with paint that chips off the edges, dust and fading."""
    g = Graph(name, tangent_space_normal=False, **kw); vc = g.node('VertexColor'); pins = {'UV0': g.node('TextureCoordinate', coordinate_index=0), 'Far': g.node('PixelDepth'), 'Wear': (vc, 'R')}
    for k, d, kind in (('D', 'T_One', 'color'), ('N', 'T_Flat', 'normal'), ('R', 'T_OneData', 'masks'), ('Noise', 'T_Noise', 'data')): pins[k] = g.picture(k, d, kind)
    for k, v in (('Tint', (1, 1, 1, 1)), ('Bare', (.10, .088, .078, 0)), ('Chip', (.42, .55, .6, 0))): pins.update(split(k, g.vector(k, v)))
    for k, v in (('Tile', 1), ('Sat', 1), ('Rough', 1), ('Metal', 0), ('Bump', .8), ('Chips', 0), ('Dusty', 0)): pins[k] = g.scalar(k, v)
    where, own = 'hwPlace(Parameters)', 'Parameters.TangentToWorld[2]'
    if moves:  # dirt and chips stay where they are on a piece that turns
        w = g.node('WorldPosition'); a = g.node('TransformPosition', transform_source_type=enum('MaterialPositionTransformSource', 'TRANSFORMPOSSOURCE_WORLD'), transform_type=enum('MaterialPositionTransformSource', 'TRANSFORMPOSSOURCE_LOCAL')); g.wire(w, a)
        n = g.node('VertexNormalWS'); b = g.node('Transform', transform_source_type=enum('MaterialVectorCoordTransformSource', 'TRANSFORMSOURCE_WORLD'), transform_type=enum('MaterialVectorCoordTransform', 'TRANSFORM_LOCAL')); g.wire(n, b); pins.update(Own=a, OwnN=b); where, own = 'Own * 0.01', 'OwnN'
    work = f'float2 uv = float2(UV0.x, 1.0 - UV0.y) * Tile; float3 t = UnpackNormalMap(hwPic(N, NSampler, uv)).xyz; t.xy *= Bump; hwKept = hwThing(Parameters, {where}, {own}, hwPlace(Parameters).z, Wear, hwPic(D, DSampler, uv).rgb * Tint, Sat, hwPic(R, RSampler, uv).g * Rough, Metal, t, float4(Chip, Chipw), Bare, Chips, Dusty, Noise, NoiseSampler, Far * 0.01);'
    if slats:  # one picture down the whole shutter, so that its rust runs from slat to slat
        work = work.replace('float2 uv = float2(UV0.x, 1.0 - UV0.y) * Tile;', 'float3 P = hwPlace(Parameters); float2 uv = float2(P.x / 2.4, (3.75 - P.z) / 3.4) + UV0 * Tile * 0;').replace('t.xy *= Bump;', 't.xy *= Bump * .2;') + ' hwKept = hwSlats(hwKept, P, Noise, NoiseSampler);'; assert 'P.x' in work and '* .2' in work
    if kw.get('material_domain') == enum('MaterialDomain', 'MD_DEFERRED_DECAL'):  # markings sprayed on walls
        a = g.code('hwKnown = 0; ' + work + ' return float4(hwKept.color, hwKept.rough);', 'CMOT_FLOAT4', pins); g.out(g.part(a, 'rgb'), 'MP_BASE_COLOR'); g.out(g.part(a, 'a'), 'MP_ROUGHNESS'); g.out(g.part(g.code('return hwPic(D, DSampler, float2(UV0.x, 1.0 - UV0.y) * Tile);', 'CMOT_FLOAT4', {k: pins[k] for k in ('UV0', 'D', 'Tile')}), 'a'), 'MP_OPACITY'); g.done(); return
    g.look(work, pins, f'hwKept.color * Baked * {ROOM} + Tint * Glow', extra={'Glow': g.scalar('Glow', 0), **g.room()})
    if 'blend_mode' in kw: g.out(g.part(g.code('return hwPic(D, DSampler, float2(UV0.x, 1.0 - UV0.y) * Tile);', 'CMOT_FLOAT4', {k: pins[k] for k in ('UV0', 'D', 'Tile')}), 'a'), 'MP_OPACITY_MASK')
    g.done('used_with_skeletal_mesh', 'used_with_instanced_static_meshes')

def make_prop(name, cut=False):
    """Scanned props. The pictures are read by ordinary nodes, so that Nanite can sharpen them the right way."""
    g = Graph(name, two_sided=True, **({'blend_mode': enum('BlendMode', 'BLEND_MASKED'), 'opacity_mask_clip_value': .45} if cut else {})); w = g.node('WorldPosition'); m = g.node('Multiply', const_b=.01); g.wire(w, m, 'A')
    def at(kx, ky, zx, zy):  # xy * k + z * k
        a, b, c, d, e = g.node('Multiply'), g.node('Multiply'), g.node('Add'), g.node('Constant2Vector', r=kx, g=ky), g.node('Constant2Vector', r=zx, g=zy); g.wire(g.part(m, 'rg'), a, 'A'); g.wire(d, a, 'B'); g.wire(g.part(m, 'b'), b, 'A'); g.wire(e, b, 'B'); g.wire(a, c, 'A'); g.wire(b, c, 'B'); return c
    d, n, r = g.sample('D', 'T_One', 'color'), g.sample('N', 'T_Flat', 'normal'), g.sample('ARM', 'T_OneData', 'masks'); n1, n2 = g.sample('Noise', 'T_Noise', 'data', at(.83, .83, .31, .31)), g.sample('Noise', 'T_Noise', 'data', at(4.7, 4.7, 2.3, 1.7))
    pins = {'C': d, 'Ro': (r, 'G'), 'Me': (r, 'B'), 'D1': n1, 'D1w': (n1, 'A'), 'D2': n2, 'D2w': (n2, 'A'), 'Tint': g.vector('Tint', (1, 1, 1, 1)), 'Dusty': g.scalar('Dusty', 1), 'Blunt': g.scalar('Blunt', 0), 'Baked': g.shared('Baked'), **g.room()}  # Blunt: takes the polish off, 1 leaves none
    work = 'float rough = 1.0 - (1.0 - Ro) * (1.0 - Blunt), metal = Me; float3 c = hwProp(Parameters, C * Tint, rough, metal, Dusty, float4(D1, D1w), float4(D2, D2w)).rgb; '
    a = g.code(work + 'return float4(c, rough);', 'CMOT_FLOAT4', pins); b = g.code(work + 'return metal;', 'CMOT_FLOAT1', pins); e = g.code(work + f'return c * Baked * {ROOM.replace("hwKept.normal", "Parameters.WorldNormal")};', 'CMOT_FLOAT3', pins)
    g.out(n, 'MP_NORMAL'); g.out(g.part(a, 'rgb'), 'MP_BASE_COLOR'); g.out(g.part(a, 'a'), 'MP_ROUGHNESS'); g.out(b, 'MP_METALLIC'); g.out((r, 'R'), 'MP_AMBIENT_OCCLUSION'); g.out(e, 'MP_EMISSIVE_COLOR')
    if cut: g.out((g.sample('Alpha', 'T_OneData', 'masks'), 'R'), 'MP_OPACITY_MASK')
    g.done('used_with_nanite', 'used_with_skeletal_mesh')

def make_broken():
    """Concrete and brick debris from Tools/export/rubble.py. Drawn by Nanite, so its pictures are read by ordinary nodes too."""
    g = Graph('M_Broken'); lay = g.vector('Lay', (1, 1, 0, 0)); a, b = g.node('Multiply'), g.node('Add'); g.wire(g.node('TextureCoordinate', coordinate_index=0), a, 'A'); g.wire(g.part(lay, 'rg'), a, 'B'); both = g.node('AppendVector'); g.wire((lay, 'B'), both, 'A'); g.wire((lay, 'A'), both, 'B'); g.wire(a, b, 'A'); g.wire(both, b, 'B')
    w = g.node('WorldPosition'); m = g.node('Multiply', const_b=.01); g.wire(w, m, 'A')
    def at(kx, ky, zx, zy):
        a, b, c, d, e = g.node('Multiply'), g.node('Multiply'), g.node('Add'), g.node('Constant2Vector', r=kx, g=ky), g.node('Constant2Vector', r=zx, g=zy); g.wire(g.part(m, 'rg'), a, 'A'); g.wire(d, a, 'B'); g.wire(g.part(m, 'b'), b, 'A'); g.wire(e, b, 'B'); g.wire(a, c, 'A'); g.wire(b, c, 'B'); return c
    d, n, r, vc = g.sample('D', 'T_One', 'color', b), g.sample('N', 'T_Flat', 'normal', b), g.sample('ARM', 'T_OneData', 'masks', b), g.node('VertexColor'); n1, n2 = g.sample('Noise', 'T_Noise', 'data', at(.83, .83, .31, .31)), g.sample('Noise', 'T_Noise', 'data', at(4.7, 4.7, 2.3, 1.7))
    pins = {'C': d, 'Ro': (r, 'G'), 'V': vc, 'Open': (vc, 'A'), 'D1': n1, 'D1w': (n1, 'A'), 'D2': n2, 'D2w': (n2, 'A'), 'Tint': g.vector('Tint', (1, 1, 1, 1)), 'LeftA': g.vector('LeftA', (.36, .34, .30, 1)), 'LeftB': g.vector('LeftB', (.36, .34, .30, 1)), 'Baked': g.shared('Baked'), **g.room()}
    work = 'float rough = Ro; float3 c = hwBroken(Parameters, C, float4(V, 0), Open, rough, Tint, LeftA, LeftB, float4(D1, D1w), float4(D2, D2w)).rgb; '
    a = g.code(work + 'return float4(c, rough);', 'CMOT_FLOAT4', pins); e = g.code(work + f'return c * Baked * {ROOM.replace("hwKept.normal", "Parameters.WorldNormal")};', 'CMOT_FLOAT3', pins)
    g.out(n, 'MP_NORMAL'); g.out(g.part(a, 'rgb'), 'MP_BASE_COLOR'); g.out(g.part(a, 'a'), 'MP_ROUGHNESS'); g.out((vc, 'A'), 'MP_AMBIENT_OCCLUSION'); g.out(e, 'MP_EMISSIVE_COLOR'); g.done('used_with_nanite')

def make_rest():
    clear = dict(blend_mode=enum('BlendMode', 'BLEND_TRANSLUCENT'), two_sided=True); S = L['to_sun']; sun = f'float3({S[0]:.5f}, {-S[1]:.5f}, {S[2]:.5f})'
    g = Graph('M_Glass', shading_model=enum('MaterialShadingModel', 'MSM_UNLIT'), **clear); a = g.code(f'return hwPane(hwPlace(Parameters), -Parameters.CameraVector, {sun}, Noise, NoiseSampler);', 'CMOT_FLOAT4', {'Noise': g.picture('Noise', 'T_Noise', 'data')}); g.out(g.part(a, 'rgb'), 'MP_EMISSIVE_COLOR'); g.out(g.part(a, 'a'), 'MP_OPACITY'); g.done()
    g = Graph('M_Cracks', shading_model=enum('MaterialShadingModel', 'MSM_UNLIT'), **clear); t = g.sample('D', 'T_Cracks', 'cutout'); g.out(g.code(f'return hwPane(hwPlace(Parameters), -Parameters.CameraVector, {sun}, Noise, NoiseSampler).rgb * (0.55 + 0.75 * T.r);', 'CMOT_FLOAT3', {'Noise': g.picture('Noise', 'T_Noise', 'data'), 'T': (t, 'RGB')}), 'MP_EMISSIVE_COLOR'); g.out((t, 'A'), 'MP_OPACITY'); g.done('used_with_instanced_static_meshes')
    g = Graph('M_Shard', translucency_lighting_mode=enum('TranslucencyLightingMode', 'TLM_SURFACE_PER_PIXEL_LIGHTING'), **clear); a = g.code('return hwShard(Parameters, UV0, Noise, NoiseSampler);', 'CMOT_FLOAT4', {'UV0': g.node('TextureCoordinate', coordinate_index=0), 'Noise': g.picture('Noise', 'T_Noise', 'data')})
    g.out(g.part(a, 'rgb'), 'MP_BASE_COLOR'); g.out(g.part(a, 'a'), 'MP_OPACITY'); g.out(g.node('Constant', r=.09), 'MP_ROUGHNESS'); g.out(g.node('Constant', r=0), 'MP_METALLIC'); g.done()  # what has broken out of a window
    g = Graph('M_PropGlass', translucency_lighting_mode=enum('TranslucencyLightingMode', 'TLM_SURFACE_PER_PIXEL_LIGHTING'), **clear)
    for v, p in ((.12, 'MP_ROUGHNESS'), (.28, 'MP_OPACITY'), (0, 'MP_METALLIC')): g.out(g.node('Constant', r=v), p)
    g.out(g.node('Constant3Vector', constant=unreal.LinearColor(.275, .296, .262, 1)), 'MP_BASE_COLOR'); g.done()
    g = Graph('M_RibGlass', translucency_lighting_mode=enum('TranslucencyLightingMode', 'TLM_SURFACE_PER_PIXEL_LIGHTING'), **clear); d, n, r = g.sample('D', 'T_One', 'color'), g.sample('N', 'T_Flat', 'normal'), g.sample('ARM', 'T_OneData', 'masks'); b = g.vector('Bulb', (0, 0, 0, 0))  # the wall lamps: HaldenLamps.cpp says where the bulb is and whether it burns
    a = g.code('return hwRibbed(Parameters, C, Ro, float4(Bulb, Bulbw));', 'CMOT_FLOAT4', {'C': d, 'Ro': (r, 'G'), 'Bulb': b, 'Bulbw': (b, 'A')}); g.out(n, 'MP_NORMAL'); g.out(g.code('return C * 0.62;', 'CMOT_FLOAT3', {'C': d}), 'MP_BASE_COLOR'); g.out(g.code('return 0.10 + Ro * 0.45;', 'CMOT_FLOAT1', {'Ro': (r, 'G')}), 'MP_ROUGHNESS')
    g.out(g.node('Constant', r=0), 'MP_METALLIC'); g.out(g.part(a, 'rgb'), 'MP_EMISSIVE_COLOR'); g.out(g.part(a, 'a'), 'MP_OPACITY'); g.done()
    g = Graph('M_Sky', shading_model=enum('MaterialShadingModel', 'MSM_UNLIT'), two_sided=True, is_sky=True); g.out(g.code('return hwSky(-Parameters.CameraVector, Sky, SkySampler);', 'CMOT_FLOAT3', {'Sky': g.picture('Sky', 'T_Sky', 'data')}), 'MP_EMISSIVE_COLOR'); g.done()
    g = Graph('M_Sleeve', tangent_space_normal=False); vc = g.node('VertexColor'); pins = {'UV0': g.node('TextureCoordinate', coordinate_index=0), 'V': vc, 'Vw': (vc, 'A'), 'Weave': g.picture('Weave', 'T_Arms_sleeve_D', 'data'), 'Creases': g.picture('Creases', 'T_Creases_N', 'data'), 'Noise': g.picture('Noise', 'T_Noise', 'data')}
    g.look('float2 uv = UV0 / 0.264; hwKept = hwSleeve(Parameters, uv, float4(V, Vw), Texture2DSample(Weave, WeaveSampler, uv).rgb, Texture2DSample(Creases, CreasesSampler, UV0 / 0.32).rgb, Noise, NoiseSampler);', pins, f'hwKept.color * hwKept.shade * Baked * {ROOM}', extra=g.room()); g.done('used_with_skeletal_mesh')

def make_scope():
    """The eyepiece of the rifle's telescope: black glass that throws back a little of the room, with the picture from the front glass in it."""
    g = Graph('M_ScopeEye', has_pixel_animation=True); g.book = '/Halden/Scope.ush'; g.out(g.node('Constant3Vector', constant=unreal.LinearColor(.004, .004, .005, 1)), 'MP_BASE_COLOR'); g.out(g.node('Constant', r=.07), 'MP_ROUGHNESS'); g.out(g.node('Constant', r=0), 'MP_METALLIC'); g.out(g.node('Constant', r=.35), 'MP_SPECULAR')
    g.out(g.code('return hwScope(UV0, Eye, On, Wide, View, ViewSampler);', 'CMOT_FLOAT3', {'UV0': g.node('TextureCoordinate', coordinate_index=0), 'Eye': g.vector('Eye', (-5.4, 0, 0, 0)), 'On': g.scalar('On', 0), 'Wide': g.scalar('Wide', table('gun/rifle.json')['scope']['eye_r_cm'] * 2.06), 'View': g.picture('View', 'T_Noise', 'data')}), 'MP_EMISSIVE_COLOR'); g.done()

def make_marks():
    """What is painted on the floor for the bomb: a letter, worn by boots."""
    g = Graph('M_SiteMark', material_domain=enum('MaterialDomain', 'MD_DEFERRED_DECAL'), blend_mode=enum('BlendMode', 'BLEND_TRANSLUCENT')); d = g.sample('D', 'T_SiteA', 'cutout'); g.out((d, 'RGB'), 'MP_BASE_COLOR'); g.out((d, 'A'), 'MP_OPACITY'); g.out(g.scalar('Rough', .75), 'MP_ROUGHNESS'); g.done()

def make_air():
    """Smoke, sparks, drops, muzzle flash, dust in the light, bullet holes and blood. One mesh each, many times over; every one brings its own numbers (Source/HaldenWorks/Unreal/HaldenAir.cpp)."""
    S = L['to_sun']; sun = f'float3({S[0]:.5f}, {-S[1]:.5f}, {S[2]:.5f})'; lit = 'HwLit L; L.torch = Torch; L.way = Way; L.burst = Burst; L.sx = SunX; L.sy = SunY; L.sz = SunZ; L.sun = ' + sun + '; '
    def start(name, *pictures, **kw):
        g = Graph(name, **kw); g.book = '/Halden/Air.ush'; pins = {'UV0': g.node('TextureCoordinate', coordinate_index=0), 'One': g.node('PerInstanceCustomData', data_index=0)}  # the node only tells Unreal that there are numbers; the shader reads them itself
        for k, d, kind in pictures: pins[k] = g.picture(k, d, kind)
        return g, pins
    noise, seen = ('Noise', 'T_Noise', 'data'), ('Sun', 'T_One', 'data'); lights = lambda g: {k: g.shared(k) for k in ('Torch', 'Way', 'Burst', 'SunX', 'SunY', 'SunZ')}
    thin = dict(blend_mode=enum('BlendMode', 'BLEND_TRANSLUCENT'), shading_model=enum('MaterialShadingModel', 'MSM_UNLIT'), two_sided=True, translucency_pass=enum('MaterialTranslucencyPass', 'MTP_BEFORE_DOF')); glow = {**thin, 'blend_mode': enum('BlendMode', 'BLEND_ADDITIVE')}; mark = dict(material_domain=enum('MaterialDomain', 'MD_DEFERRED_DECAL'), blend_mode=enum('BlendMode', 'BLEND_TRANSLUCENT'), tangent_space_normal=False)
    g, pins = start('M_Puff', noise, seen, **thin); pins.update(lights(g), Deep=g.node('SceneDepth'), Far=g.node('PixelDepth')); a = g.code(lit + 'return hwPuff(Parameters, UV0, Deep - Far, Noise, NoiseSampler, Sun, SunSampler, L);', 'CMOT_FLOAT4', pins); g.out(g.part(a, 'rgb'), 'MP_EMISSIVE_COLOR'); g.out(g.part(a, 'a'), 'MP_OPACITY'); g.done('used_with_instanced_static_meshes')
    g, pins = start('M_Flash', noise, **glow); g.out(g.code('return hwFlash(Parameters, UV0, Noise, NoiseSampler);', 'CMOT_FLOAT3', pins), 'MP_EMISSIVE_COLOR'); g.done('used_with_instanced_static_meshes')
    g, pins = start('M_Mote', seen, enable_responsive_aa=True, **glow); own = {k: pins[k] for k in ('UV0', 'One')}; own.update(Now=g.shared('Now'), Eye=g.shared('Eye'), Look=g.shared('Look'), **{f'{n}{i}': g.shared(f'{n}{i}') for n in ('Blast', 'Jet') for i in range(4)})
    where = 'float4 blast[4] = { Blast0, Blast1, Blast2, Blast3 }, jet[4] = { Jet0, Jet1, Jet2, Jet3 }; HwMote m = hwMote(float3(hwGiven(0), hwGiven(1), hwGiven(2)), hwGiven(3), hwGiven(4), Now, Eye.xyz, Look.xyz, blast, jet); '
    g.out(g.code(where + 'return hwMoteAt(LWCToFloat(GetWorldPosition(Parameters)), UV0, m, Look.xyz);', 'CMOT_FLOAT3', own), 'MP_WORLD_POSITION_OFFSET'); g.out(g.code(lit + where + 'return hwMoteLight(hwPlace(Parameters), UV0, hwGiven(3), Now, Eye.xyz, m, Sun, SunSampler, L);', 'CMOT_FLOAT3', {**pins, **own, **lights(g)}), 'MP_EMISSIVE_COLOR'); g.done('used_with_instanced_static_meshes')
    for name, call, shots in (('M_Hole', 'hwHole(Parameters, UV0, Holes, HolesSampler, Noise, NoiseSampler)', (('Holes', 'T_Marks', 'data'), noise)), ('M_Blood', 'hwBlood(Parameters, UV0, Now, Blood, BloodSampler, Noise, NoiseSampler)', (('Blood', 'T_Blood', 'data'), noise))):
        g, pins = start(name, *shots, **mark); pins['Now'] = g.shared('Now'); head = f'if (!hwKnown) {{ hwKept = {call}; hwKnown = 1; }} '
        a, b, c = (g.code(head + t, 'CMOT_FLOAT4', pins) for t in ('return float4(hwKept.color, hwKept.alpha);', 'return float4(hwKept.normal, hwKept.rough);', 'return float4(hwKept.metal, hwKept.spec, 0, 0);'))
        for n, w, to in ((a, 'rgb', 'BASE_COLOR'), (a, 'a', 'OPACITY'), (b, 'rgb', 'NORMAL'), (b, 'a', 'ROUGHNESS'), (c, 'r', 'METALLIC'), (c, 'g', 'SPECULAR')): g.out(g.part(n, w), 'MP_' + to)
        g.done('used_with_instanced_static_meshes')

def make_kit(name, cut=False):
    """What soldiers wear. Wounds are places on the body at rest, so blood stays where it soaked in however they move."""
    g = Graph(name, tangent_space_normal=False, two_sided=cut, **({'blend_mode': enum('BlendMode', 'BLEND_MASKED'), 'opacity_mask_clip_value': .42} if cut else {})); vc = g.node('VertexColor'); at = g.node('VertexInterpolator'); g.wire(g.node('PreSkinnedPosition'), at)
    pins = {'UV0': g.node('TextureCoordinate', coordinate_index=0), 'Rest': at, 'Open': (vc, 'R'), 'Navy': g.scalar('Navy', 0)}
    for k, d, kind in (('D', 'T_One', 'cutout' if cut else 'color'), ('N', 'T_Flat', 'normal'), ('R', 'T_OneData', 'masks'), ('Weave', 'T_Arms_sleeve_D', 'data'), ('Noise', 'T_Noise', 'data')): pins[k] = g.picture(k, d, kind)
    for i in range(6): pins.update(split(f'W{i}', g.vector(f'W{i}', (0, 0, 0, 0)))); pins.update(split(f'F{i}', g.vector(f'F{i}', (0, 0, -1, 1))))
    both = lambda c: '{ ' + ', '.join(f'float4({c}{i}, {c}{i}w)' for i in range(6)) + ' }'
    work = f'float2 uv = float2(UV0.x, 1.0 - UV0.y); float4 w[6] = {both("W")}, f[6] = {both("F")}; hwKept = hwKit(Parameters, Rest * 0.01, UV0, hwPlace(Parameters).z, Open, hwPic(D, DSampler, uv).rgb, hwPic(R, RSampler, uv).r, 0.0, UnpackNormalMap(hwPic(N, NSampler, uv)).xyz, Weave, WeaveSampler, Noise, NoiseSampler, w, f, Navy);'
    g.look(work, pins, f'hwKept.color * hwKept.shade * Baked * {ROOM}', extra=g.room())
    if cut: g.out(g.part(g.code('return hwPic(D, DSampler, float2(UV0.x, 1.0 - UV0.y));', 'CMOT_FLOAT4', {k: pins[k] for k in ('UV0', 'D')}), 'a'), 'MP_OPACITY_MASK')
    g.done('used_with_skeletal_mesh')

def instance(name, parent, scalars=None, vectors=None, textures=None, two_sided=None):
    path = f'{GAME}/Mat/{name}'; mi = load(path) or TOOLS.create_asset(name, GAME + '/Mat', unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew()); MEL.set_material_instance_parent(mi, load(f'{GAME}/Mat/{parent}'))
    for k, v in (scalars or {}).items(): MEL.set_material_instance_scalar_parameter_value(mi, k, float(v))
    for k, v in (vectors or {}).items(): MEL.set_material_instance_vector_parameter_value(mi, k, unreal.LinearColor(*[float(x) for x in v], *([0.0] * (4 - len(v)))))
    for k, v in (textures or {}).items():
        t = tex(v)
        if t: MEL.set_material_instance_texture_parameter_value(mi, k, t)
        else: bad(f'{name}: no picture {v}')
    if two_sided is not None: put(mi, base_property_overrides=put(unreal.MaterialInstanceBasePropertyOverrides(), override_two_sided=True, two_sided=two_sided))
    MEL.update_material_instance(mi); return mi

def layer_instance(mat, lm):
    # Walls and ceilings are single sheets. Their backs are drawn too, black: through the hair-thin gaps where two meet you would see daylight otherwise. The same goes for the outer shell (ext with baked light; the rest of ext hangs in front of openings and must stay open from inside).
    # The sides of windows and doorways (reveal), the cubicle walls and the brick edges of the holes are partly laid the wrong way round in the level, so their backs are drawn like the front.
    wrong = mat in ('reveal', 'wall_tile', 'wall_brick', 'column')
    s = T['surfaces'][mat]; b, c = s.get('b') or s['a'], s.get('c') or s['a']; n = f'MI_{mat}_{lm or "room"}'
    return instance(n, 'M_Layers', {'AntiTile': 0 if s.get('tile') else 1, 'Joints': 1 if s.get('joints') else 0, 'UseLM': 1 if lm else 0, 'Backs': int(wrong)},
        {'Scale': (1 / s['sA'], 1 / s['sB'], 1 / s.get('sC', 1), s.get('n', 1)), 'TintA': s['tA'], 'TintB': s['tB'], 'TintC': s.get('tC') or s['tA'], 'Blend': s['blend'], 'Extra': (s.get('band', 0), s.get('puddle', 0), 1 if s.get('hazard') else 0, s.get('grime', .8)), 'Rect': L['mask']},
        {'A': s['a'] + '_d', 'An': s['a'] + '_n', 'Ar': s['a'] + '_r', 'B': b + '_d', 'Bn': b + '_n', 'Br': b + '_r', 'C': c + '_d', **({'LM': 'T_LM_' + lm} if lm else {})}, wrong or mat.startswith(('wall', 'ceil')) or (mat == 'ext' and bool(lm)))
def thing_instance(mat, moves=False):
    if mat == 'sill': return instance('MI_sill', 'M_Thing', {'Rough': .62, 'Metal': .35, 'Dusty': 1, 'Bump': 0}, None, {'D': 'T_Sill'})
    d = T['details'][mat]; c = d.get('chip'); parent = 'M_Slats' if mat == 'shutter' else 'M_Stencil' if d.get('over') else 'M_Sign' if d.get('atlas') else 'M_ThingMoves' if moves else 'M_Thing'
    return instance(f'MI_{mat}' + ('_moves' if moves else ''), parent, {'Tile': 1 / d['s'] if d.get('t') else 1, 'Sat': d.get('sat', 1), 'Rough': d.get('r', 1), 'Metal': d.get('m', 0), 'Bump': (d.get('n') or .8) if d.get('t') else 0, 'Chips': 1 if c is not None else 0, 'Dusty': 1 if c is not None or d.get('atlas') else 0, **({} if d.get('over') else {'Glow': d.get('e', 0)})},
        {'Tint': (*d['c'], 1), **({'Chip': (c.get('k', .42), c.get('r', .55), c.get('m', .6), 1 if c.get('stripes') else 0), 'Bare': c.get('bare', (.10, .088, .078))} if c is not None else {})},
        {'D': d['t'] + '_d', 'N': d['t'] + '_n', 'R': d['t'] + '_r'} if d.get('t') else {'D': 'T_Paper'} if d.get('paper') else {'D': 'T_Signs'} if d.get('atlas') else {}, True if d.get('paper') else None)
def ribbed(m): return m['name'] == 'industrial_wall_lamp_glass'  # the one glass with a shape of its own; all the others are plain panes and dials
def prop_instance(prop, m):
    f = lambda k: m[k].replace('_{res}.jpg', '') if m[k] else None
    if ribbed(m): return instance('MI_P_' + m['name'], 'M_RibGlass', None, None, {'D': f('d'), 'N': f('n'), 'ARM': f('arm')})
    if m['glass']: return load(GAME + '/Mat/M_PropGlass')
    t = {k: v for k, v in (('D', f('d')), ('N', f('n')), ('ARM', f('arm'))) if v}; cut = '_opacity' in (t.get('D') or '')
    if cut: t['Alpha'] = t['D'] + '_mask'; t['D'] = 'exterior_aircon_unit_rusted_02_diff' if 'rusted' in t['D'] else 'exterior_aircon_unit_02_diff'  # the grille of the air conditioners is cut out of a plate
    if m['alpha'] == 'MASK': cut = True; t['Alpha'] = prop + '_alpha'
    return instance('MI_P_' + m['name'], 'M_PropCut' if cut else 'M_Prop', None, {'Tint': m['col']}, t)

# ---------------------------------------------------------------- the parts of the job
def job_pictures():
    lv, gun = os.path.join(IMP, 'level'), os.path.join(IMP, 'gun'); j = [(f'{lv}/T_One.png', 'T_One', 'color', False), (f'{lv}/T_One.png', 'T_OneData', 'masks', False), (f'{lv}/T_Flat.png', 'T_Flat', 'normal', False), (f'{lv}/T_Signs.png', 'T_Signs', 'cutout', False), (f'{lv}/T_Paper.png', 'T_Paper', 'color', False), (f'{lv}/T_Sill.png', 'T_Sill', 'color', False)]
    j += [(f'{lv}/{n}', n[:-4], 'data', False) for n in ('T_Noise.png', 'T_FloorMask.png', 'T_FloorPaint.png', 'T_LM_hall.jpg', 'T_LM_rest.jpg', 'T_Sky.jpg')] + [(f'{gun}/T_Arms_sleeve_D.jpg', 'T_Arms_sleeve_D', 'data', False), (f'{gun}/T_Creases_N.png', 'T_Creases_N', 'data', False), (f'{gun}/T_Arms_glove_D.jpg', 'T_Arms_glove_D', 'color', False), (f'{gun}/T_Arms_glove_N.jpg', 'T_Arms_glove_N', 'normal', False)]
    for n in sorted({s[k] for s in T['surfaces'].values() for k in ('a', 'b', 'c') if s.get(k)} | {d['t'] for d in T['details'].values() if d.get('t')}): j += [(f'{PH}/{n}_d.jpg', n + '_d', 'color', False), (f'{PH}/{n}_n.jpg', n + '_n', 'normal', False), (f'{PH}/{n}_r.jpg', n + '_r', 'masks', False)]
    seen = set()
    for prop, v in P.items():
        for m in v['mats']:
            for k, kind in (('d', 'color'), ('n', 'normal'), ('arm', 'masks')):
                if not m[k] or m['glass'] and not ribbed(m): continue
                n = m[k].replace('_{res}.jpg', '')
                if n in seen: continue
                seen.add(n)
                if '_opacity' in n: j.append((f'{PH}/{n}.jpg', n + '_mask', 'masks', False)); r = n.replace('_01_opacity', '_02_diff').replace('_02_opacity', '_02_diff'); j.append((f'{PH}/{r}.jpg', r, 'color', False))
                else: j.append((f'{PH}/{n}.jpg', n, kind, kind == 'normal'))
            if m['alpha'] == 'MASK': j.append((f'{PH}/{prop}_alpha.jpg', prop + '_alpha', 'masks', False))
    j += [(f'{PH}/service_pistol_diff.jpg', 'service_pistol_diff', 'color', False), (f'{PH}/service_pistol_nor_gl.jpg', 'service_pistol_nor_gl', 'normal', True), (f'{PH}/service_pistol_arm.jpg', 'service_pistol_arm', 'masks', False)]
    j += [(f'{PH}/{RIFLE}{more}_{k}.jpg', f'{RIFLE}{more}_{k}', kind, kind == 'normal') for more in ('', '_accesories') for k, kind in (('diff', 'color'), ('nor_gl', 'normal'), ('arm', 'masks'))]
    j += [(f'{IMP}/gun/T_Shotgun_{k}.jpg', 'T_Shotgun_' + k, kind, kind == 'normal') for k, kind in (('D', 'color'), ('N', 'normal'), ('ARM', 'masks'))]
    j += [(f'{IMP}/extras/{n}.png', n, kind, False) for n, kind in (('T_SiteA', 'cutout'), ('T_SiteB', 'cutout'), ('T_Marks', 'data'), ('T_Blood', 'data'), ('T_Cracks', 'cutout'), ('T_JobCard', 'color'))]
    for n, part, cloths in WORN:
        f = f'{IMP}/people/T_{n}_{part}'; j += [(f'{f}{c}_D' + ('.png' if part == 'opacity' else '.jpg'), f'T_{n}_{part}{c}_D', 'cutout' if part == 'opacity' else 'color', False) for c in cloths] + [(f'{f}_N.jpg', f'T_{n}_{part}_N', 'normal', False), (f'{f}_R.jpg', f'T_{n}_{part}_R', 'masks', False)]
    pictures(j)
def job_materials():
    make_collection(); make_layers(); make_thing('M_Thing'); make_thing('M_ThingMoves', True); make_thing('M_Slats', slats=True); make_thing('M_Sign', blend_mode=enum('BlendMode', 'BLEND_MASKED'), opacity_mask_clip_value=.5); make_thing('M_Stencil', blend_mode=enum('BlendMode', 'BLEND_TRANSLUCENT'), material_domain=enum('MaterialDomain', 'MD_DEFERRED_DECAL'))
    make_prop('M_Prop'); make_prop('M_PropCut', True); make_broken(); make_rest(); make_scope(); make_marks(); make_air(); make_kit('M_Kit'); make_kit('M_KitCut', True); say('materials written')
    for mat, lm in sorted({(m['mat'], m['lm'] or '') for m in L['meshes'] if m['mat'] in T['surfaces']}): layer_instance(mat, lm)
    for mat in sorted({m['mat'] for m in L['meshes']} - set(T['surfaces']) - {'glass'}): thing_instance(mat)
    for mat in ('door', 'steel', 'bright'): thing_instance(mat, True)
    stone = {'D': 'granular_concrete_d', 'N': 'granular_concrete_n', 'ARM': 'granular_concrete_r'}; k = 1 / .55
    instance('MI_B_chunk', 'M_Broken', None, {'Lay': (k, k, 0, 0), 'Tint': (1.32, 1.46, 1.82, 1), 'LeftA': (.40, .385, .33, 1), 'LeftB': (.125, .165, .135, 1)}, stone); instance('MI_B_brick', 'M_Broken', None, {'Lay': (k, k, 0, 0), 'Tint': (1.30, .50, .36, 1), 'LeftA': (.215, .205, .185, 1), 'LeftB': (.25, .238, .215, 1)}, stone)
    k = 1 / T['surfaces']['rubble']['sA']; instance('MI_B_rubble', 'M_Broken', None, {'Lay': (k, k, 0, 1 - k), 'Tint': (.74, .73, .72, 1)}, {'D': 'concrete_debris_d', 'N': 'concrete_debris_n', 'ARM': 'concrete_debris_r'})
    for prop, v in P.items():
        for m in v['mats']: prop_instance(prop, m)
    for n, part, cloths in WORN:
        for c in cloths: instance(f'MI_K_{n}_{part}{c}', 'M_KitCut' if part == 'opacity' else 'M_Kit', {'Navy': c == '_black' and part in ('body', 'helmet', 'equipment')}, None, {'D': f'T_{n}_{part}{c}_D', 'N': f'T_{n}_{part}_N', 'R': f'T_{n}_{part}_R'})
    instance('MI_Pistol', 'M_Prop', {'Dusty': 0, 'Blunt': .42}, {'Tint': (.46, .47, .50, 1)}, {'D': 'service_pistol_diff', 'N': 'service_pistol_nor_gl', 'ARM': 'service_pistol_arm'})
    instance('MI_Rifle', 'M_Prop', {'Dusty': 0, 'Blunt': .14}, {'Tint': (.80, .78, .76, 1)}, {'D': RIFLE + '_diff', 'N': RIFLE + '_nor_gl', 'ARM': RIFLE + '_arm'}); instance('MI_RifleKit', 'M_Prop', {'Dusty': 0, 'Blunt': .22}, {'Tint': (.82, .82, .82, 1)}, {k: f'{RIFLE}_accesories_{v}' for k, v in (('D', 'diff'), ('N', 'nor_gl'), ('ARM', 'arm'))}); instance('MI_Shotgun', 'M_Prop', {'Dusty': 0, 'Blunt': .10}, {'Tint': (.92, .91, .90, 1)}, {k: 'T_Shotgun_' + k for k in ('D', 'N', 'ARM')}); instance('MI_ScopeFront', 'M_Thing', {'Rough': .06, 'Metal': 0, 'Bump': 0}, {'Tint': (.010, .006, .016, 1)})
    instance('MI_Glove', 'M_Thing', {'Rough': .85, 'Bump': 1}, None, {'D': 'T_Arms_glove_D', 'N': 'T_Arms_glove_N'}); instance('MI_Knit', 'M_Thing', {'Rough': .93}, {'Tint': (.075, .064, .049, 1)}); instance('MI_LightBody', 'M_Thing', {'Rough': .42, 'Metal': .75}, {'Tint': (.0080, .0080, .0103, 1)}); instance('MI_LightLens', 'M_Thing', {'Rough': .15}, {'Tint': (.0144, .0176, .0232, 1)}); instance('MI_RifleTape', 'M_Thing', {'Rough': .78, 'Bump': 0}, {'Tint': (.0125, .0125, .0135, 1)})
    instance('MI_JobCard', 'M_ThingMoves', {'Rough': .93, 'Metal': 0, 'Bump': 0, 'Chips': 0, 'Dusty': 0}, None, {'D': 'T_JobCard'})
    for n in 'AB': instance('MI_Site' + n, 'M_SiteMark', None, None, {'D': 'T_Site' + n})
    for n, (c, rough, metal, glow) in LOOSE.items(): instance('MI_X_' + n, 'M_Thing', {'Rough': rough, 'Metal': metal, 'Glow': glow}, {'Tint': (*c, 1)})
    EAL.save_directory(GAME + '/Mat', only_if_is_dirty=True); say('material instances written')

def dress(mesh, pick):
    """Give every slot of a mesh its material by the name the slot had in the file."""
    for i, s in enumerate(mesh.get_editor_property('static_materials')):
        n = str(s.get_editor_property('material_slot_name')); m = pick(n)
        if m: mesh.set_material(i, m)
        else: bad(f'{mesh.get_name()}: nothing for slot {n}')
def solid(mesh):
    b = mesh.get_editor_property('body_setup')
    if b: put(b, collision_trace_flag=enum('CollisionTraceFlag', 'CTF_USE_COMPLEX_AS_SIMPLE'))
def level_material(m):
    if m['kind'] == 'glass': return 'M_Glass'
    return f'MI_{m["mat"]}_{m["lm"] or "room"}' if m['mat'] in T['surfaces'] else 'MI_' + m['mat']
LEVEL = GAME + '/Level'
def piece(n):
    """A piece of the building. The importer puts the file's name in front of the piece's own."""
    return next((q for q in (f'{LEVEL}/Level_{n}', f'{LEVEL}/{n}') if EAL.does_asset_exist(q)), None)
def job_level():
    dest = LEVEL; want = {m['mesh']: m for m in L['meshes']}; note = os.path.join(ROOT, 'Saved', 'halden_level.txt'); now = hashlib.sha1(open(f'{IMP}/level/Level.fbx', 'rb').read()).hexdigest(); was = open(note).read() if os.path.exists(note) else ''
    if REDO or was != now or not all(piece(n) for n in want):  # new, changed, or stopped halfway
        got = meshes([(f'{IMP}/level/Level.fbx', '')], dest, split=True); say(f'building: {len(got)} pieces came in of {len(want)}')
    more, seen = f'{IMP}/level/Frames.fbx', os.path.join(ROOT, 'Saved', 'halden_frames.txt'); had = open(seen).read() if os.path.exists(seen) else ''; new = hashlib.sha1(open(more, 'rb').read()).hexdigest() if os.path.exists(more) else ''
    if new and (REDO or was != now or had != new): got = meshes([(more, '')], dest, split=True); say(f'windows: {len(got)} pieces came in'); open(seen, 'w').write(new)  # the steel windows on their own (Tools/export/windows.py)
    sub = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem); k = 0
    for n, m in want.items():
        a = piece(n) and load(piece(n)); k += 1
        if not a: bad('piece of the building is missing: ' + n); continue
        mat = load(f'{GAME}/Mat/{level_material(m)}'); a.set_material(0, mat); solid(a)
        if m['kind'] != 'glass':
            try: s = sub.get_lod_build_settings(a, 0); put(s, generate_distance_field_as_if_two_sided=True); sub.set_lod_build_settings(a, 0, s)
            except Exception as e: bad(f'build settings: {e}')
        if k % 200 == 0: say(f'building {k}/{len(want)}'); EAL.save_directory(dest, only_if_is_dirty=True); unreal.SystemLibrary.collect_garbage()
    meshes([(f'{IMP}/level/{d["mesh"]}.fbx', d['mesh']) for d in L['doors']], dest)
    for d in L['doors']:
        a = load(f'{dest}/{d["mesh"]}')
        if a: dress(a, lambda n: load(f'{GAME}/Mat/MI_{n.replace("M_", "", 1)}_moves')); solid(a)
    EAL.save_directory(dest, only_if_is_dirty=True); open(note, 'w').write(now); say('building done')
RUBBLE, DEBRIS = GAME + '/Rubble', ('chunk', 'brick', 'rubble')
def debris(n): return next((q for q in (f'{RUBBLE}/Rubble_{n}', f'{RUBBLE}/{n}') if EAL.does_asset_exist(q)), None)
def job_rubble():
    """The debris in its broken form. Without the file the smooth blocks of the web game stay."""
    path = f'{IMP}/level/Rubble.fbx'; note = os.path.join(ROOT, 'Saved', 'halden_rubble.txt')
    if not os.path.exists(path): say('no Import/level/Rubble.fbx (Tools/export/rubble.py makes it in Blender): the plain debris stays'); return
    now = hashlib.sha1(open(path, 'rb').read()).hexdigest(); was = open(note).read() if os.path.exists(note) else ''; names = {m['mesh']: m['mat'] for m in L['meshes'] if m['mat'] in DEBRIS}
    if REDO or was != now or not any(debris(n) for n in names): got = meshes([(path, '')], RUBBLE, split=True, nanite=True); say(f'debris: {len(got)} heaps came in')
    for n, mat in names.items():
        a = debris(n) and load(debris(n))
        if a: a.set_material(0, load(f'{GAME}/Mat/MI_B_{mat}')); solid(a)
    EAL.save_directory(RUBBLE, only_if_is_dirty=True); open(note, 'w').write(now); say('debris done')
def job_props():
    dest = GAME + '/Props'; new = [n for n in P if REDO or not load(f'{dest}/SM_{n}')]; clear = lambda n: any(m['glass'] for m in P[n]['mats'])
    for some, nanite in (([n for n in new if not clear(n)], True), ([n for n in new if clear(n)], False)):
        for i in range(0, len(some), 12): meshes([(f'{IMP}/props/SM_{n}.fbx', 'SM_' + n) for n in some[i:i + 12]], dest, nanite=nanite); say(f'props {min(i + 12, len(some))}/{len(some)}')
    for n, v in P.items():
        a = load(f'{dest}/SM_{n}')
        if not a: bad('prop is missing: ' + n); continue
        by = {m['name']: m for m in v['mats']}; dress(a, lambda s: load(GAME + '/Mat/M_PropGlass') if by.get(s[3:], {}).get('glass') and not ribbed(by[s[3:]]) else load(f'{GAME}/Mat/MI_P_{s[3:]}')); solid(a); size(a, [(v['max'][i] - v['min'][i]) * 100 for i in range(3)])
    EAL.save_directory(dest, only_if_is_dirty=True); say('props done')
def size(mesh, want):
    b = mesh.get_bounding_box(); have = [b.max.x - b.min.x, b.max.y - b.min.y, b.max.z - b.min.z]
    if any(abs(h - w) > max(1.0, w * .03) for h, w in zip(have, want)): bad(f'{mesh.get_name()} is {[round(x, 1) for x in have]} cm, should be {[round(x, 1) for x in want]}: wrong axes or scale')
def job_gun():
    dest = GAME + '/Gun'; long, pump = table('gun/rifle.json')['parts'], table('gun/shotgun.json')['parts']; parts = ['SM_Pistol_' + p for p in ('Body', 'Slide', 'Hammer', 'Trigger', 'Mag', 'Round')] + ['SM_WeaponLight'] + ['SM_Rifle_' + p for p in long] + ['SM_Shotgun_' + p for p in pump]; meshes([(f'{IMP}/gun/{n}.fbx', n) for n in parts], dest); by = {'M_LightBody': 'MI_LightBody', 'M_LightLens': 'MI_LightLens', 'M_Rifle': 'MI_Rifle', 'M_Shotgun': 'MI_Shotgun', 'M_RifleKit': 'MI_RifleKit', 'M_ScopeEye': 'M_ScopeEye', 'M_ScopeGlass': 'MI_ScopeFront', 'M_RifleTape': 'MI_RifleTape'}; info = {**{'SM_Pistol_' + k: v for k, v in table('gun/pistol.json')['parts'].items()}, **{'SM_Rifle_' + k: v for k, v in long.items()}, **{'SM_Shotgun_' + k: v for k, v in pump.items()}}
    for n in parts:
        a = load(f'{dest}/{n}')
        if not a: bad('gun part is missing: ' + n); continue
        dress(a, lambda s: load(f'{GAME}/Mat/{by.get(s, "MI_Pistol")}')); p = info.get(n)
        if p: size(a, [h - l for l, h in zip(p['min_cm'], p['max_cm'])])
    if REDO or not load(dest + '/SK_Arms'): meshes([(f'{IMP}/gun/SK_Arms.fbx', 'SK_Arms')], dest, skeletal=True)
    a = load(dest + '/SK_Arms')
    if not a: bad('arms are missing'); return
    ms = list(a.get_editor_property('materials'))
    for m in ms: put(m, material_interface=load(GAME + '/Mat/' + ('M_Sleeve' if 'sleeve' in str(m.get_editor_property('material_slot_name')).lower() else 'MI_Glove')))
    put(a, materials=ms); EAL.save_directory(dest, only_if_is_dirty=True); say('guns and arms done')

def job_extras():
    dest = GAME + '/Extras'; want = {'SM_BombTop': (8.85, 19.46, 22.98), 'SM_BombLamp': (1, 1, 1), 'SM_Case': (1.92, 1, 1), 'SM_Chip': (1.84, 1.56, 1.18)}; meshes([(f'{IMP}/extras/{n}.fbx', n) for n in want], dest)
    for n, cm in want.items():
        a = load(f'{dest}/{n}')
        if a: dress(a, lambda s: load(f'{GAME}/Mat/MI_X_{s[3:]}')); size(a, cm)
        else: bad('missing: ' + n)
    EAL.save_directory(dest, only_if_is_dirty=True); say('bomb, cases and chips done')
def job_torch():
    """The beam of the weapon light as an IES profile: the same pattern the web game projects, a hot middle, a ring, a dim edge."""
    ring = [(0, 255), (.16, 250), (.24, 168), (.30, 112), (.36, 122), (.42, 92), (.62, 74), (.80, 54), (.92, 22), (1, 0)]; edge = math.tan(.46); deg = [i * .5 for i in range(54)] + [30, 60, 90]; cd = []
    for d in deg:
        r = math.tan(math.radians(d)) / edge if d < 80 else 9; k = next((i for i in range(1, len(ring)) if ring[i][0] >= r), 0); (a, x), (b, y) = (ring[k - 1], ring[k]) if k else ((0, 0), (9, 0)); cd.append(1000 * ((x + (y - x) * (min(r, b) - a) / (b - a)) / 255) ** 2.2)
    path = os.path.join(ROOT, 'Saved', 'Torch.ies'); rows = lambda v, f: '\n'.join(' '.join(f % x for x in v[i:i + 10]) for i in range(0, len(v), 10))
    open(path, 'w', newline='\r\n').write(f'IESNA:LM-63-1995\n[TEST] weapon light\n[MANUFAC] Halden Works\nTILT=NONE\n1 1000 1 {len(deg)} 1 1 2 0.02 0.02 0\n1 1 0\n{rows(deg, "%.1f")}\n0\n{rows(cd, "%.2f")}\n')
    bring([(path, 'Torch')], GAME + '/Light'); a = load(GAME + '/Light/Torch'); EAL.save_directory(GAME + '/Light', only_if_is_dirty=True)
    say('torch beam done') if a else bad('the beam of the torch did not come in')
def job_people():
    dest = GAME + '/People'; first = {}
    for n, part, cloths in WORN: first[f'M_{n}_{part}'] = f'MI_K_{n}_{part}{cloths[0]}'
    for n in dict.fromkeys(n for n, _, _ in WORN):
        f = f'{IMP}/people/SK_{n}.fbx'; note = os.path.join(ROOT, 'Saved', f'halden_{n}.txt'); now = hashlib.sha1(open(f, 'rb').read()).hexdigest(); was = open(note).read() if os.path.exists(note) else ''
        if REDO or was != now or not load(f'{dest}/SK_{n}'): meshes([(f, 'SK_' + n)], dest, skeletal=True)
        a = load(f'{dest}/SK_{n}')
        if not a: bad('soldier is missing: ' + n); continue
        ms = list(a.get_editor_property('materials'))
        for m in ms:
            k = str(m.get_editor_property('material_slot_name'))
            if k in first: put(m, material_interface=load(f'{GAME}/Mat/{first[k]}'))
            else: bad(f'SK_{n}: nothing for slot {k}')
        put(a, materials=ms); open(note, 'w').write(now)
    EAL.save_directory(dest, only_if_is_dirty=True); say('people done')

PROBES = struct.unpack('<%df' % (os.path.getsize(IMP + '/data/probes.bin') // 4), open(IMP + '/data/probes.bin', 'rb').read())
def room_light(x, y):
    """x east, y north, metres: the light arriving from six sides, as the web game baked it."""
    p = L['probes']; fx, fy = min(max((x - p['x0']) / p['dx'], 0), p['nx'] - 1.001), min(max((y - p['y0']) / p['dy'], 0), p['ny'] - 1.001); i, j = int(fx), int(fy); a, b = fx - i, fy - j; o = [(j * p['nx'] + i) * 18, (j * p['nx'] + i + 1) * 18, ((j + 1) * p['nx'] + i) * 18, ((j + 1) * p['nx'] + i + 1) * 18]; w = [(1 - a) * (1 - b), a * (1 - b), (1 - a) * b, a * b]
    return [sum(PROBES[o[k] + s] * w[k] for k in range(4)) for s in range(18)]
# The outer walls of the level stop where the room behind them stops, so the building was open at its corners, beside the big gate and under the edges of the roofs. The baked light of the web game never noticed; a real sun shines in.
# Posts and bands that close it: from x, to x, from y, to y, from z, to z, in metres.
CLOSED = ((26.02, 26.42, -.59, -.02, -.3, 8.3), (26.02, 26.42, 34.0, 34.49, -.3, 8.3), (26.02, 26.42, 44.02, 44.37, -.3, 5.3), (6.02, 6.37, -7.37, -7.02, -.3, 3.5), (-6.37, -6.02, -7.37, -7.02, -.3, 3.5), (-10.7, -10.02, -.42, -.02, -.3, 3.5), (-10.7, -10.02, 34.02, 34.62, -.3, 3.5),
          (-3.12, -2.77, 42.02, 42.37, -.3, 3.5), (9.68, 10.23, 44.02, 44.42, -.3, 5.3), (13.6, 14.0, -.59, -.25, -.3, 4.2), (18.0, 18.4, -.59, -.25, -.3, 4.2), (14.0, 18.0, -.59, -.25, 3.8, 4.2), (26.02, 26.42, -.02, 34.0, 8.01, 8.3), (26.02, 26.42, 34.49, 44.02, 5.01, 5.3), (6.02, 6.37, -7.02, -.25, 3.21, 3.5), (-6.02, 6.02, -7.37, -7.02, 3.21, 3.5))
def job_map():
    path = GAME + '/Maps/HaldenWorks'; lev = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem); act = unreal.get_editor_subsystem(unreal.EditorActorSubsystem); V, R = unreal.Vector, unreal.Rotator
    if load(path): lev.load_level(path); [act.destroy_actor(a) for a in act.get_all_level_actors() if a.actor_has_tag('Halden')]
    else: lev.new_level(path)
    def spawn(cls, name, folder, at=V(0, 0, 0), turn=R(0, 0, 0), tags=()):
        a = act.spawn_actor_from_class(cls, at, turn); a.set_actor_label(name); a.set_folder_path(folder); put(a, tags=['Halden', *tags]); return a
    def stand(mesh, name, folder, tags, at=V(0, 0, 0), turn=R(0, 0, 0), scale=1.0, light=None, moves=False):
        a = spawn(unreal.StaticMeshActor, name, folder, at, turn); c = a.static_mesh_component; c.set_static_mesh(mesh); a.set_actor_scale3d(V(scale, scale, scale)); put(c, mobility=enum('ComponentMobility', 'MOVABLE' if moves else 'STATIC'), component_tags=list(tags))
        o, e = a.get_actor_bounds(False)
        for i, v in enumerate(room_light(o.x * .01, -o.y * .01) if light is None else light): c.set_default_custom_primitive_data_float(i, v)
        return a, c
    small = {'paper', 'cable', 'tilechip', 'tube_on', 'tube_off', 'sign', 'stencil', 'bake', 'plate', 'red', 'grn', 'blk'}
    broken = any(debris(m['mesh']) for m in L['meshes'] if m['mat'] in DEBRIS)
    for m in L['meshes']:
        q = debris(m['mesh']) if broken and m['mat'] in DEBRIS else piece(m['mesh']); mesh = q and load(q)
        if not mesh: continue
        a, c = stand(mesh, m['mesh'], 'Building/' + (m['zone'] or 'outside'), [m['mat']]); glass = m['kind'] == 'glass'; thin = glass or m['mat'] in small
        put(c, cast_shadow=not thin and m['mat'] != 'ground', cast_shadow_as_two_sided=True)
        if thin: c.set_collision_enabled(enum('CollisionEnabled', 'NO_COLLISION')); put(c, affect_distance_field_lighting=False)
        else: c.set_collision_profile_name('BlockAll')
    for i, (x0, x1, y0, y1, z0, z1) in enumerate(CLOSED):
        a, c = stand(load('/Engine/BasicShapes/Cube'), f'Closed_{i}', 'Building/outside', ['ext'], V((x0 + x1) * 50, -(y0 + y1) * 50, (z0 + z1) * 50)); a.set_actor_scale3d(V(x1 - x0, y1 - y0, z1 - z0)); c.set_material(0, load(GAME + '/Mat/MI_ext_room')); c.set_collision_profile_name('BlockAll')
    say('building stands')
    for i, p in enumerate(L['props']):
        mesh = load(f'{GAME}/Props/SM_{p["n"]}')
        if not mesh: continue
        h, t = math.radians(p['yaw']) / 2, math.radians(p['tilt']) / 2; q = (math.cos(h) * math.sin(t), math.sin(h) * math.cos(t), -math.sin(h) * math.sin(t), math.cos(h) * math.cos(t))  # turned about up, then tipped over, counted as on the web: x, y up, z
        a, c = stand(mesh, f'{p["n"]}_{i}', 'Props/' + p['zone'], ['prop', p['n']] + (['loose'] if p['loose'] else []), V(p['p'][0] * 100, -p['p'][1] * 100, p['p'][2] * 100), unreal.Quat(-q[0], -q[2], -q[1], q[3]).rotator(), p['s'], moves=p['loose'] or p['n'].startswith('hanging')); c.set_collision_profile_name('BlockAll')
    say('props stand')
    S = L['to_sun']; d = (-S[0], S[1], -S[2]); a = spawn(unreal.DirectionalLight, 'Sun', 'Light', V(800, -1700, 3000), R(roll=0, pitch=math.degrees(math.asin(d[2])), yaw=math.degrees(math.atan2(d[1], d[0])))); c = a.light_component
    put(c, mobility=enum('ComponentMobility', 'MOVABLE'), intensity=16.0, light_source_angle=.6, dynamic_shadow_distance_movable_light=12000.0, volumetric_scattering_intensity=2.2, atmosphere_sun_light=False); c.set_light_color(unreal.LinearColor(1, .92, .80, 1), True)
    sky, c = stand(load('/Engine/BasicShapes/Sphere'), 'Sky', 'Light', ['sky'], scale=1600.0, light=[0] * 18); c.set_material(0, load(GAME + '/Mat/M_Sky')); c.set_collision_enabled(enum('CollisionEnabled', 'NO_COLLISION')); put(c, cast_shadow=False, affect_distance_field_lighting=False, affect_dynamic_indirect_lighting=False)
    a = spawn(unreal.SkyLight, 'SkyLight', 'Light', V(800, -1700, 1500)); put(a.light_component, mobility=enum('ComponentMobility', 'MOVABLE'), source_type=enum('SkyLightSourceType', 'SLS_CAPTURED_SCENE'), sky_distance_threshold=30000.0, intensity=1.0, lower_hemisphere_is_black=False)
    for i, l in enumerate(L['lamps']):
        a = spawn(unreal.RectLight, f'Lamp_{i}', 'Light', V(l['x'] * 100, -l['y'] * 100, (l['z'] - .02) * 100), R(roll=0, pitch=-90, yaw=0 if l['ax'] == 'y' else 90), ['LampLight']); c = a.light_component
        put(c, mobility=enum('ComponentMobility', 'MOVABLE'), intensity_units=enum('LightUnits', 'LUMENS'), intensity=26.0 if l['on'] == 1 else 9.0, source_width=l['L'] * 100, source_height=9.0, barn_door_length=0.0, attenuation_radius=1400.0); c.set_light_color(unreal.LinearColor(.86, 1, .88, 1), True)
    a = spawn(unreal.ExponentialHeightFog, 'Dust', 'Light'); put(a.component, fog_density=.04, fog_height_falloff=.001, fog_max_opacity=.2, enable_volumetric_fog=True, volumetric_fog_scattering_distribution=.62, volumetric_fog_extinction_scale=1.4, volumetric_fog_distance=4500.0, volumetric_fog_albedo=unreal.Color(r=242, g=230, b=212, a=255))
    a = spawn(unreal.PostProcessVolume, 'EditorView', 'Light'); s = a.get_editor_property('settings'); put(s, override_auto_exposure_method=True, auto_exposure_method=enum('AutoExposureMethod', 'AEM_MANUAL'), override_auto_exposure_apply_physical_camera_exposure=True, auto_exposure_apply_physical_camera_exposure=False, override_auto_exposure_bias=True, auto_exposure_bias=3.0); put(a, unbound=True, settings=s)
    sp = L['spawn']['south']['mid']; spawn(unreal.PlayerStart, 'Start', 'Light', V(sp[0] * 100, -sp[1] * 100, 100), R(roll=0, pitch=0, yaw=-90))
    lev.save_current_level(); EAL.save_directory(GAME, only_if_is_dirty=True); say(f'map saved: {len(act.get_all_level_actors())} things in it')
    keep = {piece(m['mesh']) for m in L['meshes']} | {f'{LEVEL}/{d["mesh"]}' for d in L['doors']}; old = [q for q in (a.split('.')[0] for a in EAL.list_assets(LEVEL, recursive=False)) if q not in keep]  # what earlier imports left in this folder, which is this script's own
    for q in old: EAL.delete_asset(q)
    if old: say(f'{len(old)} pieces of earlier imports taken out')

def job_data():
    """What a packaged game has to carry along."""
    for n in (*(['data/moves.hwb'] if os.path.exists(os.path.join(IMP, 'data/moves.hwb')) else []), 'data/people.hwb', 'data/layout.json', 'data/probes.bin', 'data/tour.json', 'data/loose.json', *(f'data/{b}.bin' for b in ('bank', 'made', 'echo', 'voice', 'voice_more', 'rifle', 'shotgun')), 'gun/pistol.json', 'gun/rifle.json', 'gun/shotgun.json', *('fonts/' + f for f in sorted(os.listdir(os.path.join(IMP, 'fonts'))))): to = os.path.join(ROOT, 'Content', 'HaldenData', n); os.makedirs(os.path.dirname(to), exist_ok=True); shutil.copyfile(os.path.join(IMP, n), to)

def main():
    say('Unreal ' + unreal.SystemLibrary.get_engine_version()); unreal.SystemLibrary.execute_console_command(None, 'Interchange.FeatureFlags.Import.FBX 0')
    only = [n for n in os.environ.get('HALDEN_ONLY', '').split(',') if n]  # for quick changes, e.g. materials,map
    for job in (job_pictures, job_materials, job_level, job_rubble, job_props, job_gun, job_torch, job_extras, job_people, job_map, job_data):
        if only and job.__name__[4:] not in only: continue
        try: job()
        except Exception: bad(f'{job.__name__} stopped:\n{traceback.format_exc()}')
    say(f'FINISHED with {len(BAD)} problems')
main()
