"""Editor graphs for the Stillreach squall, the outwash and the Watcher."""
import unreal as u

from blackspire import custom
from dale import assets, ROOT
from moonfall_materials import graph, node, props, sampler

DEST = '/Game/Stillreach'
TOOLS = u.AssetToolsHelpers.get_asset_tools()
SCREE = '/Game/Materials/Landscape/Textures/StoneyGround/T_StoneyGround_'
SLATE = '/Game/Moonfall/Chapel/rock_01_'


def save(mat,outputs):
    for prop,src in outputs.items():
        if not graph.connect_material_property(src,'',prop):
            raise RuntimeError(f'Missing material input {prop}')
    # A data-only editor can serialize the graph. Compilation then takes
    # place in the first rendering session on the target GPU.
    if '-nullrhi' not in u.SystemLibrary.get_command_line().lower():
        graph.recompile_material(mat)
    if not assets.save_loaded_asset(mat,False): raise RuntimeError(mat.get_path_name())
    return mat


def texture(name):
    path = DEST+'/'+name
    if assets.does_asset_exist(path):
        return u.load_asset(path)
    task = u.AssetImportTask()
    task.filename = str(ROOT/'ArtSource/Stillreach'/(name+'.png'))
    task.destination_path = DEST
    task.automated = True
    TOOLS.import_asset_tasks([task])
    tex = next(t for t in task.get_objects() if isinstance(t,u.Texture2D))
    tex.set_editor_properties(dict(virtual_texture_streaming=False,srgb=True,
        compression_settings=u.TextureCompressionSettings.TC_BC7))
    if not assets.save_loaded_asset(tex,False): raise RuntimeError(path)
    return tex


def material(name):
    if assets.does_asset_exist(DEST+'/'+name):
        mat = u.load_asset(DEST+'/'+name)
        graph.delete_all_material_expressions(mat)
        return mat
    return TOOLS.create_asset(name,DEST,u.Material,u.MaterialFactoryNew())


def sample(mat,tex,y,normal=False):
    return node(mat,'TextureSample',-1110,y,texture=tex,sampler_type=sampler(tex,normal))


def cloud_noise(mat,y):
    return node(mat,'TextureObject',-1110,y,
        texture=u.load_asset('/Engine/EngineSky/VolumetricClouds/T_VolumeNoiseShape128'),
        sampler_type=u.MaterialSamplerType.SAMPLERTYPE_MASKS)


def point(mat):
    return node(mat,'WorldPosition',-1110,-510,
        world_position_shader_offset=u.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS)


