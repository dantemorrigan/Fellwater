"""Close terrain layers and projected litter. Run from the UE editor."""
from math import atan, cos, degrees, hypot, radians, sin
from pathlib import Path
import sys

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import unreal as u
import hearth_survey as vale
import moonfall_survey as hill
import topography as dale
import trail_verges
from dale import ROOT, actors, assets, editor, levels, save, spawn, xyz
from moonfall_materials import graph, link, node, props, sampler, save as finish

DEST = '/Game/Footing'
SCANS = {'Loam':'brown_mud_leaves_01', 'Scree':'rock_ground_02', 'Fall':'leafy_grass'}
BASES = {'Dale':('SM_Dale','/Game/Dale/M_Pasture'),
         'Moonfall':('SM_Moonfall','/Game/Moonfall/M_AbbeyPath'),
         'Hearth':('SM_HearthVale','/Game/Hearth/M_Switchback')}
TAG = 'FellwaterGroundMarks'
FOLDER = 'Ground detail/Drifts'


def texture(filename, kind):
    path = DEST + '/' + Path(filename).stem
    if assets.does_asset_exist(path):
        return u.load_asset(path)
    task = u.AssetImportTask()
    task.filename = str(ROOT / 'ArtSource/Footing' / filename)
    task.destination_path = DEST
    task.automated = True
    u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    tex = next(t for t in task.get_objects() if isinstance(t, u.Texture2D))
    compression = u.TextureCompressionSettings
    tex.set_editor_properties(dict(virtual_texture_streaming=False, srgb=kind=='color',
        compression_settings={'normal':compression.TC_NORMALMAP, 'color':compression.TC_DEFAULT,
                              'packed':compression.TC_MASKS}[kind]))
    if not assets.save_loaded_asset(tex, False):
        raise RuntimeError(path)
    u.log(f'FOOTING {tex.get_path_name()} {tex.blueprint_get_size_x()} px')
    return tex


def scans():
    result = {}
    for key, name in SCANS.items():
        packed = 'mask' if key=='Fall' else 'arm'
        result[key] = (texture(name+'_color_4k.png','color'),
                       texture(name+'_nor_dx_4k.jpg','normal'),
                       texture(name+'_'+packed+'_2k.jpg','packed'))
    return result


def sample(mat, tex, uv, x, y, normal=False):
    # Share the wrap sampler across the new layers and keep streams distance driven.
    src = node(mat,'TextureSample',x,y,texture=tex,sampler_type=sampler(tex,normal),
               sampler_source=u.SamplerSourceMode.SSM_WRAP_WORLD_GROUP_SETTINGS)
    link(uv,src,'Coordinates')
    return src


def custom(mat, title, code, values, x, y, scalar=False):
    pins = []
    for name in values:
        pin = u.CustomInput()
        pin.set_editor_property('input_name',name)
        pins.append(pin)
    output = u.CustomMaterialOutputType
    expr = node(mat,'Custom',x,y,description=title,code=code,inputs=pins,
                output_type=output.CMOT_FLOAT1 if scalar else output.CMOT_FLOAT3)
    for name, src in values.items():
        link(src,expr,name)
    return expr


# UV0 is aligned with the survey grid. Use the red trail/bank paint as a guide,
# then cut through it at the scale of actual fragments in the stone scan.
DEPOSITS = """
float worn = smoothstep(.04,.94,Paint.r);
float shoulder = 4.*worn*(1.-worn);
float patchiness = smoothstep(.042,.137,Macro.g + .046*Paint.b + .04*(Paint.g-.5));
float beds = smoothstep(.07,.24,Strata.r*.68+Macro.g*.39+.05*Paint.b);
float fragment = smoothstep(.08,.26,Stone.r + .19*(1.-StoneArm.r));
float stones = (.17+.64*beds+.13*fragment)*worn + .25*shoulder*beds;
float plants = smoothstep(.01,.087,Leaf.g-.52*Leaf.r);
float litter = (.11+.50*patchiness+.20*plants)*(1.-.91*worn)+.33*shoulder;
float wet = saturate((1.-beds)*(.32+.68*worn)+.17*shoulder);
float nearField = 1.-smoothstep(1600.,4900.,DistanceCm);
return saturate(float3(litter*LeafCover,stones*ShaleCover,wet*Damp))*nearField;
"""

COLOUR = """
float3 mud = Leaf*float3(.77,.76,.68)*lerp(.57,1.,LeafArm.r);
float3 chips = Stone*float3(.91,.83,.74)*lerp(.49,1.,StoneArm.r);
float3 shade = lerp(lerp(Original,mud,Cover.x),chips,Cover.y);
return shade*(1.-.21*Cover.z);
"""

