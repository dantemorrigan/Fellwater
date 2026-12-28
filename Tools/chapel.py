"""Import Chapel.blend exports and place them in the open Moonfall level.

Use the same legacy FBX factory as the knight. Existing packages keep their
edits. Reimport a changed FBX from its Static Mesh editor.
"""
from pathlib import Path

import unreal as u
from knight import fbx_options, save


SOURCE = Path(__file__).resolve().parents[1] / 'ArtSource/Moonfall/Chapel'
DEST = '/Game/Moonfall/Chapel'
TOOLS = u.AssetToolsHelpers.get_asset_tools()
GRAPH = u.MaterialEditingLibrary
LIB = u.EditorAssetLibrary

# Tint, roughness and local scan roots. Moss and chisel marks are on the
# individual stones. The tonality of each course comes from the FBX colours.
ROCK = 'Rock01'
MOSS = 'Surfaces/MossyGround/T_MossyGround'
WOOD = 'Surfaces/BarkEnlarged/T_BarkEnlarged'
FINISHES = {
    'Fellstone': (ROCK, (.74, .78, .87), .78),
    'Dressed': (ROCK, (.83, .88, .99), .70),
    'Shale': (ROCK, (.43, .50, .74), .35),
    'Lime': (ROCK, (.22, .23, .28), .93),
    'Greenstone': (MOSS, (.97, .95, .86), .87),
    'Oak': (WOOD, (.59, .46, .34), .81),
    'Soot': (ROCK, (.044, .034, .025), .91),
}
NAMES = {
    'Portal': 'The outer arch',
    'Nave': 'West hall and lancets',
    'Roof': 'Slate pitches',
    'Hearth': 'The cold hearth',
    'Flags': 'Flagstone pavement',
    'Oak': 'Tie beams and benches',
}


def rock_texture(suffix):
    suffixes = {'_A':'diff_4k','_N':'nor_dx_4k','_R':'rough_2k'}
    name = 'rock_01_' + suffixes[suffix]
    if LIB.does_asset_exist(f'{DEST}/{name}'):
        return LIB.load_asset(f'{DEST}/{name}')
    task = u.AssetImportTask()
    task.filename = str(SOURCE.parent / ROCK / (name+'.jpg'))
    task.destination_path = DEST
    task.automated = True
    task.save = False
    TOOLS.import_asset_tasks([task])
    tex = next(t for t in task.get_objects() if isinstance(t,u.Texture2D))
    if suffix != '_A':
        compression = u.TextureCompressionSettings
        tex.set_editor_property('compression_settings',compression.TC_NORMALMAP if suffix == '_N' else compression.TC_MASKS)
        tex.set_editor_property('srgb',False)
    return save(tex)


def finish_stone(work):
    # The full 4K scan passes through x4plus. The existing Unreal surface
    # tool blends its prediction into the 8K photograph with protected seams.
    for suffix,channel,size in [('_A','diff',4096),('_N','nor_dx',4096),('_R','rough',2048)]:
        tex = rock_texture(suffix)
        scan = work / ('rock_01_'+channel+'_8k.jpg')
        detail = str(work / 'StoneDetail8K.png') if suffix == '_A' else ''
        if not u.DaleEditing.upscale_surface(tex,size,8192,str(scan),detail):
            raise RuntimeError(f'Cannot refine {tex.get_name()}')
        # All six pieces share this one set. Keep the fine pits visible even
        # on the first frame after a direct jump to the porch or nave.
        tex.set_editor_property('never_stream',True)
        save(tex)
        meta = LIB.find_asset_data(DEST+'/'+tex.get_name())
        dim = str(meta.get_tag_value('Dimensions')).replace(' ','')
        if dim != '8192x8192':
            raise RuntimeError(f'{tex.get_name()} stored as {dim}')
        u.log(f'Moonfall surface {tex.get_name()} {dim}')
        u.SystemLibrary.collect_garbage()


