"""Author GreenForest in the Unreal editor using the Blackwater level as a template."""
from pathlib import Path
import sys
sys.dont_write_bytecode = True
sys.path.insert(0,str(Path(__file__).resolve().parent))
from math import sin, cos, degrees, atan2, atan
from collections import defaultdict
from random import Random
import unreal as u
import dale
from dale import assets, actors, levels, editor, xyz
from moonfall_materials import node, props, sampler, save, link
from footing import custom, sample
from forest_road import section, CENTER, curve
from blackwater_survey import ground, trail_ground

LEVEL = '/Game/Blackwater/GreenForest'

def graph(name):
    path = '/Game/Dale/'+name
    if assets.does_asset_exist(path):
        material = u.load_asset(path)
        u.MaterialEditingLibrary.delete_all_material_expressions(material)
        return material
    return u.AssetToolsHelpers.get_asset_tools().create_asset(name,'/Game/Dale',u.Material,u.MaterialFactoryNew())

def traveler():
    mat = graph('M_Traveler')
    mat.set_editor_property('two_sided',True)
    settings = u.TextureCompressionSettings
    def channel(name,compression,y):
        destination = '/Game/Dale/Traveler'
        path = destination+'/'+name
        exists = assets.does_asset_exist(path)
        if exists:
            tex = u.load_asset(path)
        else:
            task = u.AssetImportTask()
            task.filename = str(dale.ROOT/'ArtSource/Walker'/(name+'.jpg'))
            task.destination_path = destination
            task.automated = True
            u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
            tex = next(t for t in task.get_objects() if isinstance(t,u.Texture2D))
        normal = compression == settings.TC_NORMALMAP
        options = dict(compression_settings=compression,srgb=name=='BaseColor',
                       virtual_texture_streaming=False,flip_green_channel=normal)
        if not exists or any(tex.get_editor_property(k) != v for k,v in options.items()):
            tex.set_editor_properties(options)
            if not assets.save_loaded_asset(tex,False): raise RuntimeError(path)
        return node(mat,'TextureSampleParameter2D',-1200,y,parameter_name=name,
                    texture=tex,sampler_type=sampler(tex,normal))
    base = channel('BaseColor',settings.TC_DEFAULT,-660)
    packed = channel('Surface',settings.TC_MASKS,-75)
    normal = channel('NormalMap',settings.TC_NORMALMAP,425)
    dye = node(mat,'VertexColor',-1200,-310)
    # The original atlas gives ~10 texels/cm at the shoulder. Reuse Rob
    # Tuytel's Brown Leather scan at ~60 texels/cm in the same tangent frame.
    uv = node(mat,'TextureCoordinate',-1580,950,u_tiling=6.,v_tiling=6.)
    grain = sample(mat,u.load_asset('/Game/Dale/Coachwork/T_CoachFinish'),uv,-1200,770)
    hide = sample(mat,u.load_asset('/Game/Dale/Coachwork/brown_leather_nor_dx_2k'),uv,-1200,1120,True)
    jacket = custom(mat,'Jacket without lining or hardware',"""
float brown = smoothstep(.001,.008,Cloth.r-Cloth.b) * (1.-smoothstep(.20,.36,Cloth.r));
return (1.-Uncoated)*brown*(1.-smoothstep(.13,.7,Map.b));
""",dict(Uncoated=dye,Cloth=base,Map=packed),-860,-310,True)
    link(dye,jacket,'Uncoated','A')
    color = custom(mat,'Leather dye',"""
float pores = clamp(2.45*(Scan.r-.21),-.25,.28);
return Cloth.rgb*Tint.rgb*(1.+Jacket*pores);
""",dict(Cloth=base,Tint=dye,Jacket=jacket,Scan=grain),-490,-560)
    wear = custom(mat,'Hide and denim','return clamp(Map.g+Jacket*.23*(Scan.g-.66),.22,1.);',
                  dict(Map=packed,Jacket=jacket,Scan=grain),-490,-195,True)
    relief = custom(mat,'Leather grain over the original creases',"""
float3 combined = normalize(float3(Folds.xy + .46*Grain.xy*Folds.z, Folds.z));
return lerp(Folds,combined,Jacket);
""",dict(Folds=normal,Grain=hide,Jacket=jacket),-490,430)
    fittings = custom(mat,'Metal fittings','return Map.b;',dict(Map=packed),-490,90,True)
    save(mat,{props.MP_BASE_COLOR:color,props.MP_ROUGHNESS:wear,props.MP_METALLIC:fittings,props.MP_NORMAL:relief})
    u.log('TRAVELER MATERIAL SAVED')

def hand_lamp():
    # Runtime texture parameters only. The defaults are project textures
    # so local fitting files are never saved into the distributable packages.
    mat = graph('M_HandLamp')
    mat.set_editor_property('two_sided',True)
    def channel(name,default,y):
        tex = u.load_asset('/Game/Dale/Traveler/'+default)
        return node(mat,'TextureSampleParameter2D',-1260,y,parameter_name=name,
                    texture=tex,sampler_type=sampler(tex,default=='NormalMap'))
    base = channel('BaseColor','BaseColor',-810)
    rough = channel('Roughness','Surface',-470)
    metal = channel('Metalness','Surface',-120)
    normal = channel('NormalMap','NormalMap',210)
    lens = channel('Lens','BaseColor',550)
    power = node(mat,'ScalarParameter',-1150,960,parameter_name='Power',default_value=0.)
    beam = custom(mat,'Lamp switch','return Light.rgb*Power*float3(2.2,1.94,1.47);',
                  dict(Light=lens,Power=power),-440,670)
    dx = custom(mat,'Tangent space','return float3(N.x,-N.y,N.z);',dict(N=normal),-480,300)
    wear = custom(mat,'Grip','return max(.13,Value.r);',dict(Value=rough),-460,-360,True)
    alloy = custom(mat,'Barrel','return Value.r;',dict(Value=metal),-450,-90,True)
    save(mat,{props.MP_BASE_COLOR:base,props.MP_ROUGHNESS:wear,props.MP_METALLIC:alloy,
              props.MP_NORMAL:dx,props.MP_EMISSIVE_COLOR:beam})
    u.log('LAMP MATERIAL SAVED')

