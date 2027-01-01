"""Weathered finishes and the few luminous surfaces inside Blackspire."""
import unreal as u
from blackspire import custom
from dale import assets
from hall_plan import STAINS
from moonfall_materials import graph, link, node, props, sampler, save
from vespers_dust import DRIFT, SCATTER, SIZE

DEST='/Game/Blackspire'
ROCK='/Game/Moonfall/Chapel/rock_01_'
MOSS='/Game/Megascans/Surfaces/MossyGround/T_MossyGround_'


def material(name):
    return u.AssetToolsHelpers.get_asset_tools().create_asset('M_'+name,DEST,u.Material,u.MaterialFactoryNew())


def sample(m,path,y,normal=False,scale=1):
    texture=u.load_asset(path)
    tex=node(m,'TextureSample',-1200,y,texture=texture,sampler_type=sampler(texture,normal))
    if scale!=1:
        uv=node(m,'TextureCoordinate',-1420,y,u_tiling=scale,v_tiling=scale)
        link(uv,tex,'Coordinates')
    return tex


def stone(m,paving=False):
    # Film and moss follow the leaks across separate meshes in world space.
    # The roughness falls first in the low joints of the individual slabs.
    tint=sample(m,ROCK+'diff_4k',-1320)
    grain=sample(m,ROCK+'rough_2k',-990)
    wear=custom(m,'Water table, joints and staining',-735,-590,"""
float3 p = P.xyz*.01;
if (p.x > 440.) p -= float3(470.,0.,129.);
float2 uv = float2(p.x*.82+p.y*.9,p.z);
float wash = sin(uv.x*3.12+.37*sin(uv.y*1.6))+sin(uv.x*5.8+.32*sin(uv.y*.49));
float root = saturate(.46+.18*wash+.35*(Grain.r-Rock.g)+.09*sin(17.*uv.x+.28*uv.y));
float leak = saturate(1.-length((p.xy-float2(30.,-6.))*float2(.109,.144)));
float edges = smoothstep(2.,13.,abs(p.y));
float high = .7*smoothstep(10.,11.,p.z)*(1.-smoothstep(11.5,13.,p.z));
float foot = 1.-smoothstep(.12,2.3,p.z+8.4*(1.-smoothstep(-4.,-2.,p.z))+.25*wash);
float spores = .34*edges+.56*leak+.46*root+.34*foot+.31*high;
float growth = smoothstep(.08,.48,spores-1.37*Rock.g-.41*Grain.r-.16);
float wave = .53*sin(p.x*1.7+p.y)+.4*cos(p.x*.9-2.4*p.y)+.3*sin(p.y*5.35);
float puddle = smoothstep(.01,.59,.49*wave+.7*leak+1.61*(.66-Grain.r)+.18);
return float3(growth,lerp(root,puddle,FloorWeight),leak);
""",dict(P=node(m,'WorldPosition',-1250,-655),Rock=tint,Grain=grain,
         FloorWeight=node(m,'Constant',-990,-486,r=1. if paving else 0.)))
    colour=custom(m,'Cold limestone under damp moss',-362,-998,"""
float3 slab = Rock.rgb*float3(.78,.79,.74)*(.36+.71*Bed.r);
slab *= lerp(1.08,.5,saturate(Wear.g+.33*Wear.b));
return lerp(slab,Turf.rgb*float3(.43,.53,.23)*(.62+.32*Bed.r),Wear.r*.94);
""",dict(Rock=tint,Bed=node(m,'VertexColor',-715,-1420),
         Wear=wear,Turf=sample(m,MOSS+'A',-310)))
    rough=custom(m,'Standing water' if paving else 'Seeping joints',-363,-220,
        ('return lerp(lerp(.24+.27*Grain.r,.095,Wear.g),.73,Wear.r);' if paving else
         'return lerp(clamp(.44+.37*Grain.r-.34*Wear.g-.17*Wear.b,.23,.8),.82,Wear.r);'),
        dict(Wear=wear,Grain=grain),True)
    relief=custom(m,'Stone and growth',-366,282,"""
float3 n = lerp(Rock.rgb,Turf.rgb,Wear.r);
return normalize(float3(n.xy * Spread * (1.-.62*saturate(Wear.g)),max(.25,n.z)));
""",dict(Rock=sample(m,ROCK+'nor_dx_4k',86,True),Turf=sample(m,MOSS+'N',489,True),
         Wear=wear,Spread=node(m,'Constant',-708,690,r=.86 if paving else 1.72)))
    return save(m,{props.MP_BASE_COLOR:colour,props.MP_NORMAL:relief,props.MP_ROUGHNESS:rough})


