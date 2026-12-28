"""Apply the art direction to the open UE level. Save after inspecting the viewport."""
from pathlib import Path
import sys

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import unreal as u
import dale
import footing
import hearth_survey
import moonfall
import trail_verges

C, V = u.LinearColor, u.Vector4
FOLDER = 'Atmosphere/Breaks in the weather'
TAG = 'FellwaterWeatherDetail'


def detail(kind, name, pos):
    actor = dale.spawn(kind, name, FOLDER, dale.xyz(*pos))
    actor.set_editor_property('tags', [TAG])
    return actor


def pool(name, pos, radius, power, rgb, scatter=.23, specular=.78):
    # The key light already shadows the canopy. Keep local bounce lights soft.
    actor = detail(u.PointLight, name, pos)
    light = actor.get_component_by_class(u.PointLightComponent)
    light.set_mobility(u.ComponentMobility.MOVABLE)
    light.set_light_color(C(*rgb,1))
    light.set_editor_properties(dict(intensity_units=u.LightUnits.CANDELAS, intensity=power,
        attenuation_radius=100*radius, source_radius=min(76.,radius*11), soft_source_radius=98.,
        cast_shadows=False, volumetric_scattering_intensity=scatter, specular_scale=specular,
        max_draw_distance=100*(radius*2+61), max_distance_fade_range=1800.))
    return light


# Name, centre (m), radius (m), peak fill. Some centres are inside tree crowns.
# A bounded quadratic falloff keeps the road readable without a point hotspot.
ROAD_FILLS = [
    ('The split rail',(8.25,-3.86,10.48),8.3,2.4),
    ('Carriage rut',(6.11,1.97,10.82),7.1,2.8),
    ('At the well',(16.8,2.75,8.29),9.5,3.6),
    ('Slate glint',(23.45,4.27,10.4),14.7,4.5),
    ('The first turning',(37.84,-5.89,8.74),13.9,3.8),
    ('Through the paddocks',(57.2,5.36,9.4),14.,3.3),
    ('Woodland edge',(84.72,1.59,10.62),15.,3.1),
]


def soften_road_light(light, peak):
    light.modify()
    light.set_editor_property('use_inverse_squared_falloff',False)
    # The moon already lights the fog. A second volumetric source in the
    # crown paints a pale disc against the sky from the church approach.
    light.set_editor_properties(dict(intensity_units=u.LightUnits.UNITLESS, intensity=peak*.68,
        light_falloff_exponent=2.,specular_scale=.16,volumetric_scattering_intensity=0.))


def mist(name, pos, radius, density, tint, glow, falloff):
    layer = detail(u.LocalFogVolume, name, pos)
    layer.set_editor_property('tags', [TAG,'ValeMist'])
    layer.set_actor_scale3d(u.Vector(1,1,1)*(radius/5))
    fog = layer.get_component_by_class(u.LocalFogVolumeComponent)
    fog.set_mobility(u.ComponentMobility.MOVABLE)
    fog.set_editor_properties(dict(radial_fog_extinction=.085*density, height_fog_extinction=density,
        height_fog_falloff=falloff, fog_albedo=C(*tint,1), fog_phase_g=.32, fog_emissive=C(*glow,1)))


def leaf_fall(sites):
    mesh = u.load_asset('/Game/Dale/Wildlife/SM_BirchLeaf')
    for i,pos in enumerate(sites):
        source = detail(u.FellWildlife, 'Falling leaves %02d'%i, pos)
        source.set_editor_properties(dict(group=u.FellGroup.LEAVES, radius=149., count=3,
                                          seed=835+i*17, leaf_mesh=mesh))