def coachwork():
    mat = graph('M_Enamel')
    mat.set_editor_property('two_sided',True)
    paint = node(mat,'VertexColor',-790,-250)
    color = custom(mat,'Paint and leather','return pow(saturate(Paint),2.2);',dict(Paint=paint),-470,-300)
    roughness = node(mat,'ScalarParameter',-470,40,parameter_name='Roughness',default_value=.52)
    metal = node(mat,'ScalarParameter',-470,220,parameter_name='Metal',default_value=.08)
    glow = node(mat,'ScalarParameter',-770,420,parameter_name='Backlight',default_value=0.)
    light = custom(mat,'Instrument lights','return Lamp*Tint;',dict(Lamp=glow,Tint=color),-370,410)
    save(mat,{props.MP_BASE_COLOR:color,props.MP_ROUGHNESS:roughness,props.MP_METALLIC:metal,props.MP_EMISSIVE_COLOR:light})
    mat = graph('M_Windscreen')
    mat.set_editor_properties(dict(two_sided=True,blend_mode=u.BlendMode.BLEND_TRANSLUCENT))
    tint = node(mat,'Constant3Vector',-560,-130,constant=u.LinearColor(.06,.115,.119,1))
    glass = custom(mat,'Raking angle reflection',"""
float incidence = abs(dot(normalize(Eye),normalize(N)));
return .032+.096*step(0.,Front)+.43*pow(1.-saturate(incidence),3.);
""",dict(Eye=node(mat,'CameraVectorWS',-840,110),N=node(mat,'PixelNormalWS',-840,310),
         Front=node(mat,'TwoSidedSign',-840,530)),-480,160,True)
    save(mat,{props.MP_BASE_COLOR:tint,props.MP_OPACITY:glass,props.MP_ROUGHNESS:node(mat,'Constant',-340,320,r=.135)})
    upholstery()

def finish_map():
    path = '/Game/Dale/T_SaloonWear'
    if assets.does_asset_exist(path):
        return u.load_asset(path)
    task = u.AssetImportTask()
    task.filename = str(dale.ROOT/'Saved/Work/T_SaloonWear.png')
    task.destination_path = '/Game/Dale'
    task.automated = True
    u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    packed = next(t for t in task.get_objects() if isinstance(t,u.Texture2D))
    packed.set_editor_properties(dict(compression_settings=u.TextureCompressionSettings.TC_MASKS,
                                      srgb=False,virtual_texture_streaming=False))
    if not assets.save_loaded_asset(packed,False): raise RuntimeError(path)
    return packed

