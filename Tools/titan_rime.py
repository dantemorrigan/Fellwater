"""Weathering shared by the sculptures and the cut through the cirques."""
import unreal as u
from blackspire import custom
from dale import assets
from moonfall_materials import node, graph, props, link, sampler, save

DEST = '/Game/Titans'
TOOLS = u.AssetToolsHelpers.get_asset_tools()
SNOW = '/Game/Frostscape/Textures/T_Snow_'
SLATE = '/Game/Moonfall/Chapel/rock_01_'
SCREE = '/Game/Materials/Landscape/Textures/StoneyGround/T_StoneyGround_'

# Rock, track and hardpack use the same world scale on the ground and piled banks.
COVER = """
float3 n = normalize(Up);
float pore = dot(Stone.rgb, float3(.3,.5,.2));
float bed = Grain.r + .47*Chips.g;
float weathered = (bed-.29)*.71+(pore-.21)*.58 + (Churn.r-.16)*.32;
weathered += .14*(Porosity.r-.65)+.09*(Crystals.g-.64);
float height = smoothstep(10500.,39000.,Location.z);
float couloir = saturate(.19+2.6*Talus.g+1.13*Grain.g-.74*Stone.r);
float drift = Alpine * (.13 + .11*height + .63*(couloir-.41));
float crust = smoothstep(.31,.87,n.z+.13*n.y+weathered+Bias+drift);
// Snow drifts back into exposed stretches on the ascent. Preserve the
// close path but avoid drawing a continuous dark stripe across the valley.
float track = smoothstep(.16,.89,Paint.r + (bed-.27)*.61 + (Chips.r-.25)*.63 + (Churn.g-.15)*.41) * Survey;
// Across the west abutment the glacier and the snow mantle overlap.
// Share one wind-scoured strip until the last surviving arch.
float2 span = (Location.xy-float2(81600.,-8000.))*.01;
float crossing = smoothstep(-11.,-4.,span.x)*(1.-smoothstep(53.,61.,span.x));
crossing *= (1.-smoothstep(3.,5.,abs(span.y)))*saturate(Survey+step(.7,Bias));
float edge = abs(span.y+.32*sin(.26*span.x)+.46*(bed-.24)+.31*(Churn.g-.16));
float wear = (1.-smoothstep(.64,2.33,edge))*saturate(.51+weathered+.29*Chips.r);
track = lerp(track,wear,crossing);
crust = lerp(crust,1.,crossing*smoothstep(.72,.94,n.z));
track *= (1.-.57*smoothstep(5200.,28800.,RangeCm))*(.98-.19*couloir);
float tarn = smoothstep(.17,.83,Paint.g + (bed-.29)*.38) * Survey;
return float3(crust,track,tarn);
"""

ALBEDO = """
float grain = dot(Stone.rgb,float3(.31,.56,.13));
float chip = saturate(Chips.r*2.22);
float seam = saturate(Grain.g*1.85);
float grit = saturate(Churn.r*2.52);
float bloom = smoothstep(.082,.71,grain+.43*chip+.19*grit);
float3 strata = lerp(Old.rgb,Fresh.rgb,bloom) * (.54+.71*seam+.78*grain+.24*grit);
strata *= lerp(1.,.61+1.22*saturate(Talus.g*3.65),Alpine);
float pores = saturate(1.7*(Porosity.r-.41)+.52*grit);
float3 cortex = lerp(Old.rgb,Fresh.rgb,saturate(.25+.51*bloom+.11*pores));
// Broad salt stains survive the distant mips. Feather thin cracks as
// they go subpixel, leaving the sculpted socket and tooth paint intact.
float field = Grain.g - lerp(Talus.g,grain,.17);
float fissure = (1.-smoothstep(.005,.022+min(.012,.43*fwidth(field)),abs(field+.025)))
                *smoothstep(.07,.23,Talus.r+.14*Porosity.r);
cortex *= (.76+.52*smoothstep(-.068,.057,field))*(1.-.53*fissure);
cortex = lerp(cortex,cortex*float3(.57,.43,.32),.62*(1.-pores)*smoothstep(.02,.14,-field));
strata = lerp(strata,cortex*(.70+.19*pores+.25*seam+.20*grain),Bone);
float stain = (1.-Survey)*saturate(1.-Paint.r);
strata *= 1.-lerp(.48,.92,Bone)*stain;
float3 powder = lerp(float3(.39,.49,.61),float3(.88,.92,.96),saturate(Powder.r*1.14));
powder *= (.61+.19*seam+.085*chip+.13*Paint.b+.14*grit+.12*Crystals.g)*(1.-Bone*stain);
powder *= lerp(.72,1.,Crystals.r);
float furrow = smoothstep(.21,.84,grit+chip*.31+.27*seam);
float3 trail = lerp(float3(.10,.114,.12),float3(.52,.59,.66),.17+.83*furrow);
trail *= .61+.58*Powder.r;
float3 frozen = lerp(float3(.034,.105,.144),float3(.36,.54,.62),saturate(seam*chip+.14*grain+.12*Crystals.g));
float3 answer = lerp(strata,powder,Mask.r);
float rime = Bone*(1.-stain)*smoothstep(.06,.61,Mask.r)*smoothstep(-.048,.053,field+.046*fissure);
answer = lerp(answer,float3(.64,.78,.88),.44*rime);
answer = lerp(answer,trail,Mask.g);
return lerp(answer,frozen,Mask.b);
"""

