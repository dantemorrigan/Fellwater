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
return normalize(float3(normalXY, max(.45,Bed.z)));
"""

WEATHER="""
float3 P = Place*.01;
float wall = smoothstep(.012,.13,Stone.g);
float3 ash = Stone * (1.13 + .36*wall);
float3 trim = Cut * float3(.96,.98,1.02);
float3 colour = lerp(trim,ash,BlockAmount);
float stain = smoothstep(.055,.24,Wash.g);
float dark = 1.-smoothstep(0.,6.5,P.z-129.+2.0*stain);
float wet = saturate(.4*dark + .34*(1.-stain));
colour *= lerp(float3(.79,.84,.87),float3(1.13,1.075,.99),stain);
colour *= lerp(float3(1,1,1),float3(.42,.55,.43),wet);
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
    colour=custom(mat,'Damp footings and mineral wash',-380,-630,WEATHER,{
        'Place':node(mat,'WorldPosition',-840,-1370),
        'Variation':node(mat,'VertexColor',-845,-1150),
        'Wash':scaled(rock,-1400,-725,1.21,.225),
        'Stone':stone,'Cut':scaled(rock,-1400,-320,2.64,2.64),
        'BlockAmount':control('Ashlar weight',blocks,-259)})
    relief=custom(mat,'Split edges and dressed grain',-380,516,RELIEF,{
        'Block':node(mat,'TextureObject',-880,405,texture=texture,sampler_type=sampler(texture)),
        'UV':node(mat,'TextureCoordinate',-880,709),
        'Depth':control('Joint relief',depth,918),
        'Bed':scaled(norm,-1420,648,2.64,2.64,True),
        'Grit':scaled(norm,-1420,1070,11.7,11.7,True)})
    rough=custom(mat,'Mortar and worn faces',-380,61,
        'return clamp(.87-Stone.g*.66+(Noise.r-.5)*.36,.46,.97);',
        {'Stone':stone,'Noise':scaled(u.load_asset(CHAPEL+'rock_01_rough_2k'),-1410,127,2.64,2.64)},True)
    return finish(mat,{props.MP_BASE_COLOR:colour,props.MP_NORMAL:relief,props.MP_ROUGHNESS:rough})

def gate_light():
    # Cool grazing light along the outer mouldings. Limit the pool to the
    # gate so it does not wash out the black silhouette above the tree line.
    for side in (-1,1):
        pos=xyz(464,side*12,139 if side>0 else 146)
        obj=spawn(u.PointLight,'Moon bounce','Gate light',pos)
        comp=obj.get_component_by_class(u.PointLightComponent)
        comp.set_mobility(u.ComponentMobility.MOVABLE)
        comp.set_light_color(u.LinearColor(.44,.63,1.,1))
        comp.set_editor_properties(dict(intensity_units=u.LightUnits.CANDELAS,
            intensity=245. if side>0 else 140.,attenuation_radius=2450.,source_radius=185.,
            soft_source_radius=220.,cast_shadows=False,specular_scale=.57,volumetric_scattering_intensity=.04))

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
    gate_light()
    hearth_slopes.apply()
    editor.set_level_viewport_camera_info(xyz(447,8.21,125.42),Rot(0,29,-16))
    levels.editor_set_game_view(True)
    save()
    u.log('SPIRE LEVEL SAVED')

if __name__=='__main__': apply()
