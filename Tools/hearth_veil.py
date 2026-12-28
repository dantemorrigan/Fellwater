"""Hearth's inner switchbacks and the moving veil around Blackspire."""
import sys
from pathlib import Path
sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).resolve().parent))
import unreal as u
from dale import actors, editor, levels, assets, save, xyz, Rot
from hearth import MAP, DEST, material
from moonfall import prop
from moonfall_materials import graph, props, node, link, save as finish
from hearth_slopes import undergrowth

# Adaptive density samples in metres. The back face covers views inside
# the volume too. Stop at scene depth so nearer branches and arches occlude it.
CLOUD="""
if (Face > 0.) return float4(0,0,0,0);
float3 ray = -normalize(Sight.xyz);
float3 eye = (EyeWS.xyz - Centre.xyz)*.01;
float b = dot(eye,ray);
float span = sqrt(max(0., b*b-dot(eye,eye)+Radius*Radius));
float startT = max(0.,-b-span);
float scale = length(SurfaceWS.xyz-EyeWS.xyz)*.01/max(.1,SurfaceDepth);
float endT = min(-b+span,OpaqueDepth*scale);
if (endT<=startT) return float4(0,0,0,0);
struct Billows {
    float turbulence(float3 p) {
        float3 f=frac(p);
        f=f*f*(3.-2.*f);
        float4 corners=dot(floor(p),float3(1.,67.,157.))+float4(0.,1.,67.,68.);
        float4 a=frac(corners*.1031), b=frac((corners+157.)*.1031);
        a*=a+33.33;
        b*=b+33.33;
        float4 v=lerp(frac(2.*a*a),frac(2.*b*b),f.z);
        return lerp(lerp(v.x,v.y,f.x),lerp(v.z,v.w,f.x),f.y);
    }
    // The four components carry the nearest lobe's outward direction
    // and signed distance. Blend adjacent normals across a soft join.
    float4 swell(float4 bank,float3 q,float r) {
        float len=max(.001,length(q));
        float d=len-r;
        float w=saturate(.5+(bank.w-d)*.048);
        return float4(lerp(bank.xyz,q/len,w),lerp(bank.w,d,w)-10.4*w*(1.-w));
    }
    float4 shape(float3 p) {
        float4 h=float4(0,0,1,500);
        h=swell(h,p-float3(20,-74,11),53.);
        h=swell(h,p-float3(14,-51,55),44.);
        h=swell(h,p-float3(-18,-83,39),33.);
        h=swell(h,p-float3(-24,-40,20),37.);
        h=swell(h,p-float3(-37,-9,-8),33.);
        h=swell(h,p-float3(-12,38,2),48.);
        h=swell(h,p-float3(16,61,43),48.);
        h=swell(h,p-float3(30,102,8),39.);
        h=swell(h,p-float3(43,41,78),34.);
        h=swell(h,p-float3(-49,38,-37),35.);
        h=swell(h,p-float3(-78,4,-60),31.);
        return swell(h,p-float3(-96,-25,-69),27.);
    }
};
Billows field;
float time=Clock*Speed;
float opacity=0.;
float3 rgb=0.;
float3 moon=normalize(float3(-.31,.68,.83));
float3 drift=float3(1.08,-2.14,2.65)*time;
float3 lift=float3(6.*sin(.103*time),9.*sin(.133*time),4.*cos(.17*time));
float t=startT;
float fineStep=clamp((endT-startT)/58.,1.3,5.2);
// Advance across clear air without slicing the illuminated outer skin.
// No per-pixel random offsets, so the silhouette stays stable as it moves.
[loop] for(int k=0;k<72 && t<endT;++k) {
    float3 p=eye+ray*t;
    float3 q=p-lift;
    q.y+=.13*p.z*sin(time*.125)+5.*sin(time*.18+p.x*.051);
    q.z+=6.*sin(.062*p.y-time*.22);
    float4 bank=field.shape(q);
    if (bank.w>29.) { t+=max(fineStep,(bank.w-24.)*.72); continue; }
    float4 large=Texture3DSampleLevel(CloudNoise,CloudNoiseSampler,frac((q-drift)*.0041+.51),0.);
    float3 curl=(large.gba-.5)*.105;
    float4 small=Texture3DSampleLevel(CloudNoise,CloudNoiseSampler,frac((p-drift*1.44)*.011+curl),.65);
    float ripple=dot(small.gba,float3(.56,.29,.15));
    float roll=field.turbulence((q-drift)*.036);
    float puff=field.turbulence((p-drift*1.3)*.088+roll*.92);
    float relief=(large.r-.5)*18.+(small.r-.5)*9.+(ripple-.45)*6.
                 +(roll-.5)*19.+(puff-.5)*9.;
    float distanceToSkin=bank.w-relief;
    float stepSize=min(endT-t,fineStep*lerp(.74,1.,smoothstep(3.,14.,abs(distanceToSkin))));
    float density=(1.-smoothstep(-12.,9.,distanceToSkin))*(.58+.47*small.r);
    // Thin the column over the gate while keeping the lower banks intact.
    float window=(1.-smoothstep(9.,48.,abs(p.y+lift.y)))*smoothstep(-38.,39.,p.z);
    density*=lerp(1.,.29,window)*lerp(.65,1.18,smoothstep(.16,.84,roll*.63+puff*.37));
    density*=smoothstep(3.,24.,t)*(1.-smoothstep(Radius-18.,Radius-3.,length(p)));
    if (density>.001) {
        float3 normal=normalize(bank.xyz+.65*(large.gba-.5)+.35*(small.gba-.5));
        float sunward=saturate(dot(normal,moon)*.71+.33);
        float edge=smoothstep(-24.,4.,distanceToSkin);
        float rim=pow(1.-saturate(abs(dot(normal,ray))),2.);
        float bounce=saturate(.5+.48*normal.z);
        float light=(.09+.91*sunward)*(.15+.85*edge)*(.36+.42*small.r+.6*puff);
        float3 shade=float3(.00065,.0014,.005)+float3(.002,.004,.014)*bounce;
        shade+=float3(.027,.069,.183)*light+float3(.021,.056,.126)*rim*edge*sunward;
        float a=1.-exp(-density*stepSize*Thickness);
        rgb+=(1.-opacity)*a*shade;
        opacity+=(1.-opacity)*a;
        if(opacity>.992) break;
    }
    t+=stepSize;
}
return float4(rgb/max(.001,opacity),opacity);
"""

