"""Final lighting pass on an existing level, after the survey and weather tools."""
import unreal as u
from dale import actors, editor, xyz, Rot


def chapel_windows(scene, refresh_dust):
    from vespers_site import world
    import vespers_dust

    # In the Vespers survey the right wall faces world +X. Keep both beams
    # parallel and place their origins just inside the two stone reveals.
    windows = {'Shaft at the threshold': 3.65, 'Shaft across the choir': 8.35}
    for actor in scene:
        name = actor.get_actor_label()
        if isinstance(actor, u.SpotLight) and name in windows:
            x = windows.pop(name)
            actor.modify()
            actor.set_actor_location_and_rotation(xyz(*world(x, 3.27, 2.66)),
                                                  Rot(0, -29.45, -162.15), False, False)
            lamp = actor.get_component_by_class(u.SpotLightComponent)
            lamp.modify()
            lamp.set_light_color(u.LinearColor(.398, .63, 1., 1.))
            lamp.set_editor_properties(dict(intensity=184., attenuation_radius=870.,
                inner_cone_angle=8., outer_cone_angle=16., source_radius=14.,
                soft_source_radius=18., cast_shadows=True, cast_volumetric_shadow=True,
                volumetric_scattering_intensity=1.54, specular_scale=.26))
    if windows:
        raise RuntimeError('Missing window lights ' + str(windows))
    if not refresh_dust:
        return
    old = [a for a in scene if a.actor_has_tag('Vespers') and
           a.get_actor_label() in ('Dust in the lancets', 'Chancel haze')]
    if old:
        actors.destroy_actors(old)
    vespers_dust.install()


def lens(volume, exposure, gamma, occlusion, saturation):
    volume.modify()
    settings = volume.get_editor_property('settings')
    # Hold the black point while opening the lower midtones. Keep the
    # manual meter so a bright window or a torch cannot darken the path.
    values = dict(auto_exposure_bias=exposure, color_gamma_shadows=u.Vector4(1., 1., 1., gamma),
                  color_saturation=u.Vector4(1., 1., 1., saturation),
                  ambient_occlusion_power=occlusion, local_exposure_shadow_contrast_scale=.86)
    for key, value in values.items():
        settings.set_editor_property('override_' + key, True)
        settings.set_editor_property(key, value)
    volume.set_editor_property('settings', settings)


