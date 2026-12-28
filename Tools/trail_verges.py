"""Small-scale planting in metres. The caller opens and saves each level."""
from bisect import bisect_right
from collections import defaultdict
from functools import lru_cache
from math import atan, cos, degrees, hypot, radians, sin
from random import Random

import hearth_survey as vale
import moonfall_survey as hill
import topography as dale

TAG = 'FellwaterTrailVerge'
FOLDER = 'Ground detail/Stone and sedge'
MAPS = {'Dale': '/Game/Dale/Fellwater', 'Moonfall': '/Game/Moonfall/Moonfall',
        'Hearth': '/Game/Hearth/Hearth'}

# Signed station in metres (negative on the left) and half-length of the spill.
# A few pairs deliberately face each other at the pinch points.
CHAPEL = [
    (-.46,.41), (.86,.68), (1.92,.34), (-2.63,.54), (3.94,.58),
    (-5.57,.83), (-6.51,.43), (7.12,.31), (8.31,.63), (-9.9,.48),
    (11.68,.7), (-12.34,.39), (-14.18,.61), (15.63,.53),
    (17.94,.36), (-18.34,.48), (19.16,.42), (-19.73,.28),
]
HIGH_ROAD = [
    # Lower pastures and the stone-strewn turnout between the cottages.
    (-1.6,1.24), (2.82,1.67), (-5.83,.69), (8.7,.93), (13.2,1.4),
    (-16.7,1.92), (21.6,.81), (-26.1,.96), (32.2,1.46), (36.6,.78),
    (-42.1,2.42), (47.8,1.94), (-50.54,1.09), (52.3,.73), (-54.6,1.24),
    (64,1.42), (-72.2,1.17), (77,1.56), (-83,1.67), (-91.7,.93), (99,1.37),
    # Inside bends on the high road and the exposed shoulder below the gate.
    (-114,2.3), (122,1.74), (139,1.5), (-157,1.39), (-163,2.8), (183,1.2),
    (-199,.88), (208,1.3), (-211.52,.94), (213.46,1.65), (217,2.12),
    (-228.5,1.39), (244,1.22), (-263,2.5), (-270,1.16), (289,1.2),
    (-304,1.86), (316,2.1), (321,1.05), (-344,1.82), (-360,2.35),
    (379,1.9), (401,2.34), (-418,1.42), (-436,1.77), (443,.97),
    (448.42,1.29), (-450.63,1.63), (456,1.36), (-463,1.12),
]


def terrain(level):
    """Follow the actual survey triangles, including the offset rows of the beck."""
    if level == 'Dale':
        xs, ys = dale.land_axes()
        height, centre = dale.surface, dale.stream
    elif level == 'Hearth':
        xs, ys = vale.terrain_axes()
        height, centre = vale.ground, lambda x: 0.
    else:
        # This stretch of trail has a fine 10 x 8 cm grid.
        return hill.ground

    @lru_cache(maxsize=8192)
    def sample(x, v):
        return height(x, v+centre(x))

    def ground(x, y):
        i = bisect_right(xs,x)
        a,b = xs[i-1],xs[i]
        u = (x-a)/(b-a)
        y -= centre(a)*(1-u)+centre(b)*u
        j = bisect_right(ys,y)
        c,d = ys[j-1],ys[j]
        v = (y-c)/(d-c)
        # Both triangles share the diagonal (a,c) -> (b,d), as in ImportGrid.
        middle = sample(b,c) if u>v else sample(a,d)
        return sample(a,c)*(1-max(u,v))+middle*abs(u-v)+sample(b,d)*min(u,v)
    return ground


def pockets(level):
    """Centre, bearing along the bank, half-length and direction away from the track."""
    if level == 'Dale':
        # Fallen wall stones and dry shoulders of the ford, then the oak glade.
        for x,r in [(-3.8,.84),(1.66,1.22),(4.51,.56),(8.9,1.24),(18.6,.8),
                    (28.51,.93),(33.21,1.46),(38.7,.61),(45.12,1.24)]:
            yield x,dale.wall(x)+.69,0.,r,1
        for x,side,r in [(1,-1,.97),(3.85,1,1.15),(5.62,-1,.67),(7.3,1,.98),
                         (8.95,-1,.72),(12.57,-1,1.1),(16.63,1,.86),(18,-1,.47),
                         (27.6,-1,.88),(30.1,1,1.18),(39.48,-1,1.43)]:
            yield x,dale.stream(x)+side*(dale.width(x)+.66),0.,r,side
        yield 2.48,.81,27.,.63,1
        yield 24.66,4.82,-28.,.71,-1
        yield 32.97,-2.18,-41.,.59,1
        return

    chapel = level == 'Moonfall'
    line = (lambda x: dale.curve(hill.BEND,x)) if chapel else vale.lane
    for station,r in (CHAPEL if chapel else HIGH_ROAD):
        x,side = abs(station),1 if station>0 else -1
        slope = line(x+.5)-line(x-.5)
        if chapel:
            y = line(x)+side*(dale.curve(hill.WIDTH,x)+.02)
        else:
            width = 1.66-.39*dale.smooth(85,184,x)+.14*sin(x*.41)
            y = line(x)+side*(width-.13)*hypot(1,slope)
        yield x,y,degrees(atan(slope)),r,side


