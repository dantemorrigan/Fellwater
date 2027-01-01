"""Wind through the pass, windblown particles and the last light behind the ridge."""
from random import Random
import unreal as u

from blackspire import custom
from dale import spawn, transform, xyz, V
from moonfall import prop
from moonfall_materials import graph, node, props, save, sampler
from titan_rime import material
from titan_survey import lane


DUSK = """
float3 ray = -normalize(Eye);
float h = saturate(ray.z);
float3 wind = Seconds*float3(.0017,.0041,-.00018);
float3 p = ray * (.79/(sqrt(h*h+.093)+h))-wind;
float4 mass = Texture3DSampleLevel(Weather,WeatherSampler,frac(p),.18);
float3 curl = (mass.gba-.47)*.19;
float4 rolls = Texture3DSampleLevel(Weather,WeatherSampler,frac(2.54*p+curl+.73*wind),.36);
float4 rag = Texture3DSampleLevel(Weather,WeatherSampler,frac(7.65*p+curl*1.4-1.4*wind),.54);
float cover = smoothstep(.33,.78,.51*mass.g+.26*rolls.g+.23*rag.g);
float edge = 1.-abs(2.*cover-1.);
float3 cloud = lerp(float3(.411,.423,.449),float3(.09,.098,.117),cover);
cloud *= 1.-.38*smoothstep(.21,1.,h);
cloud += float3(.104,.087,.098)*edge*rag.r;
float glow = exp(-abs(h-.16-.082*rolls.g)*6.5) * (.58+.42*ray.x);
float3 ash = lerp(float3(.324,.199,.232),cloud,smoothstep(.08,.54,h));
ash *= .79+.28*rolls.g+.18*rag.g;
ash += float3(.295,.071,.102)*glow*(1.-.58*cover);
// Phase and maria are projected from the lunar sphere, behind the cloud deck.
float3 axis = normalize(float3(1.,.235,.584));
float3 east = normalize(cross(float3(0.,0.,1.),axis));
float2 disk = float2(dot(east,ray),dot(cross(axis,east),ray))/.108;
float r = length(disk);
disk /= max(1.,r);
float limb = sqrt(saturate(1.-dot(disk,disk)));
float2 lunar = float2(.5+.159155*atan2(disk.x,max(.0001,limb)),.5-.31831*asin(clamp(disk.y,-.9999,.9999)));
float maria = Texture2DSampleLevel(Albedo,AlbedoSampler,lunar,2.3).r;
float veil = saturate(.32*cover+.19*rag.r+.22*rolls.r);
float3 planet = float3(.9,.077,.043)*(.19+3.41*maria)*(.59+.53*limb+.19*disk.x);
float mask = (1.-smoothstep(.986,1.006,r))*step(0.,dot(axis,ray));
ash += float3(.404,.04,.033)*exp(-length(ray-axis)*9.);
return lerp(ash,planet,mask*(1.-.87*veil));
"""


# The rest of the project disables the engine's motion blur pass. Sample
# velocity here, only on this map. Keep still pixels and camera cuts sharp.
SHUTTER = """
float2 travel = Velocity.xy*float2(.5,-.5)*View.ViewSizeAndInvSize.xy;
float speed = length(travel);
if (speed < .65 || speed > 160.) return Frame.rgb;
float2 radius = travel * (min(3.,.19*speed)/speed) * View.ViewSizeAndInvSize.zw;
float2 center = GetViewportUV(Parameters);
float3 result = .38*Frame.rgb;
[unroll] for (int i=-2;i<=2;++i)
{
    if (i==0) continue;
    float2 tap = center + (.5*i)*radius;
    float2 uv = ViewportUVToSceneTextureUV(tap,PPI_PostProcessInput0);
    uv = ClampSceneTextureUV(uv,PPI_PostProcessInput0);
    result += (abs(i)==1 ? .21 : .10)*SceneTextureLookup(Parameters,uv,PPI_PostProcessInput0,true).rgb;
}
return lerp(Frame.rgb,result,smoothstep(.65,3.,speed));
"""


