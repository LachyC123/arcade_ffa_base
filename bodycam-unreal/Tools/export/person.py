"""Loads a Rocketbox person into Blender with a clean rest pose, short bone names, a root bone on the floor, and centimetres (so nothing in Unreal ends up scaled by 100)."""
import bpy, os
from mathutils import Matrix
short = lambda n: n.replace('Bip01 ', '').replace(' ', '_')
def load(p):
    bpy.ops.wm.read_factory_settings(use_empty=True); bpy.ops.import_scene.fbx(filepath=p)
    return next(o for o in bpy.data.objects if o.type == 'ARMATURE'), next((o for o in bpy.data.objects if o.type == 'MESH'), None)
def person(src, name):
    d = f'{src}/char/{name}'; arm, me = load(f'{d}/{name}.fbx'); mw, mm = arm.matrix_world.copy(), me.matrix_world.copy()
    for o in (arm, me): o.animation_data_clear()
    me.data.transform(mm); me.parent = None; me.matrix_world = Matrix.Identity(4); arm.data.transform(mw); arm.matrix_world = Matrix.Identity(4)
    for pb in arm.pose.bones: pb.matrix_basis = Matrix.Identity(4); pb.rotation_mode = 'QUATERNION'
    for m in list(me.modifiers): me.modifiers.remove(m)
    me.modifiers.new('Armature', 'ARMATURE').object = arm; me.parent = arm
    # The face is always blurred: its bones become part of the head.
    face = [b.name for b in arm.data.bones['Bip01 Head'].children_recursive]; vg = me.vertex_groups; t = vg.get('Bip01 Head') or vg.new(name='Bip01 Head'); ix = {vg[n].index for n in face if n in vg}
    for v in me.data.vertices:
        w = sum(g.weight for g in v.groups if g.group in ix)
        if w > 0: t.add([v.index], w, 'ADD')
    for n in face:
        if n in vg: vg.remove(vg[n])
    bpy.context.view_layer.objects.active = arm; bpy.ops.object.mode_set(mode='EDIT')
    for n in face: arm.data.edit_bones.remove(arm.data.edit_bones[n])
    bpy.ops.object.mode_set(mode='OBJECT')
    for b in arm.data.bones: b.name = short(b.name)
    return arm, me, d
def with_root(arm):
    bpy.context.view_layer.objects.active = arm; bpy.ops.object.mode_set(mode='EDIT'); E = arm.data.edit_bones; tops = [b for b in E if not b.parent]; r = E.new('root'); r.head = (0, 0, 0); r.tail = (0, 0.1, 0)
    for b in tops: b.parent = r
    bpy.ops.object.mode_set(mode='OBJECT'); arm.name = arm.data.name = 'Armature'  # Unreal drops a node with exactly this name, so `root` stays the first bone
def scene_cm(objs):
    s = Matrix.Scale(100, 4); bpy.context.scene.unit_settings.scale_length = 0.01
    for o in objs: o.data.transform(s)
def save_skeletal(path, objs, anim=False):
    for o in bpy.data.objects: o.select_set(o in objs)
    bpy.context.view_layer.objects.active = objs[0]
    bpy.ops.export_scene.fbx(filepath=path, use_selection=True, object_types={'ARMATURE', 'MESH'}, mesh_smooth_type='FACE', add_leaf_bones=False, bake_anim=anim, bake_anim_use_all_actions=False, bake_anim_use_nla_strips=False, bake_anim_use_all_bones=True, bake_anim_force_startend_keying=True, bake_anim_simplify_factor=0.0, path_mode='STRIP', primary_bone_axis='Y', secondary_bone_axis='X', colors_type='LINEAR')
