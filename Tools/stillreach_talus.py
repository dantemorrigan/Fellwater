"""Seat split ledges and talus on the saved Stillreach meshes in UE."""
from collections import defaultdict
from math import atan2, degrees, dist, hypot
from random import Random

import unreal as u

from dale import actors, editor, scan, spawn, transform, xyz
from stillreach_survey import height
from stillreach_materials import basalt

FOLDER = 'Basin/Talus'

# Across the windward faces, in metres (Y, Z). Follow the broken beds
# into the outer shoulders and the broken seams below the horn tips.
LEDGES = [
    (31, [(-184,751),(-208,716),(-214,654)]),
    (45, [(-288,594),(-251,577),(-227,573),(-189,527)]),
    (28, [(-201,486),(-190,437),(-174,391)]),
    (64, [(-171,368),(-243,342),(-272,308),(-363,292)]),
    (38, [(174,735),(205,684),(216,661)]),
    (35, [(160,606),(192,569),(224,557)]),
    (52, [(176,514),(255,473),(288,422)]),
    (35, [(128,370),(157,355),(176,318)]),
    (57, [(209,342),(288,303),(318,278)]),
    (48, [(-147,185),(-204,211),(-259,196),(-333,166)]),
    (71, [(-183,86),(-262,122),(-329,113),(-408,65),(-452,48)]),
    (34, [(-345,29),(-384,8),(-457,3),(-507,-32)]),
    (79, [(-120,-76),(-198,-29),(-313,-18),(-391,-53)]),
    (57, [(-399,-97),(-467,-113),(-553,-144),(-659,-167)]),
    (89, [(-138,-201),(-251,-143),(-354,-157),(-451,-194),(-530,-207)]),
    (42, [(-561,-215),(-632,-219),(-746,-260)]),
    (53, [(185,230),(244,202),(309,194),(363,139)]),
    (62, [(124,102),(209,138),(292,113),(346,93)]),
    (44, [(309,62),(360,41),(433,36),(504,-4)]),
    (87, [(169,-27),(251,3),(352,-10),(454,-75),(570,-114)]),
    (39, [(138,-108),(200,-85),(273,-86)]),
    (76, [(148,-198),(228,-156),(309,-139),(373,-155),(466,-184)]),
    (55, [(422,-132),(531,-161),(654,-192),(756,-238)]),
]


def match_stone():
    stone = {name:basalt(name) for name in ('IcelandicBoulder','HovsBeachRock')}
    groups = [a for a in actors.get_all_level_actors() if str(a.get_folder_path()) == FOLDER]
    for group in groups:
        mesh = group.get_component_by_class(u.InstancedStaticMeshComponent)
        if group.get_actor_label().startswith('Scree '):
            group.set_editor_property('tags',['SpireScree'])
        for index in range(mesh.get_num_materials()):
            mesh.set_material(index,stone[mesh.static_mesh.get_name().removeprefix('SM_')])
    u.log(f'Stillreach: matched {len(groups)} ledge and scree groups')


def shingle():
    # Low islands of gravel on the lips of the ford, and individual
    # weathered blocks above the water. Leave the walking line clear.
    rng = Random(6041)
    groups = [[] for _ in range(4)]
    stones = [u.load_asset(scan(f'MossyStonesPack_0{i}')) for i in range(4)]
    beds = [(1.9,-1.9,.86,.52,42,.13),(2.8,2.1,1.18,.49,53,.115),
            (3.6,-.3,.51,.74,28,.061),(4.1,-3.1,1.26,.78,46,.21),
            (5.9,2.2,1.7,.53,63,.18),(8.,-3.2,1.1,2.,76,.26),
            (9.8,4.,.68,1.94,70,.23),(12.8,-1.3,.67,1.31,98,.126),
            (13.3,4.5,.56,3.2,135,.17),(14.2,-5.8,.83,4.,122,.18),
            (15.1,.4,.46,4.5,113,.114),(18.9,-3.,.41,5.3,108,.16),
            (20.8,3.3,.41,3.8,105,.134),(26.,-4.,1.,4.2,83,.135)]
    for cx,cy,rx,ry,count,width in beds:
        for i in range(count):
            x = cx + rng.gauss(0,rx*.63)
            y = cy + rng.gauss(0,ry*.62)
            if x<.45 or (abs(y)<.73 and i%5==0): continue
            j = rng.randrange(4)
            box = stones[j].get_bounds()
            size = width*rng.uniform(.26,1.35)*(2.3 if not i%19 else 1.)
            k = size*50./max(box.box_extent.x,box.box_extent.y)
            pose = transform(x,y,height(x,y),rng.uniform(-180,180),k,k*.92,k*.79,
                             rng.uniform(-21,12),rng.uniform(-18,14))
            pose.translation -= pose.transform_location(box.origin)-pose.translation
            groups[j].append(pose)
    for i,poses in enumerate(groups):
        actor = spawn(u.Actor,f'Ford gravel {i+1}','Shore/Gravel')
        actor.set_editor_property('tags',['ShorePebbles'])
        u.DaleEditing.plant_group(actor,stones[i],poses,8600,True,False)
    u.log(f'Stillreach: {sum(len(poses) for poses in groups)} scanned pebbles')


