"""Edit the woodland margins of the open map, preserving its original planting."""
from collections import defaultdict
from math import atan2, ceil, cos, degrees, hypot, radians, sin, sqrt
from random import Random

import unreal as u
import dale
from hearth_ridges import Trunks
from forest_road import CENTER
from topography import CROSS, curve, stream, wall
from hearth_survey import offset
from playtest_terrain import MAPS

TAG = 'FellWoodline'
DISTANT = 'DistantWood'
PATHS = dale.plant_paths()
SPRUCE, FIR = PATHS['trees']
OAK = '/Game/Dale/Broadleaf/tree_small_02_1k'
LOW = FIR.replace('/high/', '/low/') + '_low'
HEIGHT = {SPRUCE:10.52, FIR:16.72, OAK:4.56, LOW:16.95}


def current():
    level = dale.editor.get_editor_world().get_path_name().split('.')[0]
    scene = dale.actors.get_all_level_actors()
    ground = {}
    for actor in scene:
        if isinstance(actor, u.StaticMeshActor):
            part = actor.static_mesh_component
            if part.static_mesh:
                key = part.static_mesh.get_name()
                if key in (MAPS[level], 'SM_GreenHighway'):
                    ground[key] = part
    if MAPS[level] not in ground:
        raise RuntimeError('No ground survey for ' + level)
    return level.rsplit('/',1)[-1], scene, ground


def trunks_in(scene, include_new):
    trunks = Trunks()
    for actor in scene:
        if not include_new and actor.actor_has_tag(TAG):
            continue
        for group in actor.get_components_by_class(u.InstancedStaticMeshComponent):
            mesh = group.get_editor_property('static_mesh')
            if not mesh or not mesh.get_name().startswith(('tree_small_02','spruce_')):
                continue
            for i in range(group.get_instance_count()):
                point = group.get_instance_transform(i,world_space=True).translation
                trunks.add(point.x*.01,point.y*.01)
    return trunks


def measure():
    level, scene, ground = current()
    trunks = trunks_in(scene, True)
    u.log(f'WOODLINE {level} {trunks.count} trees on {list(ground)}')

# X, Y, long and short radii (m), bearing, crown spacing, mature height.
# The two back ridges rise above the existing forest ending at X=106.
WOOD = [
    (126,-28,49,24,78,4.8,15), (144,-22,43,21,64,4.5,18),
    (157,25,42,25,42,4.7,17), (134,30,35,24,-22,4.6,14),
    (112,4,36,14,97,4.1,17), (90,-42,39,19,-12,4.8,14),
    (61,48,54,17,7,5.0,16), (29,-50,46,14,9,4.7,15),
    (125,60,43,16,12,5.7,11), (117,-65,51,14,9,5.6,12)
]
GROVES = {
    'GreenForest': WOOD + [(27,68,35,16,14,4.2,16), (25,-71,29,17,12,4.3,17)],
    'Blackwater': WOOD + [(-33,-19,42,19,57,4.6,14), (-34,24,34,16,118,4.4,16)],
    'Moonfall': [
        (-24,-7,24,9,71,3.8,14), (-14,26,22,9,23,3.7,13),
        (-1,-32,28,9,4,3.6,15), (22,-35,20,11,9,4.3,14),
        (38,-24,18,10,49,3.8,12), (49,0,24,9,84,3.8,10),
        (36,26,20,11,-24,3.7,13), (10,33,27,8,-8,4.,14)
    ],
    'Hearth': [
        (397,-58,36,16,-9,3.8,11), (432,-67,33,16,13,3.9,13),
        (454,-53,19,10,26,3.3,9), (493,-67,30,12,-14,4.2,14),
        (549,-58,38,13,23,4.,12), (574,-45,20,10,28,3.8,10),
        (372,57,49,16,-4,3.8,12), (425,66,40,15,-8,3.6,14),
        (452,48,22,9,-18,3.2,9), (488,62,32,12,7,3.8,12),
        (538,64,42,13,-5,4.,14), (576,43,24,9,-42,4.2,11),
        (593,3,48,12,88,4.1,12), (339,-35,24,11,-14,4.,9),
        (289,54,40,16,4,4.3,13), (216,-58,46,14,8,4.4,12)
    ],
    'Fellwater': [
        (-151,-117,86,35,32,6.1,14), (-89,-101,67,25,19,6.2,12),
        (-164,32,81,32,77,6.,17), (-96,130,63,31,53,6.1,15),
        (-49,160,54,25,5,6.,13), (-14,274,95,40,-10,6.3,17),
        (82,207,75,33,-37,5.9,15), (139,185,58,25,-19,5.7,14),
        (203,138,60,27,54,5.5,15), (239,223,93,41,32,6.6,16),
        (306,105,73,28,13,5.9,15), (355,25,76,25,79,6.2,17),
        (326,-146,94,35,-32,6.,17), (250,-79,57,26,52,5.4,14),
        (198,-112,48,24,31,5.8,14), (109,-128,77,22,-12,6.1,13),
        (41,-238,112,39,7,6.3,16), (-41,-175,70,21,8,6.4,13),
        (151,77,38,13,-13,5.8,11), (-52,-58,32,12,27,5.5,10)
    ]
}

