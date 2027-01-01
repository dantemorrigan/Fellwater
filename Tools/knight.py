"""Import the knight, longsword and optional foley in Unreal Editor 5.9.

Use the legacy FBX importer (Interchange.FeatureFlags.Import.FBX=False).
Use -SwordAudioOnly to reimport just the edited combat waves.
Use -RebuildSword to replace the sword mesh, grain map and sword-only finishes.
Use -ArmingCoatOnly to reimport the fitted lining on the existing harness skeleton.
Otherwise existing packages are kept unless -RebuildPlate is used for the two armour graphs.
"""
from pathlib import Path
import runpy

import unreal as u


SOURCE = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())) / 'ArtSource/Knight'
DEST = '/Game/Dale/Knight'
assets = u.EditorAssetLibrary
tools = u.AssetToolsHelpers.get_asset_tools()
graph = u.MaterialEditingLibrary
REBUILD_PLATE = '-RebuildPlate' in u.SystemLibrary.get_command_line()
REBUILD_SWORD = '-RebuildSword' in u.SystemLibrary.get_command_line()
BLADE = ('Edge', 'Steel', 'Fuller')

# UV0 repeats every 32 cm. Tints multiply the linear albedo of the source maps.
#              surface    tint                roughness min, max    normal XY
FINISHES = {
    'Edge':   ('Steel',   (2.10, 2.13, 2.15), .110, .270, .33),
    'Steel':  ('Steel',   (1.82, 1.85, 1.89), .155, .405, .55),
    'Fuller': ('Steel',   (1.16, 1.20, 1.27), .200, .530, .71),
    'Iron':   ('Steel',   (1.12, 1.15, 1.17), .180, .440, .67),
    'Brass':  ('Steel',   (2.36, 1.50,  .56), .195, .535, .90),
    'Oxide':  ('Steel',   ( .24,  .32,  .47), .200, .510, .72),
    'Charcoal': ('Steel', ( .17,  .18,  .195), .056, .399, .82),
    'Hide':   ('Leather', ( .83,  .61,  .68), .200, .710, .75),
    'Cord':   ('Leather', ( .965, .67,  .59), .255, .640, .63),
    'Seam':   ('Leather', (2.25, 2.95, 3.22), .315, .790, .86),
}


def existing(name):
    path = f'{DEST}/{name}'
    return assets.load_asset(path) if assets.does_asset_exist(path) else None


def save(obj):
    if not assets.save_loaded_asset(obj, False):
        raise RuntimeError(f'Could not save {obj.get_path_name()}')
    return obj


def import_file(file, kind, options=None, replace=False):
    task = u.AssetImportTask()
    task.filename = str(file)
    task.destination_path = DEST
    task.destination_name = file.stem
    task.automated = True
    task.replace_existing = replace
    task.save = False
    if options:
        task.factory = u.FbxFactory()
        task.options = options
    tools.import_asset_tasks([task])
    for obj in task.get_objects():
        if isinstance(obj, kind) and obj.get_name() == file.stem:
            return obj
    raise RuntimeError(f'Expected {file.stem} from {file}, received {task.imported_object_paths}')


def texture(file, channel, replace=False):
    tex = existing(file.stem)
    if not tex or replace:
        tex = import_file(file, u.Texture2D, replace=replace)
        compression = u.TextureCompressionSettings
        setting = {'COLOR': compression.TC_DEFAULT, 'NORMAL': compression.TC_NORMALMAP,
                   'MASKS': compression.TC_MASKS}[channel]
        tex.set_editor_property('compression_settings', setting)
        tex.set_editor_property('srgb', channel == 'COLOR')
        if channel == 'NORMAL':
            # The harness came from glTF. Both surface sets already use DirectX.
            tex.set_editor_property('flip_green_channel', file.stem == 'Harness_0')
        save(tex)
    u.log(f'KNIGHT {tex.get_name()} {channel} {tex.blueprint_get_size_x()}x{tex.blueprint_get_size_y()}')
    return tex


