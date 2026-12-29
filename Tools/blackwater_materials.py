"""Local materials for Blackwater Wood. Existing terrain and sky assets are read-only."""
import unreal as u
from dale import assets
from moonfall_materials import node, link, graph, props, save, sampler
from footing import sample, custom

DEST = '/Game/Blackwater'

def material(name):
    path = DEST+'/'+name
    if not assets.does_asset_exist(path):
        return u.AssetToolsHelpers.get_asset_tools().create_asset(name, DEST, u.Material, u.MaterialFactoryNew())
    mat = u.load_asset(path)
    graph.delete_all_material_expressions(mat)
    return mat

def sky():
    mat = material('M_Rainbreak')
    mat.set_editor_properties(dict(two_sided=True,shading_model=u.MaterialShadingModel.MSM_UNLIT,is_sky=True))
    panorama = u.load_asset('/Game/Moonfall/kloofendal_48d_partly_cloudy_puresky')
    inputs = dict(ViewRay=node(mat,'CameraVectorWS',-880,-410),
                  Clouds=node(mat,'TextureObject',-880,-240,texture=panorama,sampler_type=sampler(panorama)),
                  Seconds=node(mat,'Time',-880,20),
                  Radiance=node(mat,'ScalarParameter',-880,160,parameter_name='Skylight',default_value=.83))
    out = custom(mat,'Rain front over the ridge',"""
float3 ray = -normalize(ViewRay);
float up = saturate(ray.z);
float2 uv = float2(.26+atan2(ray.y,ray.x)*.159155+.00024*Seconds,
                   .498-asin(min(.99999,up))*.31831);
float c = Texture2DSampleLevel(Clouds,CloudsSampler,uv,2.3).r;
float veil = Texture2DSampleLevel(Clouds,CloudsSampler,uv+float2(.37-.00035*Seconds,.0),4.1).r;
float storm = smoothstep(.074,.56,c*.84+veil*.32);
float hole = exp(-2.8*length(ray-normalize(float3(1.,-.24,.49))));
float3 colour = lerp(float3(.28,.46,.49),float3(.047,.125,.16),smoothstep(.08,.87,up));
colour += hole*float3(.92,1.05,.96);
return Radiance*colour*(1.-storm*.68);
""",inputs,-410,-90)
    return save(mat,{props.MP_EMISSIVE_COLOR:out})

def trail(verge=None):
    mat = material('M_GreenThreshold' if verge else 'M_RainSoakedTrail')
    def read(path,scale,y,normal=False):
        uv = node(mat,'TextureCoordinate',-2400,y,u_tiling=scale,v_tiling=scale)
        return sample(mat,u.load_asset(path),uv,-2100,y,normal)
    def set_of(name,scale,y):
        path = '/Game/Footing/'+name
        return (read(path+'_color_4k',scale,y),read(path+'_nor_dx_4k',scale,y+280,True),
                read(path+'_arm_2k',scale,y+560))
    mud, mud_n, mud_arm = set_of('brown_mud_leaves_01',.74,-1580)
    stone,stone_n,stone_arm = set_of('rock_ground_02',.62,-580)
    moss_path = '/Game/Megascans/Surfaces/MossyGround/T_MossyGround_'
    moss = read(moss_path+'A',.73,460)
    moss_n = read(moss_path+'N',.73,760,True)
    macro = read('/Game/Footing/brown_mud_leaves_01_color_4k',.142,1130)
    paint = node(mat,'VertexColor',-1650,-1820)
    coverage = custom(mat,'Worn peat, loose stone and standing water',"""
float wear = smoothstep(.16,.85,Paint.r+.63*(Broad.r-.12));
float path = saturate(.29+.77*wear+.38*(Broad.r-Broad.g)-.48*(Paint.b-.46));
float rock = smoothstep(.12,.31,Broad.r*.78+Grit.r*.52+.11*(1.-Cavities.r));
float chips = path*(.05+.55*rock);
float pool = smoothstep(.53,.755,Paint.g+.21*(Broad.r-.1)+.15*(1.-MudArm.r)-.50*Grit.r);
return saturate(float3(path,chips,pool*wear*Dampness));
""",dict(Paint=paint,Broad=macro,Grit=stone,Cavities=stone_arm,MudArm=mud_arm,
          Dampness=node(mat,'ScalarParameter',-1740,430,parameter_name='Rain',default_value=1.)),-1230,-670)
    tint = custom(mat,'Dark humus under hemlocks',"""
float3 leaf = Peat*float3(.48,.48,.41)*lerp(.49,1.,MudArm.r);
float3 loam = lerp(Moss*float3(.47,.61,.45),leaf,Mask.x);
float3 wet = lerp(loam,Grit*float3(.43,.45,.43)*GritArm.r,Mask.y);
return wet*(.54+.80*Paint.b)*(1.-.54*Mask.z);
""",dict(Peat=mud,Moss=moss,Grit=stone,GritArm=stone_arm,MudArm=mud_arm,Paint=paint,Mask=coverage),-570,-1020)
    relief = custom(mat,'Silt below calm pools',"""
float3 bed = lerp(lerp(MossN,MudN,Mask.x),ShaleN,Mask.y);
return normalize(lerp(bed,float3(.0,.0,1.),Mask.z*.96));
""",dict(MossN=moss_n,MudN=mud_n,ShaleN=stone_n,Mask=coverage),-570,-380)
    sheen = custom(mat,'Rain film on exposed stone',"""
float grain = lerp(MudArm.g,GritArm.g,Mask.y);
return lerp(lerp(.69,.16+.35*grain,Mask.x),.082,Mask.z);
""",dict(MudArm=mud_arm,GritArm=stone_arm,Mask=coverage),-570,30,True)
    if verge: tint,relief,sheen = verge(mat,tint,relief,sheen)
    return save(mat,{props.MP_BASE_COLOR:tint,props.MP_NORMAL:relief,props.MP_ROUGHNESS:sheen})


def roots(name):
    # These scans normally pick up the sample landscape via its runtime
    # virtual texture. Blackwater has a mesh floor, so use the scans directly.
    mat = material('M_Wet'+name)
    graph.set_base_material_usage(mat,u.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES,True)
    graph.set_base_material_usage(mat,u.MaterialUsage.MATUSAGE_NANITE,True)
    prefix = '/Game/Megascans/3D_Assets/'+name+'/T_'+name
    uv = node(mat,'TextureCoordinate',-1260,0)
    colour = sample(mat,u.load_asset(prefix+'_A'),uv,-980,-290)
    normal = sample(mat,u.load_asset(prefix+'_N'),uv,-980,120,True)
    stain = custom(mat,'Rain-darkened wood','return Bark*float3(.71,.66,.59);',
                   dict(Bark=colour),-460,-300)
    rough = node(mat,'ScalarParameter',-480,-30,parameter_name='Wet roughness',default_value=.38)
    return save(mat,{props.MP_BASE_COLOR:stain,props.MP_NORMAL:normal,props.MP_ROUGHNESS:rough})
