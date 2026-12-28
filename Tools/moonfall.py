"""Layout and lighting operations for the saved Moonfall level, in metres."""
import unreal as u
from dale import assets, actors, levels, editor, spawn, save, xyz, Rot, V
from moonfall_survey import ground
import moonfall_materials as materials

MAP='/Game/Moonfall/Moonfall'
LOOKS={
    'Trail':(0,0,ground(0,0)+1.65,0,.5),
    'Porch':(17.76,3.06,ground(17.76,3.06)+1.66,-12,8),
    'Nave':(26.63,.28,3.63,149,1),
    'Copse':(16.9,-5.65,ground(16.9,-5.65)+1.65,43,9)
}

def require_map():
    if not editor.get_editor_world().get_path_name().startswith(MAP+'.'):
        raise RuntimeError('Open Moonfall before editing')

def clear(*folders):
    require_map()
    old=[a for a in actors.get_all_level_actors() if str(a.get_folder_path()) in folders]
    if old: actors.destroy_actors(old)

def focus(name='Trail'):
    x,y,z,yaw,pitch=LOOKS[name]
    actors.set_selected_level_actors([])
    levels.editor_set_game_view(True)
    editor.set_level_viewport_camera_info(xyz(x,y,z),Rot(0,pitch,yaw))
    levels.editor_invalidate_viewports()

def cameras():
    clear('Waypoints')
    for tag,(x,y,z,yaw,pitch) in LOOKS.items():
        camera=spawn(u.CameraActor,tag,'Waypoints',xyz(x,y,z),pitch,yaw)
        camera.set_editor_property('tags',[u.Name(tag)])
        camera.get_component_by_class(u.CameraComponent).set_editor_properties(
            dict(field_of_view=96.,constrain_aspect_ratio=False))
    spawn(u.PlayerStart,'Foot of the hill','Waypoints',xyz(0,0,1.12))

def prop(label,folder,mesh,pos,yaw=0,solid=True):
    if not mesh: raise RuntimeError('Missing mesh for '+label)
    actor=spawn(u.StaticMeshActor,label,folder,pos,0,yaw)
    comp=actor.static_mesh_component
    comp.set_static_mesh(mesh)
    comp.set_collision_profile_name('BlockAll' if solid else 'NoCollision')
    return actor

def land():
    clear('The hillside')
    path='/Game/Dale/SM_Moonfall'
    mat=materials.trail()
    if assets.does_asset_exist(path):
        mesh=u.load_asset(path)
    else:
        mesh=u.DaleEditing.import_grid('SM_Moonfall',mat,False)
        if not mesh or not assets.save_loaded_asset(mesh,False): raise RuntimeError(path)
    a=prop('Chapel path','The hillside',mesh,V())
    a.set_editor_property('tags',['Terrain'])

def heavens():
    clear('Firmament')
    mat=materials.sky()
    dome=prop('Full moon and moving cloud banks','Firmament',u.load_asset('/Engine/EngineSky/SM_SkySphere'),V(),solid=False)
    radius=dome.static_mesh_component.get_editor_property('static_mesh').get_bounds().sphere_radius
    dome.set_actor_scale3d(V(1,1,1)*(600000/radius))
    dome.static_mesh_component.set_material(0,mat)
    dome.static_mesh_component.set_cast_shadow(False)
    dome.static_mesh_component.set_visible_in_ray_tracing(False)

