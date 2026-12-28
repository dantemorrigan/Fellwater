"""Hearth Vale planting and weather pass. Distances are metres unless noted."""
import sys
from pathlib import Path
sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).resolve().parent))
from math import cos, sin, radians
from collections import defaultdict
from random import Random
import unreal as u
from dale import actors, levels, assets, spawn, xyz, groups, transform, plant_paths, editor, Rot, save
from hearth_survey import ground, lane, offset, PLOTS, CROFT_SCALES
from topography import smooth
from moonfall_materials import node, link, graph, props, sampler, save as save_material
from breeze import configure_distances

MAP='/Game/Hearth/Hearth'
FOLDERS={'Ridge groves','Thorn brakes','Pasture','Wild verge','Hollow mist'}
OAK='/Game/Dale/Broadleaf/tree_small_02_1k'

def turf():
    # Keep the Chapel's path mask and normal maps. Layer large scan detail
    # across the slopes so receding blade cards never reveal a flat colour.
    path='/Game/Hearth/M_Windward'
    if assets.does_asset_exist(path):
        return u.load_asset(path)
    mat=assets.duplicate_asset('/Game/Moonfall/M_AbbeyPath',path)
    base=graph.get_material_property_input_node(mat,props.MP_BASE_COLOR)
    def scan(key,scale,y):
        tex=u.load_asset('/Game/Materials/Landscape/Textures/'+key+'/T_'+key+'_A')
        sample=node(mat,'TextureSample',-785,y,texture=tex,sampler_type=sampler(tex))
        link(node(mat,'TextureCoordinate',-1030,y,u_tiling=scale,v_tiling=scale),sample,'Coordinates')
        return sample
    inputs={'Soil':base,'Heath':scan('GrassyLayer',.081,1720),'Tuft':scan('GrassyLayer',.293,2160),
            'Paint':node(mat,'VertexColor',-710,2560),'UV':node(mat,'TextureCoordinate',-710,2770),
            'Seconds':node(mat,'Time',-710,2980),'RangeCm':node(mat,'PixelDepth',-710,3160)}
    pins=[]
    for name in inputs:
        pin=u.CustomInput()
        pin.set_editor_property('input_name',name)
        pins.append(pin)
    code="""
float2 p = UV * 2.45;
float band = sin(dot(p,float2(.29,.17)) + 1.7*sin(p.y*.34) - Seconds*1.22);
float ripples = sin(p.x*1.43+p.y*.71 + band*2.3 - Seconds*2.7);
float gust = .066*band+.034*ripples;
float cover = 1.-smoothstep(.03,.88,Paint.r);
float farMix = smoothstep(1700.,13500.,RangeCm);
float shade = clamp(.56 + 1.65*Heath.g + 1.8*Tuft.g,.49,1.45);
float3 moss = lerp(float3(.54,.69,.62),float3(1.04,1.,.85),smoothstep(.055,.23,Heath.g));
float3 meadow = Soil * moss * (shade+gust) * (1.-.17*farMix);
return lerp(Soil,meadow,cover);
"""
    mix=node(mat,'Custom',-295,1780,description='Wind ripples and upland grass',inputs=pins,
             output_type=u.CustomMaterialOutputType.CMOT_FLOAT3,code=code)
    for name,src in inputs.items(): link(src,mix,name)
    return save_material(mat,{props.MP_BASE_COLOR:mix})

