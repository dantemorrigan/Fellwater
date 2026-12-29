"""Editable materials for the Fellwater storm and the folding of the valley."""
import unreal as ue
import sys
sys.path.insert(0,ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir())+'/Tools')
from fire import NOISE

graph = ue.MaterialEditingLibrary
prop = ue.MaterialProperty
out = ue.CustomMaterialOutputType
folder = '/Game/Dale/Storm'


def create(name):
    path = folder+'/'+name
    if ue.EditorAssetLibrary.does_asset_exist(path):
        material = ue.load_asset(path)
        graph.delete_all_material_expressions(material)
        return material
    return ue.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, ue.Material, ue.MaterialFactoryNew())


def node(kind, x, y, **fields):
    obj = graph.create_material_expression(mat, getattr(ue,'MaterialExpression'+kind), x, y)
    obj.set_editor_properties(fields)
    return obj


def finish(expr, channel):
    if not graph.connect_material_property(expr, '', channel):
        raise RuntimeError(str(channel))


def save():
    # Compile on first use in the game renderer.
    if not ue.EditorAssetLibrary.save_loaded_asset(mat, False):
        raise RuntimeError(mat.get_path_name())
    ue.log('Storm saved '+mat.get_path_name())


def custom(code, pins, result, x=-620, y=160):
    inputs = []
    for key in pins:
        pin = ue.CustomInput()
        pin.set_editor_property('input_name', key)
        inputs.append(pin)
    expression = node('Custom', x, y, inputs=inputs, code=code, output_type=result)
    for key, src in pins.items():
        if not graph.connect_material_expressions(src, '', expression, key):
            raise RuntimeError(key)
    return expression


manifest = '-ForestManifest' in ue.SystemLibrary.get_command_line()
if not manifest and ('-RipplesOnly' in ue.SystemLibrary.get_command_line() or '-CubeOnly' not in ue.SystemLibrary.get_command_line()):
    mat = create('M_DropWave')
    mat.set_editor_properties(dict(blend_mode=ue.BlendMode.BLEND_TRANSLUCENT,
                                   shading_model=ue.MaterialShadingModel.MSM_UNLIT))
    graph.set_base_material_usage(mat,ue.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES,True)
    amplitude = node('PerInstanceCustomData',-1400,190,data_index=0)
    attenuation = node('VertexInterpolator',-1100,190)
    if not graph.connect_material_expressions(amplitude,'',attenuation,''):
        raise RuntimeError('Wave amplitude')
    # A common drifting wave field disturbs all packets in the same patch of water.
    # Only slopes facing the sky highlight should catch a strong reflection.
    ripple = custom(NOISE+"""
float2 q = (UV*2.-1.)*float2(1.,-1.);
float2 water = PointWS.xy-float2(23.,2.)*Clock;
float swell = turb.field(water*float2(.15,.27))-.5;
float chop = turb.field(water.yx*.49+swell*.61)-.5;
float r = length(q);
float2 radial = q/max(.02,r);
float edge = r-.73+.114*swell+.051*chop;
float aa = min(.19,.5*fwidth(edge));
float width = .044+aa;
float d = edge/width;
float trail = (edge+.23+swell*.068)/(width*1.24);
float slope = 2.22*d*exp(-d*d)+.42*trail*exp(-trail*trail);
float crossWave = sin(dot(water,float2(.61,.94))+Clock*3.)*.16;
float2 grad = radial*slope + float2(swell*.63,chop*.49+crossWave);
float3 reflected = reflect(-Sight,normalize(float3(grad*.44,1.)));
float shine = smoothstep(.04,.89,dot(reflected,normalize(float3(.48,-.57,.67))));
float breakup = smoothstep(-.33,.22,swell+.53*chop+crossWave);
float light = saturate(shine*shine*(.28+.72*breakup));
float3 tint = lerp(float3(.0008,.001,.0011),float3(.25,.257,.264),light);
float coverage = abs(slope)*(.31+.69*breakup)*(1.-smoothstep(.87,1.,r));
return float4(tint,.78*Amplitude*coverage*(.062/width));
""",{'UV':node('TextureCoordinate',-1100,-170),
     'PointWS':node('WorldPosition',-1100,645),'Clock':node('Time',-1100,830),
     'Amplitude':attenuation,'Sight':node('CameraVectorWS',-1100,410)},out.CMOT_FLOAT4)
    for alpha, channel in [(False,prop.MP_EMISSIVE_COLOR),(True,prop.MP_OPACITY)]:
        mask = node('ComponentMask',-315,40+210*alpha,r=not alpha,g=not alpha,b=not alpha,a=alpha)
        if not graph.connect_material_expressions(ripple,'',mask,''):
            raise RuntimeError('Wave mask')
        finish(mask,channel)
    save()

