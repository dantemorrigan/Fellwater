"""Import Hollow with UE 5.9's legacy FBX factory. Preserve existing assets."""
from pathlib import Path
import json
import runpy
import unreal as u

root = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
source = root / 'ArtSource/Hollow/Unreal'
folder = '/Game/Dale/Hollow'
clips = json.loads((source / 'Clips.json').read_text(encoding='utf-8'))
knight = runpy.run_path(str(root / 'Tools/knight.py'))
import_file = knight['import_file']
existing = knight['existing']
save = knight['save']
graph = u.MaterialEditingLibrary


def destination(subfolder=''):
    import_file.__globals__['DEST'] = folder + subfolder


def surface(label):
    name = 'M_Hollow_' + label
    mat = existing(name)
    if mat:
        return mat
    textures = {}
    for slot, kind in [('BaseColor', 'COLOR'), ('Normal', 'NORMAL'), ('Roughness', 'MASKS')]:
        path = source / f'T_Hollow_{label}_{slot}.png'
        textures[slot] = knight['texture'](path, kind)
    mat = u.AssetToolsHelpers.get_asset_tools().create_asset(name, folder + '/Materials',
                                                            u.Material, u.MaterialFactoryNew())
    graph.set_base_material_usage(mat, u.MaterialUsage.MATUSAGE_SKELETAL_MESH, True)
    for index, (slot, prop, channel, output) in enumerate([
        ('BaseColor', u.MaterialProperty.MP_BASE_COLOR, 'COLOR', ''),
        ('Normal', u.MaterialProperty.MP_NORMAL, 'NORMAL', ''),
        ('Roughness', u.MaterialProperty.MP_ROUGHNESS, 'MASKS', 'R')
    ]):
        tex = textures[slot]
        prefix = 'VIRTUAL_' if tex.get_editor_property('virtual_texture_streaming') else ''
        sample = graph.create_material_expression(mat, u.MaterialExpressionTextureSample, -540, index*310-330)
        sample.texture = tex
        sample.sampler_type = getattr(u.MaterialSamplerType, 'SAMPLERTYPE_' + prefix + channel)
        if not graph.connect_material_property(sample, output, prop):
            raise RuntimeError(f'{name} failed to connect {slot}')
    strength = graph.create_material_expression(mat, u.MaterialExpressionScalarParameter, -240, 165)
    strength.set_editor_property('parameter_name', 'Specular')
    strength.set_editor_property('default_value', .24)
    graph.connect_material_property(strength, '', u.MaterialProperty.MP_SPECULAR)
    graph.recompile_material(mat)
    return save(mat)


def import_body():
    destination('/Materials')
    hide, face = surface('Skin'), surface('Face')
    destination()
    mesh = existing('SK_Hollow')
    if not mesh:
        opts = knight['fbx_options'](True)
        opts.skeleton = None
        opts.create_physics_asset = True
        mesh = import_file(source / 'SK_Hollow.fbx', u.SkeletalMesh, opts)
    slots = [s.copy() for s in mesh.get_editor_property('materials')]
    for s in slots:
        label = str(s.material_slot_name).split('.')[0].split('_')[0]
        s.set_editor_property('material_interface', {'Sallow': hide, 'Crown': face, 'Abyss': face}[label])
    mesh.set_editor_property('materials', slots)
    skeleton = mesh.get_editor_property('skeleton')
    save(skeleton)
    physics = mesh.get_editor_property('physics_asset')
    if physics:
        save(physics)
    save(mesh)
    comp = u.SkeletalMeshComponent()
    comp.set_skeletal_mesh_asset(mesh)
    u.log(f'HOLLOW body {comp.get_num_bones()} bones, {len(slots)} slots, physics {physics}')
    if comp.get_num_bones() != 28 or len(slots) != 3:
        raise RuntimeError('Unexpected Hollow rig or material layout')
    return skeleton


def animation_options(skeleton):
    opt = u.FbxImportUI()
    opt.automated_import_should_detect_type = False
    opt.original_import_type = u.FBXImportType.FBXIT_ANIMATION
    opt.mesh_type_to_import = u.FBXImportType.FBXIT_ANIMATION
    opt.import_mesh = opt.import_materials = opt.import_textures = False
    opt.import_animations = True
    opt.skeleton = skeleton
    data = opt.anim_sequence_import_data
    for field, value in dict(convert_scene=True, convert_scene_unit=True, force_front_x_axis=False,
                             use_default_sample_rate=False, custom_sample_rate=60,
                             import_bone_tracks=True, snap_to_closest_frame_boundary=True).items():
        data.set_editor_property(field, value)
    return opt


def build():
    skeleton = import_body()
    destination('/Animations')
    for name, clip in clips.items():
        seq = existing(name)
        if not seq:
            seq = import_file(source / (name + '.fbx'), u.AnimSequence, animation_options(skeleton))
        if not u.AnimationLibrary.get_animation_sync_markers(seq):
            u.AnimationLibrary.add_animation_notify_track(seq, 'Timing')
            for label, frame in clip['markers'].items():
                u.AnimationLibrary.add_animation_sync_marker(seq, label, frame / 60., 'Timing')
        save(seq)
        u.log(f'HOLLOW imported {name} {seq.get_play_length():.4f}s')
    save(skeleton)
    u.log('HOLLOW IMPORT COMPLETE')


def import_offer():
    """Keep the encounter hand on the shared 28-bone animation skeleton."""
    world = u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
    u.SystemLibrary.execute_console_command(world, 'Interchange.FeatureFlags.Import.FBX 0')
    destination()
    original = existing('SK_Hollow')
    skeleton = original.get_editor_property('skeleton')
    options = knight['fbx_options'](True)
    options.skeleton = skeleton
    mesh = existing('SK_HollowOffer')
    if not mesh:
        mesh = import_file(source / 'SK_HollowOffer.fbx', u.SkeletalMesh, options)

    def joint_names(asset):
        component = u.SkeletalMeshComponent()
        component.set_skeletal_mesh_asset(asset)
        return [str(component.get_bone_name(i)) for i in range(component.get_num_bones())]

    joints = joint_names(mesh)
    if mesh.get_editor_property('skeleton') != skeleton or len(joints) != 28 or joints != joint_names(original):
        raise RuntimeError('Incompatible forest hand skeleton')
    materials = {str(s.material_slot_name): s.material_interface for s in original.get_editor_property('materials')}
    slots = [s.copy() for s in mesh.get_editor_property('materials')]
    if len(slots) != 3:
        raise RuntimeError('Unexpected forest hand material layout')
    for slot in slots:
        slot.set_editor_property('material_interface', materials[str(slot.material_slot_name)])
    mesh.set_editor_property('materials', slots)
    save(mesh)
    u.log(f'HOLLOW OFFER SAVED {len(joints)} matching bones, {len(slots)} materials')


if __name__ == '__main__':
    if '-ForestHand' in u.SystemLibrary.get_command_line():
        import_offer()
    else:
        build()
