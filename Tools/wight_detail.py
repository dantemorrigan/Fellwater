"""Blend Real-ESRGAN detail into the existing UE source mips without remapping any slots."""
from pathlib import Path
import unreal as u

work = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Saved/WightDetail'
for name in ('Patina','Sinew'):
    path = '/Game/Dale/Wight/'+name+'4K'
    tex = u.EditorAssetLibrary.load_asset(path)
    if not u.DaleEditing.upscale_surface(tex,4096,8192,'',str(work/(name+'.png'))):
        raise RuntimeError('Surface upgrade failed for '+name)
    if not u.EditorAssetLibrary.save_loaded_asset(tex, False):
        raise RuntimeError('Save failed for '+name)
    u.log('WIGHT DETAIL saved '+path+' at 8192 x 8192')
    u.SystemLibrary.collect_garbage()
