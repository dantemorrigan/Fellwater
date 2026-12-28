"""Hearth Vale chapel finishes. Reuse the rock and woodland scans already in Fellwater."""
import unreal as u
from blackspire import custom
from dale import assets
from hearth import DEST, material
from moonfall_materials import graph, node, props, sampler, save


# Depth-clipped vapour around the canopy. Fade out below the eaves and
# inside the nave so the glass and dust stay visible through the door.
MIST = """
if (Face > 0.) return float4(0,0,0,0);
float3 eye = (EyeWS.xyz-Centre.xyz)*.01;
float3 ray = -normalize(Sight.xyz);
float b = dot(eye,ray);
float h = sqrt(max(0.,b*b-dot(eye,eye)+Radius*Radius));
float start = max(0.,-b-h);
float depth = OpaqueDepth*length(SurfaceWS.xyz-EyeWS.xyz)*.01/max(.01,SurfaceDepth);
float stop = min(depth,-b+h);
if (stop<=start || max(eye.z+ray.z*start,eye.z+ray.z*stop)<-13.)
    return float4(0,0,0,0);
float stepM = (stop-start)/12.;
float3 drift = Clock*Speed*float3(.34,-.16,.074);
float density = 0.;
float luminosity = 0.;
[unroll] for(int i=0;i<12;++i) {
    float3 q = eye+ray*(start+(i+.5)*stepM);
    float3 p = q-drift;
    float4 noise = Texture3DSampleLevel(CloudNoise,CloudNoiseSampler,
        frac(p*float3(.023,.031,.052)+.51),.3);
    float wisp = saturate(.7*noise.r+.55*noise.g+.3*noise.b);
    float high = smoothstep(-13.,-.5,q.z+3.*(wisp-.55));
    float edge = 1.-smoothstep(.18,1.,dot(q,q)/(Radius*Radius));
    float mass = high*edge*(.12+.95*wisp);
    density += mass;
    luminosity += mass*smoothstep(-10.,8.,q.z+4.*noise.g);
}
float light = luminosity/max(.001,density);
float3 colour = lerp(float3(.012,.028,.047),float3(.044,.079,.133),light);
float opacity = 1.-exp(-density*stepM*Thickness);
return float4(colour,opacity*(1.-smoothstep(42.,81.,length(eye))));
"""


def canopy_mist(refresh=False):
    # Reuse the existing noise texture and depth inputs without modifying
    # the fortress material or inheriting its 72-step smoke simulation.
    path = DEST+'/M_VespersMist'
    if assets.does_asset_exist(path):
        mat = u.load_asset(path)
        if not refresh:
            return mat
    else:
        mat = assets.duplicate_asset(DEST+'/M_BlackspireVeil',path)
    output = graph.get_material_property_input_node(mat,props.MP_EMISSIVE_COLOR)
    field = graph.get_inputs_for_material_expression(mat,output)[0]
    field.set_editor_properties(dict(code=MIST,description='Mist above the chapel roofs'))
    values = {'Radius':25.,'Speed':1.,'Thickness':.019}
    for pin in graph.get_inputs_for_material_expression(mat,field):
        if isinstance(pin,u.MaterialExpressionScalarParameter):
            pin.set_editor_property('default_value',values[str(pin.get_editor_property('parameter_name'))])
    graph.recompile_material(mat)
    if not assets.save_loaded_asset(mat,False):
        raise RuntimeError(path)
    return mat


def sample(mat,path,y,normal=False):
    tex = u.load_asset(path)
    return node(mat,'TextureSample',-1250,y,texture=tex,sampler_type=sampler(tex,normal))