def upholstery():
    def coach_texture(key):
        texture = u.load_asset('/Game/Dale/Coachwork/' + key)
        if not texture:
            raise RuntimeError('Import the finish scans with Tools/playtest_sedan.py first')
        return texture
    leather_scan = coach_texture('brown_leather_nor_dx_2k')
    veneer = coach_texture('american_walnut_veneer_diff_2k')
    patina = coach_texture('T_CoachFinish')
    insert = coach_texture('T_SeatEmboss')
    mat = graph('M_Saloon')
    mat.set_editor_properties(dict(two_sided=True,shading_model=u.MaterialShadingModel.MSM_CLEAR_COAT))
    # Each Blender corner carries its own finish. A second UV set is
    # projected from the unanimated mesh so grain stays put during a turn.
    uv = node(mat,'TextureCoordinate',-2280,-320,coordinate_index=1)
    packed = finish_map()
    grain = sample(mat,packed,uv,-1930,-640)
    coarse = node(mat,'TextureCoordinate',-2270,-1110,coordinate_index=1,u_tiling=.31,v_tiling=.31)
    finish_mask = sample(mat,packed,coarse,-1930,-1080)
    spray = node(mat,'TextureCoordinate',-1880,-1380,coordinate_index=2)
    dirt = custom(mat,'Road film on the sills and wheel arches',"""
float grit = smoothstep(.39,.61,Marks.g+.16*(Grain.b-.63));
float fleck = smoothstep(.68,.88,Grain.b+.11*Marks.r);
float splash = saturate(Panel.x*(.19+.66*grit+.29*fleck));
float rub = saturate(Panel.y*(.16+1.27*Marks.r+.46*grit));
return float3(splash, rub, saturate(Grain.r*.72+Marks.r*.43)*rub);
""",dict(Marks=finish_mask,Grain=grain,Panel=spray),-1370,-1380)
    # UV3 is zero on trim, glass, the upholstery and the instruments.
    # On the shell it gives the continuous X/Z of the closed door in cm.
    sheet = node(mat,'TextureCoordinate',-1870,-1770,coordinate_index=3)
    # A longer sample of the same packed steel grain keeps the islands of
    # exposed primer readable beyond the first couple of mip levels.
    blotch_uv = node(mat,'TextureCoordinate',-2260,-2010,coordinate_index=1,u_tiling=.078,v_tiling=.078)
    blotch = sample(mat,packed,blotch_uv,-1900,-2010)
    damage = custom(mat,'Sill seams, worn arch lips and exposed primer',"""
float paint = step(.99,Sheet.y);
float x = Sheet.x*256.;
float z = (Sheet.y-1.)*256.;
float d = abs(abs(x)-132.);
float crown = lerp(67.,69.,step(0.,x));
float wheel = length(float2(d,(z-31.)*39./(crown-31.)));
float lip = abs(wheel-39.) + max(0.,26.-z);
float door = min(abs(x+23.),min(abs(x-72.),abs(x+111.)));
float crust = (Blotch.g-.465)*8. + (Blotch.b-.66)*1.3 + (Marks.g-.46)*4.;
float pits = (Grain.b-.66)*1.9 + (Marks.b-.66)*1.3 + .55*crust;
float arch = (1.-smoothstep(2.,10.,lip+3.*crust))*step(24.,z);
float sill = 1.-smoothstep(25.,40.,z+crust*5.);
float seam = (1.-smoothstep(.7,4.1,door+crust*1.9))*(1.-smoothstep(40.,81.,z));
float edge = max(seam,max(sill,arch))*saturate(Panel.y*1.25);
float flake = smoothstep(-.17,.25,pits + .38*crust + .24*Blotch.r);
float rust = smoothstep(.12,.65,edge*(.21+flake));
float primer = smoothstep(.41,.62,edge+.5*pits)*(1.-rust)*saturate(edge*2.);
float chips = max(primer,.57*smoothstep(.068,.18,Marks.r+.58*Grain.r)*(.1+.79*edge+.20*Panel.x));
float film = saturate(.05+.65*Panel.x+.09*edge+.18*crust);
return paint*float3(rust,chips,film);
""",dict(Sheet=sheet,Panel=spray,Grain=grain,Marks=finish_mask,Blotch=blotch),-1310,-1760)
    pigment = node(mat,'VertexColor',-1940,80)
    finish = node(mat,'TextureCoordinate',-1940,310)
    finish_scan = sample(mat,patina,uv,-2440,-760)
    emboss = sample(mat,insert,sheet,-2400,-1700)
    walnut = sample(mat,veneer,coarse,-2420,-1210)
    # The veneer swatch also appears on the centre console. Its position
    # in the Blender material list can change without changing this mask.
    surface = custom(mat,'Walnut, perforated panels and leather',"""
float3 key = abs(Ink.rgb*255.-float3(115.,70.,45.));
float wood = 1.-step(.6,max(key.x,max(key.y,key.z)));
float seat = step(Sheet.y,-.5);
float hide = smoothstep(.4,.46,Finish.x)*(1.-smoothstep(.56,.70,Finish.x))*(1.-Finish.y);
return float3(wood,seat,hide*(1.-step(.99,Sheet.y)));
""",dict(Ink=pigment,Sheet=sheet,Finish=finish),-1270,-460)
    dye = custom(mat,'Faded enamel, rubbed nickel and dressed hides',"""
float vinyl = smoothstep(.37,.59,Finish.x)*(1.-Finish.y);
float3 base = pow(saturate(Ink.rgb),2.2);
float3 aged = lerp(base,dot(base,float3(.21,.72,.07)).xxx,.09*Dirt.y);
aged *= (1.+vinyl*.43*(Grain.b-.66))*(1.+.23*(Marks.g-.47));
float3 scuff = lerp(float3(.25,.21,.17),float3(.46,.47,.43),Finish.y);
aged = lerp(aged,scuff,saturate(.52*Dirt.z+.12*Grain.r*vinyl));
float3 dust = float3(.088,.063,.041)*(.58+.86*Grain.g);
float3 original = lerp(aged,dust,.48*Dirt.x);
float pores = clamp(1.+2.8*(Scan.r-.21),.52,1.55);
float press = clamp(1.+.72*(Emboss.r-.753),.40,1.07);
original *= lerp(1.,pores,Trim.z)*lerp(1.,press,Trim.y);
float3 veneer = base*clamp(1.+3.55*(Wood.rgb-float3(.17,.16,.14)),.36,1.8);
original = lerp(original,veneer,Trim.x);
float3 oxide = lerp(float3(.013,.004,.002),float3(.205,.057,.009),smoothstep(.42,.56,Marks.g+.45*Marks.r));
float oxidation = saturate(3.4*(Scan.b-.44));
float3 enamel = base*(.99+.16*(Marks.g-.46)-.18*oxidation);
enamel = lerp(enamel,float3(.26,.224,.163),Wear.g);
enamel = lerp(enamel,oxide,Wear.r);
float3 mud = float3(.056,.046,.031)*(.55+.75*Grain.g+.47*Marks.r);
enamel = lerp(enamel,mud,saturate(Wear.b*(.43+.34*smoothstep(.39,.55,Grain.g))*(1.-.73*max(Wear.r,Wear.g))));
return lerp(original,enamel,step(.99,Sheet.y));
""",dict(Ink=pigment,Grain=grain,Marks=finish_mask,Dirt=dirt,Finish=finish,
         Wear=damage,Sheet=sheet,Scan=finish_scan,Trim=surface,Emboss=emboss,Wood=walnut),-790,-810)
    rough = custom(mat,'Pitted chrome, road film and hairline cuts',"""
float vinyl = smoothstep(.32,.54,Finish.x);
float pores = (Grain.b-.66)*lerp(.066,.36,vinyl);
float metal = (Marks.g-.47)*(.15+.33*Finish.y);
float patina = pores+metal+Grain.r*.12+Dirt.x*.28+Dirt.z*.38;
patina = lerp(patina,.33*(Scan.g-.66)+.05*Grain.r,Trim.z);
patina += Trim.y*.21*saturate(.75-Emboss.r);
patina *= 1.-.8*Trim.x;
float enamel = .36 + .2*(Marks.g-.46) + .78*(Scan.b-.42) + .25*Wear.b;
enamel = lerp(enamel,.66,Wear.g);
enamel = lerp(enamel,.86,Wear.r);
return clamp(lerp(Finish.x+patina,enamel,step(.99,Sheet.y)),.10,.94);
""",dict(Grain=grain,Marks=finish_mask,Dirt=dirt,Finish=finish,Wear=damage,Sheet=sheet,
         Scan=finish_scan,Trim=surface,Emboss=emboss),-690,-250,True)
    leather = sample(mat,leather_scan,uv,-1790,-220,True)
    pores = custom(mat,'Grain pressed into the upholstery',"""
float depth = lerp(.02,.57,Trim.z);
float relief = .012+.19*Wear.r+.12*Wear.g+.08*Wear.b;
return normalize(float3(Hide.xy*lerp(depth,relief,step(.99,Sheet.y)),1.));
""",dict(Hide=leather,Trim=surface,Wear=damage,Sheet=sheet),-720,-530)
    polished = custom(mat,'Lacquer mask',"""
float trim = (1.-smoothstep(.28,.46,Finish.x))*(1.-Finish.y)*.72;
float wax = .48*(1.-saturate(Wear.r+Wear.g+Wear.b));
return lerp(trim,wax,step(.99,Sheet.y));
""",dict(Finish=finish,Sheet=sheet,Wear=damage),-810,60,True)
    coat_roughness = custom(mat,'Oxidised lacquer',
                            'return lerp(.158,.205+.34*saturate(Scan.b-.42)+.3*Wear.b,step(.99,Sheet.y));',
                            dict(Sheet=sheet,Scan=finish_scan,Wear=damage),-515,240,True)
    metal = custom(mat,'Metal finish',"""
return lerp(saturate(Finish.y),.42*Wear.g*(1.-Wear.r),step(.99,Sheet.y));
""",dict(Finish=finish,Wear=damage,Sheet=sheet),-910,-180,True)
    shine = custom(mat,'Lamp lenses and warm dials','return Colour*Lamp;',
        dict(Colour=dye,Lamp=node(mat,'ScalarParameter',-1270,520,parameter_name='Backlight',default_value=0.)),
        -760,545)
    # The custom data inputs of the UE clear coat shading model.
    pins = {k.replace('_',''):getattr(props,k) for k in dir(props) if k.startswith('MP_CUSTOM_DATA')}
    outputs = {props.MP_BASE_COLOR:dye,props.MP_ROUGHNESS:rough,props.MP_METALLIC:metal,props.MP_EMISSIVE_COLOR:shine,props.MP_NORMAL:pores}
    if 'MPCUSTOMDATA0' in pins:
        outputs[pins['MPCUSTOMDATA0']] = polished
        outputs[pins['MPCUSTOMDATA1']] = coat_roughness
    save(mat,outputs)