def grade(volume, bias, saturation, shadows, midtones, highlights, lift, bloom, threshold, grain, vignette):
    settings = volume.get_editor_property('settings')
    values = dict(auto_exposure_bias=bias, color_saturation=V(1.,1.,1.,saturation),
        color_gain_shadows=V(*shadows,1), color_gain_midtones=V(*midtones,1),
        color_gain_highlights=V(*highlights,1), color_offset_shadows=V(*lift,0),
        bloom_intensity=bloom, bloom_threshold=threshold, film_grain_intensity=grain,
        vignette_intensity=vignette, local_exposure_shadow_contrast_scale=.93,
        local_exposure_highlight_contrast_scale=.94, ambient_occlusion_radius_in_ws=True,
        ambient_occlusion_radius=66., ambient_occlusion_bias=1.1, ambient_occlusion_power=2.42,
        ambient_occlusion_intensity=1., ambient_occlusion_quality=85., screen_space_reflection_quality=95.)
    for key,value in values.items():
        settings.set_editor_property('override_'+key,True)
        settings.set_editor_property(key,value)
    volume.set_editor_property('settings',settings)


def valley(sun, key, sky, fog, volume):
    # Light the water from beyond the bend. Keep the sky and cloud materials
    # that the story storm animates, including the real-time skylight capture.
    sun.set_actor_rotation(dale.Rot(0,-28,-139),False)
    key.set_editor_properties(dict(intensity=7.45, temperature=5810., light_source_angle=2.65,
        light_source_soft_angle=1., cloud_shadow_on_surface_strength=.46,
        contact_shadow_length=16., volumetric_scattering_intensity=.81, shadow_bias=.26))
    sky.set_light_color(C(.78,.92,1.,1))
    sky.set_editor_properties(dict(intensity=1.34, lower_hemisphere_color=C(.009,.018,.015,1)))
    fog.set_editor_properties(dict(fog_density=.03, fog_height_falloff=.24,
        fog_max_opacity=.52, fog_inscattering_luminance=C(.28,.39,.46,1),
        volumetric_fog_extinction_scale=1.53, volumetric_fog_scattering_distribution=.38,
        volumetric_fog_distance=10600., volumetric_fog_albedo=u.Color(199,222,224,255)))
    for name,x,y,z,r,d in [
            ('Low water',12.8,8.9,.36,5.7,.49), ('Beyond the ford',23.4,8.4,.48,8.5,.63),
            ('Wet meadow',35.6,9.1,1.16,11.5,.66), ('Bend',49.5,14.,1.65,15.,.92),
            ('Behind the fold',32.,-11.,4.2,13.,.64), ('Western hollow',58.,-6.,3.,18.,.85),
            ('Alder grove',26.,22.,2.7,12.,.78), ('East fell',52.,37.,4.,21.,1.05),
            ('Upstream',-12.,9.7,.18,9.,.54), ('High pass',84.,16.,3.,25.,.94),
            ('Distant field',107.,-21.,5.3,32.,1.04)]:
        mist(name,(x,y,z),r,.77*d,(.65,.81,.84),(.026,.043,.054),1050. if r<10 else 590.)
    leaf_fall([(4.73,-2.21,6.21),(7.49,9.87,4.74),(16.78,-2.35,5.9),(29.8,12.08,4.88)])
    grade(volume,.12,.86,(.83,.98,1.01),(.97,1.02,.99),(1.04,1.,.92),
          (.004,.009,.01),.36,.68,.093,.29)


