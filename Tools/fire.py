"""Import the two fire plates and six mono cues, then build the editable UE materials."""
from pathlib import Path

import unreal as u

SOURCE = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())) / 'ArtSource/Fire'
DEST = '/Game/Dale/Fire'
assets = u.EditorAssetLibrary
tools = u.AssetToolsHelpers.get_asset_tools()
graph = u.MaterialEditingLibrary
prop = u.MaterialProperty


def save(obj):
    if not assets.save_loaded_asset(obj, False):
        raise RuntimeError(obj.get_path_name())


def import_source(file):
    path = f'{DEST}/{file.stem}'
    if assets.does_asset_exist(path):
        return assets.load_asset(path)
    task = u.AssetImportTask()
    task.filename = str(file)
    task.destination_path = DEST
    task.destination_name = file.stem
    task.automated = True
    task.save = False
    tools.import_asset_tasks([task])
    obj = next(o for o in task.get_objects() if o.get_name() == file.stem)
    if isinstance(obj, u.SoundWave):
        obj.set_editor_property('looping', file.stem == 'Flame')
        obj.set_sound_asset_compression_type(u.SoundAssetCompressionType.PCM)
        obj.set_editor_property('loading_behavior', u.SoundWaveLoadingBehavior.FORCE_INLINE)
    else:
        obj.set_editor_properties(dict(srgb=True, never_stream=True, virtual_texture_streaming=False,
                                       compression_settings=u.TextureCompressionSettings.TC_BC7))
    save(obj)
    return obj


# Sample two adjacent frames. Dissolve the final eight frames into the start
# so neither plate jumps at the wrap. The texture sampler handles sRGB.
PLATE = """
struct FlameReel
{
    float3 cell(Texture2D tex, SamplerState samp, float2 uv, float index)
    {
        float2 tile = float2(fmod(index,8.),floor(index*.125));
        return Texture2DSample(tex,samp,(tile+clamp(uv,.008,.992))*.125).rgb;
    }
    float3 show(Texture2D tex, SamplerState samp, float2 uv, float clock)
    {
        float t = frac(clock/56.)*56.;
        float k = floor(t);
        float3 a = lerp(cell(tex,samp,uv,k+8.),cell(tex,samp,uv,min(63.,k+9.)),frac(t));
        if (k < 48.) return a;
        float3 b = lerp(cell(tex,samp,uv,k-48.),cell(tex,samp,uv,k-47.),frac(t));
        return lerp(a,b,smoothstep(48.,56.,t));
    }
};
FlameReel reel;
"""

NOISE = """
struct Turbulence
{
    float hash(float2 p)
    {
        float3 q=frac(p.xyx*float3(.1031,.1030,.0973));
        q+=dot(q,q.yzx+33.33);
        return frac((q.x+q.y)*q.z);
    }
    float field(float2 p)
    {
        float2 a=floor(p), b=frac(p);
        b=b*b*(3.-2.*b);
        return lerp(lerp(hash(a),hash(a+float2(1,0)),b.x),
                    lerp(hash(a+float2(0,1)),hash(a+1.),b.x),b.y);
    }
    float curl(float2 p)
    {
        float2 q=float2(p.x*1.7-p.y*1.2,p.y*1.7+p.x*1.2);
        return .55*field(p)+.27*field(q)+.13*field(q*2.37)+.05*field(q*5.13);
    }
};
Turbulence turb;
"""

