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
float3 moon=normalize(float3(1.,.322,.593));
float3 drift=float3(.82,-2.14,.86)*time;
float3 lift=float3(6.*sin(.103*time),9.*sin(.133*time),4.*cos(.17*time));
float t=startT;
float fineStep=clamp((endT-startT)/58.,1.3,5.2);
// Advance across clear air without slicing the illuminated outer skin.
// No per-pixel random offsets, so the silhouette stays stable as it moves.
[loop] for(int k=0;k<72 && t<endT;++k) {
    float3 p=eye+ray*t;
    float3 q=p-lift;
    q.y+=.23*p.z+.13*p.z*sin(time*.125)+5.*sin(time*.18+p.x*.051);
    q.z+=6.*sin(.062*p.y-time*.22);
    float4 bank=field.shape(q);
    if (bank.w>29.) { t+=max(fineStep,(bank.w-24.)*.72); continue; }
    float4 large=Texture3DSampleLevel(CloudNoise,CloudNoiseSampler,frac((q-drift)*.0041+.51),0.);
    float3 curl=(large.gba-.5)*.105;
    float4 small=Texture3DSampleLevel(CloudNoise,CloudNoiseSampler,frac((p-drift*1.44)*.011+curl),.65);
    float ripple=dot(small.gba,float3(.56,.29,.15));
    float roll=field.turbulence((q-drift)*.036);
    float puff=field.turbulence((p-drift*1.3)*float3(.078,.059,.144)+roll*.92);
    float relief=(large.r-.5)*18.+(small.r-.5)*9.+(ripple-.45)*6.
                 +(roll-.5)*19.+(puff-.5)*9.;
    float distanceToSkin=bank.w-relief;
    float stepSize=min(endT-t,fineStep*lerp(.74,1.,smoothstep(3.,14.,abs(distanceToSkin))));
    float density=(1.-smoothstep(-12.,9.,distanceToSkin))*(.58+.47*small.r);
    // Thin the column over the gate while keeping the lower banks intact.
    float window=(1.-smoothstep(9.,48.,abs(p.y+lift.y)))*smoothstep(-38.,39.,p.z);
    // Wind shears the cap into thin wisps. Keep the bulk in the cut below the keep.
    float wisps=smoothstep(.26,.76,roll*.5+puff*.3+small.r*.2);
    float cap=lerp(1.,.17,smoothstep(-36.,63.,p.z))*(1.-smoothstep(44.,103.,p.z));
    density*=lerp(1.,.33,window)*cap*(.17+.83*wisps);
    density*=smoothstep(3.,24.,t)*(1.-smoothstep(Radius-18.,Radius-3.,length(p)));
    if (density>.001) {
        float3 normal=normalize(bank.xyz+.65*(large.gba-.5)+.35*(small.gba-.5));
        float sunward=saturate(dot(normal,moon)*.71+.33);
        float edge=smoothstep(-24.,4.,distanceToSkin);
        float rim=pow(1.-saturate(abs(dot(normal,ray))),2.);
        float bounce=saturate(.5+.48*normal.z);
        float light=(.09+.91*sunward)*(.15+.85*edge)*(.36+.42*small.r+.6*puff);
        float3 shade=float3(.004,.007,.012)+float3(.004,.007,.011)*bounce;
        shade+=float3(.042,.069,.11)*light+float3(.037,.056,.085)*rim*edge*sunward;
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

def update_veil():
    """Keep the existing volume, parameters and artist connections in place."""
    mat=u.load_asset(DEST+'/M_BlackspireVeil')
    mask=graph.get_material_property_input_node(mat,props.MP_EMISSIVE_COLOR)
    expr,=graph.get_inputs_for_material_expression(mat,mask)
    if not isinstance(expr,u.MaterialExpressionCustom) or expr.get_editor_property('description')!='Blackspire | Rolling veil':
        raise RuntimeError('Check the Blackspire veil graph before updating')
    if expr.get_editor_property('code')==CLOUD:
        return
    mat.modify()
    expr.modify()
    expr.set_editor_property('code',CLOUD)
    graph.recompile_material(mat)
    if not assets.save_loaded_asset(mat,False):
        raise RuntimeError('Could not save the Blackspire veil')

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
// Carry the pasture through the grass fade on both sides of the valley.
float mask=smoothstep(3400.,10600.,RangeCm)*(1.-smoothstep(.025,.76,Paint.r));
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
float2 q=float2(.8*p.x+.6*p.y,.8*p.y-.6*p.x);
float bank=grass.lump(q*float2(.038,.071));
float stand=grass.lump(p*.138+bank*1.8);
float patch=grass.lump(q*float2(.42,.61)+stand*1.6);
// Filter out individual clumps when the view grazes the hillside.
float footprint=max(length(ddx(p)),length(ddy(p)));
float blades=grass.lump(p*float2(1.08,.86)+patch*.64+.083*sin(Clock*1.4+p.y*.6));
float tuft=lerp(blades,patch,smoothstep(.16,.68,footprint));
tuft=lerp(tuft,stand,smoothstep(.55,1.8,footprint));
float heath=smoothstep(.23,.77,.23*bank+.34*stand+.43*tuft);
float3 tint=lerp(float3(.39,.51,.46),float3(1.14,1.09,.92),heath);
return BaseTint*lerp(float3(1.,1.,1.),tint,mask);
"""

def pasture_field(mat):
    """Find the distant turf on the base colour path without touching the asset."""
    if not mat:
        raise RuntimeError('Missing terrain material')
    field=graph.get_material_property_input_node(mat,props.MP_BASE_COLOR)
    # Footing and Rainwash wrap the original field with a litter layer.
    if isinstance(field,u.MaterialExpressionCustom) and field.get_editor_property('description')=='Litter and gravel':
        field=graph.get_inputs_for_material_expression(mat,field)[0]
    if not isinstance(field,u.MaterialExpressionCustom) or field.get_editor_property('description')!='Heather | field scale':
        raise RuntimeError('Unexpected terrain graph in '+mat.get_path_name())
    return field

def refresh_pasture(path):
    mat=u.load_asset(path)
    field=pasture_field(mat)
    if field.get_editor_property('code').replace('\r\n','\n').strip()!=HEATHER.strip():
        field.set_editor_property('code',HEATHER)
        graph.recompile_material(mat)
        if not assets.save_loaded_asset(mat,False): raise RuntimeError(path)
    return mat

def upland():
    for copy in ('/Game/Footing/M_HearthRainwash','/Game/Footing/M_HearthFooting'):
        if assets.does_asset_exist(copy):
            refresh_pasture(copy)
    path=DEST+'/M_Switchback'
    if assets.does_asset_exist(path):
        return refresh_pasture(path)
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