RELIEF = """
float3 n = lerp(Original,LeafNormal,Cover.x);
return normalize(lerp(n,StoneNormal,Cover.y));
"""

SHEEN = """
float rough = lerp(Original,LeafArm.g,Cover.x);
rough = lerp(rough,.28+.53*StoneArm.g,Cover.y);
return clamp(rough-.19*Cover.z,.31,.94);
"""


def ground_material(level, maps):
    path = DEST+'/M_'+level+'Footing'
    if assets.does_asset_exist(path):
        mat = u.load_asset(path)
        base = graph.get_material_property_input_node(mat,props.MP_BASE_COLOR)
        if isinstance(base,u.MaterialExpressionCustom) and base.get_editor_property('description')=='Litter and gravel':
            return mat
    else:
        # Work on local copies so the wind graph, crater mesh and the
        # independent survey builders keep their inputs.
        mat = assets.duplicate_asset(BASES[level][1], path)
    def layer(key, scale, y):
        uv = node(mat,'TextureCoordinate',-2270,y,u_tiling=scale,v_tiling=scale)
        return [sample(mat,t,uv,-1890,y+310*i,i==1) for i,t in enumerate(maps[key])]
    leaf,nl,al = layer('Loam',1.87,-4090)
    rock,nr,ar = layer('Scree',1.21,-3030)
    broad = node(mat,'TextureCoordinate',-2270,-4620,u_tiling=.229,v_tiling=.317)
    cross = node(mat,'TextureCoordinate',-2270,-4960,u_tiling=.614,v_tiling=.478)
    masks = dict(Paint=node(mat,'VertexColor',-1380,-4720),
                 Macro=sample(mat,maps['Loam'][0],broad,-1890,-4620),
                 Strata=sample(mat,maps['Scree'][0],cross,-1890,-4960),
                 DistanceCm=node(mat,'PixelDepth',-1370,-4400),Leaf=leaf,Stone=rock,StoneArm=ar)
    amounts = {'Dale':(.71,.80,.78),'Moonfall':(1.,.83,.94),'Hearth':(.72,.96,.59)}
    for i,(key,amount) in enumerate(zip(('LeafCover','ShaleCover','Damp'),amounts[level])):
        masks[key] = node(mat,'ScalarParameter',-1370,-4150+i*202,parameter_name=key,
                          default_value=amount,slider_min=0.,slider_max=1.)
    cover = custom(mat,'Trail edges, scree and damp hollows',DEPOSITS,masks,-984,-4000)
    outputs = {}
    for prop,title,code,inputs,y in (
            (props.MP_BASE_COLOR,'Litter and gravel',COLOUR,dict(Leaf=leaf,Stone=rock,LeafArm=al,StoneArm=ar),-2330),
            (props.MP_NORMAL,'Fragment relief',RELIEF,dict(LeafNormal=nl,StoneNormal=nr),-1420),
            (props.MP_ROUGHNESS,'Damp soil',SHEEN,dict(LeafArm=al,StoneArm=ar),-520)):
        base = graph.get_material_property_input_node(mat,prop)
        outputs[prop] = custom(mat,title,code,dict(Original=base,Cover=cover,**inputs),
                               -130,y,prop==props.MP_ROUGHNESS)
    return finish(mat,outputs)


# The red survey channel marks both the beck and high scree in the dale.
# At Hearth it dips between the wheel tracks. The chapel's green channel
# marks moss at the edge of the trail.
RUNOFF = {
    'Dale': """
float bank = wear*(1.-smoothstep(.12,.68,Paint.g));
float water = lerp(.12*(1.-Paint.b),.43+.66*pockets,bank);
""",
    'Moonfall': """
float water = (.12+.18*Paint.g+.78*wear)*(.27+.88*pockets);
""",
    'Hearth': """
float ruts = smoothstep(.69,.98,Paint.r);
float water = (.10+.90*ruts)*(.36+1.18*pockets);
"""}

RAIN_MASK = """
float wear = smoothstep(.07,.95,Paint.r+.46*(Strata.r-.17));
float edge = 4.*wear*(1.-wear);
float leaf = smoothstep(.023,.103,Leaf.g-.51*Leaf.r);
float drift = smoothstep(.038,.155,Macro.g+.062*(Paint.g-.35));
float litter = (.13+.49*drift+.27*leaf)*(1.-.81*wear)+.42*edge;
float bed = smoothstep(.07,.24,.68*Strata.r+.33*Macro.g+.05*Paint.b);
float chip = smoothstep(.12,.36,Stone.r+.18*StoneArm.r);
float stones = (.12+.48*bed+.44*chip)*wear+.33*edge*chip;
float hollow = .32*Paint.b+.68*Strata.r+.41*Macro.g;
float pockets = (1.-smoothstep(.18,.41,hollow))*(1.-.56*chip);
"""