def apply_current(refresh_dust=True):
    scene = actors.get_all_level_actors()
    level = editor.get_editor_world().get_name()
    sun, = [a for a in scene if isinstance(a, u.DirectionalLight)]
    sky, = [a.get_component_by_class(u.SkyLightComponent) for a in scene if isinstance(a, u.SkyLight)]
    key = sun.get_component_by_class(u.DirectionalLightComponent)
    for obj in (sun, key, sky):
        obj.modify()
    # Small contact distances preserve thin pine boughs in the penumbra.
    key.set_editor_properties(dict(contact_shadow_length_in_ws=True, contact_shadow_length=5.,
                                   contact_shadow_non_casting_intensity=0., cast_volumetric_shadow=True))
    grade, = [a for a in scene if isinstance(a, u.PostProcessVolume) and a.get_editor_property('unbound')]
    # The foliage shadows need diffuse skylight, especially under the oaks.
    # Keep the captured sky out of the dense mist in proportion to its gain.
    if level in ('Blackwater', 'GreenForest'):
        # The upper edge of the western break catches the ridge through the firs.
        sun.set_actor_rotation(Rot(0, -33.65, 172.0), False)
        key.set_light_color(u.LinearColor(1., .921, .806, 1.))
        key.set_editor_properties(dict(intensity=5.71, light_source_angle=2.22,
                                        volumetric_scattering_intensity=.38))
        sky.set_light_color(u.LinearColor(.973, .91, 1., 1.))
        sky.set_editor_properties(dict(intensity=2.09 if level == 'GreenForest' else 2.28,
            lower_hemisphere_color=u.LinearColor(.037, .049, .053, 1.), volumetric_scattering_intensity=.52))
        lens(grade, exposure=.10, gamma=1.107, occlusion=1.90, saturation=.81)
        settings = grade.get_editor_property('settings')
        settings.set_editor_property('override_color_gain_shadows', True)
        settings.set_editor_property('color_gain_shadows', u.Vector4(.94, .972, 1.06, 1.))
        grade.set_editor_property('settings', settings)
    elif level == 'Moonfall':
        sun.set_actor_rotation(Rot(0, -31., -135.), False)
        key.set_light_color(u.LinearColor(.56, .74, 1., 1.))
        key.set_editor_properties(dict(intensity=5.28, light_source_angle=1.9,
                                        volumetric_scattering_intensity=.32))
        sky.set_light_color(u.LinearColor(1., .875, .91, 1.))
        sky.set_editor_properties(dict(intensity=3.26, volumetric_scattering_intensity=.34,
            lower_hemisphere_color=u.LinearColor(.051, .076, .127, 1.)))
        lens(grade, exposure=.25, gamma=1.105, occlusion=1.93, saturation=.72)
    elif level == 'Hearth':
        sun.set_actor_rotation(Rot(0, -29.45, -162.15), False)
        key.set_light_color(u.LinearColor(.51, .72, 1., 1.))
        key.set_editor_properties(dict(intensity=3.78, light_source_angle=1.85,
                                        volumetric_scattering_intensity=.31))
        sky.set_light_color(u.LinearColor(.98, .98, .82, 1.))
        sky.set_editor_properties(dict(intensity=3.52, volumetric_scattering_intensity=.27,
            lower_hemisphere_color=u.LinearColor(.059, .083, .128, 1.)))
        lens(grade, exposure=.22, gamma=1.117, occlusion=1.82, saturation=.84)
    elif level == 'Fellwater':
        # Keep the warm rim on the beck. Its glints are already close to white.
        sky.set_editor_properties(dict(intensity=1.48, lower_hemisphere_color=u.LinearColor(.027, .038, .033, 1.)))
        lens(grade, exposure=.10, gamma=1.035, occlusion=2.12, saturation=.86)
    else:
        raise RuntimeError('Unexpected level ' + level)

    practicals = {'Window wash', 'Votive window', 'The remaining taper', 'Amber on the altar'}
    hidden = []
    for actor in scene:
        if isinstance(actor, u.LocalFogVolume):
            air = actor.get_component_by_class(u.LocalFogVolumeComponent)
            air.modify()
            air.set_editor_property('fog_emissive', u.LinearColor(0., 0., 0., 1.))
            if level == 'Hearth' and actor.actor_has_tag('ValeMist'):
                air.set_editor_properties(dict(fog_albedo=u.LinearColor(.32, .465, .60, 1.), fog_phase_g=.17))
        if not isinstance(actor, (u.PointLight, u.SpotLight)):
            continue
        name = actor.get_actor_label()
        if level == 'Hearth' and name in ('Shaft at the threshold', 'Shaft across the choir'):
            continue
        lamp = actor.get_component_by_class(u.LightComponent)
        lamp.modify()
        lamp.set_editor_property('volumetric_scattering_intensity', 0.)
        if level == 'Hearth' and (name in practicals or name.startswith('Candle spill')):
            lamp.set_editor_property('specular_scale', .21)
            # These are the actual window and wick positions, never road fills.
            lamp.set_editor_property('intensity', {'Window wash': 7.8, 'Votive window': 6.2,
                'The remaining taper': 4.3, 'Amber on the altar': 7.4}.get(name, 9.2))
        else:
            # Keep the original authoring handles available in the Outliner.
            lamp.set_visibility(False)
            hidden.append(name)
    if level == 'Hearth':
        from hearth_veil import update_veil
        update_veil()
        chapel_windows(scene, refresh_dust)
    sky.recapture_sky()
    u.log(f'LIGHTING {level} key={sun.get_actor_rotation()} disabled {len(hidden)} fills {hidden}')