def material(part, maps, scratches=None, film=None):
    name = ('M_Blade' if film else 'M_') + part
    mat = existing(name)
    rebuild = (REBUILD_PLATE and part in ('Harness', 'Charcoal')) or (
        REBUILD_SWORD and part in (*BLADE, 'Iron', 'Cord'))
    if mat and not rebuild:
        return mat
    if mat:
        graph.delete_all_material_expressions(mat)
    else:
        mat = tools.create_asset(name, DEST, u.Material, u.MaterialFactoryNew())

    def node(kind, x, y, **fields):
        expr = graph.create_material_expression(mat, getattr(u, 'MaterialExpression' + kind), x, y)
        for key, value in fields.items():
            expr.set_editor_property(key, value)
        return expr

    def link(src, dst, pin, output=''):
        if not graph.connect_material_expressions(src, output, dst, pin):
            raise RuntimeError(f'{name} cannot connect {dst.get_name()} input {pin}')

    def finish(src, prop, output=''):
        if not graph.connect_material_property(src, output, prop):
            raise RuntimeError(f'{name} cannot connect {prop}')

    def sample(channel, y, tex=None, x=-1050):
        tex = tex or maps[channel]
        prefix = 'VIRTUAL_' if tex.get_editor_property('virtual_texture_streaming') else ''
        sampler = getattr(u.MaterialSamplerType, 'SAMPLERTYPE_' + prefix + channel)
        return node('TextureSample', x, y, texture=tex, sampler_type=sampler)

    def scale(src, label, rgb, y):
        factor = node('VectorParameter', -760, y + 130, parameter_name=label,
                      default_value=u.LinearColor(*rgb, 1))
        product = node('Multiply', -505, y)
        link(src, product, 'A')
        link(factor, product, 'B')
        return product

    prop = u.MaterialProperty
    color, masks, normal = sample('COLOR', -490), sample('MASKS', -90), sample('NORMAL', 305)
    plate = None
    if part in BLADE:
        # UV1 runs from heel to point. Only a little of the enhanced grain is
        # needed over the original steel to keep the grind from looking striped.
        grain = sample('COLOR', -900, maps['GRAIN'])
        link(node('TextureCoordinate', -1310, -900, coordinate_index=1), grain, 'Coordinates')
        blend = node('LinearInterpolate', -750, -700)
        link(color, blend, 'A')
        link(grain, blend, 'B')
        link(node('ScalarParameter', -1050, -620, parameter_name='Fine polish',
                  default_value=.125), blend, 'Alpha')
        color = blend
    if part in ('Brass', 'Oxide', 'Charcoal', 'Harness'):
        graph.set_base_material_usage(mat, u.MaterialUsage.MATUSAGE_SKELETAL_MESH, True)
    if part == 'Harness':
        # Keep leather and cloth matte while burnishing the plate. The original
        # metallic channel separates the pale tabard from the surrounding steel.
        plate = node('SmoothStep', -745, -45, const_min=.15, const_max=.85)
        link(masks, plate, 'Value', 'B')
        finish(plate, prop.MP_METALLIC)
        dye = node('LinearInterpolate', -490, -425)
        for pin, label, tint, y in [('A', 'Black cloth', (.032, .035, .040), -625),
                                    ('B', 'Anthracite', (.37, .40, .435), -395)]:
            link(node('VectorParameter', -775, y, parameter_name=label,
                      default_value=u.LinearColor(*tint, 1)), dye, pin)
        link(plate, dye, 'Alpha')
        dyed = node('Multiply', -245, -380)
        link(color, dyed, 'A')
        link(dye, dyed, 'B')
        color = dyed
        polish = node('LinearInterpolate', -685, 145, const_a=.142, const_b=.344)
        link(masks, polish, 'Alpha', 'G')
        rough = node('LinearInterpolate', -365, 80)
        link(masks, rough, 'A', 'G')
        link(polish, rough, 'B')
        link(plate, rough, 'Alpha')
        relief = .72
    else:
        surface, tint, low, high, relief = FINISHES[part]
        color = scale(color, 'Tint', tint, -490)
        rough = node('LinearInterpolate', -455, -30, const_a=low, const_b=high)
        link(masks, rough, 'Alpha', 'R')
        finish(node('Constant', -450, -150, r=float(surface == 'Steel')), prop.MP_METALLIC)
    detail = scale(normal, 'Normal scale', (relief, relief, 1.), 305)
    normal = node('Normalize', -275, 305)
    link(detail, normal, '')

    if scratches:
        # The body uses an atlas. The vambraces and finger plates use a 32 cm tile.
        tiling = 7.25 if plate else (.78 if part in BLADE else 1.13)
        coord = node('TextureCoordinate', -1090, 790, u_tiling=tiling, v_tiling=tiling)
        wear = sample('MASKS', 715, scratches, -835)
        link(coord, wear, 'Coordinates')
        if plate:
            exposed = node('Multiply', -495, 725)
            link(wear, exposed, 'A', 'R')
            link(plate, exposed, 'B')
            wear = exposed

        def scuff(base, label, strength, y):
            amount = node('ScalarParameter', -120, y + 125, parameter_name=label,
                          default_value=strength)
            marks = node('Multiply', 110, y + 100)
            link(wear, marks, 'A', '' if plate else 'R')
            link(amount, marks, 'B')
            result = node('Add', 330, y)
            link(base, result, 'A')
            link(marks, result, 'B')
            return result

        color = scuff(color, 'Exposed steel', .075 if part in BLADE else .155, -420)
        rough = scuff(rough, 'Scratch roughness', .16 if part in BLADE else .245, 10)
    finish(rough, prop.MP_ROUGHNESS)
    finish(color, prop.MP_BASE_COLOR)
    finish(normal, prop.MP_NORMAL)
    if film:
        return film(part, mat)
    if scratches:
        graph.layout_material_expressions(mat)
    graph.recompile_material(mat)
    return save(mat)