RELIEF = """
float3 n = normalize(Up);
float3 w = n*n;
w *= w;
w /= max(.001,w.x+w.y+w.z);
float3 rock = float3(0.,SideX.xy)*w.x+float3(SideY.x,0.,SideY.y)*w.y+float3(RockNormal.xy,0.)*w.z;
float3 beds = float3(.78,.62,0.)*Split.x+float3(-.26,.33,1.)*Split.y;
float3 drift = float3(SnowNormal.xy,dot(SnowNormal.xy,float2(.24,-.37)));
float3 crystal = float3(.8*Fine.x-.6*Fine.y,.6*Fine.x+.8*Fine.y,.23*Fine.x-.16*Fine.y);
float3 gouge = lerp(rock*(.86-.29*Bone),drift*.88+crystal*.37,Mask.r);
gouge += beds*.23*Bone*(1.-Mask.r);
gouge += beds*Alpine*(.74-.54*Mask.r);
float3 grit = float3(.49*GritNormal.x,GritNormal.y,.36*GritNormal.x-.48*GritNormal.y);
gouge = lerp(gouge,rock*.28+drift*.51+grit*.59+crystal*.27,Mask.g);
gouge = lerp(gouge,drift*.15+crystal*.035,Mask.b);
// Tangential projection avoids both a hard basis switch and lighting seams
// where a cheek, a horn or a cliff curls from vertical into an upward face.
return normalize(n+gouge-n*dot(gouge,n));
"""

WEAR = """
float dry = Dry+.29*(Porosity.r-.64)+.07*(Grain.r-.15);
float powder = .65+.28*Crystals.g;
float trail = .47+.22*Crystals.g+.09*Porosity.r;
float rough = lerp(lerp(dry,powder,Mask.r),trail,Mask.g);
return clamp(lerp(rough,.13+.19*Crystals.g+.08*Grain.r,Mask.b),.16,.96);
"""

OCCLUSION = """
float cavity = 1.-.57*Bone*(1.-saturate(Paint.r));
float cleft = lerp(.78,1.,smoothstep(.045,.30,Stone.g+.09*Porosity.r));
float packed = lerp(.57,1.,Crystals.r);
float value = lerp(cleft,packed,Mask.r);
return lerp(cavity*lerp(value,.68*packed+.32*cleft,Mask.g),.95,Mask.b);
"""

SPECULAR = """
float substrate = lerp(.35,.23,Bone);
float glint = lerp(.20,.32,Crystals.g);
return lerp(lerp(substrate,glint,Mask.r)+.06*Mask.g,.33,Mask.b);
"""

TRIPLANAR = """
float3 w = Up*Up;
w *= w;
w /= max(.001,w.x+w.y+w.z);
return SideX.rgb*w.x+SideY.rgb*w.y+Top.rgb*w.z;
"""

TOP = 'return float3(P.xy/472.,0.);'
BEDDING = """
float2 bedding = float2(.78*P.x+.62*P.y,.33*P.y-.26*P.x+P.z);
return float3(bedding*float2(1.,1.67)/17600.,0.);
"""
PORES = 'return float3(float2(.74*P.x+.67*P.y,.45*P.y-.52*P.x+P.z)/274.,0.);'
FINE = """
float2 drift = float2(.80*P.x+.60*P.y+.23*P.z,-.60*P.x+.80*P.y-.16*P.z);
return float3(drift/34.,0.);
"""
SNOW_UV = 'return float3((P.xy + P.z*float2(.24,-.37))/186.,0.);'