def shutter():
    mat = material('M_Shutter')
    mat.set_editor_property('material_domain',u.MaterialDomain.MD_POST_PROCESS)
    def sample(name,y):
        kind = next(getattr(u.SceneTextureId,k) for k in dir(u.SceneTextureId)
                    if k.replace('_','').upper()=='PPI'+name)
        return node(mat,'SceneTexture',-880,y,scene_texture_id=kind)
    blur = custom(mat,'Short exposure',-380,0,SHUTTER,dict(
        Frame=sample('POSTPROCESSINPUT0',-160),Velocity=sample('VELOCITY',140)))
    return save(mat,{props.MP_EMISSIVE_COLOR:blur})


# Work on the mapped scene, before the HUD. The inner taps mix nearby
# tones. The wider taps contribute light only, never a second silhouette.
DIFFUSION = """
#if MOBILE_SHADING_PATH
return Frame.rgb;
#else
float2 center = GetViewportUV(Parameters);
float2 pixel = View.ViewSizeAndInvSize.zw * clamp(View.ViewSizeAndInvSize.y / 900., .85, 1.8);
const float3 luma = float3(.2126, .7152, .0722);
const float2 offsets[8] = {
    float2(-.68,-.68), float2(.68,-.68), float2(.68,.68), float2(-.68,.68),
    float2(1.83,0), float2(0,1.83), float2(-1.83,0), float2(0,-1.83)
};
float3 base = Frame.rgb;
float3 sum = 0.;
float weight = 0.;
float3 light = 0.;
[unroll] for (int i=0; i<8; ++i)
{
    float2 tap = center + offsets[i]*pixel;
    float2 uv = ViewportUVToSceneTextureUV(tap,PPI_PostProcessInput0);
    float3 c = SceneTextureLookup(Parameters,ClampSceneTextureUV(uv,PPI_PostProcessInput0),PPI_PostProcessInput0,true).rgb;
    float3 d = c - base;
    float w = (i<4 ? 1. : .40) / (1. + 29.*dot(d*d,luma));
    sum += w*c;
    weight += w;
    // A soft knee lets scarlet light spread out beyond the lunar rim.
    tap = center + offsets[i]*pixel*(i<4 ? 3.15 : 3.65);
    uv = ViewportUVToSceneTextureUV(tap,PPI_PostProcessInput0);
    c = SceneTextureLookup(Parameters,ClampSceneTextureUV(uv,PPI_PostProcessInput0),PPI_PostProcessInput0,true).rgb;
    float red = max(0.,c.r - max(c.g,c.b));
    float source = smoothstep(.37,.85,dot(luma,c) + 1.24*red);
    light += (i<4 ? .17 : .08)*source*c;
}
float3 softened = (base*3.5 + sum)/(3.5 + weight);
float3 film = lerp(base,softened,Diffusion);
return film + Scatter*light*(1.-saturate(film));
#endif
"""


