"""Green Forest highway furniture. Run place() with GreenForest open."""
from math import atan2, cos, degrees, sin

import unreal as u
import dale
from forest_road import section
from footing import custom, sample
from moonfall_materials import link, node, props, save


FOLDER = 'Highway/Signs'
DEST = '/Game/Dale/Signs'
# Survey station, shoulder offset, painted panel, width, height and centre above grade.
POSTS = [
    (-1174, -5.14, 'Winding', 1.18, 1.18, 2.09),
    (-746, -5.22, 'Deer', 1.18, 1.18, 2.13),
    (-287, -5.07, 'Limit35', .78, .975, 2.04),
]


def material(name):
    path = DEST + '/' + name
    if dale.assets.does_asset_exist(path):
        mat = u.load_asset(path)
        u.MaterialEditingLibrary.delete_all_material_expressions(mat)
        return mat
    return u.AssetToolsHelpers.get_asset_tools().create_asset(name, DEST, u.Material, u.MaterialFactoryNew())


def enamel(name, width, height, angle):
    path = DEST + '/' + name
    if dale.assets.does_asset_exist(path):
        paint = u.load_asset(path)
    else:
        task = u.AssetImportTask()
        task.filename = str(dale.ROOT / 'ArtSource/Drive/Signs' / (name + '.png'))
        task.destination_path = DEST
        task.automated = True
        u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
        paint = next(t for t in task.get_objects() if isinstance(t, u.Texture2D))
        paint.set_editor_properties(dict(srgb=True, virtual_texture_streaming=False))
        dale.assets.save_loaded_asset(paint, False)

    mat = material('M_' + name)
    mat.set_editor_property('blend_mode', u.BlendMode.BLEND_MASKED)
    # Project along the sheet normal so the lettering faces the approaching
    # driver independently of the UV layout on the six stock mesh faces.
    uv = custom(mat, 'Enamel coordinates', f"""
float3 p = Point - Pivot;
return float3(.5 + dot(p.xy,float2({cos(angle):.7f},{sin(angle):.7f}))/{100*width:.4f},
              .5 - p.z/{100*height:.4f},0);
""", dict(Point=node(mat, 'WorldPosition', -1580, -200),
          Pivot=node(mat, 'ObjectPositionWS', -1580, 50)), -1280, -250)
    xy = node(mat, 'ComponentMask', -1020, -260, r=True, g=True, b=False, a=False)
    link(uv, xy, '')
    face = sample(mat, paint, xy, -820, -300)
    if not u.MaterialEditingLibrary.connect_material_property(face, 'A', props.MP_OPACITY_MASK):
        raise RuntimeError('Missing enamel mask')
    incidence = custom(mat, 'Approach angle', f"""
return saturate(dot(Eye.xy,float2({-sin(angle):.7f},{cos(angle):.7f})));
""", dict(Eye=node(mat, 'CameraVectorWS', -1270, 260)), -820, 155, True)
    color = custom(mat, 'Dipped metal back', 'return lerp(float3(.16,.17,.16),Ink,smoothstep(0.,.16,Facing));',
                   dict(Ink=face, Facing=incidence), -430, -360)
    glow = custom(mat, 'Glass bead return', 'return Ink * .14 * pow(Facing,8.);',
                  dict(Ink=face, Facing=incidence), -430, 45)
    return save(mat, {props.MP_BASE_COLOR:color, props.MP_EMISSIVE_COLOR:glow,
                      props.MP_ROUGHNESS:node(mat, 'Constant', -280, 270, r=.37)})


def place():
    if dale.editor.get_editor_world().get_path_name().split('.')[0] != '/Game/Blackwater/GreenForest':
        raise RuntimeError('Open GreenForest before placing signs')
    old = [a for a in dale.actors.get_all_level_actors() if str(a.get_folder_path()) == FOLDER]
    if old:
        dale.actors.destroy_actors(old)
    stock = u.load_asset('/Engine/BasicShapes/Cube')
    zinc = material('M_Galvanized')
    save(zinc, {props.MP_BASE_COLOR:node(zinc, 'Constant3Vector', -480, -190,
                                         constant=u.LinearColor(.22,.25,.24,1)),
                props.MP_METALLIC:node(zinc, 'Constant', -340, 40, r=.68),
                props.MP_ROUGHNESS:node(zinc, 'Constant', -340, 160, r=.56)})

    for station, offset, name, width, height, rise in POSTS:
        x, y, ground = section(station, offset)
        ahead = section(station-21, -1.82)
        angle = atan2(x-ahead[0], ahead[1]-y)
        plate = enamel(name, width, height, angle)

        def part(label, across, forward, up, size, finish):
            pos = dale.xyz(x+across*cos(angle)+forward*sin(angle),
                           y+across*sin(angle)-forward*cos(angle), ground+up)
            actor = dale.spawn(u.StaticMeshActor, name+' '+label, FOLDER, pos, yaw=degrees(angle))
            mesh = actor.static_mesh_component
            mesh.set_static_mesh(stock)
            mesh.set_material(0, finish)
            mesh.set_collision_profile_name('NoCollision')
            actor.set_actor_scale3d(u.Vector(*size))

        top = rise+.34*height
        for side in (-1, 1):
            part('Return '+str(side), side*.033, .033, (top-.25)/2, (.006,.04,top+.25), zinc)
        part('Channel', 0, .01, (top-.25)/2, (.072,.008,top+.25), zinc)
        part('Enamel', 0, 0, rise, (width,.012,height), plate)
    u.log('GREEN FOREST: three painted signs on galvanized channel posts')
