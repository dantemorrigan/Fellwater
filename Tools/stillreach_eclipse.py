"""The Watcher's eclipse. The facing plane is 222 m across at full size."""
import unreal as u

from blackspire import custom
from moonfall_materials import link, node, props
from stillreach_materials import cloud_noise, material, save


# Measure lengths in apparent shadow radii. The plane grows with the hands,
# then holds its size while the gas falls in and the last light dissipates.
SHADOW = """
float closing = saturate(Collapse);
float opening = smoothstep(0.,.31,BloomPhase);
float contraction = smoothstep(.05,.86,closing);
float sizeNow = 1.-.955*contraction;
float2 skyPos = (UV-.5)*float2(6.25352,-6.25352);
float skyRadius = length(skyPos);
float2 radial = skyPos/max(skyRadius,.0001);
"""

LIGHT = SHADOW + """
float2 ray = float2(.987*radial.x+.161*radial.y, .987*radial.y-.161*radial.x);
float r = skyRadius/sizeNow;
float aa = clamp(.61*fwidth(r),.004,.14);
float grazing = smoothstep(1.-aa,1.+aa,r);
float shadow = 1.-grazing;

// Approximate the first bent ray to the inclined equatorial plane.
// The near side crosses in front of the shadow. The far side arches
// over it, with a second, compressed image returning below the rim.
float2 orbitDir = normalize(float2(ray.x+.00001,ray.y/.156));
float bend = 1.+orbitDir.y*.988;
float pathSin = rsqrt(1.+41.09*ray.y*ray.y);
float orbit = r*r/max(.0001,r*pathSin+.19245*bend*bend);
float secondary = 1.29+(r-1.068-.026*abs(ray.y))*(10.-5.*abs(ray.y));
float plasma = 0.;
float halo = 0.;
float spinUp = 4.8*closing*closing;
[unroll] for(int imageIndex=0;imageIndex<2;++imageIndex)
{
    float annulus = imageIndex==0 ? orbit : secondary;
    float blur = clamp(.51*fwidth(annulus),.005,.34);
    float u = clamp(annulus,.98,2.46);
    float t = Seconds+spinUp;
    float2 az = imageIndex==0 ? orbitDir : -ray;
    float2 turns = float2(1.41*t+.82*u,.74*t+1.31*u);
    float2 sn = sin(turns), cs = cos(turns);
    float2 a = float2(cs.x*az.x-sn.x*az.y,sn.x*az.x+cs.x*az.y);
    float2 b = float2(cs.y*az.x-sn.y*az.y,sn.y*az.x+cs.y*az.y);
    float2 flow = lerp(a,b,smoothstep(1.23,2.2,u));
    float mip = clamp(log2(1.+10.*blur),.1,2.7);
    float3 gas = Texture3DSampleLevel(Cloud,CloudSampler,
        frac(float3(flow*.16,u*.63+.033*t)),mip).gba;
    float track = u+.046*(gas.x-gas.y)+.019*a.y;
    float3 strands = Texture3DSampleLevel(Cloud,CloudSampler,
        frac(float3(b*.39,track*2.4+.14*t)),mip+.46).gba;
    float ribbons = smoothstep(.17,.81,.46*gas.g+.38*strands.r+.31*strands.b);
    float veins = .5+.5*cos(61.*track+3.*strands.g+2.7*a.y);
    float filaments = lerp(veins,.5,smoothstep(.012,.088,blur));
    float heat = .42+.97*ribbons+.42*filaments;
    float inner = smoothstep(1.22-blur,1.37+blur,track);
    float outer = 1.-smoothstep(1.49-blur,2.14+blur,track);
    float blueShift = 1.-.55*az.x;
    float branch = imageIndex==0 ? lerp(1.,grazing,step(0.,ray.y))
                                 : grazing*(.14+.32*saturate(-ray.y));
    float glow = heat*blueShift*branch;
    plasma += inner*outer*glow*(.49+1.86*exp(-3.5*abs(track-1.39)));
    halo += glow*.17*exp(-3.*abs(annulus-1.56));
}

float rimWidth = .013+aa;
float rim = exp2(-pow(abs(r-1.013)/rimWidth,2.));
float photon = rim*(.67-.27*ray.x)*(.049/rimWidth);
float scatter = .23*exp(-11.*abs(r-1.04))+.056*exp(-3.*abs(r-1.06));
float quiet = 1.-smoothstep(.66,.85,closing);
float gasLight = (plasma+photon+scatter+halo)*quiet*(.7+.3*BloomPhase+.91*contraction);
float flash = smoothstep(.68,.795,closing)*(1.-smoothstep(.795,.995,closing));
float burst = 11.*exp(-53.*skyRadius*skyRadius)+.78*exp(-3.9*skyRadius);
burst += .88*exp(-22.*abs(ray.y*skyRadius)-2.4*skyRadius);
float brightness = gasLight+flash*burst;
float3 silver = lerp(float3(.46,.64,.91),float3(.91,.954,1.),smoothstep(.05,1.48,brightness));
float edge = 1.-smoothstep(2.54,3.04,skyRadius);
float coverage = saturate(shadow*quiet+brightness*1.55);
float3 radiance = silver*brightness/max(.021,coverage)+float3(.0008,.0013,.0022)*shadow;
return float4(radiance,coverage*edge*opening);
"""

# Distort the actual backdrop in the annulus outside the shadow. The
# offset is zero at the edge even on passes that ignore material opacity.
LENS = SHADOW + """
float d = skyRadius/sizeNow;
float falloff = smoothstep(.81,1.02,d)*(1.-smoothstep(1.08,2.6,d));
float strength = clamp(1850./max(DistanceCm,1.),0.,.035);
return -radial*strength*falloff*sizeNow*opening*(1.-smoothstep(.64,.86,closing));
"""


def eclipse():
    mat = material('M_Eclipse')
    offset = next(v for v in dir(u.RefractionMode) if v.replace('_','').lower()=='rm2doffset')
    mat.set_editor_properties(dict(two_sided=True,blend_mode=u.BlendMode.BLEND_TRANSLUCENT,
        shading_model=u.MaterialShadingModel.MSM_UNLIT,use_translucency_vertex_fog=False,
        refraction_method=getattr(u.RefractionMode,offset)))
    pins = dict(UV=node(mat,'TextureCoordinate',-1120,-540),
        BloomPhase=node(mat,'ScalarParameter',-1120,-346,parameter_name='BloomPhase',default_value=1.),
        Collapse=node(mat,'ScalarParameter',-1120,-116,parameter_name='Collapse',default_value=0.))
    gas = custom(mat,'Lensed disc and photon ring',-670,-407,LIGHT,
        dict(pins,Seconds=node(mat,'Time',-1120,118),Cloud=cloud_noise(mat,329)))
    gas.set_editor_property('output_type',u.CustomMaterialOutputType.CMOT_FLOAT4)
    rgb = node(mat,'ComponentMask',-317,-402,r=True,g=True,b=True,a=False)
    opacity = node(mat,'ComponentMask',-317,-195,r=False,g=False,b=False,a=True)
    link(gas,rgb,'')
    link(gas,opacity,'')
    lens = custom(mat,'Deflection of the background',-639,324,LENS,
        dict(pins,DistanceCm=node(mat,'PixelDepth',-1120,642)))
    lens.set_editor_property('output_type',u.CustomMaterialOutputType.CMOT_FLOAT2)
    return save(mat,{props.MP_EMISSIVE_COLOR:rgb,props.MP_OPACITY:opacity,props.MP_REFRACTION:lens})