def verge(mat,tint,relief,sheen,road):
    # Both materials sample the same wet leaf litter at the same world
    # coordinates. The highway UV frame faces the opposite direction.
    world = node(mat,'WorldPosition',-2070,2000)
    mask = custom(mat,'Shoulder to wet forest floor',"""
float2 p = PointWS.xy*.01;
float spread = 1.19+.17*cos(3.25*p.y)+.06*sin(8.6*p.y);
float edge = 1.-smoothstep(.16,spread,abs(p.x+2.5));
return edge*(1.-smoothstep(95.,101.,abs(p.y)));
""",dict(PointWS=world),-1570,2340,True)
    xy = node(mat,'ComponentMask',-1780,1940,r=True,g=True,b=False,a=False)
    link(world,xy,'')
    uv = node(mat,'Multiply',-1550,1940,const_b=.0074)
    link(xy,uv,'A')
    peat = '/Game/Footing/brown_mud_leaves_01'
    mud = sample(mat,u.load_asset(peat+'_color_4k'),uv,-1190,1500)
    normal = sample(mat,u.load_asset(peat+'_nor_dx_4k'),uv,-1190,1820,True)
    soil = custom(mat,'Damp grit at the trail mouth',"""
return lerp(TextureTint,Earth*float3(.56,.54,.48),Edge);
""",dict(TextureTint=tint,Earth=mud,Edge=mask),110,-660)
    detail = custom(mat,'Continuous grain across the shoulder',
        'return normalize(lerp(Bank,float3(Soil.xy*'+('-1.' if road else '1.')+',Soil.z),Edge));',
        dict(Bank=relief,Soil=normal,Edge=mask),110,-240)
    rough = custom(mat,'Damp stone','return lerp(Shine,.59,Edge);',
                   dict(Shine=sheen,Edge=mask),110,160,True)
    return soil,detail,rough

def approach_material():
    from blackwater_materials import trail
    return trail(lambda *args: verge(*args,False))

def highway():
    mat = graph('M_WetAsphalt')
    def read(path,k,y,normal=False):
        uv = node(mat,'TextureCoordinate',-2160,y,u_tiling=k,v_tiling=k)
        return sample(mat,u.load_asset('/Game/Footing/'+path),uv,-1880,y,normal)
    grit = read('rock_ground_02_color_4k',1.83,-1220)
    normal = read('rock_ground_02_nor_dx_4k',1.83,-870,True)
    earth = read('brown_mud_leaves_01_color_4k',.66,-520)
    cover = read('leafy_grass_color_4k',.57,-210)
    wear = read('brown_mud_leaves_01_color_4k',.071,90)
    shoulder = read('brown_mud_leaves_01_nor_dx_4k',.66,460,True)
    paint = node(mat,'VertexColor',-1770,800)
    coord = node(mat,'TextureCoordinate',-1800,1040)
    # MUTCD Fig. 3B-1, no passing in either direction on the wooded curves.
    # Five-inch stripes, five-inch centre gap, white at both outer edges.
    mask = custom(mat,'Worn edges, wet wheel tracks and centre paint',"""
float lane = abs(UV.x);
float aa = max(.004,.52*fwidth(UV.x));
float fleck = dot(Stone,float3(.21,.72,.07));
float verge = smoothstep(.09,.84,Colours.r+.5*(fleck-.26));
float border = min(abs(lane-3.58),abs(lane-.127));
float stripe = 1.-smoothstep(.0635-aa,.0635+aa,border);
float ink = stripe*(1.-.56*smoothstep(.09,.39,fleck))*saturate(.095/aa);
float tyre = 1.-smoothstep(.06,.27,abs(abs(lane-1.82)-.69));
float surface = saturate(.35+2.1*Macro.r+.19*tyre-.29*fleck);
return float3(verge,ink,surface);
""",dict(Stone=grit,Macro=wear,Colours=paint,UV=coord),-1280,-510)
    # FFellTyreTracks stores the measured left/right offsets and coverage
    # every 50 cm. Only the portion already driven receives the wet tread.
    address = custom(mat,'Tyre strip address',
        'return float2(saturate(((UV.y+1020.)*2.+.5)/2048.),.5);',dict(UV=coord),-2100,1360)
    address.set_editor_property('output_type',u.CustomMaterialOutputType.CMOT_FLOAT2)
    default = u.load_asset('/Game/Footing/brown_mud_leaves_01_arm_2k')
    strip = node(mat,'TextureSampleParameter2D',-1830,1340,parameter_name='TyreStrip',
                 texture=default,sampler_type=sampler(default))
    link(address,strip,'Coordinates')
    weight = node(mat,'ScalarParameter',-1710,1190,parameter_name='TyreWeight',default_value=0.)
    rut = custom(mat,'Loose shoulder, damp tyre hollows and scuffed lips',"""
float shoulder = -UV.x;
float here = smoothstep(-62.,-42.,UV.y)*(1.-smoothstep(5.4,12.,UV.y));
float edge = smoothstep(3.55,3.94,shoulder+.24*(Earth.r-.2))*(1.-smoothstep(5.88,6.66,shoulder));
float patch = edge*here;
float2 offsets = abs(shoulder - Strip.rg/max(.001,Strip.b));
float d = min(offsets.x,offsets.y);
float coverage = Strip.b*Weight*smoothstep(-1020.,-1017.,UV.y)*saturate(.14/max(.01,fwidth(UV.x)));
float groove = 1.-smoothstep(.003,.011,abs(d-.039));
float lug = smoothstep(.15,.35,abs(frac(10.*UV.y+3.6*d)-.5));
float tread = lerp(1.,.68+.32*lug-.39*groove,1.-smoothstep(.009,.04,fwidth(UV.y)));
float track = coverage*(1.-smoothstep(.073,.119,d+.012*(Earth.r-.3)))*tread;
float rim = coverage*(1.-smoothstep(.008,.066,abs(d-.132)));
float mud = smoothstep(.13,.46,.31*Dirt.g+1.23*Earth.g+.22*Stone.r);
return float3(patch*saturate(.33+.9*mud+.3*rim),track,patch*rim);
""",dict(UV=coord,Dirt=wear,Earth=earth,Stone=grit,Strip=strip,Weight=weight),-1160,1040)
    tint = custom(mat,'Weathered tarmac and a soft gravel verge',"""
float grey = dot(Stone,float3(.26,.65,.09));
float3 macadam = float3(.059,.064,.070)*(.47+1.67*grey)*(.76+1.28*Macro.r);
float3 lines = lerp(float3(.93,.52,.034),float3(.77,.79,.74),step(2.,abs(UV.x)));
float3 bank = lerp(Stone*.61+Soil*.37,Turf*float3(.49,.61,.46),smoothstep(.03,.87,Colours.g+.44*Soil.r));
float wiggle = .034*sin(UV.x*17.3)+.11*sin(UV.x*4.7)+.024*(grey-.16);
float joint = abs(frac((UV.y + wiggle + .46*UV.x)/17.7)-.5)*17.7;
float seam = abs(UV.x+1.65+.48*sin(UV.y*.71)+.09*sin(UV.y*5.14)+.022*sin(UV.y*24.));
float width = .012 + .025*saturate(Soil.g*5.);
float cracks = 1.-smoothstep(.007,width,min(joint,seam));
float weather = smoothstep(.36,.81,sin(.123*UV.y+.81*UV.x)+Macro.g+Soil.r);
float patch = smoothstep(.08,.39,Colours.b+.095*(Soil.g-grey));
float3 worn = lerp(macadam,Stone*.235*(1.-.65*Colours.b),patch);
worn = lerp(worn,lines,Mask.g*.84)*(1.-Mask.b*.23)*(1.-.22*Rut.y);
float3 gritBed = Stone*float3(.59,.51,.41) * (.52+.68*smoothstep(.07,.41,grey));
float3 washed = lerp(Soil*float3(.57,.50,.42),gritBed,smoothstep(.10,.36,grey+.23*Macro.g));
bank = lerp(bank, washed, Rut.x);
bank *= 1.-.56*Rut.y+.21*Rut.z;
return lerp(worn*(1.-.71*cracks*weather),bank*(.76+.44*Macro.r),Mask.r);
""",dict(Stone=grit,Macro=wear,Soil=earth,Turf=cover,Colours=paint,UV=coord,Mask=mask,Rut=rut),-540,-780)
    relief = custom(mat,'Rain film',"""
float2 shingle = Bank.xy*(1.+.44*Rut.x)+Grit.xy*(.85*Rut.x+.35*Rut.z);
float3 verge = normalize(float3(shingle*(1.-.35*Rut.y),max(.24,Bank.z)));
return normalize(lerp(float3(Grit.xy*(.24-.135*Mask.b),1.),verge,Mask.r));
""",dict(Grit=normal,Bank=shoulder,Mask=mask,Rut=rut),-530,-80)
    sheen = custom(mat,'Twin tracks','return lerp(.48-.31*Mask.b+.08*Mask.g+.11*Rut.y,.77-.18*Rut.x-.27*Rut.y+.06*Rut.z,Mask.r);',dict(Mask=mask,Rut=rut),-510,340,True)
    tint,relief,sheen = verge(mat,tint,relief,sheen,True)
    return save(mat,{props.MP_BASE_COLOR:tint,props.MP_NORMAL:relief,props.MP_ROUGHNESS:sheen})

