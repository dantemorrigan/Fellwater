"""Hearth Vale storage props from ArtSource/Hearth/Supplies. The caller saves Hearth."""
import sys
from math import atan, cos, degrees, hypot, radians, sin
from pathlib import Path

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import unreal as u
from dale import ROOT, V, Rot, actors, assets, editor, xyz
from hearth import MAP, tools
from knight import fbx_options
from moonfall import prop
from moonfall_materials import node, link, sampler, props, save as save_material
from trail_verges import terrain

SOURCE = ROOT / 'ArtSource/Hearth/Supplies'
DEST = '/Game/Hearth/Supplies'
TAG = 'HearthSupplies'
FOLDER = 'Crofts/Supplies'
MODELS = {
    'Cask': ('wooden_barrels_01_barrel01',91.68),
    'StavedCask': ('wooden_barrels_01_barrel02',91.99),
    'SplitCask': ('wooden_barrels_01_pieces',35.40),
    'RopeChest': ('wooden_crate_01',34.96),
}


def import_file(path,kind):
    task = u.AssetImportTask()
    task.filename = str(path)
    task.destination_path = DEST
    task.destination_name = path.stem
    task.automated = True
    if kind == u.StaticMesh:
        task.factory = u.FbxFactory()
        task.options = fbx_options(False)
    tools.import_asset_tasks([task])
    return next(obj for obj in task.get_objects() if isinstance(obj,kind))


def material(name,prefix):
    existing = DEST+'/M_'+name
    if assets.does_asset_exist(existing):
        return u.load_asset(existing)
    mat = tools.create_asset('M_'+name,DEST,u.Material,u.MaterialFactoryNew())

    def texture(channel,y,compression):
        label = prefix+'_'+channel+'_1k'
        path = DEST+'/'+label
        if assets.does_asset_exist(path):
            tex = u.load_asset(path)
        else:
            tex = import_file(SOURCE/(label+'.jpg'),u.Texture2D)
            tex.set_editor_properties(dict(virtual_texture_streaming=False,compression_settings=compression,
                srgb=channel=='diff',flip_green_channel=False))
            if not assets.save_loaded_asset(tex,False):
                raise RuntimeError(path)
        return node(mat,'TextureSample',-810,y,texture=tex,sampler_type=sampler(tex,channel=='nor_dx'))

    settings = u.TextureCompressionSettings
    colour = texture('diff',-420,settings.TC_DEFAULT)
    packed = texture('arm',-75,settings.TC_MASKS)
    normal = texture('nor_dx',320,settings.TC_NORMALMAP)
    pins = {props.MP_BASE_COLOR:colour,props.MP_NORMAL:normal}
    for i,pin in enumerate((props.MP_AMBIENT_OCCLUSION,props.MP_ROUGHNESS,props.MP_METALLIC)):
        mask = node(mat,'ComponentMask',-400,120-i*126,r=i==0,g=i==1,b=i==2,a=False)
        link(packed,mask,'')
        pins[pin] = mask
    return save_material(mat,pins)


