"""Editor commandlet. Export model inputs with -ExportSurfaces or apply the prepared maps."""
import csv
from pathlib import Path
import shutil

import unreal as u

root = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
stage = root / "Saved/Definition"
backup = root / "Saved/OriginalSurfaces"
assets = u.EditorAssetLibrary


def export_source(texture, output):
    if output.exists():
        return
    output.parent.mkdir(exist_ok=True, parents=True)
    task = u.AssetExportTask()
    task.object = texture
    task.exporter = u.TextureExporterPNG()
    task.automated = True
    task.prompt = False
    task.filename = str(output)
    if not u.Exporter.run_asset_export_task(task):
        raise RuntimeError(output)


def update(row, export):
    package = row['package']
    name = package.rsplit('/', 1)[1]
    target = int(row['target'])
    original = int(row['original'])
    neural = row['enhance'] == '1'
    scan = stage / 'Tree' / row['scan'] if row['scan'] else None
    detail = stage / 'Neural' / (name + '.png') if neural else None
    if export and (not neural or scan or '/Knight/' in package):
        return
    meta = assets.find_asset_data(package)
    size = str(meta.get_tag_value('Dimensions')).replace(' ', '')
    # Several stone textures shipped with a runtime cap below their source resolution.
    stone = package.startswith('/Game/Megascans/3D_Assets/') or name.startswith('T_StoneyGround_')
    resized = size == f'{target}x{target}'
    if resized and (export or not stone):
        return
    if not resized and size != f'{original}x{original}':
        raise RuntimeError(f'Unexpected dimensions on {package}: {size}')
    texture = assets.load_asset(package)
    if resized and not texture.get_editor_property('max_texture_size'):
        return
    if export:
        export_source(texture, stage / 'Input' / (name + '.png'))
        return
    for file in (scan, detail):
        if not resized and file and not file.is_file():
            raise FileNotFoundError(file)
    file = Path(package.removeprefix('/Game/')).with_suffix('.uasset')
    saved = backup / file
    if not saved.exists():
        saved.parent.mkdir(exist_ok=True, parents=True)
        shutil.copy2(root / 'Content' / file, saved)
    if not resized and not u.DaleEditing.upscale_surface(texture, original, target, str(scan or ''), str(detail or '')):
        raise RuntimeError(f'Could not resize {package}')
    if stone and texture.get_editor_property('max_texture_size'):
        texture.set_editor_property('max_texture_size', 0)
    if not assets.save_loaded_asset(texture, False):
        raise RuntimeError(f'Could not save {package}')
    u.log(f'SURFACE {name} {size} -> {target}x{target}')


def run():
    cmd = u.SystemLibrary.get_command_line()
    export = '-ExportSurfaces' in cmd
    if not export and '-ApplySurfaces' not in cmd:
        raise RuntimeError('Choose -ExportSurfaces or -ApplySurfaces')
    with (root / 'Tools/surfaces.csv').open(encoding='utf-8-sig') as manifest:
        for row in csv.DictReader(manifest):
            update(row, export)
            u.SystemLibrary.collect_garbage()
    u.log('SURFACE finished')


if __name__ == '__main__':
    run()