def lighting(vale=False):
    folder='Blue hour'
    if not vale: clear(folder)
    def light(kind,component,label,pos,pitch=0,yaw=0):
        obj=spawn(kind,label,folder,xyz(*pos),pitch,yaw)
        c=obj.get_component_by_class(component)
        c.set_mobility(u.ComponentMobility.MOVABLE)
        return c

    key=light(u.DirectionalLight,u.DirectionalLightComponent,'Cold light through the east oaks',(16,7,12),-56,-76)
    key.set_light_color(u.LinearColor(.265,.49,1,1))
    key.set_editor_properties(dict(intensity=2.5 if vale else 4.1,atmosphere_sun_light=False,light_source_angle=4.35,
        light_source_soft_angle=1.2,cast_shadows=True,cast_dynamic_shadows=True,
        contact_shadow_length_in_ws=True,contact_shadow_length=11.,contact_shadow_casting_intensity=1.,
        dynamic_shadow_distance_movable_light=11000.,dynamic_shadow_cascades=4,shadow_bias=.28,
        shadow_slope_bias=.42,volumetric_scattering_intensity=.38))
    sky=light(u.SkyLight,u.SkyLightComponent,'Blue skylight',(12,0,9))
    sky.set_editor_properties(dict(real_time_capture=False,cubemap_resolution=128,sky_distance_threshold=45000.,
        intensity=.87 if vale else 1.37,lower_hemisphere_color=u.LinearColor(.017,.021,.033,1)))
    sky.set_light_color(u.LinearColor(1.,.91,.8,1))
    sky.recapture_sky()

    # The key and portal lights cast shadows. The diffuse pools only model
    # bounced light and should not trace the canopy again for each pixel.
    def pool(name,pos,radius,intensity,color,scatter,shadow=False):
        source=light(u.PointLight,u.PointLightComponent,name,pos)
        source.set_editor_properties(dict(intensity_units=u.LightUnits.CANDELAS,intensity=intensity,
            attenuation_radius=100*radius,source_radius=58.,soft_source_radius=68.,cast_shadows=shadow,
            volumetric_scattering_intensity=scatter,specular_scale=.44))
        source.set_light_color(u.LinearColor(*color,1))
    if not vale:
        pool('Light across the lintel',(18.3,2.51,9.32),11.5,131,(.25,.46,1.),1.12,True)
        pool('Clearing in the mist',(22.6,6.75,4.73),6.48,21,(.34,.665,1.),.32)
        pool('Light on the shale',(5.42,.1,5.95),10.8,81,(.59,.77,.98),.25)
        pool('Light on the rise',(14.0,1.63,5.67),8.16,53,(.52,.74,.99),.52)
        pool('Light from the lancets',(26.1,2.16,3.97),5.2,6.2,(.38,.63,1.),.32)
    fog=spawn(u.ExponentialHeightFog,'Wet air',folder,V(0,0,158)).get_component_by_class(u.ExponentialHeightFogComponent)
    fog.set_editor_properties(dict(fog_density=.006 if vale else .092,fog_height_falloff=.52,start_distance=60.,fog_max_opacity=.87,
        fog_inscattering_luminance=u.LinearColor(.065,.113,.251,1.),fog_cutoff_distance=220000. if vale else 60000.,
        enable_volumetric_fog=True,volumetric_fog_distance=6400.,volumetric_fog_extinction_scale=1.73,
        volumetric_fog_scattering_distribution=.36,volumetric_fog_start_distance=54.,
        volumetric_fog_near_fade_in_distance=105.,volumetric_fog_albedo=u.Color(186,211,244,255)))
    for name,x,y,z,scale,density in [] if vale else [
        ('North hollow',32,6,4.27,2.38,1.08),('The yews',24,-10,3.8,2.12,1.28),
        ('East bank',19,10,3.11,1.39,1.14),('Lower grove',-10,-3,1.49,2.13,1.07),
        ('West bank',8,-10,2.62,1.79,1.19),('Windfall',4,13,2.51,1.96,1.09),
        ('Ditch at the bend',7.42,3.83,.87,.96,.56),('Cold moss',4.67,-3.68,.78,1.03,.74),
        ('Old stones',17.07,-1.95,2.06,1.14,.69),('Steps',19.88,5.18,2.25,.96,.46),
        ('The far eaves',30.26,-2.61,2.43,1.27,.82),('The low road',-3.35,2.34,.51,.84,.66)]:
        pocket=spawn(u.LocalFogVolume,name,folder,xyz(x,y,z))
        pocket.set_actor_scale3d(V(scale,scale,scale))
        c=pocket.get_component_by_class(u.LocalFogVolumeComponent)
        c.set_editor_properties(dict(radial_fog_extinction=density*.17,height_fog_extinction=density,
            height_fog_falloff=980. if scale<1.3 else 536.,fog_albedo=u.LinearColor(.51,.68,1.,1),fog_phase_g=.31,
            fog_emissive=u.LinearColor(.012,.026,.068,1.)))

    grade=spawn(u.PostProcessVolume,'Night negative',folder,xyz(12,1,6))
    settings=grade.get_editor_property('settings')
    values=dict(auto_exposure_method=u.AutoExposureMethod.AEM_MANUAL,
        auto_exposure_apply_physical_camera_exposure=False,auto_exposure_bias=.0,
        bloom_threshold=.30,bloom_intensity=.54,lens_flare_intensity=0.,film_grain_intensity=.17,
        color_saturation=u.Vector4(1.,1.,1.,.89),color_gain_shadows=u.Vector4(1.,1.,1.05,1.),
        color_offset_shadows=u.Vector4(.014,.011,.013,0.),color_gain_highlights=u.Vector4(.97,1.,1.115,1.),
        local_exposure_shadow_contrast_scale=.88,local_exposure_highlight_contrast_scale=.92,
        ambient_occlusion_radius_in_ws=True,ambient_occlusion_radius=44.,ambient_occlusion_bias=1.2,
        ambient_occlusion_power=2.34,ambient_occlusion_intensity=1.,ambient_occlusion_quality=78.,
        vignette_intensity=.28,motion_blur_amount=0.,screen_space_reflection_quality=82.)
    for k,v in values.items():
        settings.set_editor_property('override_'+k,True)
        settings.set_editor_property(k,v)
    grade.set_editor_properties(dict(unbound=True,settings=settings))

def create():
    if assets.does_asset_exist(MAP):
        if not levels.load_level(MAP): raise RuntimeError('Failed to open '+MAP)
    elif not levels.new_level(MAP):
        raise RuntimeError('Failed to create '+MAP)
    cameras()
    land()
    heavens()
    lighting()
    focus()
    save()
