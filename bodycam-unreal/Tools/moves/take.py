"""Step 1 of 2, run inside the Unreal editor by moves.ps1: reads the poses out of the motion captured animations that come with Unreal
(rifle and pistol, eight directions, walking and jogging; crouching from the Mover examples) and writes them as plain numbers to Saved/Moves/raw.json.
Epic's animations may be used in any game made with Unreal, but not handed on by themselves: so neither they nor what is made of them is in git."""
import json, os, time, traceback
import unreal

OUT = os.environ['HALDEN_MOVES']; T0 = time.time(); LOG = []
def say(t): LOG.append(f'{time.time() - T0:6.1f}  {t}'); open(os.path.join(OUT, 'take.txt'), 'w', encoding='utf-8').write('\n'.join(LOG))
BONES = ['root', 'pelvis', *(f'spine_0{i}' for i in range(1, 6)), 'neck_01', 'neck_02', 'head', *(f'{b}_{s}' for s in 'lr' for b in ('clavicle', 'upperarm', 'lowerarm', 'hand', 'thigh', 'calf', 'foot', 'ball', 'middle_01', 'index_01', 'pinky_01')), 'ik_hand_gun', 'weapon_r']
A, M = '/Game/Characters/Mannequins/Anims', '/MoverExamples/Characters/Mannequins/Animations/Manny'
WANT = {}
for w in ('Rifle', 'Pistol', 'Unarmed'):
    for g in ('Walk', 'Jog'):
        for d in ('Fwd', 'Fwd_Left', 'Left', 'Bwd_Left', 'Bwd', 'Bwd_Right', 'Right', 'Fwd_Right'): WANT[f'{w}_{g}_{d}'] = f'{A}/{w}/{g}/MF_{w}_{g}_{d}'
WANT.update({'Rifle_Idle': f'{A}/Rifle/MF_Rifle_Idle_ADS', 'Pistol_Idle': f'{A}/Pistol/MF_Pistol_Idle_ADS', 'Unarmed_Idle': f'{A}/Unarmed/MM_Idle', 'Rifle_CC': f'{A}/Rifle/AIM/MM_Rifle_Idle_ADS_AO_CC', 'Rifle_CU': f'{A}/Rifle/AIM/MM_Rifle_Idle_ADS_AO_CU', 'Rifle_CD': f'{A}/Rifle/AIM/MM_Rifle_Idle_ADS_AO_CD',
    **{f'{w}_{n}': f'{A}/{w}/MM_{w}_{n}' for w in ('Rifle', 'Pistol') for n in ('Reload', 'Equip', 'Fire')},
    **{f'Hit_{n}': f'{A}/Rifle/HitReact/MM_HitReact_{n}' for n in ('Back_Med_01', 'Front_Hvy_01', 'Front_Lgt_01', 'Front_Lgt_02', 'Front_Lgt_03', 'Front_Lgt_04', 'Front_Med_01', 'Front_Med_02')},
    **{f'Crouch_{n}': f'{M}/MM_Unarmed_Crouch_{n}' for n in ('Idle', 'Entry', 'Exit', 'Walk_Fwd', 'Walk_Bwd', 'Walk_Left', 'Walk_Right')}, 'Vault': f'{M}/VaultOver'})

def main():
    X, S = unreal.AnimPoseExtensions, unreal.AnimPoseSpaces; o = unreal.AnimPoseEvaluationOptions()
    for k, v in (('evaluation_type', unreal.AnimDataEvalType.RAW), ('should_retarget', False), ('extract_root_motion', False), ('incorporate_root_motion_into_pose', True)):
        try: o.set_editor_property(k, v)
        except Exception as e: say(f'option {k}: {str(e)[:120]}')
    out = {'bones': BONES, 'ref': {}, 'clips': {}}
    def row(t): p, q = t.translation, t.rotation; return [round(v, 5) for v in (p.x, p.y, p.z, q.x, q.y, q.z, q.w)]
    for name, path in WANT.items():
        a = unreal.EditorAssetLibrary.load_asset(path)
        if not a: say(f'no {name}  {path}'); continue
        dur = a.get_play_length(); n = max(2, int(round(dur * 30)) + 1); frames = []; have = None; kind = str(a.get_editor_property('additive_anim_type')) if hasattr(a, 'get_editor_property') else ''
        for i in range(n):
            pose = X.get_anim_pose_at_time(a, min(dur, i * dur / (n - 1)), o)
            if have is None:
                names = {str(b) for b in X.get_bone_names(pose)}; have = [b for b in BONES if b in names]
                if not out['ref']: out['ref'] = {b: row(X.get_ref_bone_pose(pose, b, S.WORLD)) for b in have}
            frames.append([row(X.get_bone_pose(pose, b, S.WORLD)) if b in have else None for b in BONES])
        out['clips'][name] = {'dur': dur, 'frames': frames, 'additive': kind, 'root': bool(a.get_editor_property('enable_root_motion'))}; say(f'{name}  {dur:.3f} s  {n} pictures  {len(have)} bones  {kind}')
    json.dump(out, open(os.path.join(OUT, 'raw.json'), 'w')); say('DONE')
try: main()
except Exception: say(traceback.format_exc())
unreal.SystemLibrary.quit_editor()