def weather():
    # UE sets AbsoluteWorldPosition at each sample along the view and shadow
    # rays. The surface-only "exclude offsets" position is undefined here.
    from moonfall_materials import link
    mat = material('M_Squall')
    mat.set_editor_properties(dict(is_sky=False, two_sided=False,
        material_domain=u.MaterialDomain.MD_VOLUME, blend_mode=u.BlendMode.BLEND_ADDITIVE,
        shading_model=u.MaterialShadingModel.MSM_DEFAULT_LIT))
    graph.set_base_material_usage(mat,u.MaterialUsage.MATUSAGE_VOLUMETRIC_CLOUD,True)
    node(mat,'VolumetricAdvancedMaterialOutput',-240,535,
         const_phase_g=.49, const_phase_g2=-.22, const_phase_blend=.22,
         multi_scattering_approximation_octave_count=1,
         const_multi_scattering_contribution=.48, const_multi_scattering_occlusion=.34,
         const_multi_scattering_eccentricity=.42, ray_march_volume_shadow=True)
    altitude = node(mat,'Saturate',-1100,-60)
    link(node(mat,'CloudSampleAttribute',-1500,-62),altitude,'','NormAltitudeInLayer')
    wind = node(mat,'ScalarParameter',-1100,364,parameter_name='WindSpeed',default_value=1.)
    density = node(mat,'ScalarParameter',-1100,551,parameter_name='StormDensity',default_value=1.)
    field = custom(mat,'Wind shear and erosion across the rain shelf',-790,-40,"""
// Kilometres in world space. The upper deck drifts more slowly across the
// valley. The low shelf breaks into smaller curls in the faster crosswind.
float3 p = Position*.00001;
float t = Seconds * Wind;
float3 upper = p - t * float3(.006, .009, 0.);
float3 lower = p - t * float3(-.005, .023, .0006);
// Use the signed 3D Perlin field from UE's Noise expression. Each
// frequency advects in metres, including the undercut edge of the shelf.
float front = FastGradientPerlinNoise3D_TEX(upper*float3(.48,.64,.52)+.317);
float3 drift = lower*float3(1.27,1.74,1.14)+float3(.48,-.27,.19)*front;
float roll = FastGradientPerlinNoise3D_TEX(drift);
float3 curl = lower*float3(3.68,4.06,3.19)+float3(.82,-.4,.28)*roll;
curl.xy += t*float2(.009,-.012);
float tuft = FastGradientPerlinNoise3D_TEX(curl);
float fray = FastGradientPerlinNoise3D_TEX(2.59*curl+.55*tuft);
float edge = FastGradientPerlinNoise3D_TEX(6.74*curl+.79*fray);
float erosion = .58*tuft+.29*fray+.13*edge;
float bulk = .49+.35*front+.55*roll+.53*erosion;
float base = .135-.17*roll-.125*erosion;
float low = smoothstep(base-.055,base+.085,H)*(1.-smoothstep(.245,.446,H));
float high = smoothstep(.28,.52,H)*(1.-smoothstep(.76,.995,H));
float rain = low*smoothstep(.35,.68,bulk);
float ceiling = high*(.09+.91*smoothstep(-.29,.22,front+.29*roll));
// Break the cloud bank on the eastern shoulder. The mist fades the
// outermost banks before the end of the ray, even at a grazing angle.
float swath = abs(p.y-.45*p.x-.43+4.4*front+1.7*roll);
float split = smoothstep(1.8,8.1,p.x)*(1.-smoothstep(.46,5.6,swath));
float shelf = rain*.0078+ceiling*.0036;
float shade = .48+.62*H-1.48*roll-1.25*erosion-.38*edge;
float distanceFade = 1.-smoothstep(25.,74.,length(p.xy));
return float3(Density*shelf*(1.-.86*split)*distanceFade,saturate(shade),split);
""",dict(Position=node(mat,'WorldPosition',-1100,-335),H=altitude,
         Seconds=node(mat,'Time',-1100,231),
         Wind=wind,Density=density))
    extinction = custom(mat,'Extinction per metre',-410,-104,'return Field.x;',dict(Field=field),scalar=True)
    # Approximate the residual diffuse sky inside the low deck. Weight it
    # by local extinction so the clear air and all the gaps stay transparent.
    bounce = custom(mat,'Sky light under the shelf',-410,170,"""
float3 fill = lerp(float3(.014,.021,.034),float3(.087,.111,.151),smoothstep(.14,.91,Field.y));
return Field.x*(fill + float3(.16,.17,.19)*Field.z);
""",dict(Field=field))
    tint = node(mat,'Constant3Vector',-415,-381,constant=u.LinearColor(.736,.792,.868,1))
    return save(mat,{props.MP_BASE_COLOR:tint,props.MP_SUBSURFACE_COLOR:extinction,
                     props.MP_EMISSIVE_COLOR:bounce})


