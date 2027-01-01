"""Build the player's additive longsword heat layer without touching the steel or blood film."""

import unreal as u


DEST = '/Game/Dale/Fire'
NAME = 'M_Embersteel'
GRAPH = u.MaterialEditingLibrary
ASSETS = u.EditorAssetLibrary

# SM_Longsword's local Y spans the flats, Z starts at the crossguard.
# Keep the same taper as the wet film in BladeFilm.cpp.
STEEL = """
float z = clamp(BladeCM.z, 0., 107.);
float w = 3.46 - .43*saturate(z/12.) - .28*saturate((z-12.)/14.)
    - .47*saturate((z-26.)/35.) - .23*saturate((z-61.)/15.)
    - .39*saturate((z-76.)/14.) - .57*saturate((z-90.)/9.)
    - .72*saturate((z-99.)/6.) - .37*saturate((z-105.)/2.);
float edge = saturate(abs(BladeCM.y)/max(.07,w));
float heel = smoothstep(1.4, 6.8, z);
float tip = smoothstep(100.,106.9,z);

// Embedded scales cool before the metal around them. Register them to
// the original hammer marks in UV0, even as the weapon turns.
float2 p = float2(BladeCM.y, z*.47);
float flecks = sin(4.3*p.x + 2.17*p.y) * cos(5.2*p.y - 2.65*p.x);
float flakes = smoothstep(.60,.83, Rough + .17*flecks + .12*sin(p.y*2.4 + p.x*.75));
float oxide = flakes * (.22 + .35*(1.-Heat)) * (1.-smoothstep(.85,1.,edge));

// The hotter edge races a few centimetres ahead of the fuller.
float wave = Front*124. - z + 5.*edge + 1.7*flecks;
float covered = smoothstep(0.,15.,wave) * heel;
float shimmer = .046*sin(z*.48 - Clock*5.8 + BladeCM.y*.9)
              + .027*sin(z*1.16 + Clock*8.7 + flecks);
float temper = .32 + .29*smoothstep(.16,.76,edge) + .38*smoothstep(.65,.99,edge);
float t = saturate(Heat * covered * (lerp(temper,.98,tip) + shimmer - oxide));
float3 red = float3(.35,.009,.001) * smoothstep(.035,.50,t);
float3 orange = float3(1.46,.29,.009) * smoothstep(.36,.85,t);
float3 straw = float3(1.8,1.32,.32) * smoothstep(.79,.985,t);
return (red + orange + straw) * (1. - .4*flakes);
"""


def build():
    path = f'{DEST}/{NAME}'
    if ASSETS.does_asset_exist(path):
        mat = ASSETS.load_asset(path)
        GRAPH.delete_all_material_expressions(mat)
    else:
        tools = u.AssetToolsHelpers.get_asset_tools()
        mat = tools.create_asset(NAME, DEST, u.Material, u.MaterialFactoryNew())
    mat.set_editor_property('shading_model', u.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property('blend_mode', u.BlendMode.BLEND_ADDITIVE)

    def node(kind, x, y, **props):
        expr = GRAPH.create_material_expression(mat, getattr(u, 'MaterialExpression' + kind), x, y)
        for key, value in props.items():
            expr.set_editor_property(key, value)
        return expr

    roughness = ASSETS.load_asset('/Game/Dale/Knight/Steel_Roughness')
    sampler = ('SAMPLERTYPE_VIRTUAL_MASKS' if roughness.get_editor_property('virtual_texture_streaming')
               else 'SAMPLERTYPE_MASKS')
    inputs = {
        'BladeCM': node('LocalPosition', -940, -480),
        'Clock': node('Time', -940, -320),
        'Heat': node('ScalarParameter', -940, -170, parameter_name='Heat', default_value=1.),
        'Front': node('ScalarParameter', -940, 20, parameter_name='Front', default_value=1.),
        'Rough': node('TextureSample', -940, 210, texture=roughness,
                      sampler_type=getattr(u.MaterialSamplerType, sampler)),
    }
    pins = []
    for name in inputs:
        pin = u.CustomInput()
        pin.set_editor_property('input_name', name)
        pins.append(pin)
    glow = node('Custom', -490, -220, inputs=pins, code=STEEL,
                description='Tempering from heel to tip', output_type=u.CustomMaterialOutputType.CMOT_FLOAT3)
    for name, source in inputs.items():
        if not GRAPH.connect_material_expressions(source, 'R' if name == 'Rough' else '', glow, name):
            raise RuntimeError(f'Embersteel missing {name}')
    for source, prop in [(glow, u.MaterialProperty.MP_EMISSIVE_COLOR),
                         (node('Constant', -290, 245, r=1.), u.MaterialProperty.MP_OPACITY)]:
        if not GRAPH.connect_material_property(source, '', prop):
            raise RuntimeError(f'Embersteel connection failed for {prop}')
    GRAPH.recompile_material(mat)
    if not ASSETS.save_loaded_asset(mat, False):
        raise RuntimeError(f'Unable to save {path}')
    u.log(f'EMBERSTEEL saved {path}')


if __name__ == '__main__':
    build()