CORE = PLATE + NOISE + """
// View ray through a unit sphere. Use the front intersection and the chord
// midpoint to move the inner fire independently of the outer, rolling skin.
float3 n=normalize(Surface);
float3 eye=normalize(Sight);
float d=saturate(dot(n,eye));
float3 mid=n-d*eye;
float3 side=normalize(cross(eye,float3(.001,0,1)));
float3 up=cross(side,eye);
float2 p=float2(dot(side,mid),-dot(up,mid));
float r=length(mid);
float drift=Clock*1.65;
float2 dye=p*3.1+float2(.27*drift,drift);
float f=turb.curl(dye+.62*turb.curl(dye.yx+drift));
float edge=.8+.25*(f-.5)+.021*sin(17.*p.y+6.*p.x+drift*2.);
float fog=1.-smoothstep(edge-.075,edge+.055,r);
float spin=.84*Clock+1.92*d+.57*f;
float2 vortex=float2(cos(spin)*p.x-sin(spin)*p.y,sin(spin)*p.x+cos(spin)*p.y);
float2 uv=.5+.39*vortex+.09*(f-.5);
float3 outer=reel.show(Plate,PlateSampler,uv,24.*Clock);
float3 inside=reel.show(Plate,PlateSampler,.50+p*.33+float2(.11*(f-.5),-.06),31.*Clock+17.);
float heat=saturate(.07+.32*inside.r+.89*outer.g+.23*f);
float rim=exp(-abs(r-edge+.058)*41.);
float strand=turb.curl(4.3*vortex+float2(-drift,.26*drift)+float2(f,.44*heat));
float vein=1.-smoothstep(.003,.058,abs(strand-.55));
float3 c=lerp(float3(.58,.009,.001),float3(3.95,.52,.018),heat*heat);
c+=outer*float3(1.41,1.29,.65)+inside*float3(.41,.5,.12);
c*=.51+.77*smoothstep(.31,.64,strand);
c+=float3(3.6,1.22,.102)*(rim+vein*(.32+heat));
c+=float3(4.2,2.08,.33)*pow(saturate(1.-r),2.7)*(.48+heat);
return float4(c,fog);
"""

CROWN = PLATE + NOISE + """
float t=Clock+Seed*35.+Phase;
float2 p=UV;
float f=turb.curl(float2(4.*p.x,3.*p.y+t*2.5));
p.x+=.12*(f-.5)+.047*sin(6.*p.y+4.*t)*(1.-p.y);
float3 fire=reel.show(Plate,PlateSampler,p,t*(23.+Seed*9.));
float border=1.-smoothstep(.18,.486,abs(p.x-.5)+.08*(f-.5));
float foot=1.-smoothstep(.55,.985,p.y+.22*(f-.4)+.42*abs(p.x-.5));
float tip=smoothstep(.075,.49,p.y+.52*(f-.55)+.11*fire.r);
float mask=border*foot*tip*smoothstep(.02,.30,fire.r);
return float4(fire*float3(3.3,2.52,1.16),mask);
"""

SMOKE = NOISE + """
float2 p=UV*2.-1.;
float t=Clock+Seed*18.;
float n=turb.curl(2.6*p+float2(.32*t,t*.82)+.6*turb.curl(3.*p.yx-t*.7));
float a=(1.-smoothstep(.25,.96,length(p)+.4*(n-.5)))*saturate(n-.18);
return float4(lerp(float3(.016,.014,.015),float3(.17,.14,.114),n*n),a*.61);
"""

SCORCH = NOISE + """
float2 p=2.*UV-1.;
float n=turb.curl(4.*p);
float grain=turb.field(103.*p);
float r=length(p)+.45*(n-.5)+.14*(grain-.5);
float soot=(1.-smoothstep(.5,.905,r))*(1.-smoothstep(.87,.99,length(p)));
float3 ash=Texture2DSample(Ash,AshSampler,UV).rgb;
float debris=Texture2DSample(Clumps,ClumpsSampler,UV).r;
float cinder=soot*debris*smoothstep(.38,.79,grain)*smoothstep(.23,.63,n);
float3 dust=lerp(float3(.009,.005,.003),ash*.67,debris);
"""