def material(name):
    if assets.does_asset_exist(DEST+'/'+name):
        mat = u.load_asset(DEST+'/'+name)
        graph.delete_all_material_expressions(mat)
        return mat
    return TOOLS.create_asset(name,DEST,u.Material,u.MaterialFactoryNew())


def weathering():
    if assets.does_asset_exist(DEST+'/M_SnowLine'):
        return touch_up()
    mat = material('M_SnowLine')
    mat.set_editor_property('tangent_space_normal',False)
    for usage in (u.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES,u.MaterialUsage.MATUSAGE_NANITE):
        graph.set_base_material_usage(mat,usage,True)
    def scalar(name,value,y):
        return node(mat,'ScalarParameter',-1590,y,parameter_name=name,default_value=value)
    def color(name,rgb,y):
        return node(mat,'VectorParameter',-920,y,parameter_name=name,default_value=u.LinearColor(*rgb,1))
    up = node(mat,'VertexNormalWS',-2730,60)
    world = node(mat,'WorldPosition',-2730,-205)
    paint = node(mat,'VertexColor',-1570,-1230)
    def layer(name,path,projection,y,normal=False):
        tex = u.load_asset(path)
        if not tex:
            raise RuntimeError(path)
        texel = node(mat,'TextureSample',-1840,y,texture=tex,sampler_type=sampler(tex,normal))
        uv = custom(mat,name,-2310,y,projection,dict(P=world,N=up))
        pair = node(mat,'ComponentMask',-2030,y,r=True,g=True,b=False,a=False)
        link(uv,pair,'')
        link(pair,texel,'Coordinates')
        return texel
    rock = layer('Rock faces',SLATE+'diff_4k',TOP,-1780)
    grain = layer('Striations',SLATE+'diff_4k',
                  'return float3((P.xy*float2(.83,1.2)+P.z*float2(.2,2.32))/3700.,0.);',-1390)
    chips = layer('Shingle',SCREE+'A',
                  'return float3((P.yx + P.z*float2(-.48,.6))/264.,0.);',-980)
    powder = layer('Fine snow',SNOW+'BaseColor',SNOW_UV,-560)
    rock_normal = layer('Split stone',SLATE+'nor_dx_4k',TOP,240,True)
    snow_normal = layer('Wind ripples',SNOW+'Normal',SNOW_UV,620,True)
    furrows = 'return float3((P.xy*float2(.49,1.72)+P.z*float2(.36,-.48))/154.,0.);'
    churn = layer('Wind-scoured grain',SCREE+'A',furrows,1490)
    grit_normal = layer('Churned snow',SCREE+'N',furrows,1890,True)
    talus = layer('Shelves and chutes',SLATE+'diff_4k',BEDDING,2310)
    split = layer('Folded beds',SLATE+'nor_dx_4k',BEDDING,2710,True)
    survey = scalar('Survey',0,-178)
    alpine = scalar('Alpine',0,322)
    bone = scalar('Bone',0,509)
    cover = custom(mat,'Snow line and exposed cuts',-1220,-790,COVER,
                   dict(Up=up,Stone=rock,Grain=grain,Chips=chips,Churn=churn,Paint=paint,Survey=survey,
                        Alpine=alpine,Talus=talus,Location=world,RangeCm=node(mat,'PixelDepth',-1600,712),
                        Bias=scalar('Accumulation',-.10,32)))
    shade = custom(mat,'Old and fresh fractures',-474,-934,ALBEDO,
                   dict(Stone=rock,Grain=grain,Chips=chips,Churn=churn,Powder=powder,Paint=paint,Survey=survey,
                        Mask=cover,Talus=talus,Alpine=alpine,Bone=bone,Old=color('Weathered',(.043,.055,.074),-1510),
                        Fresh=color('Cleft',(.18,.19,.21),-1235)))
    normal = custom(mat,'Granular relief',-492,429,RELIEF,
                    dict(Up=up,RockNormal=rock_normal,SnowNormal=snow_normal,GritNormal=grit_normal,
                         Mask=cover,Split=split,Alpine=alpine,Bone=bone))
    rough = custom(mat,'Ice and powder',-495,-403,WEAR,
                   dict(Dry=scalar('Roughness',.73,1000),Mask=cover,Grain=grain),True)
    metal = custom(mat,'Exposed metal',-495,27,'return Alloy*(1.-Mask.r);',
                   dict(Alloy=scalar('Metal',0.,1210),Mask=cover),True)
    return detail(mat,shade,normal,rough,metal)


