"""Woodland belts on the flanks of Hearth Vale's high road."""
from collections import defaultdict
from math import cos, sin, radians, sqrt
from random import Random

import unreal as u
from dale import actors, editor, plant_paths, spawn, transform, xyz
from hearth_survey import ground, offset, lane

OAK = '/Game/Dale/Broadleaf/tree_small_02_1k'
WOODS = 'Hill woods'
HEATH = 'Hill heath'

# Stations, half-length and width, bearing, upper canopy height, conifer fraction.
# Short fingers return towards the road on the inside of each bend.
GROVES = [
    (140,-32,35,13,17,14,.19), (152,37,41,17,-6,16,.29),
    (169,-14,19,10,-14,9,.25), (188,-49,42,23,-27,17,.27),
    (202,28,31,18,8,15,.38), (215,3,19,9,-20,9,.33),
    (229,-43,32,14,5,16,.40), (244,45,43,20,15,17,.34),
    (257,-18,29,12,21,12,.26), (265,-63,45,23,-12,19,.47),
    (289,42,30,14,-18,16,.29), (293,-41,26,10,18,14,.46),
    (309,5,21,12,-21,11,.25), (319,64,41,19,13,18,.54),
    (326,-61,41,19,-17,17,.54), (345,-29,24,11,27,13,.35),
    (356,42,29,12,9,16,.54), (370,-10,19,9,-12,10,.49),
    (382,-56,43,19,9,14,.62), (388,28,19,13,-20,12,.36),
    (409,57,32,17,-16,16,.59), (411,9,14,7,13,9,.31),
    (427,-34,29,12,21,13,.57), (436,32,23,11,-9,12,.57),
    (446,-12,13,7,-22,8,.34), (453,56,19,13,8,12,.49),
    (457,-58,17,15,-7,11,.52),
]

# Original bank station, new cross-slope position, density. Keep fog between
# the stands and reduce self-lighting on the high shoulder below the gate.
BANKS = {142:(25,.75),160:(-15,.63),188:(45,.89),197:(-38,.87),
         223:(-6,.56),246:(-42,.82),257:(36,.76),285:(-16,.56),
         307:(28,.79),332:(-39,.86),352:(11,.57),373:(43,.85),
         392:(-26,.69),418:(23,.72),439:(-27,.79),451:(14,.49),
         466:(-6,.41),482:(52,.86),494:(-53,.86)}


def settle_banks(scene):
    for actor in scene:
        if not isinstance(actor, u.LocalFogVolume) or not actor.actor_has_tag('ValeMist'):
            continue
        x = round(actor.get_actor_location().x / 100)
        if x not in BANKS:
            continue
        y, density = BANKS[x]
        actor.set_actor_location(xyz(x,y,ground(x,y)+.16), False, False)
        fog = actor.get_component_by_class(u.LocalFogVolumeComponent)
        fog.set_editor_properties(dict(radial_fog_extinction=.053*density,
            height_fog_extinction=density, fog_emissive=u.LinearColor(.004,.008,.019,1)))


def root_level(x, y, radius):
    # Plant the trunk below the downhill lip, including the coarse outer grid.
    return min(ground(x+dx,y+dy) for dx,dy in
               [(0,0), (radius,0), (-radius,0), (0,radius), (0,-radius)]) - .18


def planting(paths):
    rng = Random(17921)
    rand = rng.uniform
    spruce, fir = paths['trees']
    size = {OAK:4.53, spruce:9.75, fir:16.72}
    woods, heath = defaultdict(list), defaultdict(list)
    trunks = []
    for a,b,length,width,bearing,height,conifers in GROVES:
        ca, sa = cos(radians(bearing)), sin(radians(bearing))
        for i in range(round(length*width*.34)):
            t = rand(0,6.283185)
            r = sqrt(rng.random())
            along, across = length*r*cos(t), width*r*sin(t)
            x,y = a+ca*along-sa*across, b+sa*along+ca*across
            if x<114 or (x>456 and abs(y)<54):
                continue
            d = offset(x,y)
            if d < 3.7:
                continue
            if i % 2 == 0 or d < 8:
                s = rand(.65,1.56)
                key = rng.choice(paths['shrubs'])
                heath[key].append(transform(x,y,root_level(x,y,.17*s),rand(-180,180),s,s,s*rand(.8,1.2)))
                continue
            h = height*rand(.68,1.1)*(1-.27*r*r)
            # Looking uphill from the third waypoint, frame the entrance
            # with low crowns on the inner shoulder of the first hairpin.
            if 210 < x < 296 and abs(y+22-(x-210)*.10) < 15:
                h *= .49
            if abs(y) < 13 and x < 195:
                continue
            if d < 4+h*.27 or any((x-p)**2+(y-q)**2<gap**2 for p,q,gap in trunks):
                continue
            key = rng.choice([spruce,spruce,fir]) if rng.random()<conifers else OAK
            trunks.append((x,y,h*(.29 if key==OAK else .22)))
            scale = h/size[key]
            breadth = scale*rand(.99,1.26)
            z = root_level(x,y,.039*h)-h*.033
            woods[key].append(transform(x,y,z,rand(-180,180),breadth,breadth,scale))
    # Give the switchbacks a broken outline at village viewing distance.
    # Irregular lengths and gaps keep the verge from reading as two hedges.
    for start,end,side in [(137,163,1),(176,207,-1),(204,228,1),(235,255,-1),
                           (251,279,1),(278,304,-1),(298,322,1),(325,361,-1),
                           (352,379,1),(377,406,-1),(403,427,1),(429,454,-1)]:
        for _ in range(13):
            cx=rand(start,end)
            cy=lane(cx)+side*rand(4,14)
            for _ in range(8):
                x,y=cx+rand(-5,5),cy+rand(-3,3)
                if offset(x,y)<3.25: continue
                s=rand(.61,1.43)
                key=rng.choice(paths['shrubs'])
                heath[key].append(transform(x,y,root_level(x,y,.14*s),rand(-180,180),
                                            s*1.29,s*1.17,s*rand(.65,1.03)))
    return woods, heath