def expression(mat,code,inputs,channels,title):
    pins=[]
    for key in inputs:
        pin=u.CustomInput()
        pin.set_editor_property('input_name',key)
        pins.append(pin)
    out=node(mat,'Custom',-468,1450,inputs=pins,code=code,description=title,output_type=channels)
    for key,src in inputs.items(): link(src,out,key)
    return out

def shroud():
    path=DEST+'/M_BlackspireVeil'
    if assets.does_asset_exist(path):
        mat=u.load_asset(path)
        graph.delete_all_material_expressions(mat)
    else:
        mat=material('M_BlackspireVeil')
    mat.set_editor_properties(dict(blend_mode=u.BlendMode.BLEND_TRANSLUCENT,
        shading_model=u.MaterialShadingModel.MSM_UNLIT,two_sided=True,disable_depth_test=True,
        use_translucency_vertex_fog=False))
    before=next(v for v in dir(u.MaterialTranslucencyPass) if v.replace('_','').lower()=='mtpbeforedof')
    mat.set_editor_property('translucency_pass',getattr(u.MaterialTranslucencyPass,before))
    inputs={key:node(mat,kind,-1110,220*i) for i,(key,kind) in enumerate([
        ('Face','TwoSidedSign'),('Sight','CameraVectorWS'),('EyeWS','CameraPositionWS'),
        ('Centre','ActorPositionWS'),('SurfaceWS','WorldPosition'),('SurfaceDepth','PixelDepth'),
        ('OpaqueDepth','SceneDepth'),('Clock','Time')])}
    noise=u.load_asset('/Engine/EngineSky/VolumetricClouds/T_VolumeNoiseShape128')
    inputs['CloudNoise']=node(mat,'TextureObject',-1470,1880,texture=noise,
        sampler_type=u.MaterialSamplerType.SAMPLERTYPE_MASKS)
    for i,(key,value) in enumerate([('Radius',175.),('Thickness',.014),('Speed',1.)]):
        inputs[key]=node(mat,'ScalarParameter',-1130,1830+i*192,parameter_name=key,default_value=value)
    result=expression(mat,CLOUD,inputs,u.CustomMaterialOutputType.CMOT_FLOAT4,'Blackspire | Rolling veil')
    outputs={}
    for alpha,pin in enumerate([props.MP_EMISSIVE_COLOR,props.MP_OPACITY]):
        mask=node(mat,'ComponentMask',-235,1390+210*alpha,r=not alpha,g=not alpha,b=not alpha,a=bool(alpha))
        link(result,mask,'')
        outputs[pin]=mask
    return finish(mat,outputs)

