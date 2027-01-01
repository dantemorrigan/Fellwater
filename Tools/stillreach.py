"""Install Stillreach once in Unreal Editor. Keep subsequent edits in the map."""
from math import cos, radians, sin
from pathlib import Path
from random import Random
import sys

sys.dont_write_bytecode = True
sys.path.insert(0,str(Path(__file__).resolve().parent))
import unreal as u
from dale import ROOT, actors, assets, editor, levels, scan, spawn, transform, xyz, V, Rot
from knight import fbx_options
from moonfall import prop
from stillreach_survey import EYE, VIEWS, height
from stillreach_materials import DEST, TOOLS, basalt, silt, weather, scud, figure
from stillreach_eclipse import eclipse
import stillreach_talus
import stillreach_motes
import stillreach_outcrops

MAP = DEST+'/Stillreach'


def preserve_silhouette(mesh):
    # The fallback is also used for surface traces and ray-traced shadows.
    # A reduced hull cuts across the projecting ledges.
    settings = mesh.get_editor_property('nanite_settings')
    settings.set_editor_properties(dict(fallback_target=u.NaniteFallbackTarget.PERCENT_TRIANGLES,
                                        fallback_percent_triangles=1.))
    mesh.set_editor_property('nanite_settings',settings)
    if not assets.save_loaded_asset(mesh,False): raise RuntimeError(mesh.get_name())


def import_fbx(name,kind,options,replace=False):
    path = DEST+'/'+name
    if not replace and assets.does_asset_exist(path): return u.load_asset(path)
    task = u.AssetImportTask()
    task.filename = str(ROOT/'Saved/StillreachImport'/(name+'.fbx'))
    task.destination_path = DEST
    task.destination_name = name
    task.automated = True
    task.replace_existing = task.replace_existing_settings = replace
    task.factory = u.FbxFactory()
    task.options = options
    TOOLS.import_asset_tasks([task])
    return next(m for m in task.get_objects() if isinstance(m,kind))