def roadside():
    rng = Random(2419)
    paths = dale.plant_paths()
    fir, spruce = paths['trees']
    distant = spruce.replace('/high/','/low/')+'_low'
    oak = '/Game/Dale/Broadleaf/tree_small_02_1k'
    meadow = defaultdict(list)
    line = defaultdict(list)
    banks = defaultdict(list)
    for side in [-1,1]:
        # Keep the original trail planting above the eastern cut.
        def site(y,off):
            if side<0 and -132<y<132: return None
            return section(y,side*off)
        for index in range(1600):
            y = rng.uniform(-1410,165)
            p = site(y,rng.uniform(13,39))
            if not p: continue
            x,world_y,z = p
            h = rng.uniform(.76,1.66)
            line[distant].append(dale.transform(x,world_y,z-.42,rng.uniform(0,360),h,h,h,rng.uniform(-6,6)))
        # Overlapping belts break up the skyline through the side windows.
        # Space large trunks along the road, then vary the depth and crown.
        for near,far,spacing in [(7.55,11.4,4.7),(11.2,19.,3.65)]:
            for i in range(int(1550/spacing)):
                y = -1400 + (i+rng.uniform(.08,.92))*spacing
                p = site(y,rng.uniform(near,far))
                if not p: continue
                x,world_y,z = p
                model = rng.choice([fir,spruce,spruce,oak])
                k = rng.uniform(.89,1.56)*(1.36 if model==oak else 1.)
                banks[model].append(dale.transform(x,world_y,z-.26,rng.uniform(-180,180),k,k,k,rng.uniform(-4,4)))
        for i in range(1380):
            y = rng.uniform(-1390,147)
            p = site(y,rng.uniform(5.8,13.6))
            if not p: continue
            x,world_y,z = p
            k = rng.uniform(.73,1.74)
            meadow[rng.choice(paths['shrubs'])].append(dale.transform(x,world_y,z-.07,rng.uniform(0,360),k,k,k))
        for i in range(530):
            y = rng.uniform(-1390,147)
            for j in range(4):
                p = site(y+rng.uniform(-1.3,1.3),rng.uniform(5.25,8.8))
                if not p: continue
                x,world_y,z = p
                k = rng.uniform(.8,1.73)
                meadow[rng.choice(paths['ferns'])].append(dale.transform(x,world_y,z-.06,rng.uniform(0,360),k,k,k))
        for i in range(4500):
            y = rng.uniform(-1390,147)
            p = site(y,rng.uniform(4.25,6.95))
            if not p: continue
            x,world_y,z = p
            k = rng.uniform(.65,1.95)
            meadow[rng.choice(paths['grass'][:2])].append(dale.transform(x,world_y,z-.038,rng.uniform(0,360),k,k,k))
    # Wrap the forest around the outside of the pull-off. Low growth
    # stays behind the trunk line so the bonnet and open door have room.
    for start,end in [(-129.,-8.),(8.,129.)]:
        for i in range(57):
            y = rng.uniform(start,end)
            if abs(y)<95.:
                x = rng.uniform(-1.38,4.6)
                z = trail_ground(x,y)
            else:
                x,y,z = section(-y,-rng.uniform(7.13,7.1+max(0,abs(y)-95)*.1))
            model = rng.choice([fir,spruce,spruce,oak])
            k = rng.uniform(.76,1.32)
            banks[model].append(dale.transform(x,y,z-.26,rng.uniform(-180,180),k,k,k,rng.uniform(-4,4)))
        for i in range(540):
            y = rng.uniform(start,end)
            if abs(y)<95.:
                x = rng.uniform(-2.45,2.)
                z = trail_ground(x,y)
            else:
                x,y,z = section(-y,-rng.uniform(5.7,7.))
            model = rng.choice(paths['shrubs']+paths['ferns'])
            k = rng.uniform(.72,1.52)
            meadow[model].append(dale.transform(x,y,z-.11,rng.uniform(0,360),k,k,k))
    dale.groups('Highway/Horizon',line,15700,False)
    dale.groups('Highway/Shelter',banks,11500,True,True)
    dale.groups('Highway/Shoulder',meadow,6300,False)

def road_air():
    from moonfall_materials import link
    mat = graph('M_RoadAir')
    mat.set_editor_properties(dict(two_sided=True,blend_mode=u.BlendMode.BLEND_TRANSLUCENT,
                                   shading_model=u.MaterialShadingModel.MSM_UNLIT))
    point = node(mat,'VertexColor',-950,-245)
    edge = custom(mat,'Soft falloff','float2 p=UV*2.-1.; return pow(saturate(1.-dot(p,p)),1.65);',
                  dict(UV=node(mat,'TextureCoordinate',-1030,135)),-780,135,True)
    opacity = node(mat,'Multiply',-330,50)
    link(point,opacity,'A','A')
    link(edge,opacity,'B')
    save(mat,{props.MP_EMISSIVE_COLOR:point,props.MP_OPACITY:opacity})

