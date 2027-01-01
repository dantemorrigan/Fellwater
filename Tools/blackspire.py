"""Blackspire surface graphs and installation into the authored Hearth map."""
from pathlib import Path
import sys
sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).resolve().parent))

import unreal as u
from dale import ROOT, actors, levels, editor, assets, spawn, xyz, Rot, save
from hearth import MAP, DEST, material, model, tools
from moonfall_materials import node, link, graph, props, sampler, save as finish

SOURCE=ROOT/'ArtSource/Hearth'
CHAPEL='/Game/Moonfall/Chapel/'

def ashlar():
    path=DEST+'/Ashlar_x4'
    if assets.does_asset_exist(path): return u.load_asset(path)
    task=u.AssetImportTask()
    task.filename=str(SOURCE/'Ashlar_x4.png')
    task.destination_path=DEST
    task.automated=True
    tools.import_asset_tasks([task])
    tex=next(t for t in task.get_objects() if isinstance(t,u.Texture2D))
    tex.set_editor_properties(dict(virtual_texture_streaming=False,
        power_of_two_mode=u.TexturePowerOfTwoSetting.RESIZE_TO_SPECIFIC_RESOLUTION,
        resize_during_build_x=4096,resize_during_build_y=4096))
    tex.set_editor_property('compression_settings',u.TextureCompressionSettings.TC_BC7)
    if not assets.save_loaded_asset(tex,False): raise RuntimeError(path)
    u.log('SPIRE ashlar '+str(assets.find_asset_data(path).get_tag_value('Dimensions')))
    return tex

def custom(mat,title,x,y,code,inputs,scalar=False):
    pins=[]
    for key in inputs:
        pin=u.CustomInput()
        pin.set_editor_property('input_name',key)
        pins.append(pin)
    out=u.CustomMaterialOutputType
    expr=node(mat,'Custom',x,y,inputs=pins,description=title,code=code,
              output_type=out.CMOT_FLOAT1 if scalar else out.CMOT_FLOAT3)
    for key,source in inputs.items(): link(source,expr,key)
    return expr

# Use wider taps for the chipped joint lips than the grain normal. The source
# is an albedo map, so the joints are an approximation, not surveyed depth.
RELIEF="""
float2 tap = float2(.0016,0);
float L = Texture2DSample(Block,BlockSampler,UV-tap.xy).g;
float R = Texture2DSample(Block,BlockSampler,UV+tap.xy).g;
float T = Texture2DSample(Block,BlockSampler,UV-tap.yx).g;
float B = Texture2DSample(Block,BlockSampler,UV+tap.yx).g;
float4 face = smoothstep(.018,.134,float4(L,R,T,B));
float2 ridge = (face.xz-face.yw)*Depth;
float2 normalXY = ridge + Bed.xy*1.36 + Grit.xy*.55;
normalXY = lerp(normalXY, Turf.xy*1.48, Wear.r);
normalXY.x += Wear.b;
return normalize(float3(normalXY, max(.45,Bed.z)));
"""

# Follow courses across the gatehouse. Keep a chipped lip on one side
# of each split and taper the smaller offshoot back into the stone.
WEAR="""
float3 p = PositionCm*.01;
float h = p.z-129.;
float grain = Grain.g-.5;
float drip = smoothstep(.05,.23,Wash.g);
float seam = 1.-smoothstep(.024,.105,Stone.g);
float damp = 1.-smoothstep(.45,7.5,h+3.*drip+1.4*grain);
float ledges = abs(frac((h + 1.85*grain + .45*sin(p.y*.94))/8.1)-.53);
float run = sin(p.y*.88+p.x*.41+.28*sin(h*.92))+.71*cos(p.y*.41-p.x*.75-h*.14);
float patch = smoothstep(.23,1.24,run+.81*(1.-drip)+.32*grain);
float moss = smoothstep(.51,.98,.54*damp+.24*seam+.39*(1.-drip)+.36*grain
    +.35*patch+.27*(1.-smoothstep(.02,.16,ledges)));
float z = h+.075*grain;
float x = p.y+.41*(p.x-470.);
float fault = x-lerp(-8.2,5.05,step(0.,x)) + .27*z
    + .38*abs(z-2.1)-.65*abs(z-3.7)+.31*abs(z-6.1)
    + .075*sin(12.*z)+.028*sin(37.*z)+.065*grain;
float spur = fault - .83*(z-3.7)+.10*sin(7.*(z-3.7));
float cut = abs(spur)<abs(fault) && z>3.7 ? spur*1.8 : fault;
float width = .047+.024*grain;
float fade = (1.-smoothstep(5.,7.4,z))*(1.-smoothstep(1.,3.,abs(p.x-470.)));
float split = fade*(1.-smoothstep(.18*width,width,abs(cut)));
return float3(moss,split,sign(cut)*split*.77);
"""

