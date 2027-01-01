"""Import the Hearth residents in UE 5.9. Use -RefitResidents for edited FBXs."""
import runpy
import sys
from pathlib import Path

import unreal as u

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
from dale import ROOT, editor
from footing import custom, sample
from moonfall_materials import graph, node, props, save
from rowan_materials import weave


SOURCE = ROOT / 'ArtSource/Hearth/Residents'
DEST = '/Game/Dale/Residents'
ROWAN = '/Game/Dale/Rowan/'
# Private copy of the import helpers. Leave the Rowan importer's paths alone.
knight = runpy.run_path(str(ROOT / 'Tools/knight.py'))
knight['import_file'].__globals__['DEST'] = DEST
existing = knight['existing']


def face_maps(part):
    if part == 'TravelerFace':
        return [u.load_asset('/Game/Dale/Traveler/'+name) for name in ('BaseColor', 'Surface', 'NormalMap')]
    mode = u.TextureCompressionSettings
    textures = []
    for suffix, compression in [('Color', mode.TC_BC7), ('Surface', mode.TC_MASKS),
                                ('Normal', mode.TC_NORMALMAP)]:
        file = SOURCE / (part+suffix+'.jpg')
        tex = existing(file.stem)
        if not tex:
            tex = knight['import_file'](file, u.Texture2D)
            tex.set_editor_properties(dict(compression_settings=compression,
                srgb=suffix == 'Color', virtual_texture_streaming=False,
                flip_green_channel=suffix == 'Normal'))
            knight['save'](tex)
        textures.append(tex)
    return textures


def atlas(mat, textures):
    uv = node(mat, 'TextureCoordinate', -1950, -440)
    return [sample(mat, tex, uv, -1630, -820+345*i, i == 2) for i, tex in enumerate(textures)]


def portrait(mat, part):
    base, surface, detail = atlas(mat, face_maps(part))
    # EllisFace retains only the brim and crown of the straw hat.
    straw = part == 'EllisFace'
    color = custom(mat, 'Sun and weather', """
float light = dot(Dye.rgb,float3(.27,.65,.08));
return lerp(Dye.rgb,light.xxx,.14)*float3(.92,.96,.99);
""", dict(Dye=base), -560, -645)
    rough = custom(mat, 'Dry fibres' if straw else 'Skin and stubble',
                   'return .76+.21*Map.g;' if straw else 'return clamp(.26+.53*Map.g,.57,.86);',
                   dict(Map=surface), -560, -225, True)
    normal = custom(mat, 'Surface grain', 'return normalize(float3(N.xy*.91,N.z));',
                    dict(N=detail), -560, 80)
    return {props.MP_BASE_COLOR: color, props.MP_ROUGHNESS: rough, props.MP_NORMAL: normal,
            props.MP_SPECULAR: node(mat, 'Constant', -530, -400, r=.15 if straw else .24)}


