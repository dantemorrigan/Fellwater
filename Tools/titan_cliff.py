"""Install the first edition in an unused level. Subsequent edits stay in the map."""
from collections import defaultdict
from math import cos, degrees, atan2, hypot, radians, sin
from pathlib import Path
from random import Random
import sys
sys.dont_write_bytecode = True
sys.path.insert(0,str(Path(__file__).resolve().parent))

import unreal as u
from dale import V, Rot, assets, actors, editor, levels, scan, spawn, transform, xyz
from knight import fbx_options
from moonfall import prop
from titan_survey import Ground, LANDMARKS, SOURCE, VIEWS, lane
from titan_rime import DEST, TOOLS, finishes
import titan_weather
import titan_settlement
import titan_crown
import titan_provisions
from titan_treeline import woodline
from titan_crags import scarp
from titan_debris import dress
from titan_relics import relics

MAP = DEST+'/TitanCliff'


def span_surface(mesh):
    # A centimetre of snow and 410 m piers share one mesh. As on the Hearth
    # paving, a decimated fallback casts shadows through the walking surface.
    if mesh.get_path_name()!=DEST+'/SeveredSpan.SeveredSpan':
        raise ValueError(mesh.get_path_name())
    settings = mesh.get_editor_property('nanite_settings')
    settings.set_editor_properties(dict(fallback_target=u.NaniteFallbackTarget.PERCENT_TRIANGLES,
                                        fallback_percent_triangles=1.))
    mesh.set_editor_property('nanite_settings',settings)