RAIN_COLOUR = """
float3 peat = Leaf*float3(.71,.78,.69)*lerp(.46,1.,LeafArm.r);
float3 grit = Stone*float3(.89,.86,.81)*lerp(.42,1.,StoneArm.r);
float3 soil = lerp(lerp(Original,peat,Cover.x),grit,Cover.y);
return soil*(1.-Cover.z*float3(.47,.43,.37));
"""

RAIN_RELIEF = """
float3 n = lerp(lerp(Original,LeafNormal,Cover.x),StoneNormal,Cover.y);
n.xy *= 1.+.24*max(Cover.x,Cover.y);
float film = smoothstep(.45,.86,Cover.z);
return normalize(lerp(n,float3(0.,0.,1.),.89*film));
"""

RAIN_SHEEN = """
float rough = lerp(Original,.82*LeafArm.g,Cover.x);
rough = lerp(rough,.18+.58*StoneArm.g,Cover.y);
return lerp(rough,.115,smoothstep(.05,.82,Cover.z));
"""


def refine_ground(level):
    """Keep the original graph and texture reads. Only change four expressions on a copy."""
    mask = RAIN_MASK + RUNOFF[level] + """
float nearField = 1.-smoothstep(1600.,4900.,DistanceCm);
return saturate(float3(litter*LeafCover,stones*ShaleCover,water*Damp))*nearField;
"""
    source = DEST+'/M_'+level+'Footing'
    path = DEST+'/M_'+level+'Rainwash'
    mat = u.load_asset(path) if assets.does_asset_exist(path) else assets.duplicate_asset(source,path)
    if not mat:
        raise RuntimeError('Cannot prepare '+path)
    colour = graph.get_material_property_input_node(mat,props.MP_BASE_COLOR)
    normal = graph.get_material_property_input_node(mat,props.MP_NORMAL)
    rough = graph.get_material_property_input_node(mat,props.MP_ROUGHNESS)
    inputs = graph.get_inputs_for_material_expression(mat,colour) if colour else []
    if len(inputs)<2:
        raise RuntimeError('Missing cover mask in '+path)
    cover = inputs[1]
    if isinstance(cover,u.MaterialExpressionCustom) and cover.get_editor_property('description')=='Trail drainage':
        cover = graph.get_inputs_for_material_expression(mat,cover)[0]
    changes = []
    for expr, label, original, updated in (
            (cover,'Trail edges, scree and damp hollows',DEPOSITS,mask),
            (colour,'Litter and gravel',COLOUR,RAIN_COLOUR),
            (normal,'Fragment relief',RELIEF,RAIN_RELIEF),
            (rough,'Damp soil',SHEEN,RAIN_SHEEN)):
        if not isinstance(expr,u.MaterialExpressionCustom) or expr.get_editor_property('description')!=label:
            raise RuntimeError(f'Unexpected graph in {path} at {label}')
        code = expr.get_editor_property('code').replace('\r\n','\n').strip()
        if code == updated.strip():
            continue
        if code != original.strip():
            raise RuntimeError(f'Keeping hand edits in {path} at {label}')
        changes.append((expr,updated))
    if changes:
        for expr, code in changes:
            expr.set_editor_property('code',code)
        graph.recompile_material(mat)
        if not assets.save_loaded_asset(mat,False):
            raise RuntimeError('Cannot save '+path)
    return mat


# Soft outer edge and harder cutouts from the scan. The leafy grass mask
# preserves narrow stems and individual leaves rather than a solid patch.
DRIFT = """
float2 uv = 2.*Coords-1.;
float edge = length(uv)+.064*sin(11.*uv.x+3.*uv.y)+.052*cos(17.*uv.y-4.*uv.x);
float fade = 1.-smoothstep(.49,.88,edge);
// Reject the steep sides of rocks crossing the shallow projection box.
float3 face = cross(ddx(SurfaceWS),ddy(SurfaceWS));
float up = abs(face.z)*rsqrt(max(1.e-10,dot(face,face)));
fade *= smoothstep(.54,.83,up);
"""
MARKS = {
    'Fall': ('float3(.89,.59,.43)', '.81', 'fade*smoothstep(.105,.68,PackedMap.r)'),
    'Loam': ('float3(.58,.55,.54)', '.24+.29*PackedMap.g',
             'fade*(.44+.49*smoothstep(.019,.10,Scan.g-.44*Scan.r))'),
    'Scree': ('float3(.86,.79,.68)', '.37+.34*PackedMap.g',
              'fade*(.19+.76*smoothstep(.10,.24,Scan.r+.11*(1.-PackedMap.r)))')}


