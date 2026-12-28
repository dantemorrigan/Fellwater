"""Unreal authoring passes for the saved Blackwater Wood level."""
from pathlib import Path
import sys
sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import unreal as u
from dale import actors, assets, editor, levels, save, spawn, xyz, Rot, V
from blackwater_survey import VIEWS, ground
import blackwater_materials as materials

MAP = '/Game/Blackwater/Blackwater'
C = u.LinearColor

def clear(*folders):
    if editor.get_editor_world().get_path_name().split('.')[0] != MAP:
        raise RuntimeError('Open Blackwater Wood first')
    previous = [a for a in actors.get_all_level_actors() if str(a.get_folder_path()) in folders]
    if previous:
        actors.destroy_actors(previous)

def focus(name='Bough'):
    x,y,yaw,pitch = VIEWS[name]
    actors.set_selected_level_actors([])
    levels.editor_set_game_view(True)
    editor.set_level_viewport_camera_info(xyz(x,y,ground(x,y)+1.65),Rot(0,pitch,yaw))
    levels.editor_invalidate_viewports()

def base():
    if not assets.does_asset_exist(MAP):
        if not levels.new_level(MAP):
            raise RuntimeError('Could not create level')
    clear('Trail','Lookouts')
    mat = materials.trail()
    path = '/Game/Dale/SM_Blackwater'
    if not assets.does_asset_exist(path):
        mesh = u.DaleEditing.import_grid('SM_Blackwater',mat,False)
        if not mesh or not assets.save_loaded_asset(mesh,False):
            raise RuntimeError('Build the Blackwater survey first')
    terrain = spawn(u.StaticMeshActor,'The rain trail','Trail')
    terrain.static_mesh_component.set_editor_property('can_ever_affect_navigation',False)
    terrain.static_mesh_component.set_static_mesh(u.load_asset(path))
    terrain.static_mesh_component.set_collision_profile_name('BlockAll')
    terrain.set_editor_property('tags',['Terrain'])
    for tag,(x,y,yaw,pitch) in VIEWS.items():
        cam = spawn(u.CameraActor,tag,'Lookouts',xyz(x,y,ground(x,y)+1.65),pitch,yaw)
        cam.set_editor_property('tags',[tag])
        cam.get_component_by_class(u.CameraComponent).set_editor_properties(
            dict(field_of_view=78.,constrain_aspect_ratio=False))
    spawn(u.PlayerStart,'Woodland entrance','Lookouts',xyz(0,0,ground(0,0)+1.15))
    lighting()
    focus()
    save()