def fbx_options(skeletal):
    opt = u.FbxImportUI()
    opt.automated_import_should_detect_type = False
    opt.mesh_type_to_import = (u.FBXImportType.FBXIT_SKELETAL_MESH if skeletal
                               else u.FBXImportType.FBXIT_STATIC_MESH)
    opt.import_as_skeletal = skeletal
    if skeletal:
        opt.skeleton = existing('SK_Harness_Skeleton')
    opt.import_mesh = True
    opt.import_animations = opt.import_materials = opt.import_textures = False
    opt.create_physics_asset = False
    opt.override_full_name = True
    data = opt.skeletal_mesh_import_data if skeletal else opt.static_mesh_import_data
    data.convert_scene = data.convert_scene_unit = True
    data.force_front_x_axis = False
    data.import_uniform_scale = 1.
    data.normal_import_method = u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS
    if not skeletal:
        # Bake the parts into their shared file space. Its origin is the grip pivot.
        data.combine_meshes = data.transform_vertex_to_absolute = True
        data.bake_pivot_in_vertex = False
        data.auto_generate_collision = data.generate_lightmap_u_vs = data.build_nanite = False
    return opt


def import_mesh(name, materials):
    skeletal = name in ('SK_Harness', 'SK_ArmingCoat')
    mesh = existing(name)
    replace = (name == 'SM_Longsword' and REBUILD_SWORD) or name == 'SK_ArmingCoat'
    fresh = not mesh or replace
    if fresh:
        kind = u.SkeletalMesh if skeletal else u.StaticMesh
        opt = fbx_options(skeletal)
        if replace and not skeletal:
            opt.reset_to_fbx_on_material_conflict = True
            opt.static_mesh_import_data.reorder_material_to_fbx_order = True
        mesh = import_file(SOURCE / (name + '.fbx'), kind, opt, replace=replace)
        if skeletal and not opt.skeleton:
            save(mesh.get_editor_property('skeleton'))
    slots = mesh.get_editor_property('materials' if skeletal else 'static_materials')
    labels = [str(slot.material_slot_name) for slot in slots]
    u.log(f'KNIGHT {name} slots {labels}')
    if not labels:
        raise RuntimeError(f'{name} has no material slots')
    if name == 'SM_Longsword' and fresh:
        bounds = mesh.get_bounding_box()
        # Python commandlets do not initialise the Static Mesh Editor subsystem.
        channels = mesh.get_num_tex_coords(0)
        u.log(f'KNIGHT {name} UVs={channels} triangles={mesh.get_num_triangles(0)}')
        if channels < 2 or abs(bounds.max.z - 107) > .05 or abs(bounds.min.z + 34.6) > .05:
            raise RuntimeError('Check sword UVs, grip origin and FBX scale before saving')
        if set(labels) != {*BLADE, 'Brass', 'Oxide', 'Iron', 'Hide', 'Cord'}:
            raise RuntimeError(f'Unexpected sword slots: {labels}')
    if skeletal and (fresh or REBUILD_PLATE or any(not slot.material_interface for slot in slots)
                     or '-RebindPlate' in u.SystemLibrary.get_command_line()):
        # Editing the array borrowed from the mesh can clear it during SetMaterials.
        # Submit a detached copy and read it back from the asset before saving.
        assigned = []
        for slot, label in zip(slots, labels):
            copy = slot.copy()
            copy.set_editor_property('material_interface', materials['Harness' if label == 'Gothic' else label])
            assigned.append(copy)
        mesh.set_editor_property('materials', assigned)
        bound = [slot.material_interface for slot in mesh.get_editor_property('materials')]
        if bound != [slot.material_interface for slot in assigned]:
            raise RuntimeError('The plate materials were not assigned')
        save(mesh)
        u.log(f'KNIGHT Plate assigned to {[mat.get_name() for mat in bound]}')
    elif fresh:
        for i, label in enumerate(labels):
            key = label.split('.')[0].split('_')[0]
            mesh.set_material(i, materials[key])
        save(mesh)
    if skeletal:
        rig = u.SkeletalMeshComponent()
        rig.set_skeletal_mesh_asset(mesh)
        bones = [str(rig.get_bone_name(i)) for i in range(rig.get_num_bones())]
        u.log(f'KNIGHT {name} {len(bones)} bones {bones}')
        if hasattr(mesh, 'get_imported_bounds'):
            bounds = mesh.get_imported_bounds()
            u.log(f'KNIGHT {name} cm origin {bounds.origin} half-size {bounds.box_extent}')
    else:
        bounds = mesh.get_bounding_box()
        u.log(f'KNIGHT {name} cm {bounds.min} to {bounds.max}')