def model(name,palette,replace=False):
    path = DEST+'/'+name
    if not replace and assets.does_asset_exist(path):
        return u.load_asset(path)
    job = u.AssetImportTask()
    job.filename = str(SOURCE/(name+'.fbx'))
    job.destination_path = DEST
    job.destination_name = name
    job.automated = True
    job.replace_existing = job.replace_existing_settings = replace
    job.factory = u.FbxFactory()
    settings = fbx_options(False)
    data = settings.static_mesh_import_data
    data.build_nanite = name not in ('Glacier','CorniceBank')
    data.vertex_color_import_option = u.VertexColorImportOption.REPLACE
    job.options = settings
    TOOLS.import_asset_tasks([job])
    mesh = next(m for m in job.get_objects() if isinstance(m,u.StaticMesh))
    if name=='SeveredSpan':
        span_surface(mesh)
    for i,slot in enumerate(mesh.get_editor_property('static_materials')):
        key = str(slot.material_slot_name).split('.')[0].split('_')[0]
        mesh.set_material(i,palette[key])
    mesh.get_editor_property('body_setup').set_editor_property(
        'collision_trace_flag',u.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
    if not assets.save_loaded_asset(mesh,False): raise RuntimeError(path)
    u.log(f'Titans: {name} {mesh.get_bounding_box()}')
    return mesh


def outcrops(ground,palette):
    # Thrust blocks on the outer walls follow the dip of the cirques. Keep
    # the western approach and the glacial shelf in front of the wyrm clear.
    rng = Random(21231)
    rand = rng.uniform
    rock = [scan(k) for k in ('IcelandicBoulder','HovsBeachRock','IcelandicMossyRocks')]
    sizes = (2.56,1.24,3.02)
    high,low,scree,drifts = [defaultdict(list) for _ in range(4)]
    def clear(x,y,r):
        if hypot(x-420,y-25)<64+r or hypot((x-470)*.82,y-141)<41+r: return False
        if 806<x<1031 and abs(y+80)<17+r: return False
        if 306<x<514 and abs(y-25)<6+r: return False
        if x<826 and abs(y-lane(x))<3.8+1.46*r: return False
        return not (455<x<498 and 65<y<120)
    def stone(batch,x,y,size,yaw,k,h,tilt=-8):
        scale = size/sizes[k]
        batch[rock[k]].append(transform(x,y,ground(x,y)-size*.24,yaw,
            scale*rand(.73,1.14),scale,scale*h,tilt,rand(-17,16)))

    for x,y,span,depth,slope,size,h,count in [
            (-77,-44,155,65,-48,36,1.72,61),(-48,67,138,34,57,25,1.64,38),
            (45,65,80,22,3,16,1.31,22),(130,87,117,40,3,19,1.46,40),
            (95,-125,156,71,-34,32,1.37,34),(227,-230,262,66,22,54,1.59,72),
            (329,-117,153,49,36,29,1.38,61),(420,-117,122,55,-19,23,1.42,42),
            (235,126,103,62,-61,26,1.56,42),(354,236,138,56,14,39,1.94,50),
            (434,211,77,33,56,18,1.46,39),(601,153,134,63,65,22,1.47,53),
            (551,314,195,71,-7,46,1.42,56),(626,581,227,116,10,81,1.3,66),
            (590,-115,201,96,-17,32,1.57,63),(677,98,117,67,-42,29,1.31,44),
            (720,-156,139,38,-14,28,1.28,38),(792,-3,72,31,53,18,1.36,27),
            (1049,17,139,29,4,43,1.7,40),(1060,-182,164,45,9,46,1.52,37),
            (1017,-80,187,18,90,22,1.19,53),(861,26,130,76,17,26,2.15,37)]:
        a = radians(slope)
        for _ in range(count):
            d,w = rand(-.5,.5)*span,rand(-.5,.5)*depth
            px,py = x+d*cos(a)-w*sin(a),y+d*sin(a)+w*cos(a)
            span_m = size*rand(.25,1.3)
            if not clear(px,py,span_m*.82): continue
            if 434<px<625 and 112<py<405: continue
            if 121<px<210 and -158<py<-37: continue
            if 254<px<350 and 62<py<181: continue
            height = h*rand(.37,.69)
            stone(high,px,py,span_m,slope+rand(-28,17),rng.choice([0,0,1,2]),height,rand(-39,32))
            for j in range(3):
                a,b = px+rand(-.63,.63)*span_m,py+rand(-.48,.48)*span_m
                if clear(a,b,span_m*.33):
                    stone(high,a,b,span_m*rand(.17,.52),slope+rand(-64,59),
                          rng.choice((0,1,2)),rand(.35,1.17),rand(-31,24))

    for x,y,z,w,h in [(1013,-109,87,38,133),(1007,-148,63,56,136),(1049,-183,85,62,109),
            (1004,-43,57,43,138),(1036,-12,82,65,121),(1078,23,63,59,147),
            (1094,-207,48,76,120),(989,-196,17,49,86),(1006,28,11,82,124)]:
        for i in range(4):
            s = w*rand(.48,1.05)/2.56
            high[rock[0]].append(transform(x+rand(-12,12),y+rand(-8,8),z-rand(0,29),
                rand(18,76),s,.91*s,h*rand(.62,.93)/2.56,rand(-11,16),rand(-16,-2)))

    # The gatehouse fell on the outcrop just south of the east abutment.
    for x,y,z,w in [(1014,-58,186,32),(1017,-40,194,31),(1008,-66,165,27),
                    (1014,-98,176,32),(1026,-129,172,46),(1022,-32,150,51)]:
        high[rock[2]].append(transform(x,y,z,18,w/3.02,w/3.02,w/3.02,-22,19))

    # Narrow boulder gates break up the long sightline. The low banks are
    # tapered against the road, rather than repeated at every bend.
    for x,side,dist,size in [(4,-1,6.8,3.2),(13,1,9,5.2),(23,1,8,2.4),(41,-1,10,6),
            (60,1,12,5),(81,-1,14,7),(99,1,8,2.8),(139,1,13,4.3),(155,-1,12,4.7),
            (197,1,17,8),(224,-1,9,4),(245,1,16,7),(270,1,12,6),(301,-1,11,4),
            (322,1,9,4),(348,-1,10,3),(503,-1,10,4),(537,1,12,4),(569,-1,19,9),
            (584,1,10,3),(635,1,12,6),(659,-1,12,7),(701,-1,16,5),(744,1,11,4),
            (771,-1,11,5),(789,1,9,3)]:
        for i in range(10):
            t = x if not i else x+rand(-8,8)
            y = lane(t)+side*dist*rand(.91,1.68)
            span = size if not i else size*rand(.13,.85)
            if clear(t,y,span*.74):
                stone(low,t,y,span,rand(0,360),rng.randrange(3),rand(.53,1.57))
    for _ in range(470):
        t = rand(-41,809)
        y = lane(t)+rng.choice((-1,1))*rand(3.,12.)
        if 349<t<494: continue
        angle = degrees(atan2(lane(t+1)-lane(t-1),2.))
        if rng.random()<.45:
            az = angle+rand(-13,13)
            dx,dy = cos(radians(az)),sin(radians(az))
            feet = [ground(t+i*dx,y+i*dy) for i in (-3,0,3)]
            if abs(feet[0]+feet[2]-2*feet[1])<.84:
                pitch = degrees(atan2(feet[2]-feet[0],6.))
                drifts[DEST+'/CorniceBank'].append(transform(t,y,feet[1]-.19,az,
                    rand(.58,1.36),rand(.67,1.62),rand(.51,1.22),pitch))
        for i in range(rng.randint(3,11)):
            a,b = t+rand(-2.8,2.8),y+rand(-2.2,2.2)
            if abs(b-lane(a))<2.25: continue
            stone(scree,a,b,rand(.07,.63),rand(0,360),rng.randrange(3),rand(.29,.92))

    for label,batch,end,mat,shadow,collision in [
            ('Buttresses',high,0,'Granite',True,False),('Pass stones',low,26500,'Granite',True,True),
            ('Shale',scree,5600,'Granite',False,False),('Wind lips',drifts,10800,None,True,False)]:
        for path,poses in batch.items():
            actor = spawn(u.Actor,path.split('/')[-1],'Moraine/'+label)
            mesh = u.load_asset(path)
            group = u.DaleEditing.plant_group(actor,mesh,poses,end,shadow,collision)
            if mat:
                for i in range(group.get_num_materials()):
                    group.set_material(i,palette[mat])
        u.log(f'Titans: {label} {sum(map(len,batch.values()))} instances')


def lookouts(ground):
    for name,(x,y,yaw,pitch) in VIEWS.items():
        if y is None: y = lane(x)
        z = ground(x,y) if x<816 else 192+(x-816)*33/204
        obj = spawn(u.CameraActor,name,'Lookouts',xyz(x,y,z+1.66),pitch,yaw)
        obj.set_editor_property('tags',[u.Name(name)])
        obj.get_component_by_class(u.CameraComponent).set_editor_properties(dict(field_of_view=82.,constrain_aspect_ratio=False))
        if name=='Pass':
            spawn(u.PlayerStart,'Western saddle','Lookouts',xyz(x,y,z+1.22),0,yaw)
            editor.set_level_viewport_camera_info(xyz(x,y,z+1.66),Rot(0,pitch,yaw))


def survey(ground):
    world = editor.get_editor_world()
    trace = (u.TraceTypeQuery.ECC_VISIBILITY,False,[],u.DrawDebugTrace.NONE,True)
    def floor(x,y,z):
        return u.SystemLibrary.line_trace_single(world,xyz(x,y,z+.38),xyz(x,y,z-.38),*trace)
    gaps,blocks = [],[]
    previous = None
    for step in range(1751):
        x = step*.5
        y = lane(x)
        z = ground(x,y) if x<816 else 192+(x-816)*33/204
        if not floor(x,y,z):
            gaps.append(x)
        waist = xyz(x,y,z+1.07)
        if previous and u.SystemLibrary.capsule_trace_single(world,previous,waist,32.,73.,*trace):
            blocks.append(x)
        previous = waist
    span = [x for x in range(881,954) if floor(x,-80,192+(x-816)*33/204)]
    u.log(f'Titans: road samples 1751, holes {len(gaps)} {gaps[:8]}, obstacles {len(blocks)} {blocks[:8]}, intact at breach {len(span)} {span[:8]}')


def knight_route(ground):
    world = editor.get_editor_world()
    if not world.get_path_name().startswith(MAP+'.'):
        raise RuntimeError('Open TitanCliff first')
    mode = u.load_class(None,'/Script/Fellwater.FellwaterGameMode')
    if not mode: raise RuntimeError('Build FellwaterEditor first')
    world.get_world_settings().set_editor_property('default_game_mode',mode)
    scene = actors.get_all_level_actors()
    starts = [a for a in scene if isinstance(a,u.PlayerStart)]
    if len(starts)!=1 or not any(a.actor_has_tag('Pass') for a in scene):
        raise RuntimeError('Check the western saddle and the Pass lookout')
    glacier = u.load_asset(DEST+'/Glacier')
    surface, = [a.static_mesh_component for a in scene if isinstance(a,u.StaticMeshActor)
                and a.static_mesh_component.static_mesh==glacier]
    surface.set_editor_property('component_tags',['TitanTrail'])
    for actor in scene:
        if str(actor.get_folder_path())=='Moraine/Woodline/High timber':
            actor.set_editor_property('tags',['DistantWood'])
        if str(actor.get_folder_path())=='Pilgrim village/Candlelight':
            lamp = actor.get_component_by_class(u.PointLightComponent)
            if lamp: lamp.set_editor_property('volumetric_scattering_intensity',.025)
    titan_provisions.install(ground)
    u.log(f'Titans: {mode.get_name()}, start at {starts[0].get_actor_location()}')


def build():
    if assets.does_asset_exist(MAP):
        raise RuntimeError('Edit the saved TitanCliff map directly')
    ground = Ground()
    palette = finishes()
    meshes = {name:model(name,palette) for name in [*LANDMARKS,'Glacier']}
    titan_crown.finish()
    if not levels.new_level(MAP): raise RuntimeError(MAP)
    prop('Glacier and summit road','Moraine',meshes['Glacier'],V())
    for name in ('Mourn','Visor','Sentinel','Tarn','Wyrm'):
        x,y,z,yaw,k = LANDMARKS[name]
        item = prop(name,'Remains',meshes[name],xyz(x,y,z),yaw,name!='Wyrm')
        item.set_actor_scale3d(V(k,k,k))
    titan_settlement.place(meshes,palette)
    outcrops(ground,palette)
    scarp(ground,palette)
    dress(meshes,palette,ground)
    relics(meshes,palette,ground)
    woodline(ground,palette)
    titan_weather.light()
    titan_weather.snow()
    titan_weather.powder(ground)
    lookouts(ground)
    knight_route(ground)
    actors.set_selected_level_actors([])
    levels.editor_set_game_view(True)
    levels.editor_invalidate_viewports()
    if not levels.save_current_level(): raise RuntimeError('Save failed')
    u.log('Titans: saved '+MAP)
    survey(ground)


if __name__=='__main__':
    build()