def detail(mat,shade,normal,rough,metal):
    # The existing material instances carry the survey, patina and bone
    # settings. Keep those connections and the original artist parameters.
    def inputs(expr):
        pins = graph.get_material_expression_input_names(expr)
        return dict(zip(pins,graph.get_inputs_for_material_expression(mat,expr)))

    def extend(expr,code,**extra):
        pins = [p.copy() for p in expr.get_editor_property('inputs')]
        for name in extra:
            pin = u.CustomInput()
            pin.set_editor_property('input_name',name)
            pins.append(pin)
        expr.set_editor_property('inputs',pins)
        expr.set_editor_property('code',code)
        for name,src in extra.items():
            link(src,expr,name)

    def projection(tex,code):
        # TextureSample -> ComponentMask -> the original metre-scale projection.
        mask = graph.get_inputs_for_material_expression(mat,tex)[0]
        uv = graph.get_inputs_for_material_expression(mat,mask)[0]
        uv.set_editor_property('code',code)

    colors = inputs(shade)
    cover = colors['Mask']
    layers = inputs(cover)
    normals = inputs(normal)
    world,up = layers['Location'],layers['Up']
    top = colors['Stone']
    # The two extra planar views use the same maps as the upper face.
    # Share their sampler, including the four existing stone projections.
    for tex in (top,normals['RockNormal'],colors['Talus'],normals['Split']):
        tex.set_editor_property('sampler_source',u.SamplerSourceMode.SSM_WRAP_WORLD_GROUP_SETTINGS)
    projection(top,TOP)
    projection(normals['RockNormal'],TOP)
    projection(colors['Talus'],BEDDING)
    projection(normals['Split'],BEDDING)

    def pair(title,code,y):
        uv = custom(mat,title,-3210,y,code,dict(P=world))
        coords = node(mat,'ComponentMask',-2930,y,r=True,g=True,b=False,a=False)
        link(uv,coords,'')
        return coords

    def layer(path,uv,y,normal_map=False):
        tex = u.load_asset(path)
        if not tex:
            raise RuntimeError(path)
        sample = node(mat,'TextureSample',-2590,y,texture=tex,sampler_type=sampler(tex,normal_map),
                      sampler_source=u.SamplerSourceMode.SSM_WRAP_WORLD_GROUP_SETTINGS)
        link(uv,sample,'Coordinates')
        return sample

    x = pair('Vertical beds facing X','return float3(P.yz/472.,0.);',-3350)
    y = pair('Vertical beds facing Y','return float3(P.xz/472.,0.);',-2590)
    stone = custom(mat,'Blend outcrop planes',-1630,-2410,TRIPLANAR,dict(Top=top,Up=up,
                   SideX=layer(SLATE+'diff_4k',x,-3350),SideY=layer(SLATE+'diff_4k',y,-2590)))
    snow = layer(SNOW+'ORM',pair('Packed snow',SNOW_UV,3270),3270)
    fine = layer(SNOW+'Normal',pair('Ice crystals',FINE,3660),3660,True)
    pores = layer(SLATE+'rough_2k',pair('Open pores',PORES,4060),4060)
    for expr,code in ((cover,COVER),(shade,ALBEDO)):
        extend(expr,code,Crystals=snow,Porosity=pores)
        link(stone,expr,'Stone')
    extend(normal,RELIEF,SideX=layer(SLATE+'nor_dx_4k',x,-2980,True),
           SideY=layer(SLATE+'nor_dx_4k',y,-2210,True),Fine=fine)
    extend(rough,WEAR,Crystals=snow,Porosity=pores)
    ao = custom(mat,'Occlusion in snow and bone',-506,1050,OCCLUSION,dict(
        Crystals=snow,Porosity=pores,Mask=cover,Paint=colors['Paint'],Bone=colors['Bone'],Stone=stone),True)
    spec = custom(mat,'Packed ice glint',-506,1470,SPECULAR,dict(
        Crystals=snow,Mask=cover,Bone=colors['Bone']),True)
    return save(mat,{props.MP_BASE_COLOR:shade,props.MP_NORMAL:normal,props.MP_METALLIC:metal,
                     props.MP_ROUGHNESS:rough,props.MP_AMBIENT_OCCLUSION:ao,props.MP_SPECULAR:spec})