def lighting():
    folder = 'Last light'
    clear(folder,'Moving mist')
    dome = spawn(u.StaticMeshActor,'Rain clouds','Last light')
    sky = u.load_asset('/Engine/EngineSky/SM_SkySphere')
    dome.static_mesh_component.set_static_mesh(sky)
    dome.set_actor_scale3d(V(1,1,1)*(600000/sky.get_bounds().sphere_radius))
    dome.static_mesh_component.set_material(0,materials.sky())
    dome.static_mesh_component.set_cast_shadow(False)
    dome.static_mesh_component.set_visible_in_ray_tracing(False)
    dome.static_mesh_component.set_collision_profile_name('NoCollision')
    def source(kind,component,label,pos,pitch=0,yaw=0):
        obj = spawn(kind,label,folder,xyz(*pos),pitch,yaw)
        light = obj.get_component_by_class(component)
        light.set_mobility(u.ComponentMobility.MOVABLE)
        return light

    sun = source(u.DirectionalLight,u.DirectionalLightComponent,'Break in the western cloud',(19,1,16),-32,166)
    sun.set_light_color(C(.64,.91,.98,1))
    sun.set_editor_properties(dict(intensity=3.75,atmosphere_sun_light=False,light_source_angle=4.6,
        light_source_soft_angle=1.1,cast_shadows=True,cast_dynamic_shadows=True,
        contact_shadow_length_in_ws=True,contact_shadow_length=18.,contact_shadow_casting_intensity=1.,
        dynamic_shadow_distance_movable_light=8400.,dynamic_shadow_cascades=4,shadow_bias=.23,
        shadow_slope_bias=.38,volumetric_scattering_intensity=.68))
    fill = source(u.SkyLight,u.SkyLightComponent,'Reflected sky',(7,-3,9))
    fill.set_editor_properties(dict(real_time_capture=False,cubemap_resolution=256,sky_distance_threshold=45000.,
        intensity=.82,lower_hemisphere_color=C(.005,.012,.009,1)))
    fill.set_light_color(C(.78,.96,.94,1))
    fill.recapture_sky()
    for name,x,y,z,r,power in [('Rainlight',3.42,-.74,4.33,6.9,24),('Under the arch',7.78,-.48,6.1,9.7,63),('Silver glade',15,-1.5,6.8,12,165),
            ('Reflection on shale',6.47,.91,2.98,5.3,7),('Light between pines',19.87,-.42,3.7,7.7,33),
            ('Blackwater hollow',25,1,6.4,10,73),('Broken fir',36,-2,7.2,12,64),('Ridge',52,-2,9,13,49),
            ('Wet bark',32.74,-3.48,3.15,6.4,17),('The ascent',42.9,-.9,6.1,9.3,86)]:
        pool = source(u.PointLight,u.PointLightComponent,name,(x,y,z))
        pool.set_editor_properties(dict(intensity_units=u.LightUnits.CANDELAS,intensity=power,
            attenuation_radius=100*r,source_radius=92.,soft_source_radius=136.,cast_shadows=False,
            volumetric_scattering_intensity=.36,specular_scale=.92))
        pool.set_light_color(C(.61,.86,.89,1))
    fog = spawn(u.ExponentialHeightFog,'Cold wet air',folder,xyz(11,0,2)).get_component_by_class(u.ExponentialHeightFogComponent)
    fog.set_editor_properties(dict(fog_density=.117,fog_height_falloff=.33,start_distance=130.,fog_max_opacity=.96,
        fog_inscattering_luminance=C(.073,.145,.164,1),fog_cutoff_distance=44000.,
        enable_volumetric_fog=True,volumetric_fog_distance=8700.,volumetric_fog_extinction_scale=2.12,
        volumetric_fog_scattering_distribution=.48,volumetric_fog_start_distance=82.,
        volumetric_fog_near_fade_in_distance=106.,volumetric_fog_albedo=u.Color(177,210,214,255)))
    for i,(x,y,z,r,density) in enumerate([
            (15,-2,3.7,8.8,1.32),(21,5,1.6,10,1.25),(22,-11,3,12,.94),(31,-7,2,8,.86),
            (38,5,3,9,1.15),(49,-8,5,11,1.04),(56,8,4.5,9,.97),(64,-3,6.7,10,1.1),
            (-7,-3,2.2,7,.82),(3,11,2.5,7,.89),(6,-10,1.6,7,.73),
            (9.6,2.58,.65,3.8,.43),(24,-2,-.68,4.8,.61),(33,1,.44,4.6,.49),(48,2,2.49,4.9,.57)]):
        cloud = spawn(u.LocalFogVolume,'Mist %02d'%i,'Moving mist',xyz(x,y,z))
        cloud.set_editor_property('tags',['ValeMist'])
        cloud.set_actor_scale3d(V(r/5,r/5,r/5))
        c = cloud.get_component_by_class(u.LocalFogVolumeComponent)
        c.set_mobility(u.ComponentMobility.MOVABLE)
        c.set_editor_properties(dict(radial_fog_extinction=density*.13,height_fog_extinction=density,
            height_fog_falloff=870. if r<5 else 510.,fog_albedo=C(.62,.81,.84,1),fog_phase_g=.33,
            fog_emissive=C(.046,.078,.09,1)))
    grade = spawn(u.PostProcessVolume,'Deep spruce',folder,xyz(10,1,5))
    settings = grade.get_editor_property('settings')
    values = dict(auto_exposure_method=u.AutoExposureMethod.AEM_MANUAL,
        auto_exposure_apply_physical_camera_exposure=False,auto_exposure_bias=-.17,
        bloom_threshold=.39,bloom_intensity=.33,lens_flare_intensity=0.,film_grain_intensity=.13,
        color_saturation=u.Vector4(1.,1.,1.,.76),color_gain_shadows=u.Vector4(.83,1.,1.,.99),
        color_offset_shadows=u.Vector4(.007,.011,.011,0.),color_gain_highlights=u.Vector4(.91,1.,1.02,1.),
        local_exposure_shadow_contrast_scale=.92,local_exposure_highlight_contrast_scale=.95,
        ambient_occlusion_radius_in_ws=True,ambient_occlusion_radius=71.,ambient_occlusion_bias=1.1,
        ambient_occlusion_power=2.42,ambient_occlusion_intensity=1.,ambient_occlusion_quality=85.,
        vignette_intensity=.39,motion_blur_amount=0.,screen_space_reflection_quality=95.)
    for k,v in values.items():
        settings.set_editor_property('override_'+k,True)
        settings.set_editor_property(k,v)
    grade.set_editor_properties(dict(unbound=True,settings=settings))
    actors.set_selected_level_actors([])

def plant():
    import blackwater_woods
    blackwater_woods.canopy()
    blackwater_woods.boughs()
    focus()

def detail():
    import blackwater_woods
    blackwater_woods.floor()
    focus()

def finish():
    for obj in actors.get_all_level_actors():
        if obj.actor_has_tag('Terrain') and isinstance(obj,u.StaticMeshActor):
            obj.static_mesh_component.set_editor_property('can_ever_affect_navigation',False)
    focus()
    save()

if __name__ == '__main__':
    base()
    plant()
    detail()
    finish()
