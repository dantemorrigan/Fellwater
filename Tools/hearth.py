"""One-time UE editor import. Run hearth_survey.py before the first import."""
import sys
from pathlib import Path
sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).resolve().parent))
import unreal as u
from dale import (ROOT, actors, levels, assets, editor, xyz, V, Rot, groups, transform,
                  plant_paths, scan, spawn, save)
from moonfall import prop, lighting
import moonfall_materials as graphs
from knight import fbx_options
from hearth_survey import ground, lane, offset, PLOTS, CROFT_SCALES, window_lights
from math import sin, cos, radians, degrees, atan2, hypot
import random

DEST='/Game/Hearth'
MAP=DEST+'/Hearth'
tools=u.AssetToolsHelpers.get_asset_tools()

def material(name):
    return tools.create_asset(name,DEST,u.Material,u.MaterialFactoryNew())

def lantern():
    if assets.does_asset_exist(DEST+'/M_Wick'):
        return u.load_asset(DEST+'/M_Wick')
    mat=material('M_Wick')
    mat.set_editor_property('shading_model',u.MaterialShadingModel.MSM_UNLIT)
    glow=graphs.node(mat,'Constant3Vector',-260,0,constant=u.LinearColor(5.7,2.3,.61,1))
    return graphs.save(mat,{graphs.props.MP_EMISSIVE_COLOR:glow})

def glazing():
    cottage = u.load_asset(DEST+'/Cottage')
    meshes = u.get_editor_subsystem(u.StaticMeshEditorSubsystem)
    if meshes.get_lod_count(cottage)==1:
        if not u.DaleEditing.add_cottage_window_lod(cottage):
            raise RuntimeError('Window framing differs from the Cottage source')
        if not assets.save_loaded_asset(cottage,False):
            raise RuntimeError('Cannot save cottage LOD')
    u.log(f'HEARTH cottage LODs: {meshes.get_lod_count(cottage)}')

    # A single warm pane covers the far window. Lower its radiance as the
    # timber bars become subpixel, especially when seen from the side.
    from footing import custom
    mat = lantern()
    pin = graphs.props.MP_EMISSIVE_COLOR
    lamp = graphs.graph.get_material_property_input_node(mat,pin)
    label = 'Distant candlelight'
    if isinstance(lamp,u.MaterialExpressionCustom) and lamp.get_editor_property('description')==label:
        return
    if not isinstance(lamp,u.MaterialExpressionConstant3Vector):
        raise RuntimeError('Unexpected Wick material. Keeping existing edits.')
    lamp.set_editor_property('material_expression_editor_x',-810)
    inputs = dict(Lamp=lamp, Eye=graphs.node(mat,'CameraPositionWS',-810,200),
                  Surface=graphs.node(mat,'WorldPosition',-810,390),
                  NormalWS=graphs.node(mat,'PixelNormalWS',-810,595))
    glow = custom(mat,label,"""
float3 delta = Eye.xyz-Surface.xyz;
float distanceCm = max(1.,length(delta));
float facing = saturate(abs(dot(delta/distanceCm,NormalWS)));
float farGain = lerp(.17,.47,smoothstep(.14,.88,facing));
return Lamp*lerp(1.,farGain,smoothstep(2900.,8150.,distanceCm));
""",inputs,-405,100)
    graphs.save(mat,{pin:glow})

