"""Editor graphs for the night dome and the worn turf of the chapel path."""
import unreal as u
from dale import ROOT, assets

DEST='/Game/Moonfall'
graph=u.MaterialEditingLibrary
props=u.MaterialProperty

def new_graph(name):
    path=DEST+'/'+name
    if assets.does_asset_exist(path):
        mat=u.load_asset(path)
        graph.delete_all_material_expressions(mat)
        return mat
    return u.AssetToolsHelpers.get_asset_tools().create_asset(name,DEST,u.Material,u.MaterialFactoryNew())

def node(mat,kind,x,y,**properties):
    expr=graph.create_material_expression(mat,getattr(u,'MaterialExpression'+kind),x,y)
    for key,value in properties.items():
        expr.set_editor_property(key,value)
    return expr

def link(source,target,pin,out=''):
    if not graph.connect_material_expressions(source,out,target,pin):
        raise RuntimeError(f'Cannot wire {target.get_name()} {pin}')

def save(mat,outputs):
    for prop,src in outputs.items():
        if not graph.connect_material_property(src,'',prop):
            raise RuntimeError(f'Missing material input {prop}')
    graph.recompile_material(mat)
    if not assets.save_loaded_asset(mat,False):
        raise RuntimeError(mat.get_path_name())
    return mat

def sampler(texture,normal=False):
    if normal: kind='NORMAL'
    elif texture.get_editor_property('srgb'): kind='COLOR'
    elif texture.get_editor_property('compression_settings')==u.TextureCompressionSettings.TC_MASKS: kind='MASKS'
    elif texture.get_editor_property('compression_settings')==u.TextureCompressionSettings.TC_GRAYSCALE: kind='LINEAR_GRAYSCALE'
    else: kind='LINEAR_COLOR'
    if texture.get_editor_property('virtual_texture_streaming'):
        kind='VIRTUAL_'+kind
    return getattr(u.MaterialSamplerType,'SAMPLERTYPE_'+kind)

def trail():
    mat=new_graph('M_AbbeyPath')
    def texture(key,scale,x,y,normal=False):
        folder='Megascans/Surfaces' if key=='MossyGround' else 'Materials/Landscape/Textures'
        tex=u.load_asset(f'/Game/{folder}/{key}/T_{key}_'+('N' if normal else 'A'))
        sample=node(mat,'TextureSample',x,y,texture=tex,sampler_type=sampler(tex,normal))
        link(node(mat,'TextureCoordinate',x-210,y,u_tiling=scale,v_tiling=scale),sample,'Coordinates')
        return sample

    def blend(a,b,alpha,x,y,pin=''):
        expr=node(mat,'LinearInterpolate',x,y)
        link(a,expr,'A')
        link(b,expr,'B')
        link(alpha,expr,'Alpha',pin)
        return expr

    def tint(tex,name,color,x,y):
        expr=node(mat,'Multiply',x,y)
        link(tex,expr,'A')
        link(node(mat,'VectorParameter',x-290,y+122,parameter_name=name,default_value=u.LinearColor(*color,1)),expr,'B')
        return expr

    weights=node(mat,'VertexColor',-1930,45)
    # Blend the ragged trail edge with gravel height so that individual
    # flakes of shale interrupt the outline at foot level.
    gravel=texture('StoneyGround',1.46,-2180,-660)
    contrast=node(mat,'Multiply',-1700,-410,const_b=1.45)
    link(gravel,contrast,'A','R')
    chips=node(mat,'Add',-1420,-300)
    link(contrast,chips,'A')
    link(weights,chips,'B','R')
    wear=node(mat,'SmoothStep',-1190,-215,const_min=.22,const_max=1.01)
    link(chips,wear,'Value')
    shingle=node(mat,'ScalarParameter',-1290,-600,parameter_name='Shale',default_value=.59)
    def layer(normal):
        y=265 if normal else -1700
        turf=texture('GrassyLayer',1.04,-2210,y,normal)
        moss=texture('MossyGround',1.7,-2210,y+345,normal)
        earth=texture('DrySoil',1.36,-2210,y+690,normal)
        if normal:
            stones=texture('StoneyGround',1.46,-2210,y+1035,True)
        else:
            turf=tint(turf,'Bentgrass',(.63,.93,.71),-1610,y)
            moss=tint(moss,'Moss',(.70,1.01,.75),-1610,y+345)
            earth=tint(earth,'Peat',(.82,.45,.34),-1610,y+690)
            stones=tint(gravel,'Stones',(1.04,.79,.66),-1610,y+1070)
        carpet=blend(turf,moss,weights,-1040,y+200,'G')
        path=blend(earth,stones,shingle,-1040,y+796)
        return blend(carpet,path,wear,-700,y+460)
    color=layer(False)
    normal=node(mat,'Normalize',-355,585)
    link(layer(True),normal,'')
    shade=node(mat,'LinearInterpolate',-701,-734,const_a=.65,const_b=1.36)
    link(weights,shade,'Alpha','B')
    mottled=node(mat,'Multiply',-358,-831)
    link(shade,mottled,'A')
    link(color,mottled,'B')
    damp=node(mat,'LinearInterpolate',-350,-158,const_a=.81,const_b=.56)
    link(wear,damp,'Alpha')
    return save(mat,{props.MP_BASE_COLOR:mottled,props.MP_NORMAL:normal,props.MP_ROUGHNESS:damp})

