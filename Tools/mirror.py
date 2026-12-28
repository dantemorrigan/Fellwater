"""Black vapour on the silhouette of the polished cube."""
import sys
import unreal as u
sys.path.insert(0,u.Paths.convert_relative_path_to_full(u.Paths.project_dir())+'/Tools')
from chapel import SOURCE, TOOLS, LIB
from knight import fbx_options, save
from fire import NOISE
dst='/Game/Dale/Storm'
task=u.AssetImportTask()
task.filename=str(SOURCE/'SM_Obsidian.fbx')
task.destination_path=dst
task.automated=True
task.replace_existing=True
task.factory=u.FbxFactory()
task.options=fbx_options(False)
TOOLS.import_asset_tasks([task])
mesh=next(obj for obj in task.get_objects() if isinstance(obj,u.StaticMesh))
mesh.set_material(0,LIB.load_asset(dst+'/M_Obsidian'))
save(mesh)
name='M_EdgeMist'
graph=u.MaterialEditingLibrary
if LIB.does_asset_exist(dst+'/'+name):
    mat=LIB.load_asset(dst+'/'+name)
    graph.delete_all_material_expressions(mat)
else:
    mat=TOOLS.create_asset(name,dst,u.Material,u.MaterialFactoryNew())
mat.set_editor_properties(dict(blend_mode=u.BlendMode.BLEND_TRANSLUCENT,shading_model=u.MaterialShadingModel.MSM_UNLIT))
def node(kind,x,y,**values):
    n=graph.create_material_expression(mat,getattr(u,'MaterialExpression'+kind),x,y)
    n.set_editor_properties(values)
    return n
pins={'ViewRay':node('CameraVectorWS',-980,-100),'Clock':node('Time',-980,-280)}
for i,k in enumerate(['LocalEye','RightAxis','ForwardAxis']):
    pins[k]=node('VectorParameter',-980,i*210+60,parameter_name=k)
inputs=[]
for k in pins:
    p=u.CustomInput()
    p.set_editor_property('input_name',k)
    inputs.append(p)
code=NOISE+"""
float3 x=ForwardAxis.xyz, y=RightAxis.xyz;
float3 rd=-float3(dot(ViewRay,x),dot(ViewRay,y),dot(ViewRay,cross(x,y)));
rd+=float3(.00001,.00001,.00001);
float3 p=LocalEye.xyz;
float3 t=(-sign(rd)-p)/rd;
float3 q=p+rd*max(t.x,max(t.y,t.z));
float2 uv=float2(q.x-q.y*.68,q.z+q.y*.52);
float n=turb.curl(2.8*uv+float2(.11,-.37)*Clock);
float3 a=abs(q);
float high=max(a.x,max(a.y,a.z));
float second=max(min(a.x,a.y),min(a.z,max(a.x,a.y)));
float d=high+second-2.;
float fog=1.-smoothstep(.008,.155+.14*n,abs(d-.023));
return fog*(.115+.24*n);
"""
expr=node('Custom',-460,0,inputs=inputs,code=code,output_type=u.CustomMaterialOutputType.CMOT_FLOAT1)
for k,v in pins.items(): assert graph.connect_material_expressions(v,'',expr,k)
assert graph.connect_material_property(expr,'',u.MaterialProperty.MP_OPACITY)
save(mat)