def fit_trail(trail):
    removed = 0
    for actor in actors.get_all_level_actors():
        if actor.actor_has_tag('Terrain'):
            actor.static_mesh_component.set_static_mesh(trail)
        if str(actor.get_folder_path()).startswith('Highway'): continue
        for plants in actor.get_components_by_class(u.InstancedStaticMeshComponent):
            take, poses = [], []
            adjusted = False
            for idx in range(plants.get_instance_count()):
                pose = plants.get_instance_transform(idx,world_space=True)
                at = pose.translation
                if at.x < -249: take.append(idx)
                elif at.x < 1500 and abs(at.y)>500:
                    x,y = at.x*.01,at.y*.01
                    at.z += 100*(trail_ground(x,y)-ground(x,y))
                    pose.translation = at
                    adjusted = True
                poses.append(pose)
            if adjusted and not plants.batch_update_instances_transforms(0,poses,True,True,True):
                raise RuntimeError(plants.get_name())
            if take:
                plants.remove_instances(take)
                removed += len(take)
    return removed

def load_ground(name,mat):
    path = '/Game/Dale/'+name
    mesh = u.load_asset(path) if assets.does_asset_exist(path) else u.DaleEditing.import_grid(name,mat,False)
    if name == 'SM_GreenHighway':
        changed = u.DaleEditing.resurface_highway(mesh)
        if changed < 0: raise RuntimeError('Invalid highway survey')
        u.log(f'HIGHWAY graded {changed} vertices above the original foundation')
    if not mesh or not assets.save_loaded_asset(mesh,False): raise RuntimeError(name)
    return mesh

def build():
    road_air()
    coachwork()
    road = highway()
    if not levels.new_level_from_template(LEVEL,'/Game/Blackwater/Blackwater'):
        raise RuntimeError('GreenForest already exists or the Blackwater template is unavailable')
    if editor.get_editor_world().get_path_name().split('.')[0] != LEVEL:
        raise RuntimeError('Incorrect map')
    trail = load_ground('SM_GreenThreshold',approach_material())
    causeway = load_ground('SM_GreenHighway',road)
    removed = fit_trail(trail)
    road_actor = dale.spawn(u.StaticMeshActor,'West cut and lay-by','Highway')
    road_actor.static_mesh_component.set_static_mesh(causeway)
    road_actor.static_mesh_component.set_collision_profile_name('BlockAll')
    roadside()
    finish_cut()
    roadside_details()
    levels.editor_set_game_view(True)
    editor.set_level_viewport_camera_info(xyz(-7.78,38,2.2),dale.Rot(0,-4,-89))
    dale.save()
    u.log(f'GREEN FOREST SAVED. Cleared {removed} roadside placements.')

def join_approach():
    if editor.get_editor_world().get_path_name().split('.')[0] != LEVEL: raise RuntimeError('Incorrect map')
    upholstery()
    road = highway()
    trail = approach_material()
    for old,name,mat in [('SM_GreenApproach','SM_GreenThreshold',trail),
                         ('SM_WoodlandHighway','SM_GreenHighway',road)]:
        mesh = load_ground(name,mat)
        layers = [a.static_mesh_component for a in actors.get_all_level_actors() if isinstance(a,u.StaticMeshActor)
                  and a.static_mesh_component.static_mesh and a.static_mesh_component.static_mesh.get_name() in (old,name)]
        if len(layers)!=1: raise RuntimeError(str(layers))
        layers[0].set_static_mesh(mesh)
        layers[0].set_material(0,mat)
        u.log('APPROACH joined '+name+' with '+mat.get_name())
    levels.editor_set_game_view(True)
    editor.set_level_viewport_camera_info(xyz(-4.,3.8,1.99),dale.Rot(0,-19,-47))
    dale.save()
    u.log('APPROACH saved shared verge and coachwork')

def mirror_material():
    mat = graph('M_Silvered')
    mat.set_editor_properties(dict(two_sided=True,shading_model=u.MaterialShadingModel.MSM_UNLIT))
    texture = u.load_asset('/Engine/EngineResources/WhiteSquareTexture')
    rear = node(mat,'TextureSampleParameter2D',-1020,-305,parameter_name='Behind',
                texture=texture,sampler_type=sampler(texture))
    uv = node(mat,'TextureCoordinate',-1040,80)
    reflection = custom(mat,'Silvering and dark rim',"""
float2 d = abs(UV-.5);
float f = 1.-.22*smoothstep(.37,.50,max(d.x,d.y));
return Back.rgb*float3(.72,.84,.89)*f + float3(.006,.009,.012);
""",dict(UV=uv,Back=rear),-550,-100)
    save(mat,{props.MP_EMISSIVE_COLOR:reflection})

def finish_cut():
    if editor.get_editor_world().get_path_name().split('.')[0] != LEVEL: raise RuntimeError('Incorrect map')
    plants = dale.plant_paths()
    bank = defaultdict(list)
    old = [a for a in actors.get_all_level_actors() if str(a.get_folder_path())=='Highway/West cut']
    if old: actors.destroy_actors(old)
    rng = Random(4540)
    for y0,y1 in [(-94,-76),(13,93)]:
        for i in range(int(2.55*(y1-y0))):
            y = rng.uniform(y0,y1)
            off = rng.uniform(4.72,6.83)
            x,world_y,z = section(y,-off)
            model = rng.choice(plants['shrubs']+plants['ferns']+plants['grass'][:2])
            k = rng.uniform(.63,1.46)
            bank[model].append(dale.transform(x,world_y,z-.09,rng.uniform(0,360),k,k,k,rng.uniform(-9,9)))
        for i in range(int(.26*(y1-y0))):
            y = rng.uniform(y0,y1)
            x,world_y,z = section(y,-rng.uniform(5.38,6.5))
            k = rng.uniform(.24,.57)
            bank[dale.scan('IcelandicMossyRocks')].append(dale.transform(x,world_y,z-.21,rng.uniform(0,360),k,k,k))
    dale.groups('Highway/West cut',bank,7100,True)
    for actor in actors.get_all_level_actors():
        if isinstance(actor,u.ExponentialHeightFog):
            fog = actor.get_component_by_class(u.ExponentialHeightFogComponent)
            fog.set_editor_properties(dict(fog_density=.237,volumetric_fog_extinction_scale=3.42,
                                            fog_inscattering_luminance=u.LinearColor(.12,.193,.215,1)))