# Directional projection means the moon has no parallax when the viewer walks.
# Use two moving cloud layers and a brighter edge towards the light source.
SKY_CODE="""
float3 ray = -normalize(Eye);
float3 axis = normalize(Vale ? float3(1.,.322,.593) : float3(1.,1.,.85));
float3 east = normalize(cross(float3(0,0,1), axis));
float3 up = cross(axis, east);
float2 lunar = float2(dot(ray, east), dot(ray, up)) / Radius;
float r = length(lunar);
float mask = (1.0-smoothstep(.965,1.015,r))*step(0.0,dot(axis,ray));
float2 disk = lunar / max(r,1.0);
// Slight libration within a fixed limb keeps the rise above the roofline.
disk += float2(-disk.y,disk.x)*(.015*sin(.032*Seconds));
float2 coords = float2(.5+atan2(disk.x,sqrt(saturate(1.0001-dot(disk,disk))))*.15915494,
                       .5-asin(clamp(disk.y,-.9999,.9999))*.31830989);
float maria = Texture2DSampleLevel(Albedo,AlbedoSampler,coords,1.1).r;
float3 globe = Vale ? float3(.78,.89,1.)*(.43+2.6*saturate((maria-.08)*1.8))
                    : float3(.084,.356,.79)+float3(.28,.64,1.35)*saturate((maria-.121)*1.68);
float h = saturate(ray.z);
float dist = length(ray-axis);
// Intersect a curved layer above the viewer. Drift in cloud space so
// the whole bank translates through the zenith without a pole or seam.
float path = 1.06 / (sqrt(h*h+.125)+h);
float3 wind = float3(.0061,-.0024,.00037)*Seconds;
float3 cloudPos = ray * path * .61 - wind;
float4 mass = Texture3DSampleLevel(Weather,WeatherSampler,frac(cloudPos+.34),.35);
float3 warp = (mass.gba-.5)*.135;
float4 detail = Texture3DSampleLevel(Weather,WeatherSampler,frac(2.43*cloudPos+warp-.34*wind),.72);
float4 veil = Texture3DSampleLevel(Weather,WeatherSampler,frac(cloudPos*1.37+float3(.2,.4,.67)+wind*.47),.65);
float thin = smoothstep(.39,.72,veil.r);
float vapor = .72*mass.r+.21*detail.r+.07*detail.g+.055*thin;
float billows = smoothstep(.425,.658,vapor)*smoothstep(.015,.2,h);
float blue = smoothstep(.03,.46,h);
float3 sky = lerp(float3(.052,.081,.259),float3(.057,.164,.727),blue);
sky *= 1.0-.49*smoothstep(.57,1.,h);
float3 cloud = lerp(float3(.014,.022,.085),float3(.014,.026,.127),blue);
float rim = saturate(1-abs(vapor-.515)*12);
float facing = Texture3DSampleLevel(Weather,WeatherSampler,frac(cloudPos+.34+axis*.037),.55).r;
float scatter = saturate(.35+3.8*(mass.r-facing));
cloud += float3(.021,.045,.124)*scatter*(.6+.4*detail.g);
sky = lerp(sky,cloud,billows*.95);
sky += float3(.007,.029,.072)*rim*(.21+.49*thin)*(.2+.8*scatter)*smoothstep(.02,.22,h);
// Keep the two periods in step with UFellMoonlight in play.
float pulse = .72*sin(.34*Seconds)+.28*sin(.137*Seconds);
float ring = exp(-dist*(6.1-.51*pulse));
sky += float3(.053,.185,.58)*ring*(1.35-billows*.57)*(1.+.13*pulse);
sky += float3(.041,.158,.241)*exp(-abs(dist-Radius)*31)*(1.+.18*pulse);
if (Vale) sky *= float3(.26,.23,.20);
globe *= (1.+.087*pulse)*(1.-.085*thin-.56*billows);

// Equal-area hemisphere: stable density at the zenith, no panorama seam.
float2 field = ray.xy * (156.*rsqrt(1.+h));
float2 cell = floor(field);
float3 p = frac(cell.xyx * float3(.1031,.1030,.0973));
p += dot(p,p.yzx+33.33);
float3 seed = frac((p.xxy+p.yzz)*p.zyx);
float2 delta = frac(field)-.19-.62*seed.xy;
float power = saturate((seed.z-.957)/.043);
float sizeSq = .0022+.0064*power*power;
float2 footprint = fwidth(field);
float spread = sizeSq+min(.027,.16*dot(footprint,footprint));
float star = saturate(1.-dot(delta,delta)/spread)*(sizeSq/spread);
float phase = frac(7.13*seed.x+3.37*seed.y);
float flicker = sin(Seconds*(.81+seed.y*1.9)+39.*phase);
star *= 1.+step(.79,phase)*.59*flicker;
float visibility = smoothstep(.045,.25,h)*(1.-.98*billows)*smoothstep(.072,.23,dist);
float3 tint = lerp(float3(.72,.85,1.),float3(1.,.88,.70),seed.x*seed.x);
sky += tint*star*visibility*step(.957,seed.z)*(.37+2.35*power*power);

// One radiant, irregular arrivals and occasional pairs. Keep the first
// pass in the opening between the trees after streaming settles.
float pixelAngle = length(fwidth(ray))*.58;
float elapsedSky = Seconds-16.;
float groupId = floor(elapsedSky/36.);
float localTime = elapsedSky-36.*groupId-13.*frac(groupId*.618034);
float gap = 2.4+4.7*frac(groupId*.41421);
float companion = step(gap,localTime)*step(frac(groupId*.73205),.38);
float age = localTime-companion*gap;
[branch] if (elapsedSky >= 0. && age >= 0. && age < 1.65)
{
    float eventId = 2.*groupId+companion;
    float3 variation = frac(eventId*float3(.381966,.754878,.56984));
    float bearing = (Vale ? -.47 : -.012)+2.35*(frac(variation.x+.5)-.5);
    float pitch = .358+.47*variation.y;
    float3 center = float3(cos(bearing)*cos(pitch),sin(bearing)*cos(pitch),sin(pitch));
    float3 radiant = normalize(float3(.35,-.82,.78));
    float3 planeNormal = normalize(cross(radiant,center));
    float3 track = cross(planeNormal,center);
    float forward = dot(ray,center);
    float along = dot(ray,track)/max(.9,forward);
    float across = dot(ray,planeNormal);
    float speed = .43+.32*variation.z;
    float duration = .89-.32*variation.y-.14*companion;

    // Sample emission when the meteor crossed this point. The flare
    // lingers briefly in the train after the leading edge burns out.
    float passage = along/speed+.67*duration;
    float lag = age-passage;
    float life = min(age,passage)/duration;
    float burn = smoothstep(0.,.47,life)*(1.-smoothstep(.72,1.,life));
    float flare = (life-.67-.09*variation.x)/.067;
    burn *= (.92+1.7*exp2(-flare*flare))*(1.-.57*variation.z-.25*companion);
    float tail = max(0.,lag);
    float front = min(0.,lag)*speed;
    float d2 = across*across+front*front;
    // Conserve line energy as the subpixel trail crosses the sample grid.
    float sigma = sqrt(.00038*.00038+.18*pixelAngle*pixelAngle);
    float core = (.00038/sigma)*exp2(-d2/(sigma*sigma)-tail*16.);
    float haze = .062*exp2(-d2/.000013-tail*8.);
    float3 colour = lerp(float3(1.,.97,.88),float3(.53,.74,1.),saturate(tail*12.));
    sky += colour*(core+haze)*burn*3.8*visibility*step(.90,forward);
}
return Brightness * lerp(sky,globe,mask*.97);
"""