def material(name, code, plate=None, decal=False):
    path = f'{DEST}/{name}'
    if assets.does_asset_exist(path):
        mat = assets.load_asset(path)
        graph.delete_all_material_expressions(mat)
    else:
        mat = tools.create_asset(name, DEST, u.Material, u.MaterialFactoryNew())

    def node(kind, x, y, **kwargs):
        expr = graph.create_material_expression(mat, getattr(u, 'MaterialExpression'+kind), x, y)
        for field, val in kwargs.items():
            expr.set_editor_property(field, val)
        return expr

    def finish(output, channel):
        if not graph.connect_material_property(output, '', channel):
            raise RuntimeError(f'{name} {channel}')

    def connect(src, dst, pin):
        if not graph.connect_material_expressions(src, '', dst, pin):
            raise RuntimeError(f'{name} {pin}')

    def texture(tex, y):
        return node('TextureObject', -1150, y, texture=tex, sampler_type=(
            u.MaterialSamplerType.SAMPLERTYPE_COLOR if tex.get_editor_property('srgb')
            else u.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR))

    def custom(text, result, y):
        pins = []
        for key in inputs:
            pin = u.CustomInput()
            pin.set_editor_property('input_name', key)
            pins.append(pin)
        shader = node('Custom', -715, y, inputs=pins, code=text, description=name, output_type=result)
        for key, source in inputs.items():
            connect(source, shader, key)
        return shader

    if name == 'M_Cinder':
        graph.set_base_material_usage(mat, u.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES, True)
        finish(node('Constant3Vector', -300, -100, constant=u.LinearColor(.043,.032,.024,1.)), prop.MP_BASE_COLOR)
        finish(node('Constant', -300, 90, r=.94), prop.MP_ROUGHNESS)
        graph.recompile_material(mat)
        save(mat)
        return
    mat.set_editor_property('blend_mode', u.BlendMode.BLEND_ADDITIVE if name == 'M_Flame' else u.BlendMode.BLEND_TRANSLUCENT)
    inputs = {}
    out = u.CustomMaterialOutputType
    if decal:
        mat.set_editor_property('material_domain', u.MaterialDomain.MD_DEFERRED_DECAL)
        inputs['UV'] = node('TextureCoordinate', -1150, -300)
        for y, pin, suffix in [(0,'Ash','A'),(290,'Clumps','O')]:
            inputs[pin] = texture(assets.load_asset('/Game/Megascans/Atlases/Ash/T_Ash_'+suffix), y)
        inputs['Heat'] = node('ScalarParameter', -1150, 590, parameter_name='Heat', default_value=1.)
        finish(custom(code+'return dust;', out.CMOT_FLOAT3, -400), prop.MP_BASE_COLOR)
        finish(custom(code+'return soot*.96;', out.CMOT_FLOAT1, -80), prop.MP_OPACITY)
        finish(custom(code+'return float3(5.,.52,.035)*Heat*cinder;', out.CMOT_FLOAT3, 240), prop.MP_EMISSIVE_COLOR)
        finish(node('Constant', -315, 400, r=.93), prop.MP_ROUGHNESS)
    else:
        mat.set_editor_property('shading_model', u.MaterialShadingModel.MSM_UNLIT)
        graph.set_base_material_usage(mat, u.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES, True)
        inputs['Clock'] = node('Time', -1150, -390)
        if name == 'M_Heart':
            inputs['Surface'] = node('PixelNormalWS', -1150, -175)
            inputs['Sight'] = node('CameraVectorWS', -1150, 25)
        else:
            mat.set_editor_property('two_sided', True)
            inputs['UV'] = node('TextureCoordinate', -1150, -175)
            inputs['Seed'] = node('PerInstanceRandom', -1150, 25)
        if plate:
            inputs['Plate'] = texture(plate, 260)
        if name == 'M_Flame':
            inputs['Phase'] = node('ScalarParameter', -1150, 570, parameter_name='Phase', default_value=0.)
        shader = custom(code, out.CMOT_FLOAT4, -100)
        rgb = node('ComponentMask', -345, -120, r=True, g=True, b=True, a=False)
        alpha = node('ComponentMask', -345, 80, r=False, g=False, b=False, a=True)
        connect(shader, rgb, '')
        connect(shader, alpha, '')
        finish(rgb, prop.MP_EMISSIVE_COLOR)
        finish(alpha, prop.MP_OPACITY)
    graph.recompile_material(mat)
    save(mat)
    u.log('FIRE material '+name)


def build():
    for file in sorted((SOURCE/'Audio').glob('*.wav')):
        wave = import_source(file)
        u.log(f'FIRE sound {wave.get_name()} loop={wave.get_editor_property("looping")}')
    core, crown = [import_source(SOURCE/(name+'.png')) for name in ['T_Bonfire', 'T_Flare']]
    for plate in (core, crown):
        u.log(f'FIRE {plate.get_name()} {plate.blueprint_get_size_x()}x{plate.blueprint_get_size_y()}')
    material('M_Heart', CORE, core)
    material('M_Flame', CROWN, crown)
    material('M_Smoke', SMOKE)
    material('M_Ash', SCORCH, decal=True)
    material('M_Cinder', '')
    u.log('FIRE import complete')


if __name__ == '__main__':
    build()
