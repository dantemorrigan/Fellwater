"""Build the transient hot cut projected onto an opponent's armour."""

import unreal as u


FOLDER = '/Game/Dale/Fire'
NAME = 'M_HotGouge'

# U runs along the cut. The small patches of scale are fixed to the wound,
# with just the glow pulsing and retreating to the deepest part of the groove.
HOT_CUT = """
float2 p = CutUV*2. - 1.;
float x = p.x;
float k = abs(x);
float y = p.y + .042*sin(9.*x) + .017*sin(39.*x+.4);
float scar = saturate(1.-x*x);
float h = abs(y) / (.13+.87*scar);
float n = sin(18.*x+13.*y+.63*sin(24.*y)) * cos(17.*y-9.*x);
float grains = sin(71.*x + 31.*y) * cos(83.*y + 41.*x + n);
float chips = saturate(.48+.29*n+.39*grains);
float r = length(float2(x,1.23*y)) + .13*n + .05*grains;
float taper = 1.-smoothstep(.66,.975,k);
float band = taper*(1.-smoothstep(.05,.66,h+.11*n));
float core = taper*(1.-smoothstep(.018,.17,h+.034*grains));
float halo = (1.-smoothstep(.17,.91,r)) * (1.-smoothstep(.87,.99,length(p)));
float cracks = smoothstep(.64,.85,chips) * halo;
float pulse = .96+.04*sin(11.*Clock + 14.*x + 5.*n);
float t = saturate((.37*halo+.29*band+.49*core+.33*cracks-.12*chips)*Heat*pulse);
float3 iron = float3(1.37,.043,.002)*smoothstep(.015,.54,t);
float3 copper = float3(2.73,.64,.016)*smoothstep(.37,.82,t);
float3 molten = float3(2.91,2.21,.46)*smoothstep(.77,1.,t);
float coverage = saturate(.22*halo+.35*band+.58*core+.36*cracks);
return float4(iron+copper+molten, coverage * smoothstep(0.,.25,Heat));
"""


def build():
    graph = u.MaterialEditingLibrary
    assets = u.EditorAssetLibrary
    path = f'{FOLDER}/{NAME}'
    if assets.does_asset_exist(path):
        mat = assets.load_asset(path)
        graph.delete_all_material_expressions(mat)
    else:
        mat = u.AssetToolsHelpers.get_asset_tools().create_asset(NAME, FOLDER, u.Material, u.MaterialFactoryNew())
    mat.set_editor_property('blend_mode', u.BlendMode.BLEND_TRANSLUCENT)
    mat.set_editor_property('material_domain', u.MaterialDomain.MD_DEFERRED_DECAL)

    def node(kind, x, y, **props):
        expr = graph.create_material_expression(mat, getattr(u, 'MaterialExpression' + kind), x, y)
        for name, value in props.items():
            expr.set_editor_property(name, value)
        return expr

    inputs = {
        'CutUV': node('TextureCoordinate', -940, -210),
        'Heat': node('ScalarParameter', -940, -25, parameter_name='Heat', default_value=1.),
        'Clock': node('Time', -940, 163),
    }
    pins = []
    for name in inputs:
        pin = u.CustomInput()
        pin.set_editor_property('input_name', name)
        pins.append(pin)
    cut = node('Custom', -625, -130, inputs=pins, code=HOT_CUT, description='Hot steel groove',
               output_type=u.CustomMaterialOutputType.CMOT_FLOAT4)
    for name, source in inputs.items():
        if not graph.connect_material_expressions(source, '', cut, name):
            raise RuntimeError(f'Hot gouge missing {name}')
    color = node('ComponentMask', -286, -70, r=True, g=True, b=True, a=False)
    mask = node('ComponentMask', -286, 125, r=False, g=False, b=False, a=True)
    for channel in [color, mask]:
        if not graph.connect_material_expressions(cut, '', channel, ''):
            raise RuntimeError('Hot gouge missing output')
    soot = node('Constant3Vector', -286, -309, constant=u.LinearColor(.021, .006, .002, 1.))
    scale = node('Constant', -286, -182, r=.56)
    prop = u.MaterialProperty
    for source, output in [(color, prop.MP_EMISSIVE_COLOR), (mask, prop.MP_OPACITY),
                           (soot, prop.MP_BASE_COLOR), (scale, prop.MP_ROUGHNESS)]:
        if not graph.connect_material_property(source, '', output):
            raise RuntimeError(f'Hot gouge failed for {output}')
    graph.recompile_material(mat)
    if not assets.save_loaded_asset(mat, False):
        raise RuntimeError(f'Unable to save {path}')
    u.log(f'HOT GOUGE saved {path}')


if __name__ == '__main__':
    build()
