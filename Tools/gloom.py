"""Chapel interior. Integrate dark drifting wisps up to the first opaque surface."""
import unreal as u
import sys
sys.path.insert(0,u.Paths.convert_relative_path_to_full(u.Paths.project_dir())+'/Tools')
import storm as s
s.mat=s.create('M_NaveMist')
s.mat.set_editor_property('material_domain',u.MaterialDomain.MD_POST_PROCESS)
scene=s.node('SceneTexture',-1120,50,scene_texture_id=next(getattr(u.SceneTextureId,n) for n in dir(u.SceneTextureId) if n.replace('_','').upper()=='PPIPOSTPROCESSINPUT0'))
code=s.NOISE+"""
float3 ray=-Sight.xyz;
float distanceCM=min(810.,Depth/max(.45,dot(ray,Forward.xyz)));
float3 shade=Scene.rgb;
float fog=0.;
[unroll] for(int i=0;i<6;++i)
{
    float3 p=Origin.xyz+ray*distanceCM*((i+.5)/6.);
    float2 q=float2(p.x-.58*p.y,p.z+.37*p.y)*.009;
    float n=turb.curl(q+float2(-.13,.067)*Clock+1.13*turb.field(q*2.77+.09*Clock));
    float layer=smoothstep(.27,.69,n);
    fog+=layer*(.44+.85*(1.-smoothstep(6.,155.,p.z)))/6.;
}
float extinction=exp(-distanceCM*.0037*fog);
float3 cold=lerp(shade,dot(shade,float3(.22,.69,.09))*float3(.72,.84,1.),.42);
float3 dark=cold*float3(.49,.54,.62)*extinction;
return lerp(shade,dark,Strength);
"""
pins={'Scene':scene,'Depth':s.node('SceneDepth',-1090,270),
      'Sight':s.node('CameraVectorWS',-1100,-190),'Clock':s.node('Time',-1050,490),
      'Strength':s.node('ScalarParameter',-1090,640,parameter_name='Strength',default_value=0.)}
for i,k in enumerate(['Origin','Forward']):
    pins[k]=s.node('VectorParameter',-1090,820+200*i,parameter_name=k)
s.finish(s.custom(code,pins,s.out.CMOT_FLOAT3),s.prop.MP_EMISSIVE_COLOR)
s.save()