def limestone(refresh=False):
    # Use the scanned faces of the individual stones, then carry water stains and
    # moss across joints in world space. Exposed lips retain a damp highlight.
    name = 'M_VespersStone'
    if assets.does_asset_exist(DEST+'/'+name):
        mat = u.load_asset(DEST+'/'+name)
        if not refresh:
            return mat
        graph.delete_all_material_expressions(mat)
    else:
        mat = material(name)
    graph.set_base_material_usage(mat,u.MaterialUsage.MATUSAGE_NANITE,True)
    rock = '/Game/Moonfall/Chapel/rock_01_'
    moss = '/Game/Megascans/Surfaces/MossyGround/T_MossyGround_'
    place = node(mat,'WorldPosition',-1480,-500)
    colour = sample(mat,rock+'diff_4k',-840)
    wear = custom(mat,'Runoff from the parapet',-860,-440,"""
float3 q = (Point.xyz-float3(8710,-965,294))*.01;
float2 u = float2(q.x*.93+q.y*.76, q.z);
float seams = sin(u.x*3.7+sin(u.y*1.3)+sin(u.x*4.71)*.56);
float spill = .55*seams+.36*cos(u.x*13.+u.y*.79)+.16*sin(q.z*8.-u.x*22.);
float damp = 1.-smoothstep(-.85,1.3,q.z+spill*.69);
float shade = smoothstep(.18,.94,spill+.34*sin(q.z*2.33)+.15);
float outside = max(1.-smoothstep(.1,.56,-q.y),smoothstep(3.6,4.1,abs(q.x)));
float colonised = .43*damp+.59*shade+.13*smoothstep(4.,6.,q.z)+.17*outside;
return saturate((colonised+.29-2.21*Rock.r)*1.24);
""",{'Point':place,'Rock':colour},True)
    albedo = custom(mat,'Lichen and wet stone',-425,-818,"""
float3 p = (Place.xyz-float3(8710,-965,294))*.01;
float exposure = max(1.-smoothstep(.14,.54,-p.y),smoothstep(3.6,4.1,abs(p.x)));
float3 bed = Rock.rgb * float3(.87,.94,.92) * (.43+.76*Face.r) * lerp(1.,.39,exposure);
float3 moss = Moss.rgb * float3(.39,.53,.24) * lerp(1.,.67,exposure);
return lerp(bed,moss,smoothstep(.13,.85,Mask)*.93);
""",{'Rock':colour,'Moss':sample(mat,moss+'A',-1280),
      'Face':node(mat,'VertexColor',-790,-1100),'Mask':wear,'Place':place})
    rough = custom(mat,'Rain sheen',-435,20,
        'return clamp(.14+.32*Grain.r+.47*Mask,.2,.92);',
        {'Grain':sample(mat,rock+'rough_2k',-83),'Mask':wear},True)
    normal = custom(mat,'Split bed and moss',-408,534,"""
float3 n = lerp(Bed,Tuft,smoothstep(.3,.76,Mask)*.78);
return normalize(float3(n.xy*1.59,max(.25,n.z)));
""",{'Bed':sample(mat,rock+'nor_dx_4k',351,True),
      'Tuft':sample(mat,moss+'N',808,True),'Mask':wear})
    return save(mat,{props.MP_BASE_COLOR:albedo,props.MP_ROUGHNESS:rough,props.MP_NORMAL:normal})


def glass(label,tint,refresh=False):
    name = 'M_Vespers'+label
    if assets.does_asset_exist(DEST+'/'+name):
        mat = u.load_asset(DEST+'/'+name)
        if not refresh:
            return mat
        graph.delete_all_material_expressions(mat)
    else:
        mat = material(name)
    mat.set_editor_property('shading_model',u.MaterialShadingModel.MSM_UNLIT)
    inputs = dict(Colour=node(mat,'VectorParameter',-830,-310,parameter_name='Colour',
                              default_value=u.LinearColor(*tint,1)),
                  Point=node(mat,'WorldPosition',-830,25))
    if label == 'Flame':
        inputs['Seconds'] = node(mat,'Time',-830,215)
        formula = """
float t=Seconds+Point.x;
return Colour.rgb * (1.+.1*sin(7.*t)+.08*cos(13.71*t));
"""
    else:
        inputs['Grime'] = sample(mat,'/Game/Moonfall/Chapel/rock_01_diff_4k',225)
        inputs['Pane'] = node(mat,'VertexColor',-820,435)
        inputs['DistanceCm'] = node(mat,'PixelDepth',-820,650)
        formula = """
float z = (Point.z-294.)*.01;
float wash = .7 + .3*sin(1.85*z+.24*sin(.068*Point.x+.04*Point.y));
float u = (Point.x-8710.)+(Point.y+965.);
float2 pane = float2(u/18.+z*3.8,u/18.-z*3.8);
float2 edge = abs(frac(pane)-.5);
float width = clamp(.000056*DistanceCm,.016,.38);
float lead = 1.-.63*smoothstep(.472-width,.486+width,max(edge.x,edge.y));
float frost = .33+saturate(Grime.r*2.1)+.22*Grime.g;
return Colour.rgb * frost * Pane.r * wash * lead;
"""
    light = custom(mat,'Ripples in the glass',-328,0,formula,inputs)
    return save(mat,{props.MP_EMISSIVE_COLOR:light})


def finishes(refresh=False):
    return {'Fellstone':limestone(refresh), 'Iron':u.load_asset('/Game/Dale/Knight/M_Iron'),
            'Brass':u.load_asset('/Game/Dale/Knight/M_Brass'),
            'Flame':glass('Flame',(21.,6.1,.74)), 'Honey':glass('Honey',(3.42,1.14,.31),refresh),
            'Leadlight':glass('Leadlight',(.11,.204,.29),refresh),
            'Azure':glass('Azure',(.14,.325,.47),refresh)}