def model(name,finishes=None,nanite=False):
    path=DEST+'/'+name
    if assets.does_asset_exist(path): return u.load_asset(path)
    task=u.AssetImportTask()
    task.filename=str(ROOT/'ArtSource/Hearth'/(name+'.fbx'))
    task.destination_path=DEST
    task.automated=True
    task.factory=u.FbxFactory()
    opt=fbx_options(False)
    opt.static_mesh_import_data.build_nanite=nanite
    opt.static_mesh_import_data.vertex_color_import_option=u.VertexColorImportOption.REPLACE
    task.options=opt
    tools.import_asset_tasks([task])
    mesh=next(m for m in task.get_objects() if isinstance(m,u.StaticMesh))
    for i,slot in enumerate(mesh.get_editor_property('static_materials')):
        key=str(slot.material_slot_name).split('.')[0].split('_')[0]
        mat=finishes.get(key) if finishes else None
        if not mat:
            mat=lantern() if key=='Amber' else u.load_asset('/Game/Moonfall/Chapel/M_Chapel'+key)
        if not mat: raise ValueError(key)
        mesh.set_material(i,mat)
    mesh.get_editor_property('body_setup').set_editor_property('collision_trace_flag',u.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
    if not assets.save_loaded_asset(mesh,False): raise RuntimeError(path)
    u.log(f'HEARTH {name} {mesh.get_bounding_box()}')
    return mesh

def starlight(refresh=False):
    path=DEST+'/M_Starlight'
    if assets.does_asset_exist(path) and not refresh:
        return u.load_asset(path)
    lunar=DEST+'/Lunar8K'
    if not assets.does_asset_exist(lunar):
        task=u.AssetImportTask()
        task.filename=str(ROOT/'ArtSource/Hearth/Lunar8K.png')
        task.destination_path=DEST
        task.automated=True
        tools.import_asset_tasks([task])
        tex=u.load_asset(lunar)
        tex.set_editor_property('never_stream',True)
        if not assets.save_loaded_asset(tex,False): raise RuntimeError(lunar)
    if assets.does_asset_exist(path):
        mat=u.load_asset(path)
        graphs.graph.delete_all_material_expressions(mat)
    else:
        mat=material('M_Starlight')
    return graphs.sky(material=mat,lunar=lunar,vale=True)

def sky():
    mat=starlight()
    obj=prop('Moon over the eastern spur','Firmament',u.load_asset('/Engine/EngineSky/SM_SkySphere'),V(),solid=False)
    comp=obj.static_mesh_component
    obj.set_actor_scale3d(V(1,1,1)*(600000/comp.get_editor_property('static_mesh').get_bounds().sphere_radius))
    comp.set_material(0,mat)
    comp.set_cast_shadow(False)
    comp.set_visible_in_ray_tracing(False)
    lighting(vale=True)

def buildings():
    house,rail,keep=map(model,['Cottage','Fence','Keep'])
    prop('Blackspire','Citadel',keep,xyz(470,0,129))
    for i,(x,y,yaw,_,z) in enumerate(PLOTS):
        obj=prop('Croft %02d'%(i+1),'Crofts',house,xyz(x,y,z-.04),yaw)
        size,height=CROFT_SCALES[i]
        obj.set_actor_scale3d(V(size,size,height))
    for x,y,a,count in [(7,-3,12,4),(21,-3,-22,2),(12,9,21,4),(27,4,-17,3),
                         (39,-11,-3,5),(54,1,27,3),(58,-4,22,3),(72,9,-6,4),
                         (85,-7,-30,6),(23,23,112,6),(64,27,-3,7),(97,1,-17,5)]:
        dx,dy=cos(radians(a))*2.96,sin(radians(a))*2.96
        for i in range(count):
            z0,z1=ground(x,y),ground(x+dx,y+dy)
            pitch=degrees(atan2(z1-z0,2.96))
            obj=prop('Split rail','Paddocks',rail,xyz(x+dx/2,y+dy/2,(z0+z1)/2),a)
            obj.set_actor_rotation(Rot(0,pitch,a),False)
            obj.set_actor_scale3d(V(1/cos(radians(pitch)),1,1))
            x,y=x+dx,y+dy

def fit_cottages():
    """Update the existing Hearth actors in place. Inspect before saving."""
    from collections import defaultdict
    import hearth_weather
    import village_banks
    if not editor.get_editor_world().get_path_name().startswith(MAP+'.'):
        raise RuntimeError('Open Hearth Vale first')
    level=actors.get_all_level_actors()
    houses={a.get_actor_label():a for a in level if str(a.get_folder_path())=='Crofts'}
    lights=[a for a in level if isinstance(a,u.PointLight)]
    for number,(k,h) in enumerate(CROFT_SCALES,1):
        house=houses['Croft %02d'%number]
        if house.static_mesh_component.static_mesh.get_name() not in ('Cottage','TallCroft'):
            raise RuntimeError(house.get_actor_label())
        house.modify()
        house.set_actor_scale3d(V(k,k,h))
        u.log(f'HEARTH {house.get_actor_label()} step to lintel: {195*house.get_actor_scale3d().z:.1f} cm')

    for label,pos in window_lights():
        target=xyz(*pos)
        light,=[a for a in lights if a.get_actor_label()==label and
                hypot(*(a.get_actor_location()-target).to_tuple())<150]
        light.modify()
        light.set_actor_location(target,False,False)

    roofs=defaultdict(list)
    village_banks.eaves(roofs,houses)
    for path,poses in roofs.items():
        label='Eaves '+path.split('/')[-1]
        actor,=[a for a in level if a.actor_has_tag(village_banks.TAG) and a.get_actor_label()==label]
        group=actor.get_component_by_class(u.InstancedStaticMeshComponent)
        group.modify()
        if len(poses)!=group.get_instance_count() or not group.batch_update_instances_transforms(0,poses,True,True,True):
            raise RuntimeError('Cannot align '+label)
        u.log(f'HEARTH aligned {len(poses)} instances of {label}')
    hearth_weather.clear_steps()

def planting():
    rng=random.Random(381)
    rand=rng.uniform
    plants=plant_paths()
    oak='/Game/Dale/Broadleaf/tree_small_02_1k'
    fir=plants['trees'][0]
    trees={oak:[],fir:[]}
    def tree(x,y,h,kind=oak):
        s=h/(4.53 if kind==oak else 9.75)
        trees[kind].append(transform(x,y,ground(x,y)-.039*h,rand(-180,180),s,s,s))
    for t in [(6,8,12),(11,12,8),(4,-10,9),(33,-15,7),(38,18,8),(57,-26,12),
              (69,13,6),(78,-8,9),(104,16,10),(117,-32,12),(153,33,11),(214,10,8)]:
        tree(*t)
    for a,b,l,w,n in [(-57,-24,42,85,95),(39,-55,68,20,82),(63,62,85,24,85),
                      (143,-56,52,28,98),(194,70,88,36,108),(251,-95,65,46,89),
                      (310,142,84,54,96),(90,-175,165,78,140),(24,212,155,89,165)]:
        for _ in range(n):
            x,y=rand(a-l,a+l),rand(b-w,b+w)
            if offset(x,y)>6: tree(x,y,rand(6,17),rng.choice([oak,oak,fir]))
    groups('Copses',trees,solid=True)
    rocks={scan('IcelandicBoulder'):[],scan('IcelandicMossyRocks'):[]}
    for a,b,l,w,size,n in [(384,-55,84,24,22,85),(421,64,68,29,24,93),(530,-70,67,20,31,70),
                            (548,63,56,21,29,62),(269,47,60,21,8,33),(180,-51,42,8,7,22),
                            (11,12,5,3,1.4,10),(24,-16,3,2,1.3,8),(48,18,3,2,2,8)]:
        for _ in range(n):
            x,y=rand(a-l,a+l),rand(b-w,b+w)
            r=rand(.31,1.15)*size
            if offset(x,y)<r+4 or (x>456 and abs(y)<54+r*.4): continue
            k=rng.randrange(2)
            s=r/[2.56,3.02][k]
            rocks[list(rocks)[k]].append(transform(x,y,ground(x,y)-r*.23,rand(-180,180),s,s,s*rand(.7,1.65),rand(-24,24)))
    groups('Escarpment',rocks,solid=True)
    grass={k:[] for k in plants['meadow']+plants['dry'][:2]}
    for i in range(79000):
        x=rand(-22,125) if i<53000 else rand(125,466)
        y=lane(x)+rand(-32,32)
        d=offset(x,y)
        if d<rand(1.25,1.91): continue
        k=rng.choice(list(grass)[:2] if rng.random()<.975 else list(grass)[2:])
        s=rand(.87,1.7) if x<125 else rand(1.3,2.6)
        grass[k].append(transform(x,y,ground(x,y)-.046,rand(-180,180),s,s,rand(.56,1.32)+.24*sin(x+y)))
    groups('Bent grass',grass,10500,False)
    chips={scan('MossyStonesPack_0'+str(i)):[] for i in range(4)}
    for i in range(4900):
        x=rand(-9,461)
        y=lane(x)+rng.choice([-1,1])*rand(1.5,5.6)
        s=rand(.22,1.27)
        chips[rng.choice(list(chips))].append(transform(x,y,ground(x,y)-s*.055,rand(-180,180),s,s,s))
    groups('Shale',chips,6100,False)

def moonlight():
    for obj in actors.get_all_level_actors():
        if isinstance(obj,u.DirectionalLight):
            obj.set_actor_rotation(Rot(0,-39,-48),False)
            key=obj.get_component_by_class(u.DirectionalLightComponent)
            key.set_editor_properties(dict(intensity=4.35,light_source_angle=2.4))
            key.set_light_color(u.LinearColor(.34,.565,1.,1))
        if obj.get_actor_label()=='Village':
            obj.set_actor_rotation(Rot(0,4,2),False)
    for label,pos in window_lights():
        if label!='Window wash': continue
        light=spawn(u.PointLight,label,'Window light',xyz(*pos))
        comp=light.get_component_by_class(u.PointLightComponent)
        comp.set_mobility(u.ComponentMobility.MOVABLE)
        comp.set_light_color(u.LinearColor(1,.40,.12,1))
        comp.set_editor_properties(dict(intensity_units=u.LightUnits.CANDELAS,intensity=2.15,
            attenuation_radius=365.,source_radius=33.,cast_shadows=False,volumetric_scattering_intensity=.18))

def outcrops():
    # Broken ledges either side of the road catch the grazing light.
    rng=random.Random(1692)
    rand=rng.uniform
    slab=scan('IcelandicMossyRocks')
    stone=scan('IcelandicBoulder')
    shelves={slab:[],stone:[]}
    for x,y,length,bearing,span in [(226,-46,39,21,4),(247,-11,26,60,3),
        (274,-18,30,-16,6),(297,26,51,32,7),(318,2,26,27,4),(330,-42,43,-22,9),
        (359,-18,32,-45,6),(388,29,50,-18,8),(412,-36,38,-6,7),
        (425,27,49,46,9),(449,-19,26,-11,6),(465,17,23,14,6),
        (132,9,14,15,2),(189,19,27,35,4),(201,-37,24,9,3)]:
        for j in range(27):
            d=rand(-.5,.5)*length
            a=x+d*cos(radians(bearing))+rand(-3,3)
            b=y+d*sin(radians(bearing))+rand(-3,3)
            r=span*rand(.22,1.04)
            if offset(a,b)<r+3: continue
            key=stone if j%4==0 else slab
            s=r/(2.56 if key==stone else 3.02)
            shelves[key].append(transform(a,b,ground(a,b)-r*.17,bearing+rand(-21,21),s,s*.74,
                                           s*rand(.6,1.09),rand(-14,24),rand(-12,18)))
    groups('High ledges',shelves,solid=True)

def create():
    if assets.does_asset_exist(MAP): raise RuntimeError('Protecting existing Hearth level')
    if not levels.new_level(MAP): raise RuntimeError(MAP)
    path='/Game/Dale/SM_HearthVale'
    if assets.does_asset_exist(path):
        mesh=u.load_asset(path)
    else:
        mesh=u.DaleEditing.import_grid('SM_HearthVale',u.load_asset('/Game/Moonfall/M_AbbeyPath'),False)
        if not mesh or not assets.save_loaded_asset(mesh,False): raise RuntimeError(path)
    prop('The high road','Terrain',mesh,V()).set_editor_property('tags',['Terrain'])
    buildings()
    sky()
    planting()
    for label,x,yaw,pitch in [('Village',0,2,2),('Crossroads',49,9,6),('Ascent',210,6,16),('Gate',447,-16,29)]:
        y=lane(x)
        cam=spawn(u.CameraActor,label,'Waypoints',xyz(x,y,ground(x,y)+1.68),pitch,yaw)
        cam.set_editor_property('tags',[label])
    moonlight()
    outcrops()
    spawn(u.PlayerStart,'High pasture','Waypoints',xyz(0,0,ground(0,0)+1.1))
    editor.set_level_viewport_camera_info(xyz(0,0,ground(0,0)+1.68),Rot(0,4,2))
    levels.editor_set_game_view(True)
    save()
    u.log('HEARTH LEVEL SAVED')

if __name__=='__main__':
    create()