def decal_material(key, maps, refresh=False):
    name = 'M_Drift'+key
    if assets.does_asset_exist(DEST+'/'+name):
        mat = u.load_asset(DEST+'/'+name)
        if not refresh:
            return mat
        graph.delete_all_material_expressions(mat)
    else:
        mat = u.AssetToolsHelpers.get_asset_tools().create_asset(name,DEST,u.Material,u.MaterialFactoryNew())
    mat.set_editor_property('blend_mode',u.BlendMode.BLEND_TRANSLUCENT)
    mat.set_editor_property('material_domain',u.MaterialDomain.MD_DEFERRED_DECAL)
    uv = node(mat,'TextureCoordinate',-1480,-290)
    position = node(mat,'WorldPosition',-1140,535)
    color,normal,packed = [sample(mat,t,uv,-1140,i*350-580,i==1) for i,t in enumerate(maps[key])]
    tint,rough,cutout = MARKS[key]
    return finish(mat,{
        props.MP_BASE_COLOR:custom(mat,'Leaf and grit tint','return Scan*'+tint+';',dict(Scan=color),-460,-720),
        props.MP_OPACITY:custom(mat,'Frayed edges',DRIFT+'return '+cutout+';',
                          dict(Scan=color,PackedMap=packed,Coords=uv,SurfaceWS=position),-460,-405,True),
        props.MP_NORMAL:normal,
        props.MP_ROUGHNESS:custom(mat,'Surface sheen','return '+rough+';',dict(PackedMap=packed),-460,60,True)})


def drifts(level):
    # Station and signed lateral offset in metres, footprint, bearing, material.
    if level == 'Dale':
        # Clumps caught by the wall, trampled grass near the gate and the oak glade.
        yield from [(1.8,.45,1.29,16,'Fall'), (3.3,-.25,.95,-23,'Loam'),
                    (4.64,.68,1.45,-52,'Fall'), (20.9,4.66,1.63,83,'Fall'),
                    (24.1,4.08,1.51,46,'Fall'), (25.4,5.23,1.14,-17,'Loam'),
                    (32.7,-2.49,.81,70,'Scree'), (34.2,-3.17,1.48,150,'Fall')]
        for x,key in [(2.6,'Scree'),(7.2,'Loam'),(14.6,'Fall'),(27.9,'Scree'),(36.6,'Loam')]:
            yield x,dale.wall(x)+.74,1.13,21*x,key
        for x,side,k in [(1.7,-1,'Loam'),(3.9,1,'Fall'),(5.2,-1,'Scree'),(6.86,-1,'Scree'),
                         (7.8,1,'Loam'),(9.6,-1,'Fall'),(12.5,-1,'Scree'),(15.8,1,'Loam'),
                         (17.9,-1,'Loam'),(27.,1,'Fall'),(31.2,1,'Scree'),(38.,-1,'Loam')]:
            yield x,dale.stream(x)+side*(dale.width(x)+.34),1.08+.14*sin(x),17*x,k
        return
    if level == 'Moonfall':
        # Sheltered side of the bend, broken shale before the final rise.
        for x,d,size,rot,key in [
                (.68,.64,1.19,13,'Fall'),(1.6,-.23,.83,87,'Loam'),(2.32,.36,1.52,61,'Fall'),
                (2.97,-.31,.96,-34,'Scree'),(3.71,.14,.69,14,'Loam'),(4.79,-.43,1.42,109,'Fall'),
                (5.62,-.22,1.13,66,'Scree'),(6.53,.37,1.32,-52,'Fall'),(7.95,.19,.81,103,'Loam'),
                (8.52,.48,1.71,47,'Fall'),(9.78,-.38,1.27,140,'Scree'),(10.41,-.4,1.43,20,'Fall'),
                (11.69,.2,.92,-24,'Loam'),(12.77,-.28,1.,106,'Scree'),(14.4,.31,1.42,-88,'Fall'),
                (15.55,-.14,.86,12,'Scree'),(16.06,-.43,1.26,-5,'Fall'),(17.55,.29,.77,36,'Scree'),
                (18.5,-.33,.84,-31,'Loam'),(19.23,.49,1.12,134,'Fall')]:
            yield x,dale.curve(hill.BEND,x)+d,size,rot,key
        return
    # Wet wheel lines in the village. The high road has wider, drier stone fans.
    for x,d,size,key in [
            (1.6,-.86,1.64,'Fall'),(2.25,.27,1.01,'Loam'),(3.36,-.5,1.38,'Scree'),
            (4.7,1.15,1.52,'Fall'),(7.83,.65,1.08,'Loam'),(11.42,-.8,1.65,'Scree'),
            (16.5,1.21,1.83,'Fall'),(22.6,-.65,1.24,'Loam'),(33.,.91,1.57,'Scree'),
            (40.6,-.78,1.39,'Loam'),(48.2,-1.01,1.85,'Fall'),(50.8,.52,1.45,'Scree'),
            (52.35,-.83,1.25,'Loam'),(58.,1.32,1.71,'Fall'),(64.9,.67,1.2,'Scree'),
            (78.5,-.91,1.78,'Fall'),(86.,1.14,1.53,'Loam'),(108.,-.91,1.55,'Fall'),
            (128.,.5,1.29,'Scree'),(159.,-.81,1.84,'Fall'),(183.,.65,1.14,'Loam'),
            (204.,.9,1.4,'Scree'),(211.59,-.43,1.49,'Scree'),(213.64,.9,1.68,'Fall'),
            (227.,-.83,1.55,'Scree'),(265.,.71,1.81,'Fall'),(303.,-.72,1.3,'Loam'),
            (318.,.77,1.54,'Scree'),(352.,-.81,1.68,'Fall'),(367.,.55,1.05,'Loam'),
            (400.5,.7,1.42,'Scree'),(437.,-.92,1.68,'Fall'),(448.5,.78,1.21,'Scree'),
            (451.,-.87,1.63,'Loam'),(456.6,.81,1.32,'Scree'),(463.,-.56,1.47,'Scree')]:
        slope = vale.lane(x+.5)-vale.lane(x-.5)
        yield x,vale.lane(x)+d*hypot(1,slope),size,degrees(atan(slope))+x*21,key