def model(name,coat,replace=False):
    path = DEST+'/'+name
    options = fbx_options(False)
    data = options.static_mesh_import_data
    data.build_nanite = name.endswith('Spire')
    data.vertex_color_import_option = u.VertexColorImportOption.REPLACE
    mesh = import_fbx(name,u.StaticMesh,options,replace)
    mesh.set_material(0,coat)
    if name.endswith('Spire'): preserve_silhouette(mesh)
    if name in ('SM_Outwash','SM_WestSpire','SM_EastSpire'):
        mesh.get_editor_property('body_setup').set_editor_property(
            'collision_trace_flag',u.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
    if not assets.save_loaded_asset(mesh,False): raise RuntimeError(path)
    box = mesh.get_bounding_box()
    u.log(f'Stillreach: {name} {mesh.get_num_triangles(0)} triangles {box.min} to {box.max}')
    return mesh


def convergence():
    options = fbx_options(True)
    options.skeleton = None
    options.skeletal_mesh_import_data.vertex_color_import_option = u.VertexColorImportOption.REPLACE
    body = import_fbx('SK_Watcher',u.SkeletalMesh,options)
    skeleton = body.get_editor_property('skeleton')
    slots = [s.copy() for s in body.get_editor_property('materials')]
    slots[0].set_editor_property('material_interface',figure())
    body.set_editor_property('materials',slots)
    clip = u.FbxImportUI()
    clip.automated_import_should_detect_type = False
    clip.original_import_type = clip.mesh_type_to_import = u.FBXImportType.FBXIT_ANIMATION
    clip.import_mesh = clip.import_materials = clip.import_textures = False
    clip.import_animations = True
    clip.skeleton = skeleton
    clip.anim_sequence_import_data.set_editor_properties(dict(
        convert_scene=True,convert_scene_unit=True,force_front_x_axis=False,
        use_default_sample_rate=False,custom_sample_rate=24,import_bone_tracks=True,
        snap_to_closest_frame_boundary=True))
    action = import_fbx('A_Convergence',u.AnimSequence,clip)
    # Only the joints move. FBX writes the animation-only root in a
    # different basis than the skin. Flight is handled by the actor.
    action.set_editor_property('force_root_lock',True)
    for item in (skeleton,body,action):
        if not assets.save_loaded_asset(item,False): raise RuntimeError(item.get_name())
    u.log(f'Stillreach: {action.get_play_length():.3f} s, {body.get_bounds()}')
    if abs(action.get_play_length()-24.)>.01: raise RuntimeError('Check the gesture frame rate')
    return body,action,eclipse()


def watcher(body,action,disc):
    actor = spawn(u.load_class(None,'/Script/Fellwater.StillreachWatcher'),'The Watcher','Cleft')
    actor.set_editor_property('gesture',action)
    skin = actor.get_editor_property('body')
    skin.set_skeletal_mesh_asset(body)
    # The skeletal FBX stores the bind transforms in the armature basis.
    # Keep the correction on the component so the clip and skin stay aligned.
    if body.get_bounds().origin.x<0:
        skin.set_relative_rotation(Rot(0,0,180.),False,False)
    skin.set_editor_property('bounds_scale',1.35)
    u.log(f'Stillreach: {skin.get_num_bones()} bones, {skin.get_bone_name(0)}')
    if skin.get_num_bones()!=33: raise RuntimeError('Check Watcher skeleton')
    ring = actor.get_editor_property('disc')
    ring.set_static_mesh(u.load_asset('/Engine/BasicShapes/Plane'))
    ring.set_material(0,disc)
    actor.get_editor_property('debris').set_static_mesh(u.load_asset(scan('IcelandicBoulder')))
    stillreach_motes.install()
    stillreach_talus.install()


def storm_lighting(sky):
    # Keep the sky above the deepest part of the basin as well as the strand.
    scene = {a.get_actor_label():a for a in actors.get_all_level_actors()
             if str(a.get_folder_path())=='Weather'}

    def fixture(kind,label,loc,pitch=0,yaw=0):
        obj = scene.get(label) or spawn(kind,label,'Weather',loc,pitch,yaw)
        if not isinstance(obj,kind): raise RuntimeError(label)
        obj.modify()
        return obj

    air = fixture(u.SkyAtmosphere,'Maritime atmosphere',xyz(0,0,-460))
    atmosphere = air.get_component_by_class(u.SkyAtmosphereComponent)
    atmosphere.set_editor_properties(dict(
        transform_mode=u.SkyAtmosphereTransformMode.PLANET_TOP_AT_COMPONENT_TRANSFORM,
        # Scattering coefficients are in inverse km. Keep the low sun
        # transmissive along the long, shallow path through the atmosphere.
        rayleigh_scattering_scale=.023,rayleigh_scattering=u.LinearColor(.29,.53,1.,1),
        mie_scattering_scale=.0058,mie_anisotropy=.71,
        sky_luminance_factor=u.LinearColor(1.24,1.39,1.55,1),
        aerial_pespective_view_distance_scale=.28,height_fog_contribution=.25))

    layer = fixture(u.VolumetricCloud,'Storm shelf',V()).get_component_by_class(u.VolumetricCloudComponent)
    layer.set_editor_properties(dict(layer_bottom_altitude=1.87,layer_height=2.96,
        tracing_max_distance=84.,tracing_start_max_distance=90.,
        view_sample_count_scale=1.96,shadow_view_sample_count_scale=.68,
        shadow_tracing_distance=4.2,sky_light_cloud_bottom_occlusion=.81,
        stop_tracing_transmittance_threshold=.015))
    layer.set_material(sky)

    source = fixture(u.DirectionalLight,'Silver lining',xyz(0,8,22))
    source.set_actor_rotation(Rot(0,-10.5,-155),False)
    sun = source.get_component_by_class(u.DirectionalLightComponent)
    sun.set_mobility(u.ComponentMobility.MOVABLE)
    sun.set_light_color(u.LinearColor(.875,.948,1.,1.))
    sun.set_editor_properties(dict(intensity=3.85,specular_scale=.51,
        atmosphere_sun_light=True,atmosphere_sun_light_index=0,forward_shading_priority=1,
        cloud_scattered_luminance_scale=u.LinearColor(.88,1.,1.16,1),
        atmosphere_sun_disk_color_scale=u.LinearColor(.00035,.00035,.00035,1),
        cast_cloud_shadows=True,cloud_shadow_strength=.73,cloud_shadow_on_surface_strength=.44,
        cloud_shadow_on_atmosphere_strength=.37,cloud_shadow_extent=10.,
        cloud_shadow_map_resolution_scale=1.,light_source_angle=1.03,
        light_source_soft_angle=.65,cast_shadows=True,cast_dynamic_shadows=True,
        dynamic_shadow_distance_movable_light=61000.,dynamic_shadow_cascades=4,shadow_bias=.33,
        shadow_slope_bias=.39,contact_shadow_length=.009,cast_volumetric_shadow=True,
        volumetric_scattering_intensity=.43))
    fill = fixture(u.DirectionalLight,'Skylight through rain',xyz(0,-8,18),-42,33)
    bounce = fill.get_component_by_class(u.DirectionalLightComponent)
    bounce.set_mobility(u.ComponentMobility.MOVABLE)
    bounce.set_light_color(u.LinearColor(.58,.71,.93,1))
    bounce.set_editor_properties(dict(intensity=.86,atmosphere_sun_light=False,cast_shadows=False,
        forward_shading_priority=0,specular_scale=0.,volumetric_scattering_intensity=0.))
    vault = fixture(u.SkyLight,'Storm bounce',xyz(640,0,180)).get_component_by_class(u.SkyLightComponent)
    vault.set_mobility(u.ComponentMobility.MOVABLE)
    vault.set_editor_properties(dict(real_time_capture=True,cubemap_resolution=128,sky_distance_threshold=820000.,
        intensity=1.58,lower_hemisphere_color=u.LinearColor(.024,.031,.043,1),volumetric_scattering_intensity=.51))
    fog = fixture(u.ExponentialHeightFog,'Inversion',xyz(1850,0,-297))
    fog.get_component_by_class(u.ExponentialHeightFogComponent).set_editor_properties(dict(
        fog_density=.0052,fog_height_falloff=.025,start_distance=220.,fog_max_opacity=.93,
        fog_inscattering_luminance=u.LinearColor(.143,.165,.199,1.),fog_cutoff_distance=0.,
        enable_volumetric_fog=True,volumetric_fog_distance=38000.,volumetric_fog_extinction_scale=1.64,
        volumetric_fog_scattering_distribution=.24,volumetric_fog_start_distance=175.,
        volumetric_fog_near_fade_in_distance=540.,volumetric_fog_albedo=u.Color(186,202,226,255)))


def update_weather():
    if not editor.get_editor_world().get_path_name().startswith(MAP+'.'):
        raise RuntimeError('Open Stillreach first')
    old = [a for a in actors.get_all_level_actors() if a.get_actor_label()=='Rain front'
           and str(a.get_folder_path())=='Weather' and isinstance(a,u.StaticMeshActor)]
    if old: actors.destroy_actors(old)
    for a in actors.get_all_level_actors():
        if isinstance(a,u.VolumetricCloud) and a.get_actor_label().startswith('Crosswind'):
            a.set_actor_label('Storm shelf')
    storm_lighting(weather())
    if not levels.save_current_level(): raise RuntimeError('Could not save Stillreach weather')
    u.log('Stillreach: saved volumetric sky')


def ground_mist():
    # Overlap low-density volumes above the folds on both sides of the
    # route. Exponential fog continues through and beyond all the volumes.
    for i,(x,y,r,weight) in enumerate([
        (-190,-133,278,.32),(-92,194,247,.29),(61,-47,116,.27),
        (134,81,175,.36),(224,-172,245,.42),(291,342,352,.41),
        (427,-474,359,.4),(489,46,298,.36),(693,-190,375,.53),
        (811,510,426,.46),(982,-658,450,.49),(1074,91,406,.48),
        (1289,-266,432,.49),(1451,492,478,.52),(1620,-607,535,.47),
        (1762,87,461,.47),(1910,-283,418,.46),(2115,422,478,.52),
        (2263,-81,413,.43),(2490,248,387,.48),(2676,-288,412,.46),
        (2950,16,418,.55),(1820,-1684,791,.51),(2086,1800,838,.54)]):
        bank = spawn(u.LocalFogVolume,f'Fog bank {i+1:02}','Weather/Low cloud',xyz(x,y,height(x,y)+r*.035))
        bank.set_actor_scale3d(V(r/5,r/5,r/5))
        bank.set_editor_property('tags',['ValeMist'])
        layer = bank.get_component_by_class(u.LocalFogVolumeComponent)
        layer.set_mobility(u.ComponentMobility.MOVABLE)
        layer.set_editor_properties(dict(radial_fog_extinction=weight*.009,height_fog_extinction=weight*.061,
            height_fog_falloff=520.,fog_albedo=u.LinearColor(.142,.183,.234,1),fog_phase_g=.053,
            fog_emissive=u.LinearColor(.001,.002,.003,1)))


def lighting(sky):
    storm_lighting(sky)
    ground_mist()
    grade = spawn(u.PostProcessVolume,'Pewter daylight','Weather',xyz(0,0,6))
    settings = grade.get_editor_property('settings')
    values = dict(auto_exposure_method=u.AutoExposureMethod.AEM_MANUAL,auto_exposure_bias=0.,
        auto_exposure_apply_physical_camera_exposure=False,bloom_threshold=.51,
        lens_flare_intensity=0.,color_saturation=u.Vector4(1.,1.,1.,.86),
        local_exposure_shadow_contrast_scale=1.,local_exposure_highlight_contrast_scale=1.,
        ambient_occlusion_radius_in_ws=True,ambient_occlusion_radius=72.,ambient_occlusion_bias=1.25,
        ambient_occlusion_power=1.6,ambient_occlusion_intensity=.84,ambient_occlusion_quality=72.,
        vignette_intensity=.27,screen_space_reflection_quality=78.)
    for key,value in values.items():
        settings.set_editor_property('override_'+key,True)
        settings.set_editor_property(key,value)
    grade.set_editor_properties(dict(unbound=True,settings=settings))


def downwind(mist):
    # Each layer follows the ground slope below one shelf or buttress.
    veils = []
    for x,y,h,w,l,angle in [
        (89,12,3,8,160,-5),(152,-66,3,15,246,12),(288,70,4,19,360,-8),
        (419,-164,6,22,392,13),(550,240,5,34,553,-9),(703,-92,11,28,784,-6),
        (1010,511,11,44,736,-14),(1193,-686,12,63,990,2),(1504,-199,18,91,871,8),
        (1712,682,15,88,1140,-5),(1845,-31,16,80,1433,4),(1987,-480,22,119,1134,6),
        (2129,611,32,195,1033,-10),(2200,19,33,151,1214,-4),(2296,-85,44,136,1292,10),
        (2370,420,63,188,1040,8),(2550,-8,45,146,568,-8),(2786,94,55,242,865,-16)]:
        veils.append(transform(x,y,height(x,y)+h,angle,w,l,1,80))
    component = u.DaleEditing.plant_group(spawn(u.Actor,'Crosswind','Weather/Low cloud'),
        u.load_asset('/Engine/BasicShapes/Plane'),veils,0,False,False)
    component.set_material(0,mist)


def margins():
    stillreach_talus.shingle()
    # Thatching grass in ragged seams along the braid. Leave the foreground
    # mostly bare, with short blades to reveal the direction of the wind.
    rng = Random(573)
    rand = rng.uniform
    plots = [[],[]]
    for x,y,length,width,bearing,scale in [
        (1,-5,8,2.1,-34,.41),(3.4,5,8,2.4,19,.42),(4,-2.4,5,1.,-14,.27),
        (5.1,1.4,5,.91,-5,.24),(8.5,-6,11,1.6,-18,.29),(12,12,19,2.1,-6,.36),
        (13.1,-4,15,1.2,4,.35),(19.8,0,28,2.3,-5,.51),(23,-28,16,3,0,.39),
        (28,15,28,3.,-17,.45),(33,-16,31,2.5,-9,.57),(48,8,28,3.,13,.42)]:
        a = radians(bearing)
        for i in range(int(length*width*7)):
            d,q = rand(-.5,.5)*length,rand(-.5,.5)*width
            xx,yy = x+sin(a)*d+cos(a)*q, y+cos(a)*d-sin(a)*q
            if abs(yy)<.94 and (xx<8 or xx>24): continue
            size = scale*rand(.48,1.25)
            plots[i%2].append(transform(xx,yy,height(xx,yy)-.026,rand(0,360),
                                         size*1.38,size*1.14,size,-6,rand(-9,9)))
    for label,poses in zip('AB',plots):
        grasses = spawn(u.Actor,'Sedge '+label,'Shore')
        grasses.set_editor_property('tags',['ShoreSedge'])
        clump = u.DaleEditing.plant_group(grasses,
            u.load_asset('/Game/Frostscape/Meshes/SM_Grass_'+label),poses,12200,True,False)
        clump.set_material(0,u.load_asset('/Game/Hearth/MI_NightGrass_'+label))
    stillreach_outcrops.install()


def approach():
    world = editor.get_editor_world()
    world.get_world_settings().set_editor_property('default_game_mode',u.load_class(None,'/Script/Fellwater.FellwaterGameMode'))
    spawn(u.PlayerStart,'Arrival','Lookouts',xyz(0,0,1.1))
    trace = (u.TraceTypeQuery.ECC_VISIBILITY,False,[],u.DrawDebugTrace.NONE,True)
    def floor(x,y,precise=False):
        z = height(x,y)
        hit = u.SystemLibrary.line_trace_single(world,xyz(x,y,z+2),xyz(x,y,z-2),*trace)
        if not hit: raise RuntimeError(f'Outwash missing at {x}, {y}')
        if not precise: return z
        low,high = z-2,z+2
        for _ in range(12):
            mid = (low+high)/2
            if u.SystemLibrary.line_trace_single(world,xyz(x,y,z+2),xyz(x,y,mid),*trace):
                low = mid
            else:
                high = mid
        return high
    for tag,(x,y,pitch,yaw) in VIEWS.items():
        z = floor(x,y,True)
        camera = spawn(u.CameraActor,tag,'Lookouts',xyz(x,y,z+EYE),pitch,yaw)
        camera.set_editor_property('tags',[tag])
        camera.get_component_by_class(u.CameraComponent).set_editor_properties(dict(
            field_of_view=96.,constrain_aspect_ratio=False))
    blocks = []
    last = None
    for i in range(1481):
        x = 2*i
        pt = xyz(x,0,floor(x,0)+1.04)
        if last and u.SystemLibrary.capsule_trace_single(world,last,pt,32.,71.,*trace):
            blocks.append(x)
        last = pt
    u.log(f'Stillreach: 2960 m ground, obstacles {len(blocks)} {blocks[:10]}')
    actors.set_selected_level_actors([])
    levels.editor_set_game_view(True)
    editor.set_level_viewport_camera_info(xyz(0,0,EYE),Rot(0,VIEWS['Strand'][2],0))
    levels.editor_invalidate_viewports()


def build():
    if assets.does_asset_exist(MAP): raise RuntimeError('Edit the saved Stillreach level directly')
    if not assets.does_asset_exist('/Game/Dale/M_LensDiffusion'):
        raise RuntimeError('Missing the shared lens filter')
    u.SystemLibrary.execute_console_command(editor.get_editor_world(),'Interchange.FeatureFlags.Import.FBX 0')
    sky,mist,stone = weather(),scud(),basalt()
    land = model('SM_Outwash',silt())
    left,right = model('SM_WestSpire',stone),model('SM_EastSpire',stone)
    water = model('SM_Shallows',u.load_asset('/Game/Dale/M_Stream'))
    giant = convergence()
    if not levels.new_level(MAP): raise RuntimeError(MAP)
    prop('Outwash plain','Basin',land,V())
    prop('West spire','Basin',left,V())
    prop('East spire','Basin',right,V())
    prop('The braid','Shore',water,V(),solid=False)
    watcher(*giant)
    lighting(sky)
    downwind(mist)
    margins()
    approach()
    if not levels.save_current_level(): raise RuntimeError('Save failed')
    u.log('Stillreach: saved '+MAP)


if __name__=='__main__':
    build()