def scud():
    mat = material('M_Drift')
    mat.set_editor_properties(dict(two_sided=True,shading_model=u.MaterialShadingModel.MSM_UNLIT,
                                   blend_mode=u.BlendMode.BLEND_ADDITIVE))
    graph.set_base_material_usage(mat,u.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES,True)
    cloud = custom(mat,'Mist sliding across the lower terraces',-460,0,"""
float2 v = 2.*UV-1.;
float envelope = pow(saturate(1.-dot(v,v)),2.);
float3 q = P*float3(.000032,.000021,.00022)+float3(Seed,-.00744*Seconds,.1*Seed);
float eddy = FastGradientPerlinNoise3D_TEX(q*3.1);
float3 w = 9.7*q + .48*eddy + float3(.005,.009,.0004)*Seconds;
float vapour = FastGradientPerlinNoise3D_TEX(w);
float f = smoothstep(-.25,.35,.67*eddy+.33*vapour);
return float3(.008,.010,.013)*f*envelope*smoothstep(1400.,9400.,DistanceCm);
""",dict(P=point(mat),UV=node(mat,'TextureCoordinate',-1110,-304),Seed=node(mat,'PerInstanceRandom',-1110,-70),
        Seconds=node(mat,'Time',-1110,134),DistanceCm=node(mat,'PixelDepth',-1110,659)))
    return save(mat,{props.MP_EMISSIVE_COLOR:cloud})


