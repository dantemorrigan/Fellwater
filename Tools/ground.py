"""Author the pasture / bracken / river gravel transition graph in UE."""
import unreal as u


def build(rebuild=False):
    lib = u.EditorAssetLibrary
    graph = u.MaterialEditingLibrary
    path = '/Game/Dale/M_Pasture'
    if lib.does_asset_exist(path):
        mat = u.load_asset(path)
        if not rebuild: return mat
        graph.delete_all_material_expressions(mat)
    else:
        mat=u.AssetToolsHelpers.get_asset_tools().create_asset(
            'M_Pasture','/Game/Dale',u.Material,u.MaterialFactoryNew())

    def make(kind, x, y, **properties):
        expr=graph.create_material_expression(mat,getattr(u,'MaterialExpression'+kind),x,y)
        for key,val in properties.items():
            expr.set_editor_property(key,val)
        return expr

    def link(a,b,pin,output=''):
        if not graph.connect_material_expressions(a,output,b,pin):
            raise RuntimeError(f'Link failed for {b.get_name()} {pin}')

    def product(a,b,x,y):
        m=make('Multiply',x,y)
        link(a,m,'A')
        link(b,m,'B')
        return m

    def tint(name,value,x,y):
        return make('VectorParameter',x,y,parameter_name=name,default_value=u.LinearColor(*value,1))

    def texture(key,normal,x,y,tile,tile_v=None):
        tex=u.load_asset(f'/Game/Materials/Landscape/Textures/{key}/T_{key}_'+('N' if normal else 'A'))
        kind='NORMAL' if normal else 'COLOR'
        if tex.get_editor_property('virtual_texture_streaming'):
            kind='VIRTUAL_'+kind
        s=make('TextureSample',x,y,texture=tex,
               sampler_type=getattr(u.MaterialSamplerType,'SAMPLERTYPE_'+kind))
        coord=make('TextureCoordinate',x-190,y,u_tiling=tile,v_tiling=tile_v or tile)
        link(coord,s,'Coordinates')
        return s

    weights=make('VertexColor',-2570,60)
    def lerp(a,b,mask,x,y):
        mix=make('LinearInterpolate',x,y)
        link(a,mix,'A')
        link(b,mix,'B')
        if isinstance(mask,str):
            link(weights,mix,'Alpha',mask)
        else:
            link(mask,mix,'Alpha')
        return mix

    def highland_amount(name,amount,x,y):
        strength=make('ScalarParameter',x,y,parameter_name=name,default_value=amount,
                      slider_min=0.,slider_max=1.)
        scaled=make('Multiply',x+240,y)
        link(strength,scaled,'A')
        link(weights,scaled,'B','G')
        return scaled

    # UV0 repeats every 2.45 m. Two unrelated scales keep the dry patches legible
    # across the valley after the fine ground textures have mipmapped away.
    ridge_uv=(.157,.233)
    soil_patches=texture('DrySoil',False,-2560,-820,.035,.053)
    ridge=texture('StoneyGround',False,-2560,-470,*ridge_uv)
    broad=make('SmoothStep',-2240,-820,const_min=.14,const_max=.42)
    fine=make('SmoothStep',-2240,-470,const_min=.018,const_max=.094)
    link(soil_patches,broad,'Value','R')
    link(ridge,fine,'Value','R')
    breakup=make('LinearInterpolate',-2020,-700,const_alpha=.41)
    link(broad,breakup,'A')
    link(fine,breakup,'B')
    weather=make('LinearInterpolate',-1810,-700,const_alpha=.76)
    link(weights,weather,'A','B')
    link(breakup,weather,'B')
    wear=make('SmoothStep',-1600,-700,const_min=.30,const_max=.66)
    link(weather,wear,'Value')
    bare=product(wear,highland_amount('Exposed soil',.42,-1840,-450),-1370,-640)

    grass=texture('GrassyLayer',False,-2560,-1540,1.00)
    soil=texture('DrySoil',False,-2560,-1190,.67)
    meadow=product(grass,tint('Sward',(.36,.87,.52),-2220,-1670),-1930,-1630)
    heath=product(grass,tint('Bracken',(.97,1.13,.56),-2220,-1440),-1930,-1400)
    baked=product(soil,tint('Outcrop',(.54,.60,.68),-2220,-1210),-1930,-1170)
    turf=lerp(meadow,heath,'G',-1600,-1510)
    field=lerp(turf,baked,bare,-1100,-1160)

    # Red marks both shingle and high scree. Restrict the larger rocks to the
    # upper slopes with green, and use the same blend for colour and normals.
    gravel=texture('StoneyGround',False,-2560,-110,1.58)
    stones=product(gravel,tint('Shingle',(1.16,1.04,.92),-2230,-80),-1930,-50)
    scree=product(ridge,tint('Scree',(1.02,1.15,1.32),-2230,-300),-1930,-260)
    fractured=highland_amount('Scree relief',.48,-1840,70)
    rocks=lerp(stones,scree,fractured,-1110,-280)
    ground=lerp(field,rocks,'R',-840,-880)
    clouds=lerp(tint('Fresh',(.62,.74,.66),-1430,-1540),
                tint('Sun bleached',(1.46,1.34,1.09),-1430,-1320),'B',-840,-1260)
    colour=product(ground,clouds,-480,-690)

    n0=texture('GrassyLayer',True,-2200,340,1)
    n1=texture('DrySoil',True,-2200,690,.67)
    n2=texture('StoneyGround',True,-2200,1040,1.58)
    ridge_normal=texture('StoneyGround',True,-2200,1390,*ridge_uv)
    field_normal=lerp(n0,n1,bare,-1100,480)
    rock_normal=lerp(n2,ridge_normal,fractured,-1100,1160)
    normal=make('Normalize',-450,560)
    link(lerp(field_normal,rock_normal,'R',-830,740),normal,'')
    for src,prop in [(colour,u.MaterialProperty.MP_BASE_COLOR),
                     (normal,u.MaterialProperty.MP_NORMAL),
                     (make('Constant',-340,130,r=.83),u.MaterialProperty.MP_ROUGHNESS)]:
        if not graph.connect_material_property(src,'',prop):
            raise RuntimeError(f'Missing input {prop}')
    graph.recompile_material(mat)
    lib.save_loaded_asset(mat,False)
    return mat