# Short, uneven shelves guarding exposed drops. Leave the lower landing
# under Blackspire and the west approach to the chapel open.
CRAGS = {
    'Hearth': [(417,-58,437,-69,2.8),(455,-67,474,-70,3.1),
               (475,-71,508,-74,3.4),(525,-65,551,-69,2.4),
               (411,69,430,65,2.4),(443,68,463,70,2.8),(464,70,489,71,3.3),
               (508,68,538,66,2.7),(553,63,570,58,2.9),(581,42,588,24,2.4)],
    'Fellwater': [(185,164,209,143,2.6), (265,86,285,66,2.5),
                  (-113,-128,-129,-118,2.1), (240,-80,262,-72,2.6),
                  (-136,62,-125,76,2.4), (97,-140,121,-137,2.3)],
    'Moonfall': [(-13,10,-8,14,1.4),(19,-16,27,-15,1.25),(33,13,26,16,1.5)]
}


def protected(level,x,y):
    if level in ('GreenForest','Blackwater'):
        if level == 'GreenForest':
            if x < -2.5 and abs(x-curve(CENTER,-y)) < 6.7:
                return True
            if abs(x+2.5) < .55:
                return True
        return -10 < x < 69.7 and abs(y) < (10.8 if x > 51 else 7.)
    if level == 'Fellwater':
        return abs(y-stream(x)) < 7. or abs(y-wall(x)) < 3. or (abs(y)<90 and abs(x-curve(CROSS,y)) < 3.)
    if level == 'Hearth':
        if any(abs(x-a) < 5. and abs(y-b) < 9. for a,b in ((464,56),(505,56),(556,-56))):
            return True
        return (455 < x < 578 and abs(y) < 43) or (-63 < x < 478 and offset(x,y) < 8.) or (-10 < x < 113 and abs(y)<38)
    return (-9 < x < 34 and abs(y) < 10.5)


def check_bend(mesh, poses):
    # The Hollow follows a cubic inside its four control points. Reserve
    # FFellForest::ClearBend's 118 cm around that hull and the player stop.
    # Test the whole rotated mesh, including overhang and off-centre pivots.
    stop = (5380,5850,-48,237)
    route = (5850,6124,-550,-48)
    clearance = 118
    box = mesh.get_bounds()
    e = box.box_extent
    corners = [box.origin + u.Vector(x,y,z) for x in (-e.x,e.x)
               for y in (-e.y,e.y) for z in (-e.z,e.z)]
    for pose in poses:
        points = [pose.transform_location(v) for v in corners]
        left, right = min(v.x for v in points), max(v.x for v in points)
        bottom, top = min(v.y for v in points), max(v.y for v in points)
        for x0,x1,y0,y1 in (stop,route):
            if (right+clearance >= x0 and left-clearance <= x1 and
                    top+clearance >= y0 and bottom-clearance <= y1):
                raise RuntimeError(f'{mesh.get_name()} at {pose.translation} intrudes on the Hollow approach')