def basalt(scan=None):
    names = {None:'M_RivenBasalt','IcelandicBoulder':'M_BasaltLedges','HovsBeachRock':'M_BeachLedges'}
    mat = material(names[scan])
    mat.set_editor_property('tangent_space_normal',bool(scan))
    graph.set_base_material_usage(mat,u.MaterialUsage.MATUSAGE_NANITE,True)
    if scan:
        graph.set_base_material_usage(mat,u.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES,True)
    stone = u.load_asset(SLATE+'diff_4k')
    relief = u.load_asset(SLATE+'nor_dx_4k')
    weight = dict(P=point(mat),N=node(mat,'VertexNormalWS',-1100,-290),
                  DistanceCm=node(mat,'PixelDepth',-1100,-70))
    projection = """
float3 p = P*.01;
float3 w = N*N;
w *= w;
w /= max(.001,w.x+w.y+w.z);
float2 face = float2(p.y+p.x*.63,p.z-.23*p.y+.26*p.x);
"""
    strata = custom(mat,'Vertical splits and slanting beds',-768,-207,projection+"""
float a = Texture2DSample(Stone,StoneSampler,face/93.).g;
float b = Texture2DSample(Stone,StoneSampler,float2(p.x*.006+p.y*.004,p.z*.011-p.y*.003)).g;
float c = Texture2DSample(Stone,StoneSampler,p.zy*.169).g*w.x
        + Texture2DSample(Stone,StoneSampler,p.xz*.169).g*w.y
        + Texture2DSample(Stone,StoneSampler,p.xy*.169).g*w.z;
float slab = Texture2DSample(Stone,StoneSampler,face/float2(281.,143.)).r;
float seam = smoothstep(.027,.245,.61*a+.41*b+.24*c);
return clamp((.22+1.38*seam+.86*c)*(.51+2.95*slab),.21,2.4);
""",dict(weight,Stone=node(mat,'TextureObject',-1110,127,texture=stone,sampler_type=sampler(stone))),scalar=True)
    if scan:
        # Preserve the scanned UVs, packed roughness and tangent-space normals.
        # World-space shading alone erases the grain on the biggest ledges.
        path = f'/Game/Megascans/3D_Assets/{scan}/T_{scan}_'
        pigment = sample(mat,u.load_asset(path+'A'),497)
        planes = sample(mat,u.load_asset(path+'N'),803,True)
        packed = sample(mat,u.load_asset(path+'RMF'),1119)
        albedo = custom(mat,'Weathered basalt',-527,-355,"""
float3 stone = lerp(Color.ggg,Color.rgb,.37)*float3(.56,.633,.739);
return clamp(stone,.019,.31)*(.47+.59*Grain)*(1.-.59*smoothstep(2600.,135000.,RangeCm));
""",dict(Grain=strata,Color=pigment,RangeCm=weight['DistanceCm']))
        normal = custom(mat,'Scan fractures and shale chips',-524,67,"""
float2 chips = Texture2DSample(Relief,ReliefSampler,UV*11.).rg*2.-1.;
return normalize(float3(Scan.xy+chips*.51,max(.12,Scan.z)));
""",dict(Scan=planes,UV=node(mat,'TextureCoordinate',-788,1108),
        Relief=node(mat,'TextureObject',-1110,1445,texture=relief,sampler_type=sampler(relief,True))))
        light = custom(mat,'Ambient light in the fissures',-480,369,"""
return float3(.014,.019,.027)*(.48+.65*Grain+.43*saturate(N.z))*(.73+1.28*Color.g);
""",dict(Grain=strata,N=weight['N'],Color=pigment))
        roughness = custom(mat,'Rain-darkened facets',-509,685,
            'return clamp(RMF.r*.94,.34,.86);',dict(RMF=packed),scalar=True)
        return save(mat,{props.MP_BASE_COLOR:albedo,props.MP_NORMAL:normal,props.MP_ROUGHNESS:roughness,
            props.MP_EMISSIVE_COLOR:light,props.MP_SPECULAR:node(mat,'Constant',-336,899,r=.21)})
    albedo = custom(mat,'Broken shale',-458,-252,"""
return float3(.078,.089,.104)*Grain*(1.-.59*smoothstep(2600.,135000.,DistanceCm));
""",dict(Grain=strata,DistanceCm=weight['DistanceCm']))
    normal = custom(mat,'Cross-bedded slate normals',-493,391,projection+"""
float2 a = Texture2DSample(Relief,ReliefSampler,p.zy*.169).rg*2.-1.;
float2 b = Texture2DSample(Relief,ReliefSampler,p.xz*.169).rg*2.-1.;
float2 c = Texture2DSample(Relief,ReliefSampler,p.xy*.169).rg*2.-1.;
float2 lip = Texture2DSample(Relief,ReliefSampler,face/93.).rg*2.-1.;
float2 split = Texture2DSample(Relief,ReliefSampler,face/float2(281.,143.)).rg*2.-1.;
float3 detail = float3(0.,a.y,a.x)*w.x+float3(b.x,0.,b.y)*w.y+float3(c,0.)*w.z;
float2 beds = lip*1.66+split*1.27;
detail += float3(.63*beds.x+.26*beds.y,beds.x-.23*beds.y,beds.y);
return normalize(N+(detail-N*dot(N,detail)));
""",dict(weight,Relief=node(mat,'TextureObject',-1110,823,texture=relief,sampler_type=sampler(relief,True))))
    wear = u.load_asset(SLATE+'rough_2k')
    roughness = custom(mat,'Exposed faces and damp seams',-530,740,projection+"""
float dry = Texture2DSample(Wear,WearSampler,face/93.).r;
float shelf = Texture2DSample(Wear,WearSampler,face/float2(281.,143.)).r;
return clamp(.06+.58*dry+.36*shelf,.35,.86);
""",dict(weight,Wear=node(mat,'TextureObject',-1110,1090,texture=wear,sampler_type=sampler(wear))),scalar=True)
    beds = sample(mat,texture('Basalt'),447)
    light = custom(mat,'Blue bounce on the strata',-530,205,"""
float3 tint = min(Beds.rgb,float3(.063,.081,.113));
float exposed = saturate(.43*N.z+.28*N.y+.25);
return (.21*tint+float3(.008,.011,.016))*(.34+.84*Grain+.37*exposed);
""",dict(Beds=beds,N=weight['N'],Grain=strata))
    return save(mat,{props.MP_BASE_COLOR:albedo,props.MP_EMISSIVE_COLOR:light,props.MP_NORMAL:normal,
        props.MP_ROUGHNESS:roughness,props.MP_SPECULAR:node(mat,'Constant',-344,980,r=.19)})