def set_dressing(level, materials):
    height = trail_verges.terrain(level)
    old = [a for a in actors.get_all_level_actors()
           if a.actor_has_tag(TAG) and str(a.get_folder_path())==FOLDER]
    if old:
        actors.destroy_actors(old)
    for i,(x,y,size,angle,key) in enumerate(drifts(level),1):
        # Align the projection with the bank. A shallow box keeps the decal
        # off the upper faces of boulders and tree trunks.
        dx = (height(x+.24,y)-height(x-.24,y))/.48
        dy = (height(x,y+.24)-height(x,y-.24))/.48
        tangent = u.Vector(cos(radians(angle)),sin(radians(angle)),0.)
        rot = u.MathLibrary.make_rot_from_xz(u.Vector(dx,dy,-1.),tangent)
        mark = spawn(u.DecalActor,f'{key} drift {i:02d}',FOLDER,xyz(x,y,height(x,y)))
        mark.set_actor_rotation(rot,False)
        mark.set_editor_property('tags',[TAG])
        comp = mark.get_component_by_class(u.DecalComponent)
        comp.set_decal_material(materials[key])
        comp.set_editor_properties(dict(decal_size=u.Vector(7.5,size*44,size*51),
                                        fade_screen_size=.017,sort_order=1 if key=='Fall' else 0))
    u.log(f'FOOTING {level} placed {i} decals')


def install(level, maps, materials):
    path = trail_verges.MAPS[level]
    if editor.get_editor_world().get_path_name().split('.')[0] != path:
        if not levels.load_level(path):
            raise RuntimeError(path)
    mesh,original = BASES[level]
    terrain, = [a.static_mesh_component for a in actors.get_all_level_actors()
                if isinstance(a,u.StaticMeshActor) and a.static_mesh_component.static_mesh and
                a.static_mesh_component.static_mesh.get_name()==mesh]
    previous = terrain.get_material(0)
    if previous and previous.get_name()=='M_'+level+'Rainwash':
        mat = refine_ground(level)
    else:
        mat = ground_material(level,maps)
    if previous and previous.get_path_name().split('.')[0]==DEST+'/M_'+level+'Rainwash':
        # Refresh decals and verges without rolling back the wet surface finish.
        mat = previous
    elif previous not in (mat,u.load_asset(original)):
        raise RuntimeError('Unexpected terrain material '+previous.get_path_name())
    terrain.set_material(0,mat)
    set_dressing(level,materials)
    trail_verges.install(level)
    save()
    u.log(f'FOOTING saved {path} with {mat.get_path_name()}')


if __name__ == '__main__':
    textures = scans()
    decals = {k:decal_material(k,textures) for k in textures}
    for scene in BASES:
        install(scene,textures,decals)