def optics():
    from dale import actors
    volumes = [a for a in actors.get_all_level_actors() if isinstance(a,u.PostProcessVolume)]
    dusk = next(a for a in volumes if a.get_actor_label()=='Dusk')
    layer = next((a for a in volumes if a.actor_has_tag('CliffOptics')),None)
    if not layer:
        layer = spawn(u.PostProcessVolume,'Snow light','Twilight',dusk.get_actor_location())
        layer.set_editor_property('tags',['CliffOptics'])
    mat = material('M_SnowLight')
    mat.set_editor_properties(dict(material_domain=u.MaterialDomain.MD_POST_PROCESS,blendable_priority=10))
    frame = next(getattr(u.SceneTextureId,k) for k in dir(u.SceneTextureId)
                 if k.replace('_','').upper()=='PPIPOSTPROCESSINPUT0')
    lens = custom(mat,'Snow light',-390,0,DIFFUSION,dict(
        Frame=node(mat,'SceneTexture',-830,-205,scene_texture_id=frame),
        Diffusion=node(mat,'ScalarParameter',-830,88,parameter_name='Diffusion',default_value=.21),
        Scatter=node(mat,'ScalarParameter',-830,273,parameter_name='Scatter',default_value=.12)))
    save(mat,{props.MP_EMISSIVE_COLOR:lens})

    # Keep the underlying Dusk volume, including its movement-only shutter,
    # active for both versions. This layer can be switched off in isolation.
    settings = u.PostProcessSettings()
    values = dict(auto_exposure_bias=-.16,bloom_threshold=.47,bloom_intensity=.54,
        bloom_size_scale=4.2,film_grain_intensity=.131,film_grain_intensity_shadows=.83,
        film_grain_intensity_midtones=.26,film_grain_intensity_highlights=.04,
        color_saturation=u.Vector4(1.,1.,1.,.64),color_contrast=u.Vector4(1.,1.,1.,1.054),
        color_correction_shadows_max=.099,color_gain_shadows=u.Vector4(.88,.952,1.08,1.),
        color_gamma_shadows=u.Vector4(1.,1.,1.,1.088),ambient_occlusion_power=1.91,
        local_exposure_shadow_contrast_scale=.86,
        color_gain_midtones=u.Vector4(.994,1.,1.012,1.),
        color_gain_highlights=u.Vector4(1.07,1.012,.998,1.),
        color_saturation_shadows=u.Vector4(1.,1.,1.,.83),
        local_exposure_highlight_contrast_scale=.815,vignette_intensity=.405)
    for name,value in values.items():
        settings.set_editor_property('override_'+name,True)
        settings.set_editor_property(name,value)
    lens_pass = u.WeightedBlendable()
    lens_pass.set_editor_properties(dict(weight=1.,object=mat))
    effects = settings.get_editor_property('weighted_blendables')
    effects.set_editor_property('array',[lens_pass])
    settings.set_editor_property('weighted_blendables',effects)
    layer.set_editor_properties(dict(enabled=True,unbound=True,priority=10.,blend_weight=1.,settings=settings))


