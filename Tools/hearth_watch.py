"""Place HearthWatch.blend exports in the open Hearth map. The caller saves the map."""
import sys
from math import atan2, cos, degrees, hypot, radians, sin
from pathlib import Path

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import unreal as u
from dale import ROOT, actors, assets, editor, spawn, transform, xyz
from hearth import MAP, lantern, tools
from knight import fbx_options
from moonfall import prop
from trail_verges import terrain

SOURCE = ROOT / 'ArtSource/Hearth/Watch'
DEST = '/Game/Hearth/Watch'
FOLDER = 'Hearth watch'
TAG = 'HearthWatch'
TOWER = (111.36,-9.68)

# Five open paths through the wall in survey metres. Keep the main lane wide
# at the overlook and on the slanting junction beyond the Vespers footpath.
CURTAINS = [
    [(4.13,-2.31),(5.4,-16.6),(10.6,-29.2),(20.7,-35.7),(34.1,-36.9),(50,-34.7)],
    [(55.6,-34.2),(72.8,-34.5),(93.5,-32.3),(103.6,-28.6),(106.03,-18.63)],
    [(109.96,-11.95),TOWER,(111.2,4.6),(104.6,16.8),(98.2,24.3),(89.5,29.4)],
    [(84.4,31.1),(72.5,34.3),(58.8,35.2),(47.6,36.1)],
    [(42.3,36.3),(29.1,35.75),(15.1,30.1),(6.3,22.6),(3.28,14.3),(1.18,5.62)],
]

# The long arm points over the lane. Keep the post itself clear of the ruts,
# fenced yards, chapel approach and planted banks.
LAMPS = [
    (5.1,5.05,-65), (12.76,1.46,79), (19.57,3.76,-113),
    (28.23,-5.53,65), (35.01,-2.92,-103), (43.84,-8.94,86),
    (51.20,-2.78,-65), (60.47,-2.27,123), (67.5,6.34,-77),
    (73.78,2.08,89), (81.04,4.98,-109), (89.79,1.11,-121),
    (96.33,-9.23,50), (106.74,-17.34,58), (109.3,-13.13,-122),
]


def load_module(name, height):
    path = DEST+'/'+name
    if assets.does_asset_exist(path):
        mesh = u.load_asset(path)
    else:
        job = u.AssetImportTask()
        job.filename = str(SOURCE/(name+'.fbx'))
        job.destination_path = DEST
        job.factory = u.FbxFactory()
        job.automated = True
        options = fbx_options(False)
        options.static_mesh_import_data.build_nanite = name in ('Curtain','Watchtower')
        options.static_mesh_import_data.vertex_color_import_option = u.VertexColorImportOption.REPLACE
        job.options = options
        tools.import_asset_tasks([job])
        mesh = next(m for m in job.get_objects() if isinstance(m,u.StaticMesh))
        for i,slot in enumerate(mesh.get_editor_property('static_materials')):
            key = str(slot.material_slot_name).split('.')[0].split('_')[0]
            if key == 'Amber':
                finish = lantern()
            elif key in ('Iron','Brass'):
                finish = u.load_asset('/Game/Dale/Knight/M_'+key)
            else:
                finish = u.load_asset('/Game/Moonfall/Chapel/M_Chapel'+key)
            if not finish:
                raise RuntimeError(f'{name}: no material for {key}')
            mesh.set_material(i,finish)
        body = mesh.get_editor_property('body_setup')
        body.set_editor_property('collision_trace_flag',u.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
        if not assets.save_loaded_asset(mesh,False):
            raise RuntimeError('Could not save '+path)
    box = mesh.get_bounding_box()
    if abs(box.max.z-height)>6 or abs(box.min.x+box.max.x)>10 and name != 'Waylamp':
        raise RuntimeError(f'Check shared export origin and scale for {name}: {box}')
    u.log(f'Watch module: {name} {box}')
    return mesh


def fit():
    if not editor.get_editor_world().get_path_name().startswith(MAP+'.'):
        raise RuntimeError('Open Hearth before fitting its perimeter')
    tower = load_module('Watchtower',1506)
    span = load_module('Curtain',194)
    end = load_module('WallPier',252)
    lamp = load_module('Waylamp',346)
    ground = terrain('Hearth')
    runs, piers = [],[]
    for route in CURTAINS:
        for a,b in zip(route,route[1:]):
            dx,dy = b[0]-a[0],b[1]-a[1]
            length = hypot(dx,dy)
            bearing = degrees(atan2(dy,dx))
            count = max(1,round(length/4))
            for i in range(count):
                x,y = a[0]+dx*i/count,a[1]+dy*i/count
                z0,z1 = ground(x,y),ground(x+dx/count,y+dy/count)
                pitch = degrees(atan2(z1-z0,length/count))
                # Overlap the buried foundations slightly at each change of slope.
                scale = (hypot(length/count,z1-z0)+.045)/4
                runs.append(transform(x+dx/(2*count),y+dy/(2*count),(z0+z1)*.5,
                                      bearing,scale,1,1,pitch))
            if a != TOWER:
                piers.append(transform(*a,ground(*a),bearing,1,1,1))
        piers.append(transform(*b,ground(*b),bearing,1,1,1))

    old = [a for a in actors.get_all_level_actors()
           if a.actor_has_tag(TAG) and str(a.get_folder_path())==FOLDER]
    if old:
        actors.destroy_actors(old)

    def mark(actor):
        actor.set_editor_property('tags',[TAG])
        return actor

    for name,mesh,poses in (('Curtain wall',span,runs),('Pier caps',end,piers)):
        owner = mark(spawn(u.Actor,name,FOLDER))
        if not u.DaleEditing.plant_group(owner,mesh,poses,0,True,True):
            raise RuntimeError('Could not install '+name)
    x,y = TOWER
    z = ground(x,y)
    mark(prop('East road watchtower',FOLDER,tower,xyz(x,y,z),-24))

    def light(name,x,y,z,power,radius):
        actor = mark(spawn(u.PointLight,name,FOLDER,xyz(x,y,z)))
        source = actor.get_component_by_class(u.PointLightComponent)
        source.set_mobility(u.ComponentMobility.MOVABLE)
        source.set_light_color(u.LinearColor(1,.43,.13,1))
        source.set_editor_properties(dict(intensity_units=u.LightUnits.CANDELAS,intensity=power,
            attenuation_radius=radius,source_radius=20.,soft_source_radius=28.,
            cast_shadows=False,volumetric_scattering_intensity=.21,specular_scale=.38,
            max_draw_distance=5100.,max_distance_fade_range=1400.))

    light('Watch gallery',x-2.04,y+.92,z+8.71,4.8,343.)
    for i,(x,y,yaw) in enumerate(LAMPS,1):
        z = ground(x,y)
        mark(prop(f'Waylamp {i:02d}',FOLDER,lamp,xyz(x,y,z),yaw))
        a = radians(yaw)
        light(f'Waylamp glow {i:02d}',x+.84*cos(a),y+.84*sin(a),z+2.43,13.5,545.)
    u.log(f'HEARTH WATCH: {len(runs)} wall spans, {len(piers)} piers, '
          f'{len(LAMPS)} waylamps, one tower, {len(CURTAINS)} open passages')