def weather():
    for obj in actors.get_all_level_actors():
        if isinstance(obj,u.ExponentialHeightFog):
            fog=obj.get_component_by_class(u.ExponentialHeightFogComponent)
            fog.set_editor_properties(dict(fog_density=.034,fog_height_falloff=.12,
                fog_inscattering_luminance=u.LinearColor(.049,.083,.162,1),fog_max_opacity=.76,
                start_distance=180.,volumetric_fog_distance=11400.,
                volumetric_fog_extinction_scale=1.85,volumetric_fog_scattering_distribution=.44))
        if isinstance(obj,u.DirectionalLight):
            light=obj.get_component_by_class(u.DirectionalLightComponent)
            light.set_editor_properties(dict(light_source_angle=1.2,volumetric_scattering_intensity=.63,
                dynamic_shadow_distance_movable_light=19500.,shadow_bias=.4,contact_shadow_length=6.))
        if isinstance(obj,u.PostProcessVolume):
            settings=obj.get_editor_property('settings')
            settings.set_editor_property('film_grain_intensity',0.)
            obj.set_editor_property('settings',settings)
    # Vary the size and altitude of successive banks; leave the high spire clear.
    banks=[(-15,8,17,.65),(11,-15,11,.73),(24,15,14,.69),(38,-7,11,.48),
        (47,26,18,1.1),(53,-23,23,1.05),(68,2,16,.68),(84,33,25,1.15),
        (88,-26,21,1.1),(107,0,25,.84),(126,-36,26,1.26),(142,24,29,.93),
        (160,-12,24,.77),(188,46,36,1.2),(197,-39,31,1.1),(223,-3,26,.8),
        (246,-44,29,1.12),(257,34,32,.86),(285,-15,24,.8),(307,25,31,1.14),
        (332,-36,32,1.1),(352,8,20,.74),(373,44,30,1.2),(392,-21,27,.95),
        (418,17,24,1.05),(439,-23,22,1.25),(451,12,17,.65),(466,-3,13,.66),
        (482,51,31,1.12),(494,-51,32,1.12),(565,38,29,.87),(563,-46,28,.83)]
    for i,(x,y,r,d) in enumerate(banks):
        obj=spawn(u.LocalFogVolume,'Drift %02d'%i,'Hollow mist',xyz(x,y,ground(x,y)+.55))
        obj.set_editor_property('tags',['ValeMist'])
        obj.set_actor_scale3d(u.Vector(r/5,r/5,r/5))
        fog=obj.get_component_by_class(u.LocalFogVolumeComponent)
        fog.set_mobility(u.ComponentMobility.MOVABLE)
        fog.set_editor_properties(dict(radial_fog_extinction=.085*d,height_fog_extinction=d,
            height_fog_falloff=540.,fog_albedo=u.LinearColor(.55,.73,1.,1),fog_phase_g=.27,
            fog_emissive=u.LinearColor(.011,.023,.048,1.)))

def clear_plot(x,y,pad):
    if x>466-pad and x<573+pad and abs(y)<48+pad: return False
    if -2<x<112 and abs(y)<42:
        return all((x-a)**2+(y-b)**2>(5.7*s+pad)**2 for a,b,_,s,_ in PLOTS)
    return True

def clear_steps():
    # Keep the surrounding grass, but clear stems and stones rooted in
    # the three treads. Do this after placement to preserve the random stream.
    batches=[a.get_component_by_class(u.InstancedStaticMeshComponent)
             for a in actors.get_all_level_actors()
             if str(a.get_folder_path()) in ('Pasture','Wild verge','Shale')]
    removed=0
    for (x,y,yaw,_,z),(k,_) in zip(PLOTS,CROFT_SCALES):
        a,b=cos(radians(yaw)),sin(radians(yaw))
        center=xyz(x+4.2*k*b,y-4.2*k*a,z)
        for group in batches:
            indices=[]
            for index in group.get_instances_overlapping_sphere(center,170*k,True):
                d=group.get_instance_transform(index,True).translation-center
                if abs(a*d.x+b*d.y)<108*k and abs(a*d.y-b*d.x)<85*k:
                    indices.append(index)
            if indices:
                group.modify()
                if not group.remove_instances(indices):
                    raise RuntimeError('Cannot clear the cottage steps')
                removed+=len(indices)
    u.log(f'HEARTH cleared {removed} instances from the steps')