def light():
    mat = material('M_LastLight')
    mat.set_editor_properties(dict(two_sided=True,shading_model=u.MaterialShadingModel.MSM_UNLIT,is_sky=True))
    lunar = u.load_asset('/Game/Hearth/Lunar8K')
    sky = custom(mat,'Banks of cloud above the snow line',-425,0,DUSK,dict(
        Albedo=node(mat,'TextureObject',-883,-510,texture=lunar,sampler_type=sampler(lunar)),
        Eye=node(mat,'CameraVectorWS',-883,-230),
        Weather=node(mat,'TextureObject',-883,-50,
                     texture=u.load_asset('/Engine/EngineSky/VolumetricClouds/T_VolumeNoiseShape128'),
                     sampler_type=u.MaterialSamplerType.SAMPLERTYPE_MASKS),
        Seconds=node(mat,'Time',-883,270)))
    save(mat,{props.MP_EMISSIVE_COLOR:sky})
    dome = prop('Broken cloud deck','Twilight',u.load_asset('/Engine/EngineSky/SM_SkySphere'),xyz(420,0,0),solid=False)
    dome.set_actor_scale3d(V(1,1,1)*(1370000/dome.static_mesh_component.static_mesh.get_bounds().sphere_radius))
    dome.static_mesh_component.set_material(0,mat)
    dome.static_mesh_component.set_cast_shadow(False)
    dome.static_mesh_component.set_visible_in_ray_tracing(False)
    # The incoming direction follows the lunar disc in the cloud shader.
    key = spawn(u.DirectionalLight,'Western break','Twilight',xyz(90,50,360),-29.65,-166.78)
    key.set_editor_property('tags',['CliffMoon'])
    sun = key.get_component_by_class(u.DirectionalLightComponent)
    sun.set_mobility(u.ComponentMobility.MOVABLE)
    sun.set_light_color(u.LinearColor(.61,.765,1.,1))
    sun.set_editor_properties(dict(intensity=2.99,atmosphere_sun_light=False,light_source_angle=1.94,
        light_source_soft_angle=.82,cast_shadows=True,cast_dynamic_shadows=True,
        dynamic_shadow_distance_movable_light=29000.,dynamic_shadow_cascades=4,shadow_bias=.28,
        contact_shadow_length=0.,shadow_slope_bias=.42,
        contact_shadow_non_casting_intensity=0.,cast_volumetric_shadow=True,
        volumetric_scattering_intensity=.32))
    fill = spawn(u.DirectionalLight,'Snow bounce','Twilight',xyz(224,40,230),-31,39)
    fill_light = fill.get_component_by_class(u.DirectionalLightComponent)
    fill_light.set_mobility(u.ComponentMobility.MOVABLE)
    fill_light.set_light_color(u.LinearColor(.77,.84,.96,1))
    fill_light.set_editor_properties(dict(intensity=.17,atmosphere_sun_light=False,
        cast_shadows=False,specular_scale=0.,volumetric_scattering_intensity=0.))
    bounce = spawn(u.SkyLight,'Lead grey sky','Twilight',xyz(420,25,170)).get_component_by_class(u.SkyLightComponent)
    bounce.set_mobility(u.ComponentMobility.MOVABLE)
    bounce.set_editor_properties(dict(real_time_capture=False,cubemap_resolution=128,sky_distance_threshold=320000.,
        intensity=1.48,lower_hemisphere_color=u.LinearColor(.045,.065,.101,1),
        volumetric_scattering_intensity=.26))
    bounce.set_light_color(u.LinearColor(.87,.93,1.,1))
    bounce.recapture_sky()

    fog = spawn(u.ExponentialHeightFog,'Rose ash','Twilight',xyz(449,15,72)).get_component_by_class(u.ExponentialHeightFogComponent)
    fog.set_editor_properties(dict(fog_density=.047,fog_height_falloff=.056,start_distance=495.,
        fog_max_opacity=.88,fog_inscattering_luminance=u.LinearColor(.241,.173,.211,1),fog_cutoff_distance=510000.,
        enable_volumetric_fog=True,volumetric_fog_distance=12800.,volumetric_fog_extinction_scale=1.32,
        volumetric_fog_scattering_distribution=.18,volumetric_fog_start_distance=145.,
        volumetric_fog_near_fade_in_distance=244.,volumetric_fog_albedo=u.Color(203,185,197,255)))
    for i,(x,y,z,r,f) in enumerate([
            (73,-78,72,75,.86),(205,-184,96,86,.71),(176,-82,59,52,.73),
            (252,145,47,45,.81),(313,-41,38,69,.58),(286,57,33,57,.78),
            (388,-62,34,59,.66),(444,94,28,40,.72),(521,207,32,41,.62),
            (614,358,102,117,1.),(561,-143,64,117,.86),(684,-121,72,126,1.),
            (763,95,133,123,.88),(902,-173,130,118,1.11),(935,-7,95,150,1.48),
            (967,-75,13,146,2.1),(1147,-279,204,229,.69),(1080,159,188,164,.57),
            (45,35,102,47,.70),(74,-18,89,38,.59),(136,56,91,26,.75),
            (127,-276,100,72,1.14),(330,-297,191,135,1.36),(466,-254,132,157,1.31),
            (97,254,207,151,1.04),(326,287,84,101,.91),(647,245,77,75,.96),
            (323,50,38,59,.67),(406,66,32,35,.58),(458,12,32,28,.56),
            (502,157,29,32,.59),(582,31,73,66,.75),(682,-59,134,84,.62),
            (776,-25,173,62,.65),(919,-115,143,53,1.23),(1013,-159,230,66,.91)]):
        cloud = spawn(u.LocalFogVolume,f'Cloud bank {i+1}','Twilight/Scud',xyz(x,y,z))
        cloud.set_actor_scale3d(V(r/5,r/5,r/5))
        mist = cloud.get_component_by_class(u.LocalFogVolumeComponent)
        mist.set_editor_properties(dict(radial_fog_extinction=f*.09,height_fog_extinction=f*1.15,
            height_fog_falloff=620.,fog_albedo=u.LinearColor(.52,.43,.51,1),fog_phase_g=.17,
            fog_emissive=u.LinearColor(0.,0.,0.,1)))
    grade = spawn(u.PostProcessVolume,'Dusk','Twilight',xyz(0,0,118))
    settings = grade.get_editor_property('settings')
    values = dict(auto_exposure_method=u.AutoExposureMethod.AEM_MANUAL,auto_exposure_bias=-.18,
        auto_exposure_apply_physical_camera_exposure=False,bloom_threshold=.37,bloom_intensity=.46,
        lens_flare_intensity=0.,color_saturation=u.Vector4(1.,1.,1.,.56),film_grain_intensity=.185,
        film_grain_intensity_highlights=.54,film_grain_intensity_midtones=.88,
        color_gain_shadows=u.Vector4(.91,.967,1.026,1.),color_gain_highlights=u.Vector4(1.03,.987,.99,1.),
        local_exposure_shadow_contrast_scale=.88,local_exposure_highlight_contrast_scale=.89,
        ambient_occlusion_radius_in_ws=True,ambient_occlusion_radius=60.,ambient_occlusion_bias=1.4,
        ambient_occlusion_power=2.26,ambient_occlusion_intensity=1.,ambient_occlusion_quality=76.,
        vignette_intensity=.33,motion_blur_amount=0.,screen_space_reflection_quality=74.)
    for name,value in values.items():
        settings.set_editor_property('override_'+name,True)
        settings.set_editor_property(name,value)
    exposure = u.WeightedBlendable()
    exposure.set_editor_properties(dict(weight=1.,object=shutter()))
    effects = settings.get_editor_property('weighted_blendables')
    effects.set_editor_property('array',[exposure])
    settings.set_editor_property('weighted_blendables',effects)
    grade.set_editor_properties(dict(unbound=True,settings=settings))
    optics()


