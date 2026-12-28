"""Build the three player-only finishes. Leave the forge materials unchanged."""
import unreal as u

assets = u.EditorAssetLibrary
graph = u.MaterialEditingLibrary
folder = '/Game/Dale/Knight/'
P = u.MaterialProperty


def finish(part, mat=None):
    path = folder + 'M_Blade' + part
    if mat is None:
        if assets.does_asset_exist(path):
            return
        source = assets.load_asset(folder + 'M_' + part)
        mat = assets.duplicate_asset(source.get_path_name(), path)

    def node(kind, x, y, **fields):
        expr = graph.create_material_expression(mat, getattr(u, 'MaterialExpression' + kind), x, y)
        for key, value in fields.items():
            expr.set_editor_property(key, value)
        return expr

    def wire(source, output, dest, pin):
        if not graph.connect_material_expressions(source, output, dest, pin):
            raise RuntimeError(f'{part} could not connect {pin}')

    # Both flats share the same 8 x 128 cm transfer through
    # the wound. Clamp to the empty border beyond the guard and crosspiece.
    pos = node('LocalPosition', -1590, 850)
    pin = u.CustomInput()
    pin.set_editor_property('input_name', 'BladeCM')
    uv = node('Custom', -1250, 850, inputs=[pin], description='Blade film coordinates',
              output_type=u.CustomMaterialOutputType.CMOT_FLOAT2,
              code='return clamp(float2(.5+BladeCM.y/8,BladeCM.z/128),float2(.016,.001),float2(.984,.999));')
    wire(pos, '', uv, 'BladeCM')
    film = node('TextureSampleParameter2D', -970, 850, parameter_name='BloodFilm',
                texture=assets.load_asset(folder + 'Steel_BaseColor'))
    wire(uv, '', film, 'Coordinates')
    weight = node('Multiply', -540, 870)
    wire(film, 'R', weight, 'A')
    wire(node('ScalarParameter', -900, 1190, parameter_name='FilmStrength', default_value=0.), '', weight, 'B')
    blood = node('LinearInterpolate', -360, 500)
    for key, rgb in [('A', (.22, .004, .006)), ('B', (.064, .0007, .0016))]:
        wire(node('Constant3Vector', -760, 380 if key == 'A' else 580,
                  constant=u.LinearColor(*rgb, 1.)), '', blood, key)
    wire(film, 'G', blood, 'Alpha')
    for i, (prop, value) in enumerate([(P.MP_BASE_COLOR, None), (P.MP_METALLIC, 0.), (P.MP_ROUGHNESS, .155)]):
        original = graph.get_material_property_input_node(mat, prop)
        if not original:
            raise RuntimeError(f'{part} missing {prop}')
        mix = node('LinearInterpolate', 70, i*210, const_b=value or 0.)
        wire(original, graph.get_material_property_input_node_output_name(mat, prop), mix, 'A')
        if value is None:
            wire(blood, '', mix, 'B')
        wire(weight, '', mix, 'Alpha')
        if not graph.connect_material_property(mix, '', prop):
            raise RuntimeError(str(prop))
    graph.layout_material_expressions(mat)
    graph.recompile_material(mat)
    if not assets.save_loaded_asset(mat, False):
        raise RuntimeError(path)
    u.log('BLADE FILM saved ' + path)
    return mat


if __name__ == '__main__':
    for label in ('Steel', 'Edge', 'Fuller'):
        finish(label)