WEATHER="""
float3 P = Place*.01;
float wall = smoothstep(.012,.13,Stone.g);
float3 ash = Stone * (.91 + .29*wall);
float3 trim = Cut * float3(.72,.64,.52);
float3 colour = lerp(trim,ash,BlockAmount);
float stain = smoothstep(.055,.24,Wash.g);
float dark = 1.-smoothstep(0.,6.5,P.z-129.+2.0*stain);
float wet = saturate(.4*dark + .34*(1.-stain));
float oxide = smoothstep(-.55,.81,sin(P.x*.23+P.y*.37+.11*P.z)+.59*sin(P.z*.64+P.y*.12)+.34*stain);
colour *= lerp(float3(.48,.61,.58),float3(1.09,.86,.62),oxide);
colour *= lerp(.62,1.07,stain);
colour *= lerp(float3(1,1,1),float3(.42,.55,.43),wet);
colour = lerp(colour,Moss*float3(.52,.84,.27),Wear.r);
colour *= 1.-.86*Wear.g;
return colour * lerp(.67,1.23,Variation.r);
"""

def masonry(name,texture,blocks,depth):
    path=DEST+'/'+name
    if assets.does_asset_exist(path):
        mat=u.load_asset(path)
        graph.delete_all_material_expressions(mat)
    else:
        mat=material(name)
    graph.set_base_material_usage(mat,u.MaterialUsage.MATUSAGE_NANITE,True)
    def scaled(tex,x,y,a,b,normal=False):
        sample=node(mat,'TextureSample',x,y,texture=tex,sampler_type=sampler(tex,normal))
        link(node(mat,'TextureCoordinate',x-220,y,u_tiling=a,v_tiling=b),sample,'Coordinates')
        return sample
    def control(label,v,y):
        return node(mat,'ScalarParameter',-890,y,parameter_name=label,default_value=v)
    rock=u.load_asset(CHAPEL+'rock_01_diff_4k')
    norm=u.load_asset(CHAPEL+'rock_01_nor_dx_4k')
    stone=scaled(texture,-1430,-1140,1.,1.)
    wash=scaled(rock,-1400,-725,1.21,.225)
    grit=scaled(norm,-1420,1070,11.7,11.7,True)
    place=node(mat,'WorldPosition',-840,-1370)
    moss='/Game/Megascans/Surfaces/MossyGround/T_MossyGround_'
    wear=custom(mat,'Moss pockets and gatehouse fractures',-820,-1860,WEAR,{
        'PositionCm':place,'Wash':wash,'Stone':stone,
        'Grain':scaled(u.load_asset(CHAPEL+'rock_01_rough_2k'),-1420,-1810,5.1,5.1)})
    colour=custom(mat,'Damp footings and mineral wash',-380,-630,WEATHER,{
        'Place':place,'Wear':wear,'Moss':scaled(u.load_asset(moss+'A'),-1420,-1480,3.2,3.2),
        'Variation':node(mat,'VertexColor',-845,-1150),
        'Wash':wash,
        'Stone':stone,'Cut':scaled(rock,-1400,-320,2.64,2.64),
        'BlockAmount':control('Ashlar weight',blocks,-259)})
    relief=custom(mat,'Split edges and dressed grain',-380,516,RELIEF,{
        'Block':node(mat,'TextureObject',-880,405,texture=texture,sampler_type=sampler(texture)),
        'UV':node(mat,'TextureCoordinate',-880,709),
        'Depth':control('Joint relief',depth,918),
        'Bed':scaled(norm,-1420,648,2.64,2.64,True),
        'Grit':grit,'Wear':wear,'Turf':scaled(u.load_asset(moss+'N'),-1420,1470,3.2,3.2,True)})
    rough=custom(mat,'Mortar and worn faces',-380,61,
        'return clamp(.87-Stone.g*.66+(Noise.r-.5)*.36,.46,.97);',
        {'Stone':stone,'Noise':scaled(u.load_asset(CHAPEL+'rock_01_rough_2k'),-1410,127,2.64,2.64)},True)
    return finish(mat,{props.MP_BASE_COLOR:colour,props.MP_NORMAL:relief,props.MP_ROUGHNESS:rough})