def silt():
    mat = material('M_Outwash')
    mat.set_editor_property('tangent_space_normal',False)
    p = point(mat)
    depth = custom(mat,'Distance to the ground in cm',-870,-830,
        'return length(Eye-P);',dict(Eye=node(mat,'CameraPositionWS',-1420,-869),P=p),scalar=True)
    surfaces = dict(Stone=SCREE,Peat='/Game/Megascans/Surfaces/MossyGround/T_MossyGround_',
                    Soil='/Game/Materials/Landscape/Textures/DrySoil/T_DrySoil_')
    def maps(channel,top):
        result = {}
        for i,(label,path) in enumerate(surfaces.items()):
            tex = u.load_asset(path+channel)
            result[label] = node(mat,'TextureObject',-1430,top+i*256,texture=tex,
                                 sampler_type=sampler(tex,channel=='N'))
        return result

    # Colour and relief share the same projections. The east ridge is over
    # a kilometre from the ford, where a whole gravel tile fits in two pixels.
    uv = """
float2 m = P.xy*.01;
float2 warp = float2(FastGradientPerlinNoise3D_TEX(float3(m*.083,.49)),
                     FastGradientPerlinNoise3D_TEX(float3(m*.065,7.31)));
m += warp*1.36;
float2 gravel = float2(.8*m.x+.6*m.y, .8*m.y-.6*m.x)*.424;
float2 soil = m*.268 + float2(.53,.14);
float2 heath = m*.609;
"""
    beds = custom(mat,'Gravel, moss and wetness along the ford',-875,-531,uv+"""
float bank = Texture2DSample(Soil,SoilSampler,m*float2(.036,.023)).g;
float channel = m.x+.05*m.y+.35*sin(.42*m.y)+.89*bank;
float wet = (1.-smoothstep(.055,.852,abs(P.z*.01+3.64)))*(1.-smoothstep(23.,46.,abs(m.y)));
float ridge = smoothstep(4.3,7.8,channel)*(1.-smoothstep(32.,86.,channel));
float drainage = Texture2DSample(Peat,PeatSampler,gravel*.053).g;
float seam = FastGradientPerlinNoise3D_TEX(float3(m*float2(.009,.014),P.z*.00013));
float cover = saturate(.28*ridge+smoothstep(.087,.31,bank+drainage*.68+.25*seam+.09*warp.y)*.88);
float gravelBar = smoothstep(.12,.38,drainage+1.37*bank);
return float3(lerp(.32,.94,gravelBar),cover*(1.-wet),wet);
""",dict(P=p,**maps('A',-133)))
    def strata(channel,top):
        textures = maps(channel,top)
        tex = u.load_asset(SLATE+('nor_dx_4k' if channel=='N' else 'diff_4k'))
        textures['Slate'] = node(mat,'TextureObject',-1430,top+768,texture=tex,
                                 sampler_type=sampler(tex,channel=='N'))
        return textures

    banks = uv+"""
float shore = smoothstep(970.,5100.,RangeCm);
float hills = smoothstep(10400.,54200.,RangeCm);
float fault = FastGradientPerlinNoise3D_TEX(float3(.006*m.x,.011*m.y,P.z*.00023));
float2 strike = float2(.96*m.x+.28*m.y,.96*m.y-.28*m.x);
float2 dip = float2(.6*m.x-.8*m.y,.8*m.x+.6*m.y);
float2 chips = (strike+1.7*warp)/17.;
float2 layers = (dip-2.1*warp.yx)/53.;
float2 ledge = (dip+float2(21.,-36.)*fault)/174.;
float2 face = (strike+float2(-44.,27.)*fault)/386.;
// A top projection loses several metres to a single pixel at grazing
// angles. Carry a third exposure across the bank and up its elevation.
float2 scarp = float2(.8*m.y-.6*m.x+9.*fault,
                      P.z*.01+.097*m.x+.065*m.y+3.7*fault)/208.;
float split = smoothstep(-.29,.26,fault+.37*warp.y);
"""
    shade = custom(mat,'Graded scan colour',-501,-268,banks+"""
float3 s = Texture2DSample(Stone,StoneSampler,gravel).rgb;
float3 f = Texture2DSample(Soil,SoilSampler,soil).rgb;
float3 moss = Texture2DSample(Peat,PeatSampler,heath).rgb;
float3 dry = lerp(f,s,Mask.x);
float3 shale = lerp(dry.ggg,dry,.29)*float3(.54,.605,.714);
float3 cushion = lerp(moss.ggg,moss,.27)*float3(1.21,1.10,.88);
float3 c = lerp(shale,cushion,Mask.y);
float flecks = Texture2DSample(Stone,StoneSampler,soil*5.24).g;
float blend = 1.-smoothstep(1500.,15700.,RangeCm);
float mottling = clamp(1.+.66*fault+.46*warp.x-.33*warp.y,.48,1.56);
// Compare each scan with its local mean. This keeps fissures in shadow
// without stamping the scan's large light and dark patches across the plain.
float2 terrace = float2(Texture2DSampleBias(Stone,StoneSampler,chips,-.45).g,
                       Texture2DSampleBias(Slate,SlateSampler,layers,-.45).g);
float2 crest = float2(Texture2DSampleBias(Stone,StoneSampler,ledge,-.45).g,
                     Texture2DSampleBias(Slate,SlateSampler,face,-.45).g);
float2 meanTerrace = float2(Texture2DSampleBias(Stone,StoneSampler,chips,3.).g,
                           Texture2DSampleBias(Slate,SlateSampler,layers,3.).g);
float2 meanCrest = float2(Texture2DSampleBias(Stone,StoneSampler,ledge,3.).g,
                         Texture2DSampleBias(Slate,SlateSampler,face,3.).g);
float2 contrast = lerp((terrace-meanTerrace)/(.035+meanTerrace),
                       (crest-meanCrest)/(.035+meanCrest),hills);
float cuts = Texture2DSampleBias(Stone,StoneSampler,scarp,-.35).g;
float meanCuts = Texture2DSampleBias(Stone,StoneSampler,scarp,3.).g;
float grain = 1.+1.65*lerp(contrast.x,contrast.y,.24+.51*split);
grain = clamp(grain+1.14*hills*(cuts-meanCuts)/(.04+meanCuts),.36,2.08);
float3 tint = lerp(float3(.068,.077,.094),float3(.099,.101,.104),.58*Mask.y+.32*split);
c = lerp(c,tint*grain,shore);
return clamp(c*mottling*(1.+blend*(1.33*flecks-.10)),.009,.42)*(1.-.62*Mask.z)
       *(1.-.69*smoothstep(41200.,194000.,RangeCm));
""",dict(P=p,RangeCm=depth,Mask=beds,**strata('A',690)))
    normal = custom(mat,'Interlocked gravel and peat relief',-494,162,banks+"""
float2 s = Texture2DSample(Stone,StoneSampler,gravel).rg*2.-1.;
s = float2(.8*s.x-.6*s.y,.6*s.x+.8*s.y);
float2 f = Texture2DSample(Soil,SoilSampler,soil).rg*2.-1.;
float2 moss = Texture2DSample(Peat,PeatSampler,heath).rg*2.-1.;
float2 rock = lerp(f,s,Mask.x);
// Rotate the sampled normals back into world space before the scale blend.
float2 a = Texture2DSample(Stone,StoneSampler,chips).rg*2.-1.;
float2 b = Texture2DSample(Slate,SlateSampler,layers).rg*2.-1.;
float2 d = Texture2DSample(Stone,StoneSampler,ledge).rg*2.-1.;
float2 e = Texture2DSample(Slate,SlateSampler,face).rg*2.-1.;
float2 u = lerp(a,e,hills);
float2 v = lerp(b,d,hills);
float2 ridge = float2(.96*u.x-.28*u.y,.28*u.x+.96*u.y);
float2 flank = float2(.6*v.x+.8*v.y,.6*v.y-.8*v.x);
float2 beds = lerp(ridge,flank,.24+.51*lerp(split,1.-split,hills));
float3 detail = float3(lerp(1.21*lerp(rock,moss,Mask.y),1.46*beds,shore),0.);
float2 cuts = Texture2DSample(Stone,StoneSampler,scarp).rg*2.-1.;
detail += hills*(float3(-.6,.8,0.)*cuts.x+float3(.097,.065,1.)*cuts.y);
return normalize(N+detail-N*dot(N,detail));
""",dict(N=node(mat,'VertexNormalWS',-871,790),P=p,Mask=beds,RangeCm=depth,**strata('N',1740)))
    roughness = custom(mat,'Damp stone at the waterline',-485,448,"""
return lerp(lerp(.88-.076*Mask.x,.33,Mask.z),1.,smoothstep(3900.,32000.,RangeCm));
""",dict(Mask=beds,RangeCm=depth),scalar=True)
    specular = custom(mat,'Wet highlights near the ford',-450,991,
        'return .225*(1.-smoothstep(1800.,7700.,RangeCm));',dict(RangeCm=depth),scalar=True)
    haze = custom(mat,'Cold air across the far terraces',-449,738,"""
float2 m = P.xy*.01;
float farLand = smoothstep(1250.,4130.,RangeCm*.01);
float lightBreak = smoothstep(-.12,.54,m.y/max(1.,length(m)));
float3 air = lerp(float3(.019,.029,.045),float3(.065,.074,.091),lightBreak);
float3 bounce = min(Ground,float3(.123,.142,.168))*float3(.145,.164,.187);
return bounce+float3(.004,.005,.007)+.48*air*farLand;
""",dict(P=p,RangeCm=depth,Ground=shade))
    return save(mat,{props.MP_BASE_COLOR:shade,props.MP_EMISSIVE_COLOR:haze,props.MP_NORMAL:normal,
        props.MP_ROUGHNESS:roughness,props.MP_SPECULAR:specular})