def sky_texture(name):
    path=DEST+'/'+name
    if not assets.does_asset_exist(path):
        task=u.AssetImportTask()
        task.filename=str(ROOT/'ArtSource/Moonfall'/(name+'.jpg'))
        task.destination_path=DEST
        task.automated=True
        task.save=True
        u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    # A camera-vector projection has no mesh UV footprint for the streamer.
    # Keep both sky maps available on the first frame after level travel.
    tex=u.load_asset(path)
    if not tex.get_editor_property('never_stream'):
        tex.set_editor_property('never_stream',True)
        if not assets.save_loaded_asset(tex,False): raise RuntimeError(path)
    return path

def sky(code=SKY_CODE, material=None, lunar=None, vale=False):
    mat=material or new_graph('M_BlueHour')
    mat.set_editor_properties(dict(two_sided=True,shading_model=u.MaterialShadingModel.MSM_UNLIT,is_sky=True))
    def texture(path,y):
        tex=u.load_asset(path)
        u.log(f'Moonfall {path} {sampler(tex)}')
        return node(mat,'TextureObject',-850,y,texture=tex,sampler_type=sampler(tex))
    pins={'Eye':node(mat,'CameraVectorWS',-850,-600),
          'Albedo':texture(lunar or sky_texture('lroc_color_2k'),-400),
          'Weather':node(mat,'TextureObject',-850,-170,
                         texture=u.load_asset('/Engine/EngineSky/VolumetricClouds/T_VolumeNoiseShape128'),
                         sampler_type=u.MaterialSamplerType.SAMPLERTYPE_MASKS),
          'Seconds':node(mat,'Time',-850,120),
          'Radius':node(mat,'ScalarParameter',-850,295,parameter_name='Moon radius',default_value=.059),
          'Brightness':node(mat,'ScalarParameter',-850,497,parameter_name='Sky luminance',default_value=1.)}
    inputs=[]
    for name in pins:
        pin=u.CustomInput()
        pin.set_editor_property('input_name',name)
        inputs.append(pin)
    code='const bool Vale = '+('true' if vale else 'false')+';\n'+code
    dome=node(mat,'Custom',-375,-210,inputs=inputs,code=code,description='Moonlight, moving cloud banks and stars',
              output_type=u.CustomMaterialOutputType.CMOT_FLOAT3)
    for name,value in pins.items(): link(value,dome,name)
    return save(mat,{props.MP_EMISSIVE_COLOR:dome})

