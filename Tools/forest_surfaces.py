"""Update the Green Forest wearing course and bootprints without saving a level."""
from pathlib import Path
import sys

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import bootprint
import green_forest


def build():
    green_forest.load_ground('SM_GreenHighway', green_forest.highway())
    bootprint.build()


if __name__ == '__main__':
    build()
