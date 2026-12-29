"""Final lighting pass on an existing level, after the survey and weather tools."""
import unreal as u
from dale import actors, editor, xyz, Rot


def chapel_windows(scene):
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
            lamp.set_editor_properties(dict(intensity=148., attenuation_radius=840.,
                inner_cone_angle=8., outer_cone_angle=16., source_radius=14.,
                soft_source_radius=18., cast_shadows=True, cast_volumetric_shadow=True,
                volumetric_scattering_intensity=2.35, specular_scale=.32))
    if windows:
        raise RuntimeError('Missing window lights ' + str(windows))
    old = [a for a in scene if a.actor_has_tag('Vespers') and
           a.get_actor_label() in ('Dust in the lancets', 'Chancel haze')]
    if old:
        actors.destroy_actors(old)
    vespers_dust.install()


def apply_current():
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
    if level in ('Blackwater', 'GreenForest'):
        sky.set_editor_property('intensity', 1.14)
        key.set_editor_properties(dict(intensity=3.5, light_source_angle=2.4,
                                        volumetric_scattering_intensity=.39))
    elif level == 'Moonfall':
        sun.set_actor_rotation(Rot(0, -31., -135.), False)
        key.set_editor_properties(dict(intensity=3.45, light_source_angle=1.75,
                                        volumetric_scattering_intensity=.36))
        sky.set_editor_property('intensity', .96)
    elif level == 'Hearth':
        sun.set_actor_rotation(Rot(0, -29.45, -162.15), False)
        key.set_editor_properties(dict(intensity=2.65, light_source_angle=1.65,
                                        volumetric_scattering_intensity=.43))
        # Cool sky bounce keeps the unlit side of the gate readable.
        sky.set_editor_properties(dict(intensity=1.68, lower_hemisphere_color=u.LinearColor(.014,.022,.036,1.)))
    elif level != 'Fellwater':
        raise RuntimeError('Unexpected level ' + level)

    practicals = {'Window wash', 'Votive window', 'The remaining taper', 'Amber on the altar'}
    hidden = []
    for actor in scene:
        if isinstance(actor, u.LocalFogVolume):
            air = actor.get_component_by_class(u.LocalFogVolumeComponent)
            air.modify()
            air.set_editor_property('fog_emissive', u.LinearColor(0., 0., 0., 1.))
        if not isinstance(actor, (u.PointLight, u.SpotLight)):
            continue
        name = actor.get_actor_label()
        if level == 'Hearth' and name in ('Shaft at the threshold', 'Shaft across the choir'):
            continue
        lamp = actor.get_component_by_class(u.LightComponent)
        lamp.modify()
        lamp.set_editor_property('volumetric_scattering_intensity', 0.)
        if level == 'Hearth' and (name in practicals or name.startswith('Candle spill')):
            lamp.set_editor_property('specular_scale', .26)
        else:
            # Keep the original authoring handles available in the Outliner.
            lamp.set_visibility(False)
            hidden.append(name)
    if level == 'Hearth':
        chapel_windows(scene)
    sky.recapture_sky()
    u.log(f'LIGHTING {level} key={sun.get_actor_rotation()} disabled {len(hidden)} fills {hidden}')
