"""Build missing FX. Pass -RefreshBlood to update just the two blood shaders."""
from pathlib import Path
import runpy

import unreal as u


DEST = '/Game/Dale/Wight'


def transfer_mask():
    root = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
    knight = runpy.run_path(str(root / 'Tools/knight.py'))
    texture = knight['texture']
    texture.__globals__['DEST'] = DEST
    mask = texture(root / 'ArtSource/Wight/BloodTransfer4K.png', 'MASKS')
    if mask.blueprint_get_size_x() != 4096 or mask.blueprint_get_size_y() != 4096:
        raise RuntimeError('Run Tools/PrepareBlood.ps1 before importing the blood mask')
    return mask


def build_fx():
    assets, graph = u.EditorAssetLibrary, u.MaterialEditingLibrary
    prop = u.MaterialProperty
    refresh = '-RefreshBlood' in u.SystemLibrary.get_command_line()
    for name in ('M_WetBlood', 'M_HotFleck', 'M_PooledBlood'):
        if refresh and name == 'M_HotFleck':
            continue
        path = DEST + '/' + name
        if assets.does_asset_exist(path):
            if not refresh:
                continue
            mat = assets.load_asset(path)
            graph.delete_all_material_expressions(mat)
        else:
            mat = u.AssetToolsHelpers.get_asset_tools().create_asset(name, DEST, u.Material, u.MaterialFactoryNew())

        def node(kind, x, y, **fields):
            expr = graph.create_material_expression(mat, getattr(u, 'MaterialExpression'+kind), x, y)
            for key, value in fields.items():
                expr.set_editor_property(key, value)
            return expr

        def finish(expr, channel):
            if not graph.connect_material_property(expr, '', channel):
                raise RuntimeError(f'Could not set {channel} on {name}')

        def tint(label, x, y, rgb):
            return node('VectorParameter', x, y, parameter_name=label, default_value=u.LinearColor(*rgb, 1))

        if name == 'M_PooledBlood':
            mat.set_editor_property('material_domain', u.MaterialDomain.MD_DEFERRED_DECAL)
            mat.set_editor_property('blend_mode', u.BlendMode.BLEND_TRANSLUCENT)
            tex = transfer_mask()
            sampler = 'VIRTUAL_MASKS' if tex.get_editor_property('virtual_texture_streaming') else 'MASKS'
            mask = node('TextureSample', -930, 90, texture=tex,
                        sampler_type=getattr(u.MaterialSamplerType, 'SAMPLERTYPE_' + sampler))
            # Thin edges reveal the receiving surface. Deep pools absorb more light.
            color = node('LinearInterpolate', -400, -290)
            for pin, label, rgb, y in [('A', 'Thin film', (.185, .007, .003), -490),
                                       ('B', 'Pool', (.044, .0008, .0014), -260)]:
                if not graph.connect_material_expressions(tint(label, -850, y, rgb), '', color, pin):
                    raise RuntimeError(label)
            wetness = node('LinearInterpolate', -400, -60, const_a=.47, const_b=.21)
            coverage = node('Multiply', -400, 150, const_b=.94)
            for expr, pin in [(color, 'Alpha'), (wetness, 'Alpha'), (coverage, 'A')]:
                if not graph.connect_material_expressions(mask, 'R', expr, pin):
                    raise RuntimeError('Blood thickness')
            finish(color, prop.MP_BASE_COLOR)
            finish(wetness, prop.MP_ROUGHNESS)
            finish(coverage, prop.MP_OPACITY)
        else:
            graph.set_base_material_usage(mat, u.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES, True)
            hot = name == 'M_HotFleck'
            if hot:
                mat.set_editor_property('shading_model', u.MaterialShadingModel.MSM_UNLIT)
            else:
                finish(node('Constant', -340, 330, r=.27), prop.MP_ROUGHNESS)
                finish(node('Constant', -340, 190, r=.28), prop.MP_SPECULAR)
            dark = tint('Low', -760, -395, (6., .65, .06) if hot else (.047, .0009, .0012))
            bright = tint('High', -760, -185, (32., 14., 3.) if hot else (.184, .004, .0028))
            variation = node('PerInstanceRandom', -760, 35)
            color = node('LinearInterpolate', -345, -160)
            for source, pin in [(dark, 'A'), (bright, 'B'), (variation, 'Alpha')]:
                if not graph.connect_material_expressions(source, '', color, pin):
                    raise RuntimeError(f'Could not connect {name} colour')
            finish(color, prop.MP_EMISSIVE_COLOR if hot else prop.MP_BASE_COLOR)
        graph.recompile_material(mat)
        if not assets.save_loaded_asset(mat, False):
            raise RuntimeError(f'Could not save {name}')
        u.log(f'WIGHT created {name}')


if __name__ == '__main__':
    build_fx()
