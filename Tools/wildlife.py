"""Import the four parts of Meadow.blend and place small local habitats."""
import unreal as u
import dale
from topography import surface,level,stream

DIR='/Game/Dale/Wildlife'
PARTS={'leaf_mesh':'SM_BirchLeaf','body_mesh':'SM_AzureBody','wing_mesh':'SM_AzureWing','midge_mesh':'SM_Mayfly'}
assets=u.EditorAssetLibrary
graph=u.MaterialEditingLibrary


def pigment(rebuild=False):
    name='M_MeadowPigment'
    if assets.does_asset_exist(DIR+'/'+name):
        mat=u.load_asset(DIR+'/'+name)
        if not rebuild:return mat
        graph.delete_all_material_expressions(mat)
    else:
        mat=u.AssetToolsHelpers.get_asset_tools().create_asset(name,DIR,u.Material,u.MaterialFactoryNew())
    mat.set_editor_property('two_sided',True)
    graph.set_base_material_usage(mat,u.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES,True)
    # The FBX colour layer stores sRGB bytes. Lighting expects linear reflectance.
    pigment=graph.create_material_expression(mat,u.MaterialExpressionVertexColor,-880,-160)
    color=graph.create_material_expression(mat,u.MaterialExpressionPower,-620,-160)
    color.set_editor_property('const_exponent',2.2)
    graph.connect_material_expressions(pigment,'',color,'Base')
    rim=graph.create_material_expression(mat,u.MaterialExpressionMultiply,-310,220)
    rim.set_editor_property('const_b',.14)
    graph.connect_material_expressions(color,'',rim,'A')
    graph.connect_material_property(color,'',u.MaterialProperty.MP_BASE_COLOR)
    graph.connect_material_property(rim,'',u.MaterialProperty.MP_EMISSIVE_COLOR)
    for prop,y,value in [(u.MaterialProperty.MP_ROUGHNESS,60,.79),(u.MaterialProperty.MP_SPECULAR,-80,.14)]:
        scalar=graph.create_material_expression(mat,u.MaterialExpressionConstant,-310,y)
        scalar.set_editor_property('r',value)
        graph.connect_material_property(scalar,'',prop)
    graph.recompile_material(mat)
    assets.save_loaded_asset(mat,False)
    return mat


def build():
    dale.require_level()
    mat=pigment()
    for name in PARTS.values():
        path=DIR+'/'+name
        if assets.does_asset_exist(path):
            mesh=u.load_asset(path)
        else:
            opt=u.FbxImportUI()
            opt.automated_import_should_detect_type=False
            opt.mesh_type_to_import=u.FBXImportType.FBXIT_STATIC_MESH
            opt.import_as_skeletal=False
            opt.import_mesh=True
            opt.import_textures=False
            opt.import_materials=False
            opt.override_full_name=True
            data=opt.static_mesh_import_data
            data.combine_meshes=True
            data.auto_generate_collision=False
            data.generate_lightmap_u_vs=False
            data.vertex_color_import_option=u.VertexColorImportOption.REPLACE
            data.normal_import_method=u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS
            data.build_nanite=False
            task=u.AssetImportTask()
            task.filename=str(dale.ROOT/'ArtSource/Wildlife'/(name+'.fbx'))
            task.destination_path=DIR
            task.factory=u.FbxFactory()
            task.automated=True
            task.save=False
            task.options=opt
            u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
            mesh=next(o for o in task.get_objects() if isinstance(o,u.StaticMesh))
        mesh.set_material(0,mat)
        if not assets.save_loaded_asset(mesh,False): raise RuntimeError(path)
        bounds=mesh.get_bounding_box()
        u.log(f'DALE {mesh.get_name()} cm {bounds.min} to {bounds.max}')
    place()


def place():
    meshes={key:u.load_asset(DIR+'/'+name) for key,name in PARTS.items()}
    if not all(meshes.values()): raise RuntimeError('Missing insect or leaf mesh')
    folder='Meadow life'
    dale.clear(folder)
    groups=0
    def local(name,kind,x,y,z,r,n,*fields):
        nonlocal groups
        groups+=1
        obj=dale.spawn(u.FellWildlife,f'{name} {groups:02}',folder,dale.xyz(x,y,z))
        for k,v in dict(group=kind,radius=r,count=n,seed=4609+groups*31,
                        **{f:meshes[f] for f in fields}).items():
            obj.set_editor_property(k,v)

    # Match crowns of the original deciduous trees. Leave the conifers alone.
    for obj in dale.actors.get_all_level_actors():
        if str(obj.get_folder_path())!='Shelter belts': continue
        comp=obj.get_component_by_class(u.InstancedStaticMeshComponent)
        if not comp or 'tree_small_02' not in comp.get_editor_property('static_mesh').get_name(): continue
        for i in range(comp.get_instance_count()):
            t=comp.get_instance_transform(i,world_space=True)
            x,y,z=(d*.01 for d in t.translation.to_tuple())
            h=t.scale3d.z*4.53
            if i>23 and (i%4 or x>140): continue
            local('Birch fall',u.FellGroup.LEAVES,x,y,z+.71*h,min(215,h*31),
                  6 if i in (0,1,17) else 3,'leaf_mesh')

    for x,y,h,r,n in [(3.3,.41,.77,107,3),(8.7,4.3,.81,126,2),(20.1,4.3,.85,140,2),
                      (23.8,11.4,.99,161,3),(35,-4.8,.68,143,3),(54,-14,.8,163,2),
                      (65,4.1,.72,118,3),(-9,12.9,.78,110,2),(-23,-8,.87,172,3),
                      (39,28,.74,167,2),(78,13,.83,92,2),(6,-12,.68,99,2)]:
        local('Azure blues',u.FellGroup.BUTTERFLIES,x,y,surface(x,y)+h,r,n,'body_mesh','wing_mesh')
    for x,b,h,r,n in [(7.95,-.54,.51,52,11),(11.8,.47,.67,67,10),(-5,.44,.55,77,12),
                      (22,.36,.63,62,14),(34,-.51,.45,72,9),(57,.13,.62,83,12),
                      (68,-.52,.52,56,9),(84,.12,.53,65,11)]:
        local('Mayflies',u.FellGroup.MIDGES,x,stream(x)+b,level(x)+h,r,n,'midge_mesh')
    u.log(f'DALE {groups} local habitats')
    dale.focus('Wall')