def material(key, refresh=False, tile=None):
    name = 'M_Chapel' + key
    if LIB.does_asset_exist(f'{DEST}/{name}'):
        mat = LIB.load_asset(f'{DEST}/{name}')
        if not refresh:
            return mat
        GRAPH.delete_all_material_expressions(mat)
    else:
        mat = TOOLS.create_asset(name, DEST, u.Material, u.MaterialFactoryNew())
    path, tint, roughness = FINISHES[key]
    GRAPH.set_base_material_usage(mat, u.MaterialUsage.MATUSAGE_NANITE, True)

    def node(kind, x, y, **values):
        out = GRAPH.create_material_expression(mat, getattr(u, 'MaterialExpression' + kind), x, y)
        out.set_editor_properties(values)
        return out

    def sample(suffix, sampler, x, y):
        tex = rock_texture(suffix) if path == ROCK else LIB.load_asset('/Game/Megascans/' + path + suffix)
        if tex.get_editor_property('virtual_texture_streaming'):
            sampler = 'VIRTUAL_' + sampler
        result = node('TextureSample', x, y, texture=tex,
                      sampler_type=getattr(u.MaterialSamplerType, 'SAMPLERTYPE_' + sampler))
        if tile:
            uv = node('TextureCoordinate', x-250, y, u_tiling=tile[0], v_tiling=tile[1])
            GRAPH.connect_material_expressions(uv, '', result, 'Coordinates')
        return result

    def product(a, b, x, y):
        result = node('Multiply', x, y)
        GRAPH.connect_material_expressions(a, '', result, 'A')
        GRAPH.connect_material_expressions(b, '', result, 'B')
        return result

    albedo = sample('_A', 'COLOR', -1200, -480)
    color = node('VectorParameter', -1220, -120, parameter_name='Tint',
                 default_value=u.LinearColor(*tint, 1))
    variation = node('VertexColor', -870, -35)
    shaded = product(product(albedo, color, -856, -305), variation, -539, -295)
    wet = node('ScalarParameter', -540, 40, parameter_name='Roughness', default_value=roughness)
    normal = sample('_N', 'NORMAL', -1140, 543)
    if path == ROCK:
        response = node('LinearInterpolate', -243, 93, const_alpha=.48)
        GRAPH.connect_material_expressions(wet, '', response, 'A')
        GRAPH.connect_material_expressions(sample('_R', 'MASKS', -943, 152), 'R', response, 'B')
        wet = response
    if key in ('Fellstone','Dressed','Lime','Greenstone'):
        # Blend two scales of the tangent normal. Weight the small grain
        # separately so the broad chisel marks remain visible from the trail.
        grain = rock_texture('_N')
        small = node('TextureSample', -1140, 916, texture=grain,
                     sampler_type=u.MaterialSamplerType.SAMPLERTYPE_NORMAL)
        coords = node('TextureCoordinate', -1420, 917, u_tiling=4.17, v_tiling=4.17)
        GRAPH.connect_material_expressions(coords,'',small,'Coordinates')
        strength = node('ScalarParameter', -915, 1290, parameter_name='Grain strength', default_value=.47)
        pins = []
        for label in ('Bed','Grain','Amount'):
            pin = u.CustomInput()
            pin.set_editor_property('input_name',label)
            pins.append(pin)
        detail = node('Custom', -471, 675, description='Fractured rock and mineral grain',
                      inputs=pins, output_type=u.CustomMaterialOutputType.CMOT_FLOAT3,
                      code='return normalize(float3(Bed.xy*1.55 + Grain.xy*Amount, max(.19,Bed.z)));')
        for src,pin in [(normal,'Bed'),(small,'Grain'),(strength,'Amount')]:
            if not GRAPH.connect_material_expressions(src,'',detail,pin):
                raise RuntimeError('Cannot wire '+pin)
        normal = detail
    prop = u.MaterialProperty
    GRAPH.connect_material_property(shaded, '', prop.MP_BASE_COLOR)
    GRAPH.connect_material_property(wet, '', prop.MP_ROUGHNESS)
    GRAPH.connect_material_property(normal, '', prop.MP_NORMAL)
    GRAPH.recompile_material(mat)
    return save(mat)


def build(part, finishes, reimport=False):
    name = 'SM_Chapel' + part
    if not reimport and LIB.does_asset_exist(f'{DEST}/{name}'):
        return LIB.load_asset(f'{DEST}/{name}')
    task = u.AssetImportTask()
    task.filename = str(SOURCE / (name + '.fbx'))
    task.destination_path = DEST
    task.destination_name = name
    task.automated = True
    task.replace_existing = reimport
    task.replace_existing_settings = reimport
    task.save = False
    task.factory = u.FbxFactory()
    options = fbx_options(False)
    data = options.static_mesh_import_data
    data.vertex_color_import_option = u.VertexColorImportOption.REPLACE
    # Keep both apertures and the floor at full collision resolution.
    data.build_nanite = part in ('Roof', 'Hearth')
    task.options = options
    TOOLS.import_asset_tasks([task])
    mesh = next(obj for obj in task.get_objects() if isinstance(obj, u.StaticMesh))
    for i, slot in enumerate(mesh.get_editor_property('static_materials')):
        key = str(slot.material_slot_name).split('.')[0].split('_')[0]
        mesh.set_material(i, finishes[key])
    body = mesh.get_editor_property('body_setup')
    body.set_editor_property('collision_trace_flag', u.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
    bounds = mesh.get_bounding_box()
    u.log(f'CHAPEL {name} cm {bounds.min} to {bounds.max}')
    return save(mesh)


def place(refresh=False, reimport=()):
    import moonfall
    moonfall.require_map()
    finishes = {key: material(key, refresh) for key in FINISHES}
    parts = {part: build(part, finishes, part in reimport) for part in NAMES}
    folder = 'The chapel'
    moonfall.clear(folder)
    actors = []
    for key,mesh in parts.items():
        actor = moonfall.prop(NAMES[key], folder, mesh, u.Vector(2060,310,198), -20)
        if key == 'Hearth':
            actor.set_actor_scale3d(u.Vector(1,1,1.096))
        actors.append(actor)
    return actors