if '-RipplesOnly' not in ue.SystemLibrary.get_command_line():
    mat = create('M_ForestObsidian' if manifest else 'M_Obsidian')
    finish(node('Constant3Vector', -310,-360,constant=ue.LinearColor(.024,.026,.031,1)), prop.MP_BASE_COLOR)
    finish(node('Constant',-310,-230,r=.97), prop.MP_METALLIC)
    finish(node('Constant',-310,-90,r=.036), prop.MP_ROUGHNESS)
    cosmos = NOISE + """
    // Project the sightline onto each physical face. This remains continuous
    // across the atlas seams and keeps the interactive star at the face centre.
    float3 up = cross(AxisY.xyz,AxisNegX.xyz);
    float3 face = float3(dot(Normal,AxisNegX.xyz),dot(Normal,AxisY.xyz),dot(Normal,up));
    float3 sight = float3(dot(Eye,AxisNegX.xyz),dot(Eye,AxisY.xyz),dot(Eye,up));
    float3 origin = LocalEye.xyz;
    float3 ray = -sight+float3(.000001,.000001,.000001);
    float3 t = (-sign(ray)-origin)/ray;
    float3 hit = origin+ray*max(t.x,max(t.y,t.z));
    float2 xy = .5*(abs(face.z)>.5 ? hit.yx : (abs(face.y)>.5 ? hit.xz : hit.yz));
    float2 slope = abs(face.z)>.5 ? sight.yx : (abs(face.y)>.5 ? sight.xz : sight.yz);
    float2 offset = float2(dot(face,float3(.51,2.17,4.93)),dot(face,float3(.37,3.95,1.16)));
    float2 plane = xy + slope*.16;
    float2 p = plane*4.2 + offset + float2(Clock*.008,1.4);
    float curlNoise = turb.curl(p*1.35 + turb.curl(p*3.13));
    float dust = turb.curl(p*3.93 - slope*.62 + curlNoise*1.72);
    float ribbonDist = plane.y - plane.x*.42 + .43*(curlNoise-.47);
    float ridge = exp(-34.*abs(ribbonDist+.12*(dust-.43)));
    float veil = exp(-11.*abs(ribbonDist-.085))*.53;
    float wisps = (ridge+veil)*smoothstep(.22,.73,dust)*smoothstep(.21,.68,curlNoise);
    float3 sky = lerp(float3(.015,.042,.113),float3(.061,.028,.108),smoothstep(.28,.69,curlNoise));
    sky *= wisps*(.24+.51*turb.curl(p*8.2));
    [unroll] for (int j=0;j<3;++j)
    {
        float2 u = (xy+offset+slope*(.065+.087*j))*(13.+15.*j);
        float2 cell = floor(u);
        float seed = turb.hash(cell);
        float d = length(frac(u)-.18-.64*float2(seed,turb.hash(cell+2.7)));
        float stars = smoothstep(.66,.99,seed)*(.82+.18*sin(Clock*1.17+seed*64.));
        sky += float3(.62,.76,1.)*stars*(.132-.038*j)*exp(-d*d*339.);
    }
    sky *= smoothstep(.02,.84,dot(Normal,Eye))*(1.-smoothstep(.76,1.92,Burn+(.46-dust)*.42));
    float r = length(xy);
    float flare = .19*exp(-r*68.)+.065*exp(-min(abs(xy.x),abs(xy.y))*470.-r*28.);
    float star = (flare+exp(-r*r*15900.))*step(.98,face.x);
    float contact = Burn-.48;
    float flash = smoothstep(0.,.05,contact)*(1.-smoothstep(.05,.34,contact));
    float glow = exp(-r*r*93.) + .27*exp(-min(abs(xy.x),abs(xy.y))*112.-r*7.);
    sky += float3(.93,.93,1.)*star*(1.1+.22*sin(2.58*Clock)+8.*flash)*(1.-smoothstep(.55,.85,Burn));
    sky += float3(2.1,2.65,5.2)*glow*flash*step(.98,face.x);
    // Trace the bevels from the palm up. Use the same hit point on
    // neighbouring faces so the front stays continuous across a corner.
    if (Lift > 0. && Lift < 1.)
    {
        float3 a = abs(hit);
        float edge = 1.-max(min(a.x,a.y),min(a.z,max(a.x,a.y)));
        float height = hit.z + .085*sin(5.*hit.x-3.*hit.y+Lift*9.);
        float front = height + 1.18 - 2.55*smoothstep(.16,.89,Lift);
        float energy = smoothstep(0.,.24,Lift)*(1.-smoothstep(.52,1.,Lift));
        float seam = exp(-abs(edge)*57.)*(.22 + 1.8*exp(-abs(front)*3.6));
        float ribbon = exp(-abs(front + .22*(dust-.5))*12.)*(.03+.28*wisps);
        float haze = exp(-abs(front)*3.8-abs(edge)*5.)*(.22+.7*dust);
        sky += energy * (float3(.33,.61,1.)*seam + float3(.29,.32,1.)*(ribbon+haze));
    }
    return sky;
    """
    pins = {'LocalEye':node('VectorParameter',-1090,-440,parameter_name='LocalEye'),
            'Eye':node('CameraVectorWS',-1090,-280),
            'Normal':node('PixelNormalWS',-1090,-120),
            'Clock':node('Time',-1090,40),
            'AxisNegX':node('VectorParameter',-1090,190,parameter_name='AxisNegX'),
            'AxisY':node('VectorParameter',-1090,430,parameter_name='AxisY'),
            'Burn':node('ScalarParameter',-1090,680,parameter_name='Burn',default_value=-1.),
            'Lift':node('ScalarParameter',-1090,840,parameter_name='Lift',default_value=0.)}
    if manifest:
        # Only the prologue uses a masked surface. The fixed 10 cm shell
        # condenses from the palm, with a cold rim at the active front.
        mat.set_editor_property('blend_mode',ue.BlendMode.BLEND_MASKED)
        edge = custom(NOISE + """
        if (Condense >= 1.) return 1.;
        float3 p = (SurfaceWS - CentreWS) * .2;
        float2 plane = p.xy + float2(.61,.93)*p.z;
        float billow = turb.curl(plane*2.3 + float2(.4,-.6)*Condense);
        float fragments = turb.field(plane*13. + billow*1.6);
        float front = 3.6*Condense-1.8 - p.z + .89*(billow-.5) + .45*(fragments-.5);
        return saturate(.5 + .33*front);
        """,dict(SurfaceWS=node('WorldPosition',-1850,930),
                 CentreWS=node('ObjectPositionWS',-1850,1110),
                 Condense=node('ScalarParameter',-1850,1270,parameter_name='Condense',default_value=1.)),
                      out.CMOT_FLOAT1, -1440, 1040)
        mat.set_editor_property('opacity_mask_clip_value',.5)
        finish(edge,prop.MP_OPACITY_MASK)
        pins['Crust'] = edge
        cosmos = cosmos.replace('return sky;', """
        float frost = 1.-smoothstep(.5,.58,Crust);
        float3 voidColour = float3(.003,.005,.012)*(1.+dust);
        float3 glint = float3(.23,.59,1.3)*(.27+1.45*dust)*frost;
        return lerp(voidColour,sky,smoothstep(.59,.91,Crust))+glint;
        """)
    finish(custom(cosmos,pins,out.CMOT_FLOAT3),prop.MP_EMISSIVE_COLOR)
    save()