def install():
    world = editor.get_editor_world()
    if not world.get_path_name().startswith('/Game/Stillreach/Stillreach.'):
        raise RuntimeError('Open Stillreach first')
    scene = actors.get_all_level_actors()
    if any(str(a.get_folder_path()) == FOLDER for a in scene):
        raise RuntimeError('The talus is already installed')
    spires = [a for a in scene if a.get_actor_label() in ('West spire','East spire')]
    if len(spires) != 2:
        raise RuntimeError('Check the two spire actors')
    wall_only = [a for a in scene if a not in spires]
    ground = [a for a in wall_only if a.get_actor_label() != 'Outwash plain']
    rng = Random(4386)
    rand = rng.uniform
    scans = {name:u.load_asset(scan(name)) for name in ('IcelandicBoulder','HovsBeachRock')}
    bounds = {name:mesh.get_bounds() for name,mesh in scans.items()}
    groups = defaultdict(list)

    def contact(start,end,ignore):
        # Restrict the probes to the sculpt and the plain. Scattered
        # shoreline props must not become foundations for larger rocks.
        def reaches(point):
            return u.SystemLibrary.line_trace_single(world,start,point,
                u.TraceTypeQuery.ECC_VISIBILITY,True,ignore,u.DrawDebugTrace.NONE,True)
        if not reaches(end): return None
        low,high = start,end
        for _ in range(14):
            mid = (low+high)*.5
            if reaches(mid): high = mid
            else: low = mid
        return high*.01

    def place(p,w,d,h,yaw,pitch,roll):
        # Bound the entire rotated scan, including its unseen back.
        radius = .5*hypot(w,d,1.11*h)
        if abs(p.y) < 42+radius or hypot(p.x-1850,p.y+54) < 16+radius: return
        name = rng.choice(tuple(scans))
        b = bounds[name]
        e = b.box_extent
        pose = transform(p.x,p.y,p.z,yaw,50*w/e.x,50*d/e.y,50*h/e.z,pitch,roll)
        # Both scans have open undersides and different pivots. Seat the
        # centre just behind the hit, with local up pointing out of the face.
        pose.translation -= pose.transform_location(b.origin+u.Vector(0,0,.11*e.z))-pose.translation
        groups[name,w<9].append(pose)

    def face(y,z):
        return contact(xyz(1150,y,z),xyz(2910,y,z),wall_only)

    for size,line in LEDGES:
        for a,b in zip(line,line[1:]):
            count = max(1,round(dist(a,b)/(.67*size)))
            dip = degrees(atan2(b[1]-a[1],abs(b[0]-a[0])))
            for j in range(count):
                t = (j+rand(.16,.81))/count
                y = a[0]+(b[0]-a[0])*t
                z = a[1]+(b[1]-a[1])*t
                width = size*rand(.79,1.25)
                yaw = 90-18*y/530
                tilt = dip*(1 if y>0 else -1)
                for shift,fall,scale in [(0,0,1),(-.38,.18,.49),(.28,.28,.32),(.45,.09,.22)]:
                    p = face(y+width*shift,z-width*fall)
                    if p is None or p.z < height(p.x,p.y): continue
                    w = width*scale
                    place(p,w,w*rand(.43,.67),w*rand(.52,.84),
                          yaw+rand(-16,16),tilt+rand(-9,9),rand(44,73))

    # Debris fans of different lengths below the main faults. Resolve
    # the actual ground contact before adding any of the instances.
    for y,span,size in [
        (-112,64,15),(-181,129,27),(-296,74,24),(-361,172,34),(-425,98,28),
        (-563,160,32),(-654,88,22),(-754,109,21),
        (133,87,21),(226,152,33),(308,83,22),(398,144,36),(456,99,27),
        (531,114,20),(627,97,28),(727,144,26)]:
        toe = face(y,height(2130,y)+58)
        if toe is None: continue
        for j in range(35):
            fall = rand(0.,1.)**1.45
            x = toe.x-fall*span
            side = y+rand(-1,1)*size*(.62+1.18*fall)
            bed = height(x,side)
            p = contact(xyz(x,side,bed+135),xyz(x,side,bed-8),ground)
            if p is None: continue
            w = size*rand(.32,1.12)*(1.-.69*fall)
            if j%3: w *= rand(.14,.43)
            place(p,w,w*rand(.57,1.07),w*rand(.53,.91),
                  rand(-62,68),rand(-17,19),rand(-25,23))

    for (name,small),poses in groups.items():
        label = ('Scree ' if small else 'Ledges ')+name
        u.DaleEditing.plant_group(spawn(u.Actor,label,FOLDER),scans[name],poses,
                                 105000 if small else 0,True,True)
    u.log(f'Stillreach: {sum(map(len,groups.values()))} talus instances in {len(groups)} groups')
    match_stone()