def touch_up():
    """Upgrade the saved TitanCliff parent in place, leaving the map and instances intact."""
    mat = u.load_asset(DEST+'/M_SnowLine')
    if not mat:
        raise RuntimeError('Missing TitanCliff snow material')
    def output(prop):
        return graph.get_material_property_input_node(mat,prop)
    shade = output(props.MP_BASE_COLOR)
    if not isinstance(shade,u.MaterialExpressionCustom) or shade.get_editor_property('description')!='Old and fresh fractures':
        raise RuntimeError('Unexpected TitanCliff snow graph')
    ao = output(props.MP_AMBIENT_OCCLUSION)
    if isinstance(ao,u.MaterialExpressionCustom) and ao.get_editor_property('description')=='Occlusion in snow and bone':
        pins = dict(zip(graph.get_material_expression_input_names(shade),
                        graph.get_inputs_for_material_expression(mat,shade)))
        edits = [(pins['Mask'],COVER),(shade,ALBEDO),(output(props.MP_NORMAL),RELIEF)]
        if all(expr.get_editor_property('code')==code for expr,code in edits):
            return mat
        for expr,code in edits:
            expr.set_editor_property('code',code)
        return save(mat,{})
    result = detail(mat,shade,output(props.MP_NORMAL),output(props.MP_ROUGHNESS),output(props.MP_METALLIC))
    u.log('Titans: snow, granite and bone updated on '+result.get_path_name())
    return result


def finishes():
    master = weathering()
    def variation(name,old,fresh,bias,roughness,metal=0):
        dest = DEST+'/MI_'+name
        mi = (u.load_asset(dest) if assets.does_asset_exist(dest) else
              TOOLS.create_asset('MI_'+name,DEST,u.MaterialInstanceConstant,u.MaterialInstanceConstantFactoryNew()))
        graph.set_material_instance_parent(mi,master)
        for key,value in [('Weathered',old),('Cleft',fresh)]:
            graph.set_material_instance_vector_parameter_value(mi,key,u.LinearColor(*value,1))
        for key,value in [('Accumulation',bias),('Roughness',roughness),('Metal',metal),
                          ('Survey',float(name=='Rime')),('Bone',float(name=='Bone')),
                          ('Alpine',float(name in ('Rime','Gneiss')))]:
            graph.set_material_instance_scalar_parameter_value(mi,key,value)
        graph.update_material_instance(mi)
        if not assets.save_loaded_asset(mi,False): raise RuntimeError(dest)
        return mi
    palette = {
        'Granite':master,
        'Rime':variation('Rime',(.039,.05,.068),(.147,.181,.212),-.06,.76),
        'Gneiss':variation('Gneiss',(.023,.028,.036),(.121,.141,.179),-.135,.81),
        'Snow':variation('Snow',(.39,.48,.59),(.73,.79,.89),.79,.92),
        'Roof':variation('Roof',(.039,.052,.078),(.16,.18,.20),.21,.73),
        'Bone':variation('Bone',(.31,.245,.181),(.91,.792,.616),.12,.79),
        'Rust':variation('Rust',(.032,.022,.021),(.31,.103,.046),-.16,.63,.48),
        'Steel':variation('Steel',(.038,.046,.067),(.26,.32,.37),-.21,.37,.76),
        'Brass':variation('Brass',(.119,.047,.017),(.64,.36,.127),-.18,.43,.70),
        'Wood':variation('Wood',(.032,.019,.014),(.17,.093,.046),-.12,.77),
        'Dark':variation('Dark',(.005,.004,.006),(.019,.019,.021),-1.2,.94),
        'Ashlar':u.load_asset('/Game/Hearth/M_Ashlar'),
        'Archivolt':u.load_asset('/Game/Hearth/M_Archivolt')
    }
    m = material('M_Votive')
    m.set_editor_property('shading_model',u.MaterialShadingModel.MSM_UNLIT)
    graph.set_base_material_usage(m,u.MaterialUsage.MATUSAGE_NANITE,True)
    glow = node(m,'Constant3Vector',-280,0,constant=u.LinearColor(5.1,1.84,.42,1))
    palette['Ember'] = save(m,{props.MP_EMISSIVE_COLOR:glow})
    return palette