def aged(m,tint,rough,metal):
    # A cavity mask survives on the anatomy. Most furniture is darker at
    # the bottom, where silt has lodged in the folds of the fabric.
    colour=custom(m,'Stained surface',-416,-199,"""
float grain = saturate(.22+Grime.g*2.25);
float fade = smoothstep(.06,.64,Grime.r+Grime.b*.22);
float3 base = Colour.rgb*grain*pow(max(.01,Face.r),1.6);
return lerp(base,base*.51+float3(.038,.028,.018),fade*.61);
""",dict(Grime=sample(m,ROCK+'diff_4k',-498,scale=2.75),Face=node(m,'VertexColor',-920,-79),
        Colour=node(m,'VectorParameter',-920,-712,parameter_name='Dye',default_value=u.LinearColor(*tint,1))))
    normal=sample(m,ROCK+'nor_dx_4k',470,True,2.75)
    return save(m,{props.MP_BASE_COLOR:colour,props.MP_NORMAL:normal,
                props.MP_ROUGHNESS:node(m,'Constant',-430,77,r=rough),
                props.MP_METALLIC:node(m,'Constant',-430,225,r=metal)})


def claret(m):
    # The runner is worn through on the walking line. Higher up the red
    # survives only in the protected folds, beneath the dusty nap.
    faded=custom(m,'Threadbare madder',-416,-137,"""
float3 p = P.xyz*.01;
if (p.x > 440.) p -= float3(470.,0.,129.);
float salt = sin(2.5*p.x+sin(5.*p.y))+sin(1.8*p.z+3.*p.y);
float walk = (1.-smoothstep(.2,1.6,abs(p.y+.18*salt)))*(1.-smoothstep(.08,.4,p.z));
float mark = saturate(.28+2.1*(Dirt.g-.3)+.11*salt+.38*walk);
float3 dye = float3(.183,.014,.019)*(.52+.89*Dirt.r);
float3 ash = float3(.091,.067,.046)*(.42+.89*Grain.r);
return lerp(dye,ash,mark*.79)*pow(max(.01,Face.r),1.45);
""",dict(P=node(m,'WorldPosition',-932,190),Face=node(m,'VertexColor',-920,-39),
         Dirt=sample(m,ROCK+'diff_4k',-675,scale=1.3),Grain=sample(m,ROCK+'rough_2k',-354,scale=3.2)))
    return save(m,{props.MP_BASE_COLOR:faded,props.MP_ROUGHNESS:node(m,'Constant',-430,177,r=.84),
                   props.MP_NORMAL:sample(m,ROCK+'nor_dx_4k',420,True,3.2)})


def old_stain(m):
    # The dry edge breaks along the same grain as the porous stone.
    m.set_editor_properties(dict(blend_mode=u.BlendMode.BLEND_MASKED,opacity_mask_clip_value=.48))
    beds='\n'.join(f'd = min(d, length((p - float2({x}.,{y}.))/float2({w}.,{h}.)));'
                   for x,y,w,h in STAINS)
    grain=sample(m,ROCK+'rough_2k',-520,scale=2.9)
    tint=sample(m,ROCK+'diff_4k',-901,scale=1.23)
    mask=custom(m,'Crusted rim',-605,-130,'float d = 8.; float2 p = P.xy; if (p.x>44000.) p.x -= 47000.;\n'+beds+"""
float fissures = .067*sin(p.x*.37+sin(p.y*.41))+.082*cos(.23*p.y+.11*p.x);
float erosion = .58*(Grain.r-.68)+.72*(Dirt.g-.3)+fissures;
return saturate(1.23-d+erosion);
""",dict(P=node(m,'WorldPosition',-1100,-135),Grain=grain,Dirt=tint),True)
    colour=custom(m,'Old iron in stone',-313,-770,"""
float3 clot = float3(.082,.016,.007)*(.31+1.38*Dirt.r);
return lerp(Dirt.rgb*.4,clot,saturate(2.*Rim-.78));
""",dict(Rim=mask,Dirt=tint))
    rough=custom(m,'Dried film',-330,140,'return saturate(.55+.38*Grain.r);',dict(Grain=grain),True)
    return save(m,{props.MP_OPACITY_MASK:mask,props.MP_ROUGHNESS:rough,props.MP_BASE_COLOR:colour,
                   props.MP_NORMAL:sample(m,ROCK+'nor_dx_4k',390,True,1.23)})


def slit(m):
    m.set_editor_property('shading_model',u.MaterialShadingModel.MSM_UNLIT)
    return save(m,{props.MP_EMISSIVE_COLOR:node(m,'Constant3Vector',-240,0,constant=u.LinearColor(2.1,3.5,5.8,1))})