def highway_centres():
    # Plant above the moving canopy used for the near embankment. Never use
    # the lane, the lay-by, the signs or the stag for position samples.
    for side, starts in [
        (-1, [(-159,-34),(-25,126),(117,276),(265,396),(394,615),
              (630,738),(752,908),(897,1080),(1073,1220)]),
        (1, [(-160,-129),(134,232),(219,379),(370,535),(528,662),
             (688,812),(802,954),(942,1090),(1094,1220)])]:
        for start,end in starts:
            yield side,start,end


def margin(line,x,y):
    inside = False
    closest = float('inf')
    a,b = line[-1]
    for c,d in line:
        dx,dy = c-a,d-b
        if (b>y) != (d>y) and x < a + (y-b)*dx/dy:
            inside = not inside
        t = max(0.,min(1.,((x-a)*dx+(y-b)*dy)/(dx*dx+dy*dy)))
        closest = min(closest, (x-a-dx*t)**2 + (y-b-dy*t)**2)
        a,b = c,d
    return sqrt(closest) if inside else -sqrt(closest)


def planting(level,line,trunks):
    # The same spacing grid as the distant Hearth woods includes the trees
    # already in the map. No groups spawn on approach or depend on the eye.
    # Keep a map's planting stable when the other maps are reordered.
    seeds = {'GreenForest':7208, 'Blackwater':7209, 'Moonfall':7210,
             'Hearth':7211, 'Fellwater':7212}
    rng = Random(seeds[level])
    rand = rng.uniform
    batches = defaultdict(list)
    targets = set()
    main = next(ground for path,ground in MAPS.items() if path.endswith('/'+level))

    def soil(x,y):
        if level == 'GreenForest' and (x < -2.5 or abs(y)>95.):
            return 'SM_GreenHighway'
        return main

    def stem(x,y,height,gap):
        if protected(level,x,y) or trunks.nearby(x,y,gap):
            return
        far = margin(line,x,y) < -11.
        if far:
            # Tall sparse crowns suit the verge. On the steep face the
            # full spruce hides fluted ground down to the base of its trunk.
            chance = .29 if level in ('GreenForest','Blackwater') and x > 87. else .55
            model = LOW if rng.random() < chance else SPRUCE
        elif level in ('Fellwater','Hearth') and rng.random() < .27:
            model = OAK
        else:
            model = FIR if rng.random() < .31 else SPRUCE
        # Lower, denser branches in gullies. The taller firs break the ridge.
        h = height * rand(.74,1.08) * (1+.13*sin(.24*x+.16*y)*cos(.19*y))
        if model == OAK:
            h = min(h,11.)
        k = h/HEIGHT[model]
        spread = k*rand(1.11,1.4) if model in (FIR,LOW) else k*rand(.95,1.16)
        batch = batches[soil(x,y),model,far]
        batch.append(dale.transform(x,y,0,rand(-180,180),spread,spread*rand(.94,1.08),k))
        trunks.add(x,y)

    for cx,cy,length,width,bearing,spacing,height in GROVES[level]:
        a = radians(bearing)
        def at(u,v):
            return cx + u*cos(a)-v*sin(a), cy + u*sin(a)+v*cos(a)
        for _ in range(round(8*length*width/spacing**2)):
            u,v = rand(-1,1),rand(-1,1)
            r = u*u + v*v
            if r > 1. or rng.random() < r*.32:
                continue
            x,y = at(u*length,v*width)
            stem(x,y,height*(1.-.2*r),spacing*rand(.73,1.04))
        # Check independently spaced points in the core of each grove.
        for u in range(-int(length),int(length)+1,4):
            for v in range(-int(width),int(width)+1,4):
                if (u/length)**2+(v/width)**2 < .82:
                    x,y = at(u,v)
                    if not protected(level,x,y):
                        targets.add((round(x,1),round(y,1)))

    if level == 'GreenForest':
        for side,start,end in highway_centres():
            for _ in range(round((end-start)*1.38)):
                y = rand(start,end)
                x = curve(CENTER,-y) + side*rand(32.,56.2)
                if side > 0 and abs(y) < 130.:
                    continue
                stem(x,y,rand(12.,19.),rand(3.7,5.9))
            for y in range(start,end,5):
                if side < 0 or abs(y)>130.:
                    targets.add((round(curve(CENTER,-y)+side*47.,1),y))

    for x,y in sorted(targets):
        if not trunks.nearby(x,y,7.8):
            stem(x+rand(-.6,.6),y+rand(-.6,.6),rand(10.,15.),5.)

    # Short, full-skirted spruce screen the exposed earth between tall trunks.
    lower = []
    if level in ('GreenForest','Blackwater'):
        lower = [
            (107,-48,129,-18,8), (108,-21,129,7,11), (127,-42,155,8,8),
            (133,10,146,39,10), (142,14,170,48,8), (125,-53,145,-13,6),
            (97,-29,114,11,9), (76,42,138,59,9), (17,-44,86,-58,6)]
    elif level == 'Moonfall':
        # The notch seen above the roof and the low saddle behind the lancets.
        lower = [(51,-23,54,5,6), (53,1,48,26,7), (56,-12,63,3,6),
                 (48,23,23,35,5), (34,-34,52,-17,5)]
    for x0,y0,x1,y1,width in lower:
        length = hypot(x1-x0,y1-y0)
        for _ in range(round(length*width*.68)):
            t = rng.random()
            x = x0 + t*(x1-x0) + rand(-width,width)
            y = y0 + t*(y1-y0) + rand(-width,width)
            if trunks.nearby(x,y,2.15) or margin(line,x,y) > -11. or protected(level,x,y):
                continue
            k = rand(.4,.94)
            batches[main,SPRUCE,True].append(dale.transform(x,y,0,rand(-180,180),1.55*k,1.37*k,k))
            trunks.add(x,y)

    # Fold a fringe of thorn into the visible contour. Alternate copses and
    # broken stone shoulders rather than tracing a continuous line of rocks.
    def outcrop(x,y,bearing,k):
        for dx,dy,scale,turn,model in [
                (0,0,1,0,'IcelandicBoulder'),(.56,.48,.72,-38,'HovsBeachRock'),
                (-.31,-.91,.53,19,'HovsBeachRock')]:
            px = x+k*(cos(bearing)*dx-sin(bearing)*dy)
            py = y+k*(sin(bearing)*dx+cos(bearing)*dy)
            if protected(level,px,py):
                continue
            size = scale*k
            batches[soil(px,py),dale.scan(model),False].append(
                dale.transform(px,py,0,degrees(bearing)+turn,size,size*rand(.89,1.23),
                               size*rand(.78,1.26),rand(-13,14),rand(-11,12)))

    def thorn(x,y,size):
        if not protected(level,x,y):
            batches[soil(x,y),rng.choice(PATHS['shrubs']),False].append(
                dale.transform(x,y,0,rand(-180,180),size,size*1.13,size*.89))

    if level in ('GreenForest','Blackwater'):
        # A rock face above the worn end beyond the Hollow's entrance.
        for x,y,k in [(65.3,-5.1,1.3),(65.9,-3.1,1.26),(65.5,.6,1.),(65.2,4.8,1.4)]:
            for path,dx,dy,size in [('IcelandicBoulder',0.,0.,k),('HovsBeachRock',-.35,-1.,.78*k)]:
                batches[main,dale.scan(path),False].append(
                    dale.transform(x+dx,y+dy,0,rand(-110,75),size,1.22*size,1.25*size,-17,8))
            batches[main,rng.choice(PATHS['shrubs']),False].append(
                dale.transform(x-.65,y+.8,0,rand(-180,180),1.2,1.15,.96))

    for a,b,c,d,k in CRAGS.get(level,()):
        course = atan2(d-b,c-a)
        count = max(1,round(hypot(c-a,d-b)/(k*1.8)))
        for j in range(count+1):
            t = j/count
            x,y = a+t*(c-a)+rand(-.42,.42), b+t*(d-b)+rand(-.36,.36)
            outcrop(x,y,course+1.57, k*rand(.74,1.2))
            thorn(x+rand(-2,2),y+rand(-2,2),rand(.79,1.4))
    a,b = line[-1]
    for c,d in line:
        length = hypot(c-a,d-b)
        bearing = atan2(d-b,c-a)
        divisions = ceil(length/(3.1 if level in ('Fellwater','Hearth') else 2.))
        for j in range(divisions):
            t = (j+rand(.06,.94))/divisions
            x,y = a+t*(c-a),b+t*(d-b)
            if protected(level,x,y):
                continue
            allowance = 1.45 if level in ('GreenForest','Blackwater','Moonfall') else 3.3
            across = rand(-.5,allowance)
            x,y = x-across*sin(bearing),y+across*cos(bearing)
            if protected(level,x,y):
                continue
            if sin(.12*x-.14*y) + .44*cos(.31*y+.18*x) > .49:
                outcrop(x,y,bearing+1.57,rand(.68,1.23)*allowance*.65)
            else:
                stem(x,y,rand(6.,11.),2.7)
            thorn(x+rand(-.64,.64),y+rand(-.66,.66),rand(.64,1.39))
        a,b = c,d
    if level == 'Hearth':
        # Slanted beds below the last turn. A shallow lip of smaller stones
        # supports each exposed slab. Leave gaps between beds for the oaks.
        for x,y,yaw,k in [
                (434.8,-12.2,26,1.22), (436.4,-13.9,15,1.45), (437.6,-13.1,-8,.93),
                (438.3,-16.7,82,1.19), (440.9,-17.35,78,1.55), (442.3,-18.36,105,1.33),
                (440.3,-14.,37,1.15), (441.6,-13.7,-4,1.09), (445.4,-23.7,62,.87),
                (435.3,-17.9,-28,1.26), (438.9,-19.4,83,.85), (445.8,-26.6,12,1.34),
                (449.8,-26.7,18,1.19), (452.9,-30.1,51,1.57), (454.5,-28.9,27,1.21),
                (437.7,34.9,152,1.12), (442.2,36.6,-107,1.54), (443.8,37.7,-78,1.39),
                (449.3,35.9,-118,.94), (451.7,35.7,-94,1.41), (453.6,34.5,-121,1.18)]:
            a = radians(yaw)
            for dx,dy,s,tilt in [(0,0,1,rand(8,24)),(-.64,rand(-.42,.62),rand(.53,.74),-11)]:
                px = x+k*(cos(a)*dx-sin(a)*dy)
                py = y+k*(sin(a)*dx+cos(a)*dy)
                if not protected(level,px,py):
                    batches[main,dale.scan('IcelandicBoulder'),False].append(dale.transform(
                        px,py,0,yaw+rand(-23,37),k*s,k*s*1.05,k*s*rand(.59,.95),tilt,rand(-18,14)))
            thorn(x-k*.71*sin(a), y+k*.71*cos(a), rand(.58,.92))
            thorn(x-k*.89*cos(a), y-k*.89*sin(a), rand(.42,.61))
        for x,y,k in [
                (436,-17.3,1.),(437.2,-15.1,.9),(435.9,-13.4,.85),(438.8,-10.7,.81),
                (439.2,-12.6,.63),(440.6,-15.2,.91),(441,-13.7,.85),(442.5,-14.8,.82),
                (440.8,-18.2,.78),(443.1,-19.3,.86),(441.3,-19.1,.6),(444.9,-23.9,.9),
                (445.8,-26.5,.75),(453.4,-29.4,1.1),(451.3,-26.3,.86),(454,-30.7,.77),
                (438.1,-19.2,.83),(436.7,-17.7,1.04),(435.1,-16.9,1.27),(435.6,-19.5,.95),
                (434.9,-15.5,1.06),(437.5,-14.2,.92),(439.1,-15.4,.83),(438.4,-12.3,.78),
                (445.9,-15.4,1.09),(444.2,-14.3,.94),(446.6,-16.3,1.05),(443.8,-25.3,.8),
                (449.4,31.7,.98),(450.2,32.9,.82),(452.3,34.2,.69),(454.2,31.,1.07)]:
            thorn(x,y,k)
        for x,y,h in [(436.3,-18.6,6.),(437.1,-11.3,6.3),(445.1,-14.9,5.5),(443.8,-20.,6.1),
                      (453.9,-31.7,7.3),(450.,34.3,5.6),(453.7,30.8,4.9)]:
            stem(x,y,h,1.9)
    return batches,targets