def combat_audio(replace=False):
    files = sorted((SOURCE / 'Audio/Combat').glob('*.wav'))
    if not files:
        raise RuntimeError('Run Tools/sword_audio.py before importing combat audio')
    for file in files:
        if not replace and existing(file.stem):
            continue
        sound = import_file(file, u.SoundWave, replace=replace)
        sound.set_editor_property('looping', False)
        # All twelve transients together use less than 1 MB of PCM.
        sound.set_sound_asset_compression_type(u.SoundAssetCompressionType.PCM)
        sound.set_editor_property('loading_behavior', u.SoundWaveLoadingBehavior.FORCE_INLINE)
        save(sound)
        u.log(f'SWORD AUDIO {sound.get_path_name()}')


def build():
    sets = {}
    if not REBUILD_SWORD:
        sets['Harness'] = {'NORMAL': SOURCE / 'Harness_0.jpeg', 'COLOR': SOURCE / 'Harness_Color4K.png',
                           'MASKS': SOURCE / 'Harness_2.jpeg'}
    for surface in ('Steel', 'Leather'):
        sets[surface] = {key: SOURCE / 'Surfaces' / f'{surface}_{suffix}.png'
                         for key, suffix in [('COLOR', 'BaseColor'), ('NORMAL', 'Normal'), ('MASKS', 'Roughness')]}
    maps = {key: {channel: texture(path, channel) for channel, path in files.items()}
            for key, files in sets.items()}
    maps['Steel']['GRAIN'] = texture(SOURCE / 'Surfaces' / 'BladeGrain.png', 'COLOR', REBUILD_SWORD)
    scratches = texture(SOURCE / 'Surfaces' / 'Scratches005.png', 'MASKS')
    materials = {}
    for name, (surface, *_) in FINISHES.items():
        if REBUILD_SWORD and name in ('Charcoal', 'Seam'):
            continue
        wear = scratches if name in (*BLADE, 'Iron', 'Charcoal') else None
        materials[name] = material(name, maps[surface], wear)
        if REBUILD_PLATE and name in ('Brass', 'Oxide'):
            graph.set_base_material_usage(materials[name], u.MaterialUsage.MATUSAGE_SKELETAL_MESH, True)
            save(materials[name])
    if REBUILD_SWORD:
        film = runpy.run_path(str(SOURCE.parents[1] / 'Tools/blade_blood.py'))['finish']
        for part in BLADE:
            material(part, maps['Steel'], scratches, film)
        import_mesh('SM_Longsword', materials)
        u.log('KNIGHT LONGSWORD COMPLETE')
        return
    materials['Harness'] = material('Harness', maps['Harness'], scratches)
    materials['Gothic'] = materials['Harness']
    for name in ('SK_Harness', 'SM_Longsword', 'SM_Grip', 'SM_HelmShadow'):
        import_mesh(name, materials)
    for name in ('Draw', 'Cut', 'Stone'):
        file = SOURCE / 'Audio' / (name + '.wav')
        if file.is_file():
            wave = existing(name) or save(import_file(file, u.SoundWave))
            u.log(f'KNIGHT {wave.get_path_name()} {file.stat().st_size} bytes')
    combat_audio()
    u.log('KNIGHT IMPORT COMPLETE')


if __name__ == '__main__':
    if '-ArmingCoatOnly' in u.SystemLibrary.get_command_line():
        finishes = {slot: existing('M_' + slot) for slot in ('Hide', 'Charcoal')}
        if not all(finishes.values()) or not existing('SK_Harness_Skeleton'):
            raise RuntimeError('Import the knight before the arming coat')
        import_mesh('SK_ArmingCoat', finishes)
    elif '-SwordAudioOnly' in u.SystemLibrary.get_command_line():
        combat_audio(replace=True)
    else:
        build()