def pane(m):
    # Broken leaded lights. Missing panes open to the actual sky.
    m.set_editor_properties(dict(shading_model=u.MaterialShadingModel.MSM_DEFAULT_LIT,
        blend_mode=u.BlendMode.BLEND_MASKED,opacity_mask_clip_value=.46,two_sided=True))
    world=node(m,'WorldPosition',-926,-534)
    tint=custom(m,'Weathered glass',-400,-230,"""
float3 p = P.xyz;
if (p.x>44000.) p -= float3(47000.,0.,12900.);
float r = length(float2(p.y,p.z-1552.));
float z = p.z;
float u = p.x > 7000. ? p.y : p.x;
float2 bars = abs(frac(float2(u/25.+z/40.,u/25.-z/40.))-.5);
float lead = 1.-.74*smoothstep(.43,.5,max(bars.x,bars.y));
float dust = .14+saturate(Dirt.g*1.43)*.71;
float back = p.x > 7000. ? .61 : .25;
float3 blue = lerp(float3(.32,.43,.56),float3(.65,.72,.71),.5+.5*sin(r*.045));
return blue*back*dust*lead*(.48+.49*smoothstep(337.,1120.,z));
""",dict(P=world,Dirt=sample(m,ROCK+'diff_4k',-98)))
    cut=custom(m,'Missing lights',-425,283,"""
float3 p = P.xyz;
if (p.x>44000.) p -= float3(47000.,0.,12900.);
if (p.x < 7000.) return 1.;
float2 lead = float2(p.y/25.+p.z/40.,p.y/25.-p.z/40.);
float2 edge = abs(frac(lead)-.5);
float cell = frac(52.982*frac(dot(floor(lead),float2(.06711,.00584))));
float fracture = .35+.24*sin(p.y*.047)+.15*cos(p.z*.054);
return max(step(.452,max(edge.x,edge.y)),step(fracture,cell));
""",dict(P=world),True)
    return save(m,{props.MP_BASE_COLOR:tint,props.MP_OPACITY_MASK:cut,
                   props.MP_ROUGHNESS:node(m,'Constant',-200,104,r=.29)})


def dust(m,magic=False):
    m.set_editor_properties(dict(blend_mode=u.BlendMode.BLEND_ADDITIVE,two_sided=True,
        shading_model=u.MaterialShadingModel.MSM_UNLIT,max_world_position_offset_displacement=38.))
    graph.set_base_material_usage(m,u.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES,True)
    motion=dict(Seconds=node(m,'Time',-1050,40),Seed=node(m,'PerInstanceRandom',-1050,210))
    drift=custom(m,'Suspended dust',-490,400,DRIFT,dict(motion,
        PointWS=node(m,'WorldPosition',-1050,395,
            world_position_shader_offset=u.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS),
        EyeWS=node(m,'CameraPositionWS',-1050,575),Local=node(m,'PreSkinnedPosition',-1050,755),
        Scale=node(m,'Constant',-1050,930,r=SIZE*(2.4 if magic else 1))))
    scatter=SCATTER
    if magic:
        scatter="""
float2 p = UV*2.-1.;
float t = frac(Seed*53.+Seconds*(.09+.06*Seed));
float spark = smoothstep(.78,.91,t)*(1.-smoothstep(.91,1.,t));
float spot = exp(-17.*dot(p,p))+.06*exp(-3.*dot(p,p));
return float3(.38,.76,1.)*Strength*spot*spark*(1.-smoothstep(970.,1610.,RangeCm));
"""
    light=custom(m,'Scattering',-490,-400,scatter,dict(motion,
        UV=node(m,'TextureCoordinate',-1050,-550),RangeCm=node(m,'PixelDepth',-1050,-350),
        Strength=node(m,'ScalarParameter',-1050,-175,parameter_name='Scattering',default_value=2.1 if magic else .73)))
    return save(m,{props.MP_WORLD_POSITION_OFFSET:drift,props.MP_EMISSIVE_COLOR:light})


def finishes():
    def finish(name,fn,*args):
        path=DEST+'/M_'+name
        if assets.does_asset_exist(path):
            return u.load_asset(path)
        m=material(name)
        if fn!=dust:
            graph.set_base_material_usage(m,u.MaterialUsage.MATUSAGE_NANITE,True)
        return fn(m,*args)
    wall=finish('DampStone',stone)
    flag=finish('WetFlags',stone,True)
    metal=finish('Tarnish',aged,(.39,.207,.055),.39,.61)
    palette=dict(Fellstone=wall,Web=wall,Dressed=wall,Paving=flag,Cave=wall,Pane=finish('PaleGlass',pane),
        Gold=metal,Brass=metal,Velvet=finish('Claret',claret),Seam=finish('Slit',slit),Strata=wall,
        Rust=finish('SunkIron',aged,(.143,.073,.042),.58,.63),
        Blood=finish('OldStain',old_stain),
        Bone=finish('Relic',aged,(.58,.48,.326),.71,0.))
    for slot,kind in [('Sable','Soot'),('Wax','Oak'),('Iron','Shale'),('Shale','Shale'),('Soot','Soot'),
                      ('Greenstone','Greenstone'),('Lime','Lime'),('Oak','Oak')]:
        palette[slot]=u.load_asset('/Game/Moonfall/Chapel/M_Chapel'+kind)
    for slot,kind in [('Flame','Flame'),('Ember','Honey')]:
        palette[slot]=u.load_asset('/Game/Hearth/M_Vespers'+kind)
    palette['Dust']=finish('HallDust',dust)
    palette['Cinder']=finish('Cinder',dust,True)
    return palette