def clear_bay():
    # Check branch and foliage bounds as well as trunks. The parking pocket
    # widens as the car leaves its lane, then stays open around the door.
    cleared = 0
    for a in actors.get_all_level_actors():
        for group in a.get_components_by_class(u.InstancedStaticMeshComponent):
            mesh = group.get_editor_property('static_mesh')
            if not mesh: continue
            box = mesh.get_bounding_box()
            reach = max(abs(box.min.x),abs(box.min.y),abs(box.max.x),abs(box.max.y))
            take = []
            for i in range(group.get_instance_count()):
                t = group.get_instance_transform(i,True)
                at = t.translation
                # Keep grass off the flanks and the sight line to the stag.
                if 67100 < at.y < 68000 and -6210 < at.x < -5860:
                    take.append(i)
                    continue
                if at.x>600 or at.x<-900 or at.y<-1500 or at.y>7800: continue
                extent = reach*max(t.scale3d.x,t.scale3d.y)
                if at.y+extent < -610 or at.y-extent > 6700: continue
                margin = min(1.,max(0.,(at.y-extent-2200.)/4100.))
                if at.x-extent < -361.-183.*margin:
                    take.append(i)
            if take:
                group.remove_instances(take)
                cleared += len(take)
    u.log(f'BAY CLEARANCE: removed {cleared} overhanging placements')

def roadside_details():
    import road_edge, road_signs
    if editor.get_editor_world().get_path_name().split('.')[0] != LEVEL: raise RuntimeError('Incorrect map')
    u.SystemLibrary.execute_console_command(editor.get_editor_world(),'Interchange.FeatureFlags.Import.FBX 0')
    road_edge.place()
    clear_bay()
    road_signs.place()
    litter()
    stag()
    fur()
    u.log('VERGE DETAILS COMPLETE')

def roadside_mesh(name,rough,metal):
    directory = '/Game/Dale/Roadside'
    path = directory+'/'+name
    if assets.does_asset_exist(path):
        mesh = u.load_asset(path)
    else:
        opt = u.FbxImportUI()
        opt.automated_import_should_detect_type = False
        opt.mesh_type_to_import = u.FBXImportType.FBXIT_STATIC_MESH
        opt.import_as_skeletal = False
        opt.import_mesh = True
        opt.import_textures = False
        opt.import_materials = False
        opt.override_full_name = True
        data = opt.static_mesh_import_data
        data.combine_meshes = True
        data.auto_generate_collision = False
        data.generate_lightmap_u_vs = False
        data.vertex_color_import_option = u.VertexColorImportOption.REPLACE
        data.normal_import_method = u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS
        data.build_nanite = name=='Deer'
        task = u.AssetImportTask()
        source = 'Deer' if name in ('Deer','Coat') else 'Litter'
        task.filename = str(dale.ROOT/'ArtSource/Drive'/source/(name+'.fbx'))
        task.destination_path = directory
        task.factory = u.FbxFactory()
        task.automated = True
        task.options = opt
        u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
        mesh = next(o for o in task.get_objects() if isinstance(o,u.StaticMesh))
    mat = graph('M_Road'+name)
    mat.set_editor_property('two_sided',True)
    u.MaterialEditingLibrary.set_base_material_usage(mat,u.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES,True)
    if name == 'Deer':
        u.MaterialEditingLibrary.set_base_material_usage(mat,u.MaterialUsage.MATUSAGE_NANITE,True)
    color = custom(mat,'Worn print','return pow(saturate(Print.rgb),2.2);',
                   dict(Print=node(mat,'VertexColor',-790,-110)),-510,-130)
    outputs = {props.MP_BASE_COLOR:color,props.MP_METALLIC:node(mat,'Constant',-490,50,r=metal),
               props.MP_ROUGHNESS:node(mat,'Constant',-490,200,r=rough)}
    if name=='Coat':
        outputs[props.MP_WORLD_POSITION_OFFSET] = guard_hairs(mat)
        outputs[props.MP_SPECULAR] = node(mat,'Constant',-490,330,r=.24)
    save(mat,outputs)
    for slot in range(len(mesh.get_editor_property('static_materials'))): mesh.set_material(slot,mat)
    if not assets.save_loaded_asset(mesh,False): raise RuntimeError(path)
    box = mesh.get_bounding_box()
    u.log(f'ROADSIDE {mesh.get_name()} cm {box.min} to {box.max}')
    return mesh

def litter():
    directory = '/Game/Dale/Roadside'
    folder = 'Highway/Litter'
    if any(str(a.get_folder_path()) == folder for a in actors.get_all_level_actors()): return
    for name,rough,metal in [('Can',.46,.51),('Newspaper',.83,0.)]:
        roadside_mesh(name,rough,metal)
    # Scattered near three places where a traveller could pull off.
    cans = [(-1289.,-4.01,51),(-1062.,4.14,-21),(-825.,-4.06,6),(-591.,-4.19,-82),(-346.,4.08,104),(-225.,-4.14,31)]
    papers = [(-1288.24,-4.26,34),(-1002.,-4.05,-83),(-590.57,-4.01,112),(-331.,4.10,-54),(-154.,-4.08,22)]
    groups = defaultdict(list)
    for model,placements in [('Can',cans),('Newspaper',papers)]:
        for station,off,yaw in placements:
            x,y,z = section(station,off)
            groups[directory+'/'+model].append(dale.transform(x,y,z+.005,yaw,1.,1.,1.))
    dale.groups(folder,groups,3800,True)

def stag():
    # Match the actual shoulder gradient under the body, keeping the
    # antler tips and outstretched leg outside the solid edge stripe.
    folder = 'Highway/Warning'
    old = [a for a in actors.get_all_level_actors() if str(a.get_folder_path())==folder]
    if old: actors.destroy_actors(old)
    mesh = roadside_mesh('Deer',.69,0.)
    station, offset = -675., -4.94
    x,y,z = section(station,offset)
    def height(dx,dy):
        return section(station-dy,curve(CENTER,station-dy)-x-dx)[2]
    pitch = degrees(atan((height(.6,0.)-height(-.6,0.))/1.2))
    roll = degrees(atan((height(0.,-.9)-height(0.,.9))/1.8))
    a = dale.spawn(u.StaticMeshActor,'Fallen stag',folder,xyz(x,y,z-.028))
    a.set_actor_rotation(dale.Rot(roll,pitch,0.),False)
    a.set_editor_property('tags',[u.Name('HighwayStag')])
    part = a.static_mesh_component
    part.set_static_mesh(mesh)
    part.set_editor_property('receives_decals',False)
    part.set_collision_profile_name('NoCollision')
    blood = u.load_asset('/Game/Dale/Wight/M_PooledBlood')
    for i,(dx,dy,w,h,yaw) in enumerate([
        (-.19,.23,137,88,-14),(-.68,.16,70,69,29),(-.59,.74,72,42,39),
        (-.95,.51,49,22,71),(-.93,1.09,27,29,-43),(-1.02,1.35,9,17,38),
        (.46,.38,56,28,-51),(.86,.74,78,14,-53),(1.32,1.16,36,17,-41),
        (1.57,1.35,16,11,27),(-.65,1.47,7,11,18),(-.89,1.71,4,6,-40)
    ]):
        mark = dale.spawn(u.DecalActor,f'Trail {i:02}',folder,
                          xyz(x+dx,y+dy,height(dx,dy)),-90,yaw)
        comp = mark.get_component_by_class(u.DecalComponent)
        comp.set_decal_material(blood)
        comp.set_editor_properties(dict(decal_size=u.Vector(36.,w,h),fade_screen_size=.002))
    # An opening through the canopy, on the road side of the carcass.
    light = dale.spawn(u.PointLight,'Verge skylight',folder,xyz(x-1.13,y+1.46,z+2.48))
    lamp = light.get_component_by_class(u.PointLightComponent)
    lamp.set_mobility(u.ComponentMobility.MOVABLE)
    lamp.set_editor_properties(dict(intensity_units=u.LightUnits.CANDELAS,intensity=75.,
                                    source_radius=96.,attenuation_radius=585.,cast_shadows=False,
                                    volumetric_scattering_intensity=.08))
    u.log(f'STAG at {x:.3f},{y:.3f},{z:.3f}, angle {pitch:.2f},{roll:.2f}')