HEATHER="""
float2 p=Place.xy*.01;
float hill=smoothstep(120.,155.,p.x)*(1.-smoothstep(452.,470.,p.x));
hill*=1.-smoothstep(31.,53.,abs(p.y));
float mask=hill*smoothstep(4100.,12200.,RangeCm)*(1.-smoothstep(.025,.76,Paint.r));
struct Tufts {
    float lump(float2 p){
        float2 cell=floor(p), f=frac(p);
        float4 q=frac((cell.x+53.*cell.y+float4(0.,1.,53.,54.))*.1031);
        q*=q+33.33;
        q=frac(q*q*2.);
        f=f*f*(3.-2.*f);
        return lerp(lerp(q.x,q.y,f.x),lerp(q.z,q.w,f.x),f.y);
    }
};
Tufts grass;
float stand=grass.lump(p*.138);
float patch=grass.lump(p*float2(.42,.61)+stand*1.6);
float blades=grass.lump(p*float2(1.08,.86)+patch*.64+.083*sin(Clock*1.4+p.y*.6));
float tuft=smoothstep(.28,.72,.17*stand+.41*patch+.42*blades);
float shade=lerp(.52,1.,tuft)*lerp(.79,1.,stand);
return BaseTint*lerp(1.,shade,mask);
"""
def upland():
    # Preserve the scanned albedo. Only shade the hollows in the far turf.
    path=DEST+'/M_Switchback'
    if assets.does_asset_exist(path):
        mat=u.load_asset(path)
        field=graph.get_material_property_input_node(mat,props.MP_BASE_COLOR)
        if not isinstance(field,u.MaterialExpressionCustom) or field.get_editor_property('description')!='Heather | field scale':
            raise RuntimeError('Unexpected terrain graph, keeping existing edits')
        field.set_editor_property('code',HEATHER)
        graph.recompile_material(mat)
        if not assets.save_loaded_asset(mat,False): raise RuntimeError(path)
        return mat
    mat=assets.duplicate_asset(DEST+'/M_Windward',path)
    seed=graph.get_material_property_input_node(mat,props.MP_BASE_COLOR)
    inputs={'BaseTint':seed,'Paint':node(mat,'VertexColor',-1380,3380),
            'Place':node(mat,'WorldPosition',-1380,3650),
            'RangeCm':node(mat,'PixelDepth',-1380,3870),
            'Clock':node(mat,'Time',-1380,4120)}
    colour=expression(mat,HEATHER,inputs,u.CustomMaterialOutputType.CMOT_FLOAT3,'Heather | field scale')
    colour.set_editor_property('desc','Distant clumps above the crofts')
    return finish(mat,{props.MP_BASE_COLOR:colour})

def apply():
    if not editor.get_editor_world().get_path_name().startswith(MAP+'.'):
        if not levels.load_level(MAP): raise RuntimeError(MAP)
    terrain=next(a for a in actors.get_all_level_actors() if a.get_actor_label()=='The high road')
    terrain.static_mesh_component.set_material(0,upland())
    undergrowth()
    old=[a for a in actors.get_all_level_actors() if str(a.get_folder_path())=='Blackspire mist']
    if old: actors.destroy_actors(old)
    mat=shroud()
    mesh=u.load_asset('/Engine/BasicShapes/Sphere')
    cloud=prop('The roiling veil','Blackspire mist',mesh,xyz(466,0,178),solid=False)
    cloud.set_actor_scale3d(u.Vector(356,356,356))
    comp=cloud.static_mesh_component
    comp.set_material(0,mat)
    comp.set_cast_shadow(False)
    comp.set_visible_in_ray_tracing(False)
    editor.set_level_viewport_camera_info(xyz(0,0,9.68),Rot(0,4,2))
    levels.editor_set_game_view(True)
    save()
    u.log('VEIL SAVED')

if __name__=='__main__': apply()