def model(name):
    prefix,height = MODELS[name]
    path = DEST+'/'+name
    if assets.does_asset_exist(path):
        mesh = u.load_asset(path)
    else:
        finish = material(name,prefix)
        mesh = import_file(SOURCE/(name+'.fbx'),u.StaticMesh)
        for slot in range(len(mesh.get_editor_property('static_materials'))):
            mesh.set_material(slot,finish)
        mesh.get_editor_property('body_setup').set_editor_property(
            'collision_trace_flag',u.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
        if not assets.save_loaded_asset(mesh,False):
            raise RuntimeError(path)
    bounds = mesh.get_bounding_box()
    if abs(bounds.max.z-height)>2 or abs(bounds.min.z)>2 or abs(bounds.max.x+bounds.min.x)>3:
        raise RuntimeError(f'Expected ground-centred {name} at {height} cm, got {bounds}')
    u.log(f'Hearth supplies: {name} {bounds}')
    return mesh


# Local metres from Cottage.blend, offset to either side of the central porch.
# The two gable yards have their own alignments.
YARDS = [
    (1,'Cask',2.21,-4.36,16,1.02), (1,'StavedCask',3.14,-4.24,-21,.88),
    (1,'RopeChest',3.15,-5.04,8,1.13),
    (2,'Cask',-3.73,-4.18,110,.94), (2,'RopeChest',-2.63,-4.33,-6,1.03),
    (3,'SplitCask',4.11,-4.44,-73,1.08),
    (4,'StavedCask',-2.52,-4.45,183,1.09), (4,'Cask',-3.29,-4.99,-124,.91),
    (4,'RopeChest',-4.39,-4.41,-13,1.18),
    (5,'StavedCask',-5.67,1.94,87,.98),
    (6,'Cask',3.53,-4.27,162,.97), (6,'RopeChest',2.58,-4.21,11,1.14),
    (8,'RopeChest',-5.88,-2.31,95,1.), (8,'RopeChest',-5.92,-1.18,83,.88),
    (9,'StavedCask',2.54,-4.29,-101,1.03),
    (10,'Cask',-3.47,-4.34,-31,.96), (10,'SplitCask',-2.46,-4.69,134,.95),
]
OUTSIDE = [
    # Inside the split rail, at the turn in the village and at the east tower.
    ('RopeChest',14.46,9.06,18,1.16), ('StavedCask',15.58,9.59,-28,.95),
    ('SplitCask',40.85,-10.27,87,.91),
    ('Cask',108.32,-9.43,-19,1.08), ('StavedCask',108.43,-10.36,106,.91),
    ('RopeChest',107.49,-9.86,68,1.06), ('RopeChest',108.48,-8.42,-74,.92),
]


def fit():
    if not editor.get_editor_world().get_path_name().startswith(MAP+'.'):
        raise RuntimeError('Open Hearth before placing the supplies')
    level = actors.get_all_level_actors()
    homes = {a.get_actor_label():a for a in level if str(a.get_folder_path())=='Crofts'}
    places = list(OUTSIDE)
    for number,name,x,y,turn,size in YARDS:
        home = homes[f'Croft {number:02d}']
        centre = home.get_actor_location()
        scale = home.get_actor_scale3d()
        yaw = home.get_actor_rotation().yaw
        a = radians(yaw)
        px = centre.x*.01 + x*scale.x*cos(a)-y*scale.y*sin(a)
        py = centre.y*.01 + x*scale.x*sin(a)+y*scale.y*cos(a)
        places.append((name,px,py,yaw+turn,size))
    models = {name:model(name) for name in MODELS}
    old = [a for a in level if a.actor_has_tag(TAG) and str(a.get_folder_path())==FOLDER]
    if old:
        actors.destroy_actors(old)

    # Fit each footprint across both axes of its supporting terrain triangles.
    ground = terrain('Hearth')
    for i,(name,x,y,yaw,size) in enumerate(places,1):
        a = radians(yaw)
        u0,v0 = cos(a),sin(a)
        rx,ry = (.34,.18) if name=='RopeChest' else (.29,.29)
        rx,ry = rx*size,ry*size
        def floor(dx,dy):
            return ground(x+u0*dx-v0*dy,y+v0*dx+u0*dy)
        slope = (floor(rx,0)-floor(-rx,0))/(2*rx)
        cross = (floor(0,ry)-floor(0,-ry))/(2*ry)
        roll = -degrees(atan(cross/hypot(1,slope)))
        z = min(floor(dx,dy)-dx*slope-dy*cross for dx,dy in
                ((0,0),(rx,0),(-rx,0),(0,ry),(0,-ry)))-.009
        obj = prop(f'Supplies {i:02d} {name}',FOLDER,models[name],xyz(x,y,z),yaw)
        obj.set_actor_rotation(Rot(roll,degrees(atan(slope)),yaw),False)
        obj.set_actor_scale3d(V(size,size,size))
        obj.set_editor_property('tags',[TAG])
        obj.static_mesh_component.set_cull_distance(8100.)
    u.log(f'HEARTH SUPPLIES: {len(places)} props on 4 Poly Haven surfaces')
