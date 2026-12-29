"""Apply the playtest art changes in a fresh Unreal Editor session."""
import sys
from pathlib import Path

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))

import unreal as u
import dale
import hearth_veil
import night_sky
import playtest_lighting
import playtest_sedan
import playtest_terrain


def apply():
    prefix = '-FellRefit='
    choices = [v[len(prefix):] for v in u.SystemLibrary.get_command_line().split() if v.startswith(prefix)]
    if len(choices) != 1:
        raise RuntimeError('Specify -FellRefit=all or a comma-separated list of steps')
    steps = choices[0].split(',')
    maps = {path.rsplit('/', 1)[1]: path for path in playtest_terrain.MAPS}
    if steps == ['all']:
        steps = ['Sedan', 'Sky', *maps]
    for step in steps:
        u.log('REFIT begin ' + step)
        if step == 'Sedan':
            playtest_sedan.apply()
        elif step == 'Sky':
            night_sky.install()
            hearth_veil.shroud()
        else:
            lighting_only = step.endswith('Light')
            path = maps[step.removesuffix('Light')]
            if not dale.editor.get_editor_world().get_path_name().startswith(path + '.'):
                if not dale.levels.load_level(path):
                    raise RuntimeError('Could not open ' + path)
            playtest_lighting.apply_current()
            if not lighting_only:
                playtest_terrain.apply_current()
            dale.save()
        u.log('REFIT saved ' + step)
        u.SystemLibrary.collect_garbage()
    u.log('REFIT complete')


if __name__ == '__main__':
    apply()