# The component follows the walker to keep bounds and draw cost local. Rebase
# in world space before wrapping, so a flake stays put on a turn or a sidestep.
FLURRY = """
float layer = step(.72,frac(73.39*Seed));
float3 grid = float3(1690.,1690.,1260.)*(1.+.95*layer);
// Independent starting coordinates prevent diagonal rows of snowflakes.
float3 initial = frac(Seed*float3(133.719, 651.835, 476.314));
initial += dot(initial,initial.yzx+23.84);
initial = frac((initial.xxy+initial.yzz)*initial.zyx);
float3 fall = float3(-67.+62.*sin(Seed*682.),-176.,-43.-92.*frac(7441.*Seed))*(.63+.50*frac(Seed*869.));
float t = Seconds;
float gust = sin(.71*t)+.42*sin(1.77*t);
float3 motion = (t+.43*gust)*fall+float3(24.*cos(t*1.6+Seed*748.),-61.*gust,17.*sin(1.5*t+Seed*77.));
float3 delta = (frac(initial+(motion-EyeWS.xyz)/grid)-.5)*grid;
float3 eye = normalize(-delta);
float3 along = normalize(fall-dot(fall,eye)*eye+float3(.03,0,0));
float3 side = cross(along,eye);
// A 100 cm plane carries a soft, millimetre-scale core. Clamp its
// apparent radius when crossing the near field.
float k = (.56+.57*frac(47.67*Seed))*min(1.+.69*layer,length(delta)/382.);
float3 offset = (along*Corner.x*(.019+.0016*gust)+side*Corner.y*.015)*k;
return EyeWS.xyz+delta+offset-PointWS.xyz;
"""

GLINT = """
float2 p = UV*2.-1.;
float2 blur = float2(.98,1.03)*p;
float trace = exp(-dot(blur,blur)*2.22);
float nearFade = smoothstep(136.,265.,RangeCm);
float layer = step(.72,frac(73.39*Seed));
float farFade = 1.-smoothstep(514.,694.,RangeCm/(1.+.95*layer));
float glint = .47+.53*frac(997.77*Seed);
float gust = .8+.19*sin(.71*Seconds)+.14*sin(1.77*Seconds);
return float3(.55,.58,.62)*trace*nearFade*farFade*glint*gust*(1.-.28*layer);
"""


POWDER = """
float2 uv = UV - .5;
float t = Seconds + 15.7*Seed;
float gust = .5 + .5*sin(.51*t+2.*Seed);
float3 drift = P.xyz*float3(.0014,.00048,.0041)+float3(.12,.38,.004)*t;
float4 roll = Texture3DSampleLevel(Noise,NoiseSampler,frac(drift),.61);
float4 detail = Texture3DSampleLevel(Noise,NoiseSampler,frac(drift*2.87+.52*roll.gba),1.05);
float plume = smoothstep(.30,.71,roll.g*.52+detail.g*.33+roll.b*.15);
float envelope = saturate(1.-dot(uv,uv)*4.);
float fade = smoothstep(235.,490.,RangeCm)*(1.-smoothstep(4900.,6800.,RangeCm));
return float3(.056,.061,.073)*fade*envelope*envelope*plume*(.29+.71*gust);
"""


