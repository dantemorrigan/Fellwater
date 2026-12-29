"""Import just SK_Gauntlet using the legacy UE FBX factory, leaving SK_Reach intact."""
from pathlib import Path
import runpy

import unreal as u


knight = runpy.run_path(str(Path(__file__).with_name('knight.py')))
existing = knight['existing']
save = knight['save']
source = knight['SOURCE'] / 'SK_Gauntlet.fbx'
digits = ('Index', 'Middle', 'Ring', 'Little', 'Thumb')
finishes = {'Seam', 'Hide', 'Charcoal', 'Oxide', 'Brass'}


def check_hand(mesh):
    component = u.SkeletalMeshComponent()
    component.set_skeletal_mesh_asset(mesh)
    bones = [str(component.get_bone_name(i)) for i in range(component.get_num_bones())]
    morphs = list(mesh.get_all_morph_target_names())
    bounds = mesh.get_imported_bounds()
    half = bounds.box_extent
    size = tuple(round(2 * side, 2) for side in (half.x, half.y, half.z))
    u.log(f'GAUNTLET size {size} cm, centre {bounds.origin}')
    u.log(f'GAUNTLET {len(bones)} bones {bones}, morph targets {morphs}')

    if not 8 < max(size) < 45 or min(size) < 2:
        raise RuntimeError('Check glove scale in centimetres before saving')
    if mesh.get_editor_property('physics_asset'):
        raise RuntimeError('The gauntlet should not have a physics asset')
    if set(morphs) != {'PalmCup', 'ThumbFold', 'GripPalm', 'GripSlant'}:
        raise RuntimeError(f'Check corrective shapes in the FBX export: {morphs}')
    if 'Palm' not in bones:
        raise RuntimeError('Missing Palm bone')
    for digit in digits:
        parent = 'Palm'
        suffixes = ('1', '2', '3') if digit == 'Thumb' else ('Meta', '1', '2', '3')
        for suffix in suffixes:
            joint = digit + suffix
            if joint not in bones or str(component.get_parent_bone(joint)) != parent:
                raise RuntimeError(f'Expected {joint} under {parent}')
            parent = joint


def bind_finishes(mesh):
    # Detach slots before writing the array back, as in knight.py.
    slots = [slot.copy() for slot in mesh.get_editor_property('materials')]
    labels = [str(slot.material_slot_name).split('.')[0].split('_')[0] for slot in slots]
    u.log(f'GAUNTLET slots {labels}')
    if len(slots) != len(finishes) or set(labels) != finishes:
        raise RuntimeError(f'Unexpected gauntlet slots {labels}')
    materials = [existing('M_' + label) for label in labels]
    if not all(materials):
        raise RuntimeError('Import the knight materials before the gauntlet')
    for slot, material in zip(slots, materials):
        slot.set_editor_property('material_interface', material)
    mesh.set_editor_property('materials', slots)
    if [slot.material_interface for slot in mesh.get_editor_property('materials')] != materials:
        raise RuntimeError('Gauntlet material assignment failed')

    graph = u.MaterialEditingLibrary
    for material in materials:
        changed = False
        for usage in (u.MaterialUsage.MATUSAGE_SKELETAL_MESH, u.MaterialUsage.MATUSAGE_MORPH_TARGETS):
            if not graph.has_material_usage(material, usage):
                graph.set_base_material_usage(material, usage, True)
                changed = True
        if changed:
            save(material)


def import_hand():
    if not source.is_file():
        raise FileNotFoundError(source)
    previous = existing(source.stem)
    skeleton = existing(source.stem + '_Skeleton')
    if previous and (not skeleton or previous.get_editor_property('skeleton') != skeleton):
        raise RuntimeError('Refusing to reimport the gauntlet against a shared skeleton')
    options = knight['fbx_options'](True)
    options.skeleton = skeleton
    options.skeletal_mesh_import_data.set_editor_property('import_morph_targets', True)
    options.reset_to_fbx_on_material_conflict = True
    mesh = knight['import_file'](source, u.SkeletalMesh, options, replace=bool(previous))
    rig = mesh.get_editor_property('skeleton')
    if not rig or rig.get_name() != source.stem + '_Skeleton' or (skeleton and rig != skeleton):
        raise RuntimeError('Expected a dedicated SK_Gauntlet_Skeleton')
    check_hand(mesh)
    bind_finishes(mesh)
    u.SkeletalMeshEditorSubsystem.set_allow_cpu_access(mesh, True)
    save(rig)
    save(mesh)
    u.log(f'GAUNTLET IMPORT COMPLETE {mesh.get_path_name()} CPU access enabled')


if __name__ == '__main__':
    import_hand()