def apply_current():
    level,scene,ground = current()
    line = [(p.x,p.y) for p in u.DaleEditing.walking_contour(level)]
    if len(line) < 3:
        raise RuntimeError('No walking contour for '+level)
    existing = trunks_in(scene, False)
    retained = Trunks()
    for group in existing.cells.values():
        for x,y in group:
            retained.add(x,y)
    batches,targets = planting(level,line,retained)
    before = sum(not existing.nearby(x,y,8.) for x,y in targets)
    after = sum(not retained.nearby(x,y,8.) for x,y in targets)
    u.log(f'WOODLINE {level} sampled {len(targets)} hillside points, more than 8 m from a trunk {before} -> {after}')
    tools = u.get_editor_subsystem(u.StaticMeshEditorSubsystem)
    old = [a for a in scene if a.actor_has_tag(TAG)]
    added = []
    counts = defaultdict(int)
    try:
        for (land,path,far),poses in batches.items():
            tree = path in HEIGHT
            rock = path.startswith('/Game/Megascans/')
            kind = 'Skyline' if far else 'Woodland' if tree else 'Stone banks' if rock else 'Thorn'
            mesh = u.load_asset(path)
            if not mesh or not poses:
                raise RuntimeError('Missing '+path)
            if level in ('GreenForest','Blackwater'):
                check_bend(mesh,poses)
            actor = dale.spawn(u.Actor, kind+' '+mesh.get_name(),'Ground detail/Woodline/'+kind)
            added.append(actor)
            actor.set_editor_property('tags',[TAG,DISTANT] if far else [TAG])
            # The visible outer crowns have no cull horizon. Only the
            # inaccessible backdrop omits trunk collision and leaf contact.
            group = u.DaleEditing.plant_group(actor,mesh,poses,0 if tree or rock else 18000,
                                              not far,rock or (tree and not far))
            if not group or group.get_instance_count()!=len(poses):
                raise RuntimeError('Missing instances in '+path)
            if far:
                group.set_evaluate_world_position_offset(False)
                if tools.get_lod_count(mesh)>=3:
                    group.set_forced_lod_model(2)
            elif not rock:
                group.set_world_position_offset_disable_distance(6200 if tree else 3500)
            if not u.DaleEditing.fit_ground_cover(group,ground[land],True):
                raise RuntimeError('Check '+kind+' roots on '+land+' for '+path)
            if rock:
                surface = u.load_asset('/Game/Footing/M_Field'+path.rsplit('SM_',1)[1])
                if not surface or u.DaleEditing.seat_rocks(group,ground[land])<0:
                    raise RuntimeError('Check stone contact on '+land)
                group.set_material(0,surface)
            if level == 'Hearth' and path == OAK:
                import hearth_canopy
                for slot in range(group.get_num_materials()):
                    mat = group.get_material(slot)
                    if mat and mat.get_path_name().split('.')[0] == hearth_canopy.LEAVES:
                        group.set_material(slot,u.load_asset(hearth_canopy.CANOPY))
            counts[kind] += len(poses)
    except Exception:
        if added:
            dale.actors.destroy_actors(added)
        raise
    if old and not dale.actors.destroy_actors(old):
        raise RuntimeError('Could not replace earlier woodline pass')
    u.log(f'WOODLINE {level} groups ready for review {dict(counts)}')
