"""Refresh the two saved night materials without rebuilding either map."""
import sys
from pathlib import Path

sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).resolve().parent))

import unreal as u
import moonfall_materials
from hearth import starlight


def install():
    chapel=moonfall_materials.sky()
    village=starlight(refresh=True)
    u.log(f'NIGHT SKY SAVED {chapel.get_path_name()} and {village.get_path_name()}')


if __name__=='__main__':
    install()