def flora():
    p=plant_paths()
    rng=Random(83471)
    rand,choose=rng.uniform,rng.choice
    shrubs,trees,meadow,verge=[defaultdict(list) for _ in range(4)]
    def plant(batch,key,x,y,s,h,sink):
        batch[key].append(transform(x,y,ground(x,y)-sink,rand(-180,180),s,s,h))
    # Leave gaps in the tree line at each switchback. Lower, wind-pruned
    # crowns on the last shoulder retain the stepped silhouette of the keep.
    for a,b,l,w,n in [(-55,-5,49,86,63),(34,93,84,55,63),(108,-119,102,65,64),
        (162,33,35,14,16),(184,-51,40,18,32),(226,39,31,24,27),(251,-63,35,26,47),
        (269,-13,16,11,7),(285,70,42,36,42),(318,-64,46,26,36),(334,31,19,16,16),
        (371,-37,21,16,16),(399,54,46,32,29),(425,-61,38,19,19),
        (436,31,17,8,6),(515,-132,148,68,94),(558,120,133,56,122),
        (311,215,157,72,112),(305,-194,155,64,130),(650,0,69,127,86)]:
        for _ in range(n):
            x,y=a+rand(-l,l),b+rand(-w,w)
            if offset(x,y)<7 or not clear_plot(x,y,3): continue
            key=choose([OAK,OAK]+p['trees'])
            height=rand(4.3,11.6)*(1-.43*smooth(280,460,x))
            s=height/{OAK:4.53,p['trees'][0]:9.75,p['trees'][1]:16.72}[key]
            plant(trees,key,x,y,s*rand(.82,1.06),s,height*.055)
    groups('Ridge groves',trees,solid=True)

    # Long-lived shrub masses carry the mid and far slopes. Keep the
    # herb layer independent so its finer meshes can retire much earlier.
    for i in range(1850):
        a=rand(-93,603)
        b=lane(a)+choose([-1,1])*rand(3,12) if i<355 else rand(-146,146)
        if not clear_plot(a,b,1): continue
        length=rand(1.4,6.2)
        for j in range(rng.randint(2,6)):
            x,y=a+rand(-length,length),b+rand(-2.2,2.2)
            d=offset(x,y)
            if d<2.8 or not clear_plot(x,y,.5): continue
            s=rand(.32,1.07)*(.69+.52*smooth(5,23,d))
            plant(shrubs,choose(p['shrubs']),x,y,s,s*rand(.63,1.05),s*.16)
    groups('Thorn brakes',shrubs,0,False)

    for i in range(268000):
        if i<121000:
            x=rand(-28,471)
            y=lane(x)+rand(-18,18)
        elif i<220000:
            x,y=rand(-55,475),rand(-74,74)
        else:
            x,y=rand(-115,638),rand(-202,202)
        d=offset(x,y)
        if d<rand(1.28,1.89)-.33*smooth(95,184,x) or not clear_plot(x,y,-1.4): continue
        swell=.19*sin(x*.56+y*.92)+.13*cos(x*1.64-y*.62)+.09*sin(.34*y-.19*x)
        s=rand(.82,1.47)*(1+.65*smooth(6,34,d)+.48*smooth(43,92,d))
        key=choose(p['meadow'])
        plant(meadow,key,x,y,s,s*(.77+swell)*rand(.76,1.19),.031*s)
    groups('Pasture',meadow,15700,False)
    for i in range(7700):
        x=rand(-32,468)
        y=lane(x)+choose([-1,1])*rand(1.36,8.8) if i<4400 else rand(-64,64)
        family=choose(['grass','grass','dry','herbs','ferns','herbs'])
        for j in range(rng.randint(2,7)):
            a,b=x+rand(-.93,.93),y+rand(-.76,.76)
            if offset(a,b)<rand(1.2,1.67) or not clear_plot(a,b,-1): continue
            s=rand(.31,.79) if family!='herbs' else rand(.62,1.32)
            plant(verge,choose(p[family]),a,b,s,s*rand(.73,1.14),.023*s)
    groups('Wild verge',verge,7900,False)
    from hearth_ground import fit_grass
    fit_grass()
    configure_distances()

def apply():
    if not editor.get_editor_world().get_path_name().startswith(MAP+'.'):
        if not levels.load_level(MAP): raise RuntimeError(MAP)
    old=[a for a in actors.get_all_level_actors() if str(a.get_folder_path()) in FOLDERS|{'Bent grass'}]
    if old: actors.destroy_actors(old)
    terrain=next(a for a in actors.get_all_level_actors() if a.get_actor_label()=='The high road')
    terrain.static_mesh_component.set_material(0,turf())
    weather()
    flora()
    clear_steps()
    editor.set_level_viewport_camera_info(xyz(0,0,ground(0,0)+1.68),Rot(0,4,2))
    levels.editor_set_game_view(True)
    save()
    u.log('HEARTH WEATHER SAVED')

if __name__=='__main__': apply()