def figure():
    mat = material('M_Watcher')
    graph.set_base_material_usage(mat,u.MaterialUsage.MATUSAGE_SKELETAL_MESH,True)
    mat.set_editor_properties(dict(two_sided=True,max_world_position_offset_displacement=4500.))
    clock = node(mat,'Time',-1110,-277)
    data = dict(P=point(mat),Seconds=clock,Drift=node(mat,'VertexColor',-1110,-45))
    movement = custom(mat,'Suspension and trailing filaments',-509,-318,"""
float3 m = P*.01;
float t = Seconds*.32;
float weight = Drift.r;
float phase = t*1.34 + .012*m.y - .023*m.x;
float3 trail = float3(675.*cos(phase),1320.*sin(phase),1880.*sin(phase*.94-.013*m.z));
return trail*weight;
""",data)
    shine = custom(mat,'Cold light beneath the skin',-509,134,"""
float3 skin = min(Skin.rgb,float3(.29,.41,.59));
float v = saturate(.18+.77*skin.r+.39*skin.b);
float fog = 1.-smoothstep(486.,796.,P.z*.01);
float3 ink = float3(.011,.019,.037)*(.53+1.04*v);
float3 steel = float3(.071,.105,.164)*v;
float textureWeight = saturate(.4+2.9*(skin.r-.118)+.8*(skin.g-.208));
float3 c = lerp(ink,steel,textureWeight);
float fresnel = pow(1.-saturate(abs(dot(N,Eye))),3.);
c += float3(.018,.026,.034)*fresnel*(.44+.46*N.y);
return lerp(.31*c+float3(.004,.004,.005),float3(.071,.089,.114),.52*fog);
""",dict(P=data['P'],Skin=sample(mat,texture('Veins'),290),
        Eye=node(mat,'CameraVectorWS',-1110,637),N=node(mat,'VertexNormalWS',-1110,847)))
    return save(mat,{props.MP_EMISSIVE_COLOR:shine,props.MP_WORLD_POSITION_OFFSET:movement,
        props.MP_BASE_COLOR:node(mat,'Constant3Vector',-488,522,constant=u.LinearColor(.028,.033,.046,1)),
        props.MP_SPECULAR:node(mat,'Constant',-407,759,r=.145),
        props.MP_ROUGHNESS:node(mat,'Constant',-407,884,r=.62)})