def clear(level,x,y,plant):
    if level == 'Dale':
        return (abs(y-dale.stream(x))>dale.width(x)+.23 and
                abs(y-dale.wall(x))>.36 and hypot(x-23,y-7.56)>2.68)
    if level == 'Moonfall':
        edge = abs(y-dale.curve(hill.BEND,x))-dale.curve(hill.WIDTH,x)
        return not hill.foundation(x,y,.46) and edge>(-.04 if plant else -.17)
    return (x<465 and vale.offset(x,y)>(.99 if plant else .74) and
            all(hypot(x-a,y-b)>5.9*s+.45 for a,b,_,s,_ in vale.PLOTS))


def layout(level,paths,stones):
    ground = terrain(level)
    rng = Random(17065)
    rand = rng.uniform
    chips,tufts = defaultdict(list),defaultdict(list)
    for a,b,bearing,reach,side in pockets(level):
        c,s = cos(radians(bearing)),sin(radians(bearing))
        occupied = []
        for plant in (False,True):
            # Large pieces stay near the break. Small chips spill onto the path
            # while the blades and rosettes grow against its sheltered side.
            for i in range(round(reach*(11 if plant else 27))):
                t = rand(-1,1) if i else 0.
                along = t*reach
                across = side*(rand(.03,.34) if plant else rand(-.28,.16))
                x,y = a+c*along-s*across,b+s*along+c*across
                if not clear(level,x,y,plant):
                    continue
                size = .04+rand(.07,.21)*(1-abs(t))**2
                radius = .057 if plant else size*.42
                if any(hypot(x-u,y-v)<radius+r for u,v,r in occupied):
                    continue
                occupied.append((x,y,radius))
                z = ground(x,y)
                yaw = bearing+rand(-180,180)
                if plant:
                    key = rng.choice([paths['grass'][2],paths['grass'][3],paths['dry'][0],
                                      paths['herbs'][0],paths['herbs'][-1]])
                    k = rand(.19,.39) if key not in paths['herbs'] else rand(.43,.8)
                    tufts[key].append((x,y,z-.013,yaw,k,k,k*rand(.61,.98)))
                else:
                    # Bed each larger shard along the local incline.
                    dx,dy = cos(radians(yaw))*radius,sin(radians(yaw))*radius
                    pitch = degrees(atan((ground(x+dx,y+dy)-ground(x-dx,y-dy))/(2*radius)))
                    roll = degrees(atan((ground(x+dy,y-dx)-ground(x-dy,y+dx))/(2*radius)))
                    j = rng.randrange(len(stones))
                    k = size/(.22,.29,.24,.157)[j]
                    chips[stones[j]].append((x,y,z-.12*size,yaw,k*rand(.54,1.),k,
                                              k*rand(.47,.89),pitch+rand(-7,7),roll+rand(-6,6)))
    return chips,tufts


def install(level):
    import unreal as u
    from dale import actors, editor, plant_paths, scan, spawn, transform
    if editor.get_editor_world().get_path_name().split('.')[0] != MAPS[level]:
        raise RuntimeError('Open '+MAPS[level]+' before placing verge details')
    stones = [scan(f'MossyStonesPack_0{i}') for i in range(4)]
    chips,tufts = layout(level,plant_paths(),stones)
    meshes = {path:u.load_asset(path) for path in [*chips,*tufts]}
    for path,mesh in meshes.items():
        if not mesh:
            raise RuntimeError(path)
    old = [a for a in actors.get_all_level_actors()
           if a.actor_has_tag(TAG) and str(a.get_folder_path())==FOLDER]
    if old:
        actors.destroy_actors(old)
    for batch,end,wind in [(chips,3300,0),(tufts,2350,1500)]:
        for path,points in batch.items():
            obj = spawn(u.Actor,'Verge '+meshes[path].get_name(),FOLDER)
            obj.set_editor_property('tags',[TAG])
            group = u.DaleEditing.plant_group(obj,meshes[path],[transform(*p) for p in points],
                                              end,False,False)
            if not group:
                raise RuntimeError(path)
            if wind:
                group.set_evaluate_world_position_offset(True)
                group.set_world_position_offset_disable_distance(wind)
    u.log(f'TRAIL VERGE {level}: {sum(map(len,chips.values()))} stones, '
          f'{sum(map(len,tufts.values()))} tufts')
