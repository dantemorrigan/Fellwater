"""Tune the existing Fellwater daylight actors. Save the level after apply()."""

import unreal as ue

import dale


def cloud_cover(cloud):
    # Keep the instance path used by the original level and its wind settings.
    path = '/Game/Dale/MI_FairWeather'
    if dale.assets.does_asset_exist(path):
        mat = ue.load_asset(path)
    else:
        mat = dale.assets.duplicate_asset('/Engine/EngineSky/VolumetricClouds/m_SimpleVolumetricCloud_Inst', path)
    for name, value in {'Cloud_GlobalCoverage': .095, 'Cloud_GlobalDensity': .038,
                        'Layout_CloudGlobalScale': 116.}.items():
        if not ue.MaterialEditingLibrary.set_material_instance_scalar_parameter_value(mat, name, value):
            raise RuntimeError(f'Could not adjust {path}.{name}')
    if not dale.assets.save_loaded_asset(mat, False):
        raise RuntimeError(f'Could not save {path}')
    cloud.set_editor_properties(dict(layer_bottom_altitude=.92, layer_height=2.65,
                                     view_sample_count_scale=.82, shadow_view_sample_count_scale=.55))
    cloud.set_material(mat)


def exposure(volume):
    settings = volume.get_editor_property('settings')
    values = dict(
        auto_exposure_method=ue.AutoExposureMethod.AEM_MANUAL,
        auto_exposure_apply_physical_camera_exposure=False, auto_exposure_bias=.24,
        bloom_intensity=.36, bloom_threshold=.94, lens_flare_intensity=0.,
        color_saturation=ue.Vector4(1., 1., 1., .79),
        color_gain_shadows=ue.Vector4(.965, 1., 1.045, 1.),
        color_gain_highlights=ue.Vector4(.985, 1., 1.02, 1.),
        local_exposure_shadow_contrast_scale=.78, local_exposure_highlight_contrast_scale=.81,
        ambient_occlusion_radius_in_ws=True, ambient_occlusion_radius=32.,
        ambient_occlusion_bias=1.4, ambient_occlusion_power=2.25,
        ambient_occlusion_intensity=.97, ambient_occlusion_quality=68.,
        vignette_intensity=.16, motion_blur_amount=0., screen_space_reflection_quality=85.)
    for name, value in values.items():
        settings.set_editor_property('override_' + name, True)
        settings.set_editor_property(name, value)
    volume.set_editor_properties(dict(unbound=True, settings=settings))


def apply():
    dale.require_level()
    lights = {a.get_actor_label(): a for a in dale.actors.get_all_level_actors()
              if str(a.get_folder_path()) == 'Daylight'}
    sun = lights['Afternoon sun']
    key = sun.get_component_by_class(ue.DirectionalLightComponent)
    sky = lights['Open sky'].get_component_by_class(ue.SkyLightComponent)
    mist = lights['Valley air'].get_component_by_class(ue.ExponentialHeightFogComponent)
    cloud = lights['Cumulus'].get_component_by_class(ue.VolumetricCloudComponent)
    grade = lights['Daylight exposure']
    for obj in (sun, key, sky, mist, cloud, grade):
        obj.modify()

    # Cross the lane at an angle so the mask catches light under the brow.
    # Limit the cloud attenuation to keep a directional shadow under thick cover.
    key.set_mobility(ue.ComponentMobility.MOVABLE)
    sun.set_actor_rotation(ue.Rotator(0., -36., -51.), False)
    key.set_editor_properties(dict(
        atmosphere_sun_light=True, intensity=5.95, use_temperature=True, temperature=7200.,
        light_source_angle=4.1, light_source_soft_angle=1.8, shadow_source_angle_factor=1.12,
        enable_light_shaft_bloom=False, enable_light_shaft_occlusion=False,
        cast_cloud_shadows=True, cloud_shadow_strength=.4, cloud_shadow_on_surface_strength=.36,
        cloud_shadow_extent=3., cloud_shadow_map_resolution_scale=.5,
        volumetric_scattering_intensity=.95, cast_shadows=True, cast_dynamic_shadows=True,
        contact_shadow_length_in_ws=True, contact_shadow_length=8.,
        contact_shadow_casting_intensity=1., contact_shadow_non_casting_intensity=.26,
        dynamic_shadow_distance_movable_light=18000., dynamic_shadow_cascades=4,
        cascade_distribution_exponent=3.2, cascade_transition_fraction=.15,
        shadow_bias=.36, shadow_slope_bias=.4))

    sky.set_mobility(ue.ComponentMobility.MOVABLE)
    sky.set_editor_properties(dict(real_time_capture=True, intensity=1.95, cubemap_resolution=128,
                                   lower_hemisphere_color=ue.LinearColor(.022, .025, .024, 1.)))
    sky.set_light_color(ue.LinearColor(.87, .94, 1., 1.))
    mist.set_editor_properties(dict(
        fog_density=.029, fog_height_falloff=.24, start_distance=95., fog_max_opacity=.47,
        fog_inscattering_luminance=ue.LinearColor(.48, .54, .60, 1.),
        enable_volumetric_fog=True, volumetric_fog_distance=8200., volumetric_fog_extinction_scale=1.54,
        volumetric_fog_scattering_distribution=.32, volumetric_fog_start_distance=38.,
        volumetric_fog_near_fade_in_distance=80.))
    exposure(grade)
    cloud_cover(cloud)
    ue.log('Fellwater daylight updated: overcast sky, 8 cm contact shadows and valley mist')