def coat(mat, part):
    base, surface, folds = atlas(mat, [u.load_asset(ROWAN+'Tunic'+s) for s in ('Color', 'Surface', 'Normal')])
    yarn, grain, uv = weave(mat, False)
    hide = sample(mat, u.load_asset('/Game/Dale/Coachwork/brown_leather_nor_dx_2k'), uv, -1610, 930, True)
    # Separate the green cape, linen and jerkin on the original tunic atlas.
    # Daylight tints stay in linear space. Preserve bare hands and the buckle.
    masks = custom(mat, 'Cape, sleeve, leather', """
float3 c = sqrt(saturate(Dye.rgb));
float ratio = c.g/max(c.r,.015);
float metal = smoothstep(.12,.87,Map.b);
float hands = smoothstep(.54,.72,c.r)*(1.-smoothstep(.62,.76,ratio));
float cloth = smoothstep(.52,.72,ratio)*smoothstep(.81,.94,Map.g);
float sleeve = smoothstep(.34,.58,c.r);
return float3(cloth*(1.-sleeve),cloth*sleeve,1.-cloth)*(1.-hands)*(1.-metal);
""", dict(Dye=base, Map=surface), -1140, -530)
    colors = ((.051,.105,.165), (.395,.249,.092), (.163,.071,.024)) if part == 'EllisCoat' else (
             (.122,.022,.031), (.096,.085,.078), (.049,.038,.033))
    cape, sleeve, leather = [node(mat, 'VectorParameter', -1130, -1360+i*219,
        parameter_name=name, default_value=u.LinearColor(*rgb, 1))
        for i, (name, rgb) in enumerate(zip(('Cape', 'Sleeve', 'Jerkin'), colors))]
    color = custom(mat, 'Dyed wool and hide', """
float light = dot(Dye.rgb,float3(.26,.64,.10));
float mottling = clamp(2.2*(Scan.r-.21),-.25,.28);
float wool = 1.+.16*Yarn.z+.46*mottling;
float3 mantle = Cape.rgb*clamp(light/.056,.24,2.25)*wool;
float3 linen = Sleeve.rgb*clamp(light/.37,.32,1.7)*wool;
float3 vest = Leather.rgb*clamp(light/.061,.17,3.8)*(1.+mottling);
float3 original = lerp(Dye.rgb,light.xxx,.12);
return mantle*Area.r+linen*Area.g+vest*Area.b+original*saturate(1.-Area.r-Area.g-Area.b);
""", dict(Dye=base, Area=masks, Cape=cape, Sleeve=sleeve, Leather=leather,
          Scan=grain, Yarn=yarn), -590, -860)
    rough = custom(mat, 'Worn fittings and cloth', """
float hide = .28+.50*Map.g+.28*(Scan.g-.66);
float wool = .63+.27*Map.g-.042*Yarn.z;
float r = lerp(lerp(.30+.46*Map.g,hide,Area.b),wool,Area.r+Area.g);
return clamp(lerp(r,.31+.30*Map.g,smoothstep(.12,.87,Map.b)),.32,.97);
""", dict(Area=masks, Map=surface, Scan=grain, Yarn=yarn), -590, -150, True)
    normal = custom(mat, 'Twill and creases', """
float2 detail = .29*Yarn.xy*(Area.r+Area.g) + .57*Hide.xy*Area.b;
return normalize(float3(1.18*Folds.xy+detail*Folds.z,Folds.z));
""", dict(Folds=folds, Hide=hide, Yarn=yarn, Area=masks), -590, 230)
    metal = custom(mat, 'Old buckle', 'return .94*smoothstep(.12,.87,Map.b);',
                   dict(Map=surface), -590, -470, True)
    return {props.MP_BASE_COLOR: color, props.MP_METALLIC: metal, props.MP_NORMAL: normal,
            props.MP_ROUGHNESS: rough, props.MP_SPECULAR: node(mat, 'Constant', -520, -310, r=.29)}


def habit(mat, part):
    # Abel's UV unit is one metre. Retain the shepherd's twill at the same
    # thread spacing, with broader patches of worn, lighter wool.
    yarn, grain, uv = weave(mat, True)
    tile = next(pin for pin in graph.get_inputs_for_material_expression(mat, yarn)
                if isinstance(pin, u.MaterialExpressionTextureCoordinate))
    tile.set_editor_properties(dict(u_tiling=268., v_tiling=288.))
    uv.set_editor_properties(dict(u_tiling=2.5, v_tiling=2.5))
    rgb = (.055,.031,.018) if part == 'Cowl' else (.029,.016,.009)
    tint = node(mat, 'VectorParameter', -990, -560, parameter_name='Wool dye',
                default_value=u.LinearColor(*rgb, 1))
    color = custom(mat, 'Weathered wool', """
float mottling = clamp(2.45*(Grain.r-.21),-.25,.31);
float wear = .18*smoothstep(.52,.83,Grain.b);
return Tint.rgb*(1.+mottling+wear+.19*Yarn.z);
""", dict(Tint=tint, Grain=grain, Yarn=yarn), -525, -475)
    rough = custom(mat, 'Nap', 'return saturate(.91-.036*Yarn.z+.14*(Grain.g-.66));',
                   dict(Yarn=yarn, Grain=grain), -525, -105, True)
    normal = custom(mat, 'Threads', 'return normalize(float3(.35*Yarn.xy,1.));',
                    dict(Yarn=yarn), -525, 186)
    return {props.MP_BASE_COLOR: color, props.MP_ROUGHNESS: rough, props.MP_NORMAL: normal,
            props.MP_SPECULAR: node(mat, 'Constant', -525, -252, r=.16)}