def powder(ground):
    mat = material('M_Spindrift')
    mat.set_editor_properties(dict(blend_mode=u.BlendMode.BLEND_ADDITIVE,two_sided=True,
        shading_model=u.MaterialShadingModel.MSM_UNLIT))
    graph.set_base_material_usage(mat,u.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES,True)
    swirl = custom(mat,'Snow blown off the banks',-420,0,POWDER,dict(
        P=node(mat,'WorldPosition',-950,-765),Seconds=node(mat,'Time',-950,-536),
        Seed=node(mat,'PerInstanceRandom',-950,-368),UV=node(mat,'TextureCoordinate',-950,-129),
        RangeCm=node(mat,'PixelDepth',-950,63),Noise=node(mat,'TextureObject',-950,289,
            texture=u.load_asset('/Engine/EngineSky/VolumetricClouds/T_VolumeNoiseShape128'),
            sampler_type=u.MaterialSamplerType.SAMPLERTYPE_MASKS)))
    save(mat,{props.MP_EMISSIVE_COLOR:swirl})
    rng = Random(41)
    gusts = []
    for x in range(-26,882,4):
        y = lane(x)+rng.uniform(-6,6)
        z = ground(x,y) if x<816 else 192+(x-816)*33/204
        gusts.append(transform(x,y,z+.33,rng.uniform(-36,24),rng.uniform(1.6,4.8),
                               rng.uniform(8,21),1,rng.uniform(56,92)))
        if x%12==2:
            gusts.append(transform(x,y,z+.16,rng.uniform(-16,12),rng.uniform(.62,1.16),
                                   rng.uniform(9,17),1,rng.uniform(47,86)))
    for x,y in [(464,118),(480,125),(490,145),(513,147),(503,143),(425,86),(170,-106),(143,-94)]:
        gusts.append(transform(x,y,ground(x,y)+.56,-18,6,25,1,81))
    fog = u.DaleEditing.plant_group(spawn(u.Actor,'Blowing powder','Twilight'),
        u.load_asset('/Engine/BasicShapes/Plane'),gusts,7500,False,False)
    fog.set_material(0,mat)


def snow():
    mat = material('M_Whiteout')
    mat.set_editor_properties(dict(blend_mode=u.BlendMode.BLEND_ADDITIVE,two_sided=True,
        shading_model=u.MaterialShadingModel.MSM_UNLIT,max_world_position_offset_displacement=3000.))
    graph.set_base_material_usage(mat,u.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES,True)
    pulse = dict(Seconds=node(mat,'Time',-980,40),Seed=node(mat,'PerInstanceRandom',-980,210))
    motion = custom(mat,'Spindrift',-450,300,FLURRY,dict(pulse,
        EyeWS=node(mat,'CameraPositionWS',-980,396),Corner=node(mat,'PreSkinnedPosition',-980,599),
        PointWS=node(mat,'WorldPosition',-980,788,
                     world_position_shader_offset=u.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS)))
    flecks = custom(mat,'Wind streaks',-450,-264,GLINT,dict(pulse,
        UV=node(mat,'TextureCoordinate',-980,-435),RangeCm=node(mat,'PixelDepth',-980,-193)))
    save(mat,{props.MP_WORLD_POSITION_OFFSET:motion,props.MP_EMISSIVE_COLOR:flecks})
    owner = spawn(u.Actor,'Blizzard','Twilight')
    owner.set_editor_property('tags',['CliffSquall'])
    rng = Random(8401)
    motes = [transform(rng.uniform(-1,1),rng.uniform(-1,1),rng.random(),0,1,1,1) for i in range(32800)]
    group = u.DaleEditing.plant_group(owner,u.load_asset('/Engine/BasicShapes/Plane'),motes,0,False,False)
    owner.get_editor_property('root_component').set_mobility(u.ComponentMobility.MOVABLE)
    group.set_mobility(u.ComponentMobility.MOVABLE)
    group.set_material(0,mat)
    group.set_evaluate_world_position_offset(True)
    owner.set_actor_location(xyz(0,0,116),False,True)
