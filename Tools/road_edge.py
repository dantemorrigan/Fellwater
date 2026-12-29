"""Dress the outer edge of Green Forest's highway in the Unreal editor."""
from collections import defaultdict
from math import atan, cos, degrees, radians, sin
from random import Random

import dale
from forest_road import CENTER, section
from topography import curve


FOLDER = 'Highway/Verge'
# Station, offset (negative is driver right), size, cut-face azimuth.
STUMPS = [
    (-1326, -5.48, .84, 122), (-1209, 5.83, 1.04, -16),
    (-1058, -5.12, .73, 36), (-1046, -6.25, .92, 163),
    (-875, 5.43, .82, 77), (-791, -5.76, 1.07, -113),
    (-588, -5.29, .78, 87), (-463, 6.1, .88, -67),
    (-326, -5.7, .92, -151), (-221, 5.37, .79, 118),
    (-169, -5.34, .84, 26),
]


def place():
    if dale.editor.get_editor_world().get_path_name().split('.')[0] != '/Game/Blackwater/GreenForest':
        raise RuntimeError('Open GreenForest before dressing the highway')
    if any(str(actor.get_folder_path()) == FOLDER for actor in dale.actors.get_all_level_actors()):
        return
    rng = Random(38013)
    rand = rng.uniform
    wood, grit, litter = (defaultdict(list) for _ in range(3))
    gravel = [dale.scan(f'MossyStonesPack_{i:02}') for i in range(4)]
    twigs = [f'/Game/Megascans/3D_Plants/DeadBranches/SM_DeadBranches_{i:02}' for i in range(3)]
    leaf = '/Game/Dale/Wildlife/SM_BirchLeaf'

    def lay(batch, mesh, station, offset, yaw, size, sink, thickness=1.):
        if abs(station) < 132 or abs(offset) < 3.9:
            return
        x, y, z = section(station, offset)
        # Sample the slopes in the object's axes, including the road's lateral
        # sweep through the bends. Survey stations increase towards world -Y.
        def height(dx, dy):
            at = station-dy
            return section(at, curve(CENTER, at)-x-dx)[2]
        a, b = .16*cos(radians(yaw)), .16*sin(radians(yaw))
        pitch = degrees(atan((height(a, b)-height(-a, -b))/.32))
        roll = degrees(atan((height(b, -a)-height(-b, a))/.32))
        batch[mesh].append(dale.transform(x, y, z-sink, yaw, size, size, size*thickness, pitch, roll))

    for station, offset, scale, yaw in STUMPS:
        lay(wood, dale.scan('BrokenPineStump'), station, offset, yaw, scale, .095*scale)
        lay(wood, dale.scan('Branch_02'), station+.87, offset*.98, yaw-43, scale*.39, .015)

    # Leave stretches of clean shoulder between runs of washed-out gravel.
    # Stones collect at the ditch, fine chips at the crumbling asphalt edge.
    for side in (-1, 1):
        station = -1358.
        while station < -136.:
            station += rand(8., 24.) if side < 0 else rand(13., 33.)
            bank = rand(4.14, 4.92)
            spread = rand(.4, 1.65)
            for _ in range(rng.randint(7, 19)):
                k = rand(.095, .37)
                lay(grit, rng.choice(gravel), rng.gauss(station, spread), side*rng.gauss(bank, .23),
                    rand(-180, 180), k, .021*k, rand(.54, .92))
            if rng.random() < .56:
                for _ in range(rng.randint(1, 4)):
                    k = rand(.085, .24)
                    lay(wood, dale.scan('HovsBeachRock'), rng.gauss(station, .57),
                        side*rand(4.62, 5.9), rand(-180, 180), k, .056*k, rand(.52, .87))

        # Windrows gather in the lee of each cut, with fewer leaves over
        # the exposed rises. Keep the flow oblique to the wheel tracks.
        for start, end in [(-1345, -1196), (-1108, -978), (-890, -759),
                           (-642, -474), (-405, -310), (-242, -143)]:
            for _ in range(rng.randint(4, 8)):
                center, edge = rand(start, end), rand(4.19, 5.18)
                for _ in range(rng.randint(9, 27)):
                    along = rng.gauss(0, .78)
                    d = side*(edge + .13*along + rng.gauss(0, .18))
                    lay(litter, leaf, center+along, d, rand(-180, 180), rand(.63, 1.24), -.008)
                for _ in range(rng.randint(1, 3)):
                    lay(litter, rng.choice(twigs), rng.gauss(center, .86), side*rand(4.32, 5.39),
                        rand(-180, 180), rand(.49, 1.08), .007)

    dale.groups(FOLDER, wood, 6200, True)
    dale.groups(FOLDER, grit, 3100, False)
    dale.groups(FOLDER, litter, 2500, False)
