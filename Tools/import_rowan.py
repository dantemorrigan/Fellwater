"""Import the shepherd, his clothes and speech, then create his lane once."""
import runpy
import sys
from pathlib import Path

import unreal as u

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
from dale import ROOT, assets, editor
from rowan_materials import SOURCE, build_materials, knight


def shepherd():
    u.SystemLibrary.execute_console_command(editor.get_editor_world(), 'Interchange.FeatureFlags.Import.FBX 0')
    materials = build_materials()
    mesh = knight['existing']('SK_Rowan')
    refit = '-RefitRowan' in u.SystemLibrary.get_command_line()
    if not mesh or refit:
        options = knight['fbx_options'](True)
        options.skeleton = knight['existing']('SK_Rowan_Skeleton')
        options.skeletal_mesh_import_data.set_editor_property('import_morph_targets', True)
        options.skeletal_mesh_import_data.reorder_material_to_fbx_order = True
        options.reset_to_fbx_on_material_conflict = True
        mesh = knight['import_file'](SOURCE/'SK_Rowan.fbx', u.SkeletalMesh, options, replace=refit)
    slots = [slot.copy() for slot in mesh.get_editor_property('materials')]
    names = [str(slot.material_slot_name).split('.')[0].split('_')[0] for slot in slots]
    u.log(f'Rowan material slots {names}')
    if set(names) != set(materials):
        raise RuntimeError(f'Unexpected Rowan slots: {set(names) ^ set(materials)}')
    for slot, name in zip(slots, names):
        slot.set_editor_property('material_interface', materials[name])
    mesh.set_editor_property('materials', slots)
    body = u.SkeletalMeshComponent()
    body.set_skeletal_mesh_asset(mesh)
    bones = [str(body.get_bone_name(i)) for i in range(body.get_num_bones())]
    u.log(f'Rowan skeleton {bones}')
    data = (ROOT/'Content/Forest/Rowan.bin').read_bytes()
    count = int.from_bytes(data[4:8], 'little')
    for i in range(count):
        name = data[8+32*i:40+32*i].rstrip(b'\x00').decode()
        if name not in bones:
            raise RuntimeError('Missing Rowan bone ' + name)
    knight['save'](mesh.get_editor_property('skeleton'))
    knight['save'](mesh)
    morphs = {name.rsplit('_', 1)[-1] for name in mesh.get_all_morph_target_names()}
    u.log(f'Rowan facial targets {sorted(morphs)}')
    if len(morphs) < 17:
        raise RuntimeError('Incomplete Rowan facial rig')


def speech():
    files = sorted((SOURCE/'Voice').glob('Rowan*.wav'))
    if not files:
        return
    if len(files) != 9:
        raise RuntimeError('Incomplete set of shepherd lines')
    for file in files:
        path = '/Game/Dale/Audio/Dialogue'
        if assets.does_asset_exist(path+'/'+file.stem):
            continue
        task = u.AssetImportTask()
        task.filename = str(file)
        task.destination_path = path
        task.destination_name = file.stem
        task.automated = True
        u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
        wave = next(obj for obj in task.get_objects() if isinstance(obj, u.SoundWave))
        wave.set_sound_asset_compression_type(u.SoundAssetCompressionType.PCM)
        wave.set_editor_properties(dict(looping=False, loading_behavior=u.SoundWaveLoadingBehavior.FORCE_INLINE))
        knight['save'](wave)
        u.log(f"Rowan voice {file.stem} {wave.get_editor_property('duration'):.2f}s")


shepherd()
speech()
if not assets.does_asset_exist('/Game/Lab/NPCRoom'):
    runpy.run_path(str(ROOT / 'Tools/create_npc_room.py'))
u.log('Rowan import complete')
