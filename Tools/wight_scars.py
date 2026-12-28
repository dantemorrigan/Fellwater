"""Prepare CPU-readable combat geometry and an editable steel gouge decal."""
import unreal as u


def build_scars():
    folder = '/Game/Dale/Wight'
    assets = u.EditorAssetLibrary
    mesh = assets.load_asset(folder + '/SK_Wight')
    u.SkeletalMeshEditorSubsystem.set_allow_cpu_access(mesh, True)
    if not assets.save_loaded_asset(mesh, False):
        raise RuntimeError('Cannot save SK_Wight CPU access')
    for name, kind in [('M_SwordGouge', 'steel'), ('M_BarkCut', 'wood'),
                       ('M_StoneCut', 'stone'), ('M_SoilCut', 'soil')]:
        cut_material(folder, name, kind)


def cut_material(folder, name, kind):
    assets = u.EditorAssetLibrary
    if assets.does_asset_exist(folder + '/' + name):
        return
    graph = u.MaterialEditingLibrary
    mat = u.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, u.Material, u.MaterialFactoryNew())
    mat.set_editor_property('blend_mode', u.BlendMode.BLEND_TRANSLUCENT)
    mat.set_editor_property('material_domain', u.MaterialDomain.MD_DEFERRED_DECAL)

    def connect(expr, channel):
        if not graph.connect_material_property(expr, '', channel):
            raise RuntimeError(f'Gouge decal channel {channel}')

    uv = graph.create_material_expression(mat, u.MaterialExpressionTextureCoordinate, -920, 70)
    # The scraped lip is brighter and smoother than the compressed, dark centre.
    code = """
float2 p = 2.0*CutUV - 1.0;
float k = abs(p.x);
float y = p.y + .06*sin(13*p.x) + .022*sin(79*p.x+.4);
float w = saturate(1-k*k) * (.32 + .07*sin(22*p.x) + .025*sin(94*p.x));
float lip = 1-smoothstep(.018,.09,abs(y-.62*w));
float chip = 1-smoothstep(.01,.12,abs(y+.7*w));
float mask = (1-smoothstep(w,w+.075,abs(y)))*(1-smoothstep(.69,.99,k));
float dent = exp(-7*(p.x*p.x*4 + y*y));
"""
    # Exposed fibres follow the cut. Stone breaks up at both rims, soil
    # has a dark furrow and a raised, dry lip.
    color, roughness = {
        'steel': ('float3(.011,.006,.004) + float3(.77,.7,.58)*(lip+.44*chip)', '.6-.43*lip-.28*chip'),
        'wood': ('float3(.031,.009,.003)+float3(.68,.36,.131)*saturate(.24+.57*lip+.29*chip+.19*fibre)', '.72'),
        'stone': ('float3(.027,.023,.017)+float3(.56,.51,.38)*saturate(.46*lip+.29*chip+.17*fibre)', '.79'),
        'soil': ('float3(.03,.011,.006)+float3(.17,.091,.034)*saturate(.61*chip+.23*lip+.15*fibre)', '.85')
    }[kind]
    if kind != 'steel':
        code += """
float fibre = sin(p.y*61+sin(12*p.x)+sin(36*p.x)*.37)+.38*cos(197*p.y+9*p.x);
mask *= .94+.21*fibre;
mask += saturate(.45-abs(y-.9*w)*5)*saturate(fibre)*saturate(1-k*k);
"""
    for index, (channel, expression, result) in enumerate([
        (u.MaterialProperty.MP_BASE_COLOR,
         color, u.CustomMaterialOutputType.CMOT_FLOAT3),
        (u.MaterialProperty.MP_ROUGHNESS, roughness, u.CustomMaterialOutputType.CMOT_FLOAT1),
        (u.MaterialProperty.MP_OPACITY, 'saturate(.98*mask+.45*dent)', u.CustomMaterialOutputType.CMOT_FLOAT1),
    ]):
        pin = u.CustomInput()
        pin.set_editor_property('input_name', 'CutUV')
        expr = graph.create_material_expression(mat, u.MaterialExpressionCustom, -510, 220*index-200)
        expr.set_editor_property('inputs', [pin])
        expr.set_editor_property('code', code + 'return ' + expression + ';')
        expr.set_editor_property('output_type', result)
        if not graph.connect_material_expressions(uv, '', expr, 'CutUV'):
            raise RuntimeError('Gouge UV')
        connect(expr, channel)
    graph.recompile_material(mat)
    if not assets.save_loaded_asset(mat, False):
        raise RuntimeError('Cannot save '+name)
    u.log('WIGHT created '+name)


if __name__ == '__main__':
    build_scars()