def material(part):
    if part == 'Brass':
        return u.load_asset('/Game/Dale/Knight/M_Brass')
    if part in ('Worsted', 'Face', 'Eyes', 'Tear', 'Mouth', 'Ivory', 'Tunic'):
        return u.load_asset(ROWAN+'M_Rowan'+part)
    build = {'EllisFace': portrait, 'BramFace': portrait, 'TravelerFace': portrait,
             'EllisCoat': coat, 'BramCoat': coat, 'Habit': habit, 'Cowl': habit}[part]
    name = 'M_'+part
    mat = existing(name)
    if not mat:
        mat = knight['tools'].create_asset(name, DEST, u.Material, u.MaterialFactoryNew())
        graph.set_base_material_usage(mat, u.MaterialUsage.MATUSAGE_SKELETAL_MESH, True)
        if part in ('Habit', 'Cowl'):
            graph.set_base_material_usage(mat, u.MaterialUsage.MATUSAGE_MORPH_TARGETS, True)
        mat.set_editor_property('two_sided', part not in ('TravelerFace', 'BramFace'))
        save(mat, build(mat, part))
    return mat


def add_lod(mesh, source, refit):
    path = source.with_stem(source.stem+'_LOD1')
    if not path.is_file():
        return
    system = u.get_editor_subsystem(u.SkeletalMeshEditorSubsystem)
    if u.SkeletalMeshEditorSubsystem.get_lod_count(mesh) > 1 and not refit:
        return
    original = system.get_num_verts(mesh, 0)
    if u.SkeletalMeshEditorSubsystem.import_lod(mesh, 1, str(path)) != 1:
        raise RuntimeError('Failed to import '+str(path))
    if hasattr(system, 'set_lod_properties'):
        system.set_lod_properties(mesh, 1, {'ScreenSize': '(Default=0.14)'})
    if u.SkeletalMeshEditorSubsystem.get_lod_count(mesh) < 2 or system.get_num_verts(mesh, 0) != original:
        raise RuntimeError('Unexpected LOD change on '+mesh.get_name())
    u.log(f'Residents {path.stem}: {original} -> {system.get_num_verts(mesh, 1)} vertices')


def resident(person, tracks, refit):
    name = 'SK_'+person
    source = SOURCE / (name+'.fbx')
    mesh = existing(name)
    if not mesh or refit:
        options = knight['fbx_options'](True)
        options.skeleton = existing(name+'_Skeleton')
        options.skeletal_mesh_import_data.set_editor_property('import_morph_targets', person == 'Abel')
        options.skeletal_mesh_import_data.reorder_material_to_fbx_order = True
        options.reset_to_fbx_on_material_conflict = True
        mesh = knight['import_file'](source, u.SkeletalMesh, options, replace=refit)
    skeleton = mesh.get_editor_property('skeleton')
    if not skeleton or skeleton.get_path_name().split('.')[0] != DEST+'/'+name+'_Skeleton':
        raise RuntimeError('Expected an independent skeleton for '+name)
    body = u.SkeletalMeshComponent()
    body.set_skeletal_mesh_asset(mesh)
    bones = {str(body.get_bone_name(i)).casefold() for i in range(body.get_num_bones())}
    if bones != tracks:
        raise RuntimeError(f'{name} does not match the Rowan actions: {bones ^ tracks}')
    slots = [s.copy() for s in mesh.get_editor_property('materials')]
    parts = [str(s.material_slot_name).split('.')[0].split('_')[0] for s in slots]
    u.log(f'Residents {name}: {len(bones)} bones, slots {parts}')
    if not slots:
        raise RuntimeError('No material slots for '+name)
    for slot, part in zip(slots, parts):
        finish = material(part)
        if not finish:
            raise RuntimeError('Missing material for '+part)
        slot.set_editor_property('material_interface', finish)
    mesh.set_editor_property('materials', slots)
    knight['save'](skeleton)
    knight['save'](mesh)
    add_lod(mesh, source, refit)
    knight['save'](mesh)


def build():
    u.SystemLibrary.execute_console_command(editor.get_editor_world(), 'Interchange.FeatureFlags.Import.FBX 0')
    with (ROOT/'Content/Forest/Rowan.bin').open('rb') as stream:
        if stream.read(4) != b'ROW1' or int.from_bytes(stream.read(4), 'little') != 28:
            raise RuntimeError('Expected the 28-track Rowan actions')
        tracks = {stream.read(32).rstrip(b'\x00').decode('ascii').casefold() for _ in range(28)}
    ellis_only = globals().get('ELLIS_ONLY', False)
    refit = ellis_only or '-RefitResidents' in u.SystemLibrary.get_command_line()
    for person in (('Ellis',) if ellis_only else ('Ellis', 'Bram', 'Abel')):
        resident(person, tracks, refit)
    u.log('Hearth resident import complete')


build()