def guard_hairs(mat):
    # The FBX records the length of each combed lock and its distance
    # from the root in UV0. The skin, wound and antlers are a separate mesh.
    wind = u.load_asset('/Game/Frostscape/WorldSettings/MPC_GlobalWind')
    def channel(label,y):
        return node(mat,'CollectionParameter',-1460,y,collection=wind,parameter_name=label)
    mat.set_editor_property('max_world_position_offset_displacement',1.6)
    return custom(mat,'Guard hair flex in the canopy breeze',"""
float2 flow = float2(cos(Turns*6.2831853),sin(Turns*6.2831853));
float2 crosswind = float2(-flow.y,flow.x);
float along = dot(P.xy,flow);
float phase = Seconds * Rate * 5.;
float gust = sin(along*.0036-phase);
float ripple = sin(along*.094 + P.z*.035 - phase*3.3);
float tufts = sin(dot(P.xy,crosswind)*.215 + P.z*.082 - phase*5.4);
float bend = saturate(1.-Guide.y);
float scale = 9.*saturate(Guide.x)*bend*bend*saturate(Strength/3.45);
float2 sway = flow*(.041+.033*gust+.026*ripple) + crosswind*(.016*tufts+.012*ripple);
return scale*float3(sway,.012*ripple+.008*tufts);
""",dict(Guide=node(mat,'TextureCoordinate',-1460,470),
         P=node(mat,'WorldPosition',-1460,650,world_position_shader_offset=
                u.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS),
         Seconds=node(mat,'Time',-1460,850),
         Turns=channel('Wind Direction',1050),Rate=channel('Wind Speed',1230),
         Strength=channel('Wind Strength',1410)),-740,660)

def fur():
    if editor.get_editor_world().get_path_name().split('.')[0] != LEVEL: raise RuntimeError('Incorrect map')
    u.SystemLibrary.execute_console_command(editor.get_editor_world(),'Interchange.FeatureFlags.Import.FBX 0')
    group = actors.get_all_level_actors()
    deer = next(a for a in group if a.actor_has_tag('HighwayStag'))
    mesh = roadside_mesh('Coat',.72,0.)
    old = [a for a in group if a.get_actor_label()=='Guard hairs']
    if old: actors.destroy_actors(old)
    coat = dale.spawn(u.StaticMeshActor,'Guard hairs','Highway/Warning',deer.get_actor_location())
    coat.set_actor_rotation(deer.get_actor_rotation(),False)
    part = coat.static_mesh_component
    part.set_static_mesh(mesh)
    part.set_editor_properties(dict(receives_decals=False,cast_shadow=False,visible_in_ray_tracing=False))
    part.set_collision_profile_name('NoCollision')
    part.set_cull_distance(4100.)
    u.log('STAG COAT SAVED')

def road_preview(close=False):
    import time
    levels.editor_set_game_view(True)
    actors.set_selected_level_actors([])
    x,y,z = section(-675.,-4.94)
    editor.set_level_viewport_camera_info(xyz(x-3.5,y+6.38,z+1.36),dale.Rot(0,-8,-61.3))
    if close:
        editor.set_level_viewport_camera_info(xyz(x-1.36,y+1.74,z+1.06),dale.Rot(0,-16,-52.))
    file = dale.ROOT/'Saved/Screenshots/JourneyArt'/('CoatInUnreal.png' if close else 'RoadWarning.png')
    file.parent.mkdir(exist_ok=True,parents=True)
    start = time.monotonic()
    captures = [(8.,file)]
    if close: captures.append((9.45,file.with_name('StagBreeze.png')))
    requested = 0
    def after_draw(dt):
        nonlocal requested
        elapsed = time.monotonic()-start
        if elapsed > 45 or (requested==len(captures) and captures[-1][1].exists()):
            u.unregister_slate_post_tick_callback(handle)
            u.EditorPythonScripting.set_keep_python_script_alive(False)
        elif requested<len(captures) and elapsed>captures[requested][0]:
            u.AutomationLibrary.take_high_res_screenshot(1440,810,str(captures[requested][1]))
            requested += 1
    handle = u.register_slate_post_tick_callback(after_draw)
    u.EditorPythonScripting.set_keep_python_script_alive(True)

if __name__ == '__main__':
    if '-ShoulderMaterial' in u.SystemLibrary.get_command_line():
        highway()
        u.log('PULL-OFF MATERIAL SAVED')
    elif '-JoinApproach' in u.SystemLibrary.get_command_line():
        join_approach()
    elif '-LampMaterial' in u.SystemLibrary.get_command_line():
        hand_lamp()
    elif '-JacketMaterial' in u.SystemLibrary.get_command_line():
        traveler()
    elif '-TravelerMaterial' in u.SystemLibrary.get_command_line():
        traveler()
        hand_lamp()
    elif '-Coat' in u.SystemLibrary.get_command_line():
        fur()
        dale.save()
        road_preview(True)
    elif '-RoadsideDetails' in u.SystemLibrary.get_command_line():
        roadside_details()
        dale.save()
        road_preview()
    elif '-SaloonFinish' in u.SystemLibrary.get_command_line():
        upholstery()
        u.log('SALOON FINISH SAVED')
        if '-ForestManifest' in u.SystemLibrary.get_command_line():
            import storm
    elif '-SaloonMaterials' in u.SystemLibrary.get_command_line():
        coachwork()
        u.log('SALOON MATERIALS SAVED')
        if '-PreviewRoad' in u.SystemLibrary.get_command_line():
            road_preview()
    else:
        mirror_material()
        build()