if not manifest and '-RipplesOnly' not in ue.SystemLibrary.get_command_line():
    mat = create('M_StarDust')
    mat.set_editor_properties(dict(blend_mode=ue.BlendMode.BLEND_ADDITIVE, two_sided=True,
                                   shading_model=ue.MaterialShadingModel.MSM_UNLIT))
    graph.set_base_material_usage(mat,ue.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES,True)
    mote = custom("""
        float2 p = abs(UV*2.-1.);
        float r = length(p);
        float core = exp(-r*r*210.);
        float rays = exp(-min(p.x,p.y)*57.-r*5.)*smoothstep(.68,.95,Seed);
        float veil = exp(-r*r*6.)*(1.-smoothstep(.55,1.,r));
        float3 hue = lerp(float3(.38,.3,1.),float3(.27,.7,1.),Seed);
        return hue*(.105*veil+2.2*rays) + float3(1.8,2.3,3.)*core;
        """, {'UV':node('TextureCoordinate',-1060,80),
              'Seed':node('PerInstanceRandom',-1060,260)},out.CMOT_FLOAT3)
    finish(mote,prop.MP_EMISSIVE_COLOR)
    save()

    if '-CubeOnly' not in ue.SystemLibrary.get_command_line():
        for name, tint in [('M_Rain',(.31,.42,.58)),('M_Arc',(19.,27.,45.))]:
            mat = create(name)
            mat.set_editor_property('shading_model',ue.MaterialShadingModel.MSM_UNLIT)
            graph.set_base_material_usage(mat,ue.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES,True)
            finish(node('Constant3Vector',-380,110,constant=ue.LinearColor(*tint,1.)),prop.MP_EMISSIVE_COLOR)
            save()

        mat = create('M_Collapse')
        mat.set_editor_property('material_domain',ue.MaterialDomain.MD_POST_PROCESS)
        uv = custom("""
        float2 p = ScreenUV.xy-.5;
        float radius = length(p);
        float a = Power*(1.-smoothstep(.02,.73,radius))*1.95;
        float2 curved = float2(cos(a)*p.x-sin(a)*p.y,sin(a)*p.x+cos(a)*p.y);
        return clamp(.5+curved*(1.-Power*(.25+.62*radius)),.001,.999);
        """,{'ScreenUV':node('ScreenPosition',-960,30),
             'Power':node('ScalarParameter',-960,260,parameter_name='Power',default_value=0.)},out.CMOT_FLOAT2)
        scene = node('SceneTexture',-290,90,scene_texture_id=next(getattr(ue.SceneTextureId,n) for n in dir(ue.SceneTextureId) if n.replace('_','').upper()=='PPIPOSTPROCESSINPUT0'))
        if not graph.connect_material_expressions(uv,'',scene,''):
            raise RuntimeError('Scene UVs')
        finish(scene,prop.MP_EMISSIVE_COLOR)
        save()