def chapel(sun, key, sky, fog, volume):
    # Retain the pools that illuminate the porch and the nave during the story.
    sun.set_actor_rotation(dale.Rot(0,-43,-129),False)
    key.set_light_color(C(.385,.698,1.,1))
    key.set_editor_properties(dict(intensity=4.72, light_source_angle=3.35,
        contact_shadow_length=18., volumetric_scattering_intensity=.76, shadow_bias=.23))
    sky.set_light_color(C(.85,1.,.94,1))
    sky.set_editor_properties(dict(intensity=1.04, cubemap_resolution=256,
                                   lower_hemisphere_color=C(.006,.014,.019,1)))
    fog.set_editor_properties(dict(fog_density=.083, fog_height_falloff=.43,
        fog_inscattering_luminance=C(.056,.128,.183,1), volumetric_fog_extinction_scale=1.87,
        volumetric_fog_scattering_distribution=.49, volumetric_fog_albedo=u.Color(180,216,229,255)))
    for actor in dale.actors.get_all_level_actors():
        if str(actor.get_folder_path()) != 'Blue hour':
            continue
        if isinstance(actor,u.LocalFogVolume):
            layer = actor.get_component_by_class(u.LocalFogVolumeComponent)
            actor.modify()
            layer.modify()
            if not actor.actor_has_tag('ValeMist'):
                actor.set_editor_property('tags',list(actor.get_editor_property('tags'))+['ValeMist'])
            layer.set_mobility(u.ComponentMobility.MOVABLE)
            layer.set_editor_properties(dict(fog_albedo=C(.52,.79,.92,1),
                fog_emissive=C(.019,.045,.066,1),fog_phase_g=.36))
        elif isinstance(actor,u.PointLight) and actor.get_actor_label() in (
                'Light on the shale','Light on the rise','Light across the lintel'):
            lamp = actor.get_component_by_class(u.PointLightComponent)
            lamp.modify()
            lamp.set_light_color(C(.53,.81,1.,1))
            lamp.set_editor_property('specular_scale',.86)
    for name,pos,r,d in [('Under the oak',(9.7,-3.9,1.97),4.9,.62),
                         ('Open canopy',(13.7,6.4,2.4),5.1,.67),
                         ('Behind the tower',(27.4,-7.2,6.2),7.4,.84)]:
        mist(name,pos,r,d,(.55,.8,.96),(.029,.064,.087),680.)
    pool('Glancing light on roots',(3.65,-1.63,3.01),5.2,12.,(.58,.85,1.))
    pool('Light through the fork',(9.84,1.66,6.1),9.4,105.,(.64,.91,1.),.58)
    pool('Mist behind the bellcote',(22.53,-6.82,7.21),9.,104.,(.37,.66,.98),.66)
    pool('The last step',(18.53,4.07,3.76),4.8,10.5,(.65,.84,1.))
    leaf_fall([(6.8,-2.68,5.47),(9.35,5.14,5.22),(15.16,6.41,6.27),(18.71,-5.6,6.63)])
    grade(volume,-.12,.71,(.79,1.,.95),(.93,1.045,.965),(.93,1.01,1.),
          (.006,.011,.014),.39,.4,.112,.36)


def village_night(key, sky, volume):
    # Keep indirect fill under the trees. Reduce direct highlights on exposed slopes.
    for item in (key, sky, volume):
        item.modify()
    key.set_editor_properties(dict(intensity=2.45, light_source_angle=3.1, specular_scale=.55))
    sky.set_editor_property('intensity',.94)
    settings = volume.get_editor_property('settings')
    settings.set_editor_properties(dict(override_auto_exposure_bias=True, auto_exposure_bias=-.12,
        override_bloom_intensity=True, bloom_intensity=.33, override_bloom_threshold=True, bloom_threshold=.68))
    volume.set_editor_property('settings',settings)


