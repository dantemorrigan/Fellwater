"""Refresh the existing sedan material without touching the map or driver."""
from pathlib import Path
import sys
import unreal as u

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
from dale import ROOT, assets
from green_forest import upholstery


def import_texture(path, compression, srgb=False):
    destination = '/Game/Dale/Coachwork'
    target = destination + '/' + path.stem
    if assets.does_asset_exist(target):
        return u.load_asset(target)
    if not path.is_file():
        raise FileNotFoundError(f'{path}. Run node ArtSource/Drive/Finish/prepare.cjs first.')
    task = u.AssetImportTask()
    task.filename = str(path)
    task.destination_path = destination
    task.automated = True
    u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    tex = next(t for t in task.get_objects() if isinstance(t, u.Texture2D))
    tex.set_editor_properties(dict(compression_settings=compression, srgb=srgb,
                                   virtual_texture_streaming=False))
    if not assets.save_loaded_asset(tex, False):
        raise RuntimeError(target)
    u.log(f'SEDAN {tex.get_path_name()} {tex.blueprint_get_size_x()} x {tex.blueprint_get_size_y()}')
    return tex


def apply():
    source = ROOT / 'ArtSource/Drive/Finish'
    work = ROOT / 'Saved/Work'
    mode = u.TextureCompressionSettings
    import_texture(work / 'T_CoachFinish.png', mode.TC_MASKS)
    import_texture(work / 'T_SeatEmboss.png', mode.TC_GRAYSCALE)
    import_texture(source / 'brown_leather_nor_dx_2k.jpg', mode.TC_NORMALMAP)
    import_texture(source / 'american_walnut_veneer_diff_2k.jpg', mode.TC_DEFAULT, True)
    upholstery()
    u.log('SEDAN coachwork, veneer and upholstery saved')


if __name__ == '__main__':
    apply()