def apply():
    if not editor.get_editor_world().get_path_name().startswith('/Game/Hearth/Hearth.'):
        raise RuntimeError('Load Hearth Vale first')
    woods, heath = planting(plant_paths())
    scene = actors.get_all_level_actors()
    settle_banks(scene)
    old = [a for a in scene if str(a.get_folder_path()) in {WOODS, HEATH}]
    if old:
        actors.destroy_actors(old)
    meshes = u.get_editor_subsystem(u.StaticMeshEditorSubsystem)
    for folder,batch in [(WOODS,woods),(HEATH,heath)]:
        solid = folder == WOODS
        for path,points in batch.items():
            mesh = u.load_asset(path)
            obj = spawn(u.Actor, 'Slope '+mesh.get_name(), folder)
            group = u.DaleEditing.plant_group(obj,mesh,points,0,solid,solid)
            # One-based LOD index. Avoid the final billboard on the spruce assets.
            count = meshes.get_lod_count(mesh)
            lod = min(2,count) if not solid else (2 if count>=3 else 1)
            group.set_forced_lod_model(lod)
            group.set_world_position_offset_disable_distance(8300 if solid else 4800)
            u.log(f'HEARTH SLOPE {mesh.get_name()}: {len(points)} instances, forced model {lod}')


# Pocket centres, spread along/across the hill and mature height in metres.
# Keep the inner elbows shorter than the windbreaks around the outside.
POCKETS = [
    (147,-9,9,5,3.4), (159,-2,10,7,3.3), (166,6,8,5,2.4),
    (181,-8,9,6,4.3), (192,10,12,7,4.8), (201,1,8,5,3.1),
    (213,-12,10,6,4.1), (224,-5,12,8,3.6), (234,9,11,7,4.3),
    (245,-15,9,7,4.7), (254,-3,9,6,3.5), (260,8,9,6,4.4),
    (271,13,8,6,3.2), (278,0,10,7,4.8), (293,16,11,6,4.2),
    (296,-21,10,5,3.5), (305,-5,9,7,4.1), (316,-16,9,6,3.8),
    (328,-8,9,6,4.4), (334,5,10,6,3.7), (342,17,10,5,3.5),
    (349,-8,10,6,4.1), (363,2,10,6,4.7), (372,8,7,5,3.2),
    (383,17,9,6,3.8), (385,-10,10,5,4.2), (399,1,11,6,4.5),
    (410,-3,7,4,3.5), (422,10,9,5,3.3), (434,-9,8,5,4.7),
    (443,0,7,5,3.1), (451,16,8,5,4.2), (458,-8,6,4,3.6),
]


def inner_crowns():
    rng = Random(27515)
    rand = rng.uniform
    trees, rocks, centres = [], [], []
    eye = ground(0,0)+1.68
    road = [(x,lane(x)/x,(ground(x,lane(x))-eye)/x) for x in range(140,474)]
    for a,b,length,width,height in POCKETS:
        for _ in range(round(length*width*.72)):
            t = rand(0,6.283185)
            r = sqrt(rng.random())
            x,y = a+length*r*cos(t), b+width*r*sin(t)
            if x<140 or x>463 or offset(x,y)<3.9:
                continue
            if any((x-p)**2+(y-q)**2 < gap*gap for p,q,gap in centres):
                continue
            z = root_level(x,y,.15)
            h = height*rand(.75,1.32)*(1-.34*r)
            # Cap crown tips against the uphill road as projected from the
            # village eye. A bend behind a sapling should still catch light.
            for station,side,rise in road:
                if station>x and abs(side*x-y)<1.3+h*.47:
                    h = min(h,eye+rise*x-z-.42)
            yaw = rand(-180,180)
            if h<1.6 or rng.random()<.11:
                if h<.62:
                    continue
                s = rand(.23,.72)
                rocks.append(transform(x,y,z,yaw,s,s*.71,s*.56,rand(-17,17)))
                centres.append((x,y,.95))
            else:
                scale = h/4.53
                width_scale = scale*rand(1.08,1.47)
                trees.append(transform(x,y,z-.042*h,yaw,width_scale,width_scale,scale))
                centres.append((x,y,.53*h))
    return trees, rocks


def undergrowth():
    """Add only the inner pockets to a loaded Hearth level. Caller saves."""
    from dale import scan
    if not editor.get_editor_world().get_path_name().startswith('/Game/Hearth/Hearth.'):
        raise RuntimeError('Load Hearth Vale first')
    folder = 'Inner switchbacks'
    trees, rocks = inner_crowns()
    old = [a for a in actors.get_all_level_actors() if str(a.get_folder_path())==folder]
    if old:
        actors.destroy_actors(old)
    for name,path,points in [('Young oaks',OAK,trees),('Mossy shoulders',scan('IcelandicMossyRocks'),rocks)]:
        obj = spawn(u.Actor,name,folder)
        group = u.DaleEditing.plant_group(obj,u.load_asset(path),points,0,False,False)
        if path==OAK:
            group.set_forced_lod_model(1)
            group.set_world_position_offset_disable_distance(5300)
        u.log(f'HEARTH INNER {name}: {len(points)}')