def village(sun, key, sky, fog, volume):
    sun.set_actor_rotation(dale.Rot(0,-32,-73),False)
    key.set_light_color(C(.398,.63,1.,1))
    key.set_editor_properties(dict(contact_shadow_length=16.,
        volumetric_scattering_intensity=.69, shadow_bias=.26,shadow_slope_bias=.36))
    sky.set_light_color(C(.91,.98,1.,1))
    sky.set_editor_properties(dict(cubemap_resolution=256,
                                   lower_hemisphere_color=C(.009,.014,.024,1)))
    fog.set_editor_properties(dict(fog_density=.028, fog_height_falloff=.13,
        fog_inscattering_luminance=C(.056,.098,.153,1), volumetric_fog_extinction_scale=1.68,
        volumetric_fog_albedo=u.Color(177,206,232,255)))
    # The warm spill sits just outside each lit gable. Keep the unlit gable
    # on the overlook in moonlight and the switchbacks clear above the roofs.
    for actor in dale.actors.get_all_level_actors():
        if isinstance(actor,u.PointLight) and str(actor.get_folder_path())=='Window light':
            lamp = actor.get_component_by_class(u.PointLightComponent)
            lamp.modify()
            lamp.set_editor_properties(dict(intensity=4.6, attenuation_radius=475.,
                source_radius=49.,volumetric_scattering_intensity=.46))
    for label,pos in hearth_survey.window_lights():
        if label.startswith('Candle spill'):
            pool(label,pos,5.5,7.6,(1.,.42,.146),.43,.47)
    for name,pos,r,peak in ROAD_FILLS:
        soften_road_light(pool(name,pos,r,peak,(.52,.77,1.)),peak)
    for name,pos,r,d in [('Behind the roofs',(30.,-8.2,3.27),12.,.65),
                         ('Ditch by the lane',(16.7,5.42,3.71),6.9,.53),
                         ('The pasture',(60.,11.,1.52),12.5,.54)]:
        mist(name,pos,r,d,(.52,.72,.87),(.015,.032,.052),810.)
    leaf_fall([(6.8,7.1,13.14),(11.12,10.73,9.3),(31.67,-14.83,5.39)])
    grade(volume,-.12,.79,(.88,1.,1.),(.97,1.018,1.),(1.05,1.,.955),
          (.007,.012,.016),.33,.68,.084,.36)
    village_night(key,sky,volume)


def apply(level):
    path = trail_verges.MAPS[level]
    if dale.editor.get_editor_world().get_path_name().split('.')[0] != path:
        raise RuntimeError('Open '+path+' first')
    scene = dale.actors.get_all_level_actors()
    terrain, = [a.static_mesh_component for a in scene if isinstance(a,u.StaticMeshActor)
                and a.static_mesh_component.static_mesh
                and a.static_mesh_component.static_mesh.get_name()==footing.BASES[level][0]]
    if terrain.get_material(0).get_name() not in ('M_'+level+'Footing','M_'+level+'Rainwash'):
        raise RuntimeError('Unexpected ground material. Keeping existing edits.')
    sun, = [a for a in scene if isinstance(a,u.DirectionalLight)]
    sky_actor, = [a for a in scene if isinstance(a,u.SkyLight)]
    air, = [a for a in scene if isinstance(a,u.ExponentialHeightFog)]
    volume, = [a for a in scene if isinstance(a,u.PostProcessVolume) and a.get_editor_property('unbound')]
    sky = sky_actor.get_component_by_class(u.SkyLightComponent)
    fog = air.get_component_by_class(u.ExponentialHeightFogComponent)
    key = sun.get_component_by_class(u.DirectionalLightComponent)
    mat = footing.refine_ground(level)
    old = [a for a in scene if a.actor_has_tag(TAG) and str(a.get_folder_path())==FOLDER]
    if old:
        dale.actors.destroy_actors(old)
    for item in (terrain,sun,key,sky,fog,volume):
        item.modify()
    terrain.set_material(0,mat)
    if level=='Dale':
        import beck_banks
        beck_banks.install()
        valley(sun,key,sky,fog,volume)
        dale.focus('Wall')
    elif level=='Moonfall':
        import chapel_banks
        chapel_banks.install()
        chapel(sun,key,sky,fog,volume)
        moonfall.focus()
    else:
        import village_banks
        import hearth
        import hearth_canopy
        village_banks.install()
        hearth_canopy.install()
        hearth.glazing()
        village(sun,key,sky,fog,volume)
        dale.actors.set_selected_level_actors([])
        dale.levels.editor_set_game_view(True)
        dale.editor.set_level_viewport_camera_info(dale.xyz(0,0,9.68),dale.Rot(0,4,2))
    if level!='Dale':
        sky.recapture_sky()
    dale.levels.editor_invalidate_viewports()
    u.log(f'Weather: {level} ready with {mat.get_name()}')


if __name__ == '__main__':
    current = dale.editor.get_editor_world().get_path_name().split('.')[0]
    apply(next(level for level,path in trail_verges.MAPS.items() if path==current))