def restore_keep():
    """Reimport the edited fortress and replace only its wall planting."""
    from collections import defaultdict
    from dale import groups, scan, transform
    from knight import fbx_options
    if not editor.get_editor_world().get_path_name().startswith(MAP+'.'):
        raise RuntimeError('Open Hearth first')
    keep=next(a for a in actors.get_all_level_actors() if a.get_actor_label()=='Blackspire')
    old=keep.static_mesh_component.get_editor_property('static_mesh')
    if old.get_path_name()!=DEST+'/Blackspire.Blackspire':
        raise RuntimeError('Unexpected gate mesh')
    bounds=old.get_bounding_box()
    mats={str(s.material_slot_name):s.material_interface for s in old.get_editor_property('static_materials')}
    task=u.AssetImportTask()
    task.filename=str(SOURCE/'Blackspire.fbx')
    task.destination_path=DEST
    task.destination_name='Blackspire'
    task.factory=u.FbxFactory()
    task.replace_existing=task.replace_existing_settings=task.automated=True
    opt=fbx_options(False)
    opt.static_mesh_import_data.build_nanite=True
    opt.reset_to_fbx_on_material_conflict=True
    opt.static_mesh_import_data.reorder_material_to_fbx_order=True
    opt.static_mesh_import_data.vertex_color_import_option=u.VertexColorImportOption.REPLACE
    task.options=opt
    tools.import_asset_tasks([task])
    mesh=next(m for m in task.get_objects() if isinstance(m,u.StaticMesh) and m.get_name()=='Blackspire')
    frame=mesh.get_bounding_box()
    if abs(frame.max.z-bounds.max.z)>5 or abs(frame.max.x-bounds.max.x)>5:
        raise RuntimeError(f'Check Blackspire scale before saving: {frame}')
    for i,slot in enumerate(mesh.get_editor_property('static_materials')):
        mesh.set_material(i,mats[str(slot.material_slot_name)])
    mesh.get_editor_property('body_setup').set_editor_property(
        'collision_trace_flag',u.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
    keep.static_mesh_component.set_static_mesh(mesh)
    keep.static_mesh_component.set_collision_profile_name('BlockAll')
    if not assets.save_loaded_asset(mesh,False): raise RuntimeError(mesh.get_path_name())
    u.log(f'BLACKSPIRE imported {mesh.get_path_name()} bounds {frame}')

    # Local metres, referenced to the threshold. Ivy descends from the
    # collar stones and shorter broken courses on the damaged piers.
    ivy='/Game/Megascans/3D_Plants/CreeperIvy/SM_CreeperIvy_'
    plants=defaultdict(list)
    for x,y,z,span,drops in [
            (-1.14,8.02,9.09,.29,[1.1,2.7,4.1,5.2,4.7,2.6]),
            (-1.12,-9.46,9.08,.31,[1.5,2.6,2.1,1.4]),
            (-1.12,8.29,16.81,.32,[2.2,4.7,3.3,1.4]),
            (-1.13,-9.25,16.84,.31,[4.8,5.6,3.9,2.6,1.9]),
            (-1.16,-10.95,4.18,.19,[1.4,2.7,2.8,1.8]),
            (-1.37,6.49,2.29,.17,[.7,.97,.38]),
            (-.91,-6.22,29.02,.46,[2.,4.8,6.7,3.5,4.1,1.8]),
            (-.91,1.84,29.01,.41,[1.1,2.4,4.,3.6,2.]),
            (-.91,-10.79,29.02,.39,[4.8,7.1,8.2,11.3,13.6,6.2,8.9,4.7,3.6]),
            (-.91,6.99,29.02,.28,[7.9,12.6,8.1,5.4,6.5,11.2,8.9,3.3,4.2,7.5]),
            (-1.08,7.78,24.32,.31,[1.4,3.2,7.6,5.6,3.8,6.6,3.1]),
            (-1.31,-7.23,18.25,.16,[4.8,7.1,4.5,3.4,5.2]),
            (-1.18,-9.28,24.19,.25,[7.1,9.8,5.3,6.2,8.4,4.5]),
            (-.91,-1.87,29.,.29,[2.6,5.4,4.1,2.9,1.2,5.7]),
            (-1.26,6.52,18.,.18,[5.6,9.1,6.8,4.5])]:
        for i,length in enumerate(drops):
            t=y+span*i
            key=ivy+('02','06','05','09')[i%4]
            plants[key].append(transform(470+x,t,129+z,87+i%3*4,2.1,1.42,-length*1.38,(-3,5,-2)[i%3]))
            plants[scan('IcelandicMossClusters_02')].append(
                transform(470+x+.06,t,129+z,0,.74,.82,.65,-61))

    for x,y,z,k in [(-1.77,6.49,.43,.53),(-1.84,6.76,.62,.67),(-1.97,7.25,.73,.8),
                     (-2.36,7.07,.59,.56),(-2.46,6.44,.25,.54),(-1.65,7.31,1.,.47),
                     (-1.53,6.72,1.25,.57),(-1.23,7.03,2.05,.49),(-1.12,6.58,3.32,.45),
                     (-2.11,-10.32,.47,.6),(-2.02,-10.89,.56,.71),(-1.72,-10.12,.92,.65),
                     (-1.13,-10.62,3.28,.71),(-1.16,-10.27,3.48,.59)]:
        plants[scan('IcelandicMossClusters_06')].append(transform(470+x,y,129+z,0,k,k*1.35,k,-39))
    folder='Blackspire wall growth'
    old=[a for a in actors.get_all_level_actors() if str(a.get_folder_path())==folder]
    if old: actors.destroy_actors(old)
    groups(folder,plants,12000,False)
    u.log(f'BLACKSPIRE wall planting {sum(map(len,plants.values()))}')


def apply():
    import hearth_slopes
    if not editor.get_editor_world().get_path_name().startswith(MAP+'.'):
        if not levels.load_level(MAP): raise RuntimeError(MAP)
    keep=next(a for a in actors.get_all_level_actors() if a.get_actor_label()=='Blackspire')
    texture=ashlar()
    finishes={'Fellstone':masonry('M_Ashlar',texture,1.,.86),
              'Dressed':masonry('M_Archivolt',texture,.34,.28)}
    mesh=model('Blackspire',finishes,nanite=True)
    keep.static_mesh_component.set_static_mesh(mesh)
    keep.static_mesh_component.set_collision_profile_name('BlockAll')
    old=[a for a in actors.get_all_level_actors() if str(a.get_folder_path())=='Gate light']
    if old: actors.destroy_actors(old)
    hearth_slopes.apply()
    editor.set_level_viewport_camera_info(xyz(447,8.21,125.42),Rot(0,29,-16))
    levels.editor_set_game_view(True)
    save()
    u.log('SPIRE LEVEL SAVED')

if __name__=='__main__': apply()
