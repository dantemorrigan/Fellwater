"""Roadside planting from the last cottage to the gate. Survey units are metres."""
from collections import defaultdict
from math import cos, hypot, sin
from random import Random

from hearth_survey import ground, lane, offset
from topography import smooth

OAK = '/Game/Dale/Broadleaf/tree_small_02_1k'
EDGE = 'High road - fern banks'
THORNS = 'High road - thorn cover'
TREES = 'High road - young stands'
TAG = 'HearthHighRoadVerge'

# Station, side, run along the road, depth into the bank, upper tree height.
# Concentrate the taller thickets on the inside of turns. Leave openings
# towards the entry village, the lookout at 210 and the final threshold.
STANDS = [
    (113,1,8,6,4.2), (123,-1,12,5,5.6), (128,1,13,9,4.5),
    (140,-1,9,5,3.2), (151,1,8,6,5.8), (162,-1,15,11,4.0),
    (172,1,12,7,5.0), (182,-1,8,6,3.6), (194,1,12,8,4.1),
    (201,-1,10,5,5.4), (216,1,12,10,3.7), (222,-1,11,6,5.6),
    (234,1,8,7,4.0), (245,-1,11,7,4.7), (254,1,10,5,5.2),
    (266,-1,15,12,4.8), (274,1,11,7,5.9), (284,-1,8,6,3.8),
    (294,1,11,6,4.7), (305,-1,10,5,5.1), (315,1,15,12,4.3),
    (324,-1,11,7,5.2), (335,1,9,6,4.0), (347,-1,12,8,4.3),
    (357,1,10,6,5.4), (365,-1,13,11,3.6), (377,1,12,7,4.1),
    (389,-1,9,5,4.6), (401,1,12,10,3.8), (408,-1,12,6,4.0),
    (419,1,8,5,4.4), (430,-1,10,6,3.5), (438,1,10,7,4.2),
    (444,-1,9,8,3.1), (454,1,8,5,3.7), (459,-1,7,6,3.2),
]


def roadside(x, side, margin):
    # Same painted width and gradient correction as hearth_survey.write().
    normal = hypot(1, lane(x+.5)-lane(x-.5))
    width = 1.66-.39*smooth(85,184,x)+.14*sin(x*.41)
    y = lane(x)+side*(width+margin)*normal
    return lane(x)+side*(width+margin+.09*cos(4*y+2*x))*normal


def crown_limit(x, y, z, height):
    for start in (0,210,447):
        if x <= start:
            continue
        t = (x-start)/(470-start)
        centre = lane(start)*(1-t)
        gate_width = 13-10.5*smooth(419,452,x)
        if abs(y-centre) < 1.6+gate_width*t+.58*height:
            eye = ground(start,lane(start))+1.68
            height = min(height,eye+(129-eye)*t-z-.4)
    return height


def layout(paths):
    rng = Random(718043)
    rand, pick = rng.uniform, rng.choice
    edge, thorns, trees = (defaultdict(list) for _ in range(3))
    centres = []
    fir = paths['trees'][0]
    for a,side,length,depth,peak in STANDS:
        for _ in range(round(length*depth*.24)):
            x = a+rand(-length,length)
            if not 108 < x < 465:
                continue
            y = roadside(x,side,rand(2.26,depth))
            if any((x-p)**2+(y-q)**2 < gap*gap for p,q,gap in centres):
                continue
            z = ground(x,y)
            h = crown_limit(x,y,z,rand(.55,1.03)*peak)
            if h < 1.85:
                continue
            key = fir if rng.random()<.21 else OAK
            h = min(h,(offset(x,y)-1.85)/.61)
            s = h/(9.75 if key==fir else 4.53)
            b = rand(.8,1.06)*s
            # Sample the downhill lip beneath the trunk on steep cut banks.
            base = min(z,ground(x-.19,y),ground(x+.19,y),ground(x,y+.19),ground(x,y-.19))
            trees[key].append((x,y,base-.055*h,rand(-180,180),b,b,s))
            centres.append((x,y,.61*h+.42))

    for side in (-1,1):
        # Interrupted drifts overlap in depth, with open stretches between them.
        a = 108.
        while a < 465:
            reach = rand(1.3,5.6)
            depth = rand(.69,2.7)
            for _ in range(round(reach*4)):
                x = a+rand(-reach,reach)
                if not 107<x<466:
                    continue
                margin = max(.62,depth+rand(-1.2,1.2))
                y = roadside(x,side,margin)
                z = ground(x,y)
                scale = min(rand(.38,1.02),.64*margin)
                h = crown_limit(x,y,z,1.76*scale*rand(.76,1.12))
                if h>.38:
                    thorns[pick(paths['shrubs'])].append((x,y,z-.13*scale,rand(-180,180),
                                                         scale,scale*.93,h/1.76))
            a += reach+rand(.55,3.8)

        a = 107.
        while a < 466:
            reach = rand(.47,2.15)
            family = pick([paths['ferns'],paths['shrubs'],paths['shrubs'],paths['herbs'][-1:]])
            for _ in range(round(6*reach)):
                x = a+rand(-reach,reach)
                if not 107<x<466:
                    continue
                y = roadside(x,side,rand(.38,1.03))
                s = rand(.18,.36) if family==paths['shrubs'] else rand(.35,.68)
                edge[pick(family)].append((x,y,ground(x,y)-.09*s,rand(-180,180),s,s,s*rand(.64,.94)))
            a += reach+rand(.18,1.17)
    return {EDGE:edge, THORNS:thorns, TREES:trees}


def apply():
    """Replace tagged verge groups only. The calling pass saves the map."""
    import unreal as u
    from dale import actors, editor, plant_paths, spawn, transform

    if not editor.get_editor_world().get_path_name().startswith('/Game/Hearth/Hearth.'):
        raise RuntimeError('Load Hearth Vale first')
    batches = layout(plant_paths())
    meshes = {path:u.load_asset(path) for batch in batches.values() for path in batch}
    for path,mesh in meshes.items():
        if not mesh:
            raise RuntimeError(path)
    old = [a for a in actors.get_all_level_actors()
           if str(a.get_folder_path()) in batches and a.actor_has_tag(TAG)]
    if old:
        actors.destroy_actors(old)
    for folder,end,wind in [(EDGE,8500,3800),(THORNS,0,5200),(TREES,0,7300)]:
        for path,points in batches[folder].items():
            mesh = meshes[path]
            obj = spawn(u.Actor,'Wayside '+mesh.get_name(),folder)
            obj.set_editor_property('tags',[TAG])
            placements = [transform(*point) for point in points]
            group = u.DaleEditing.plant_group(obj,mesh,placements,end,False,False)
            if not group:
                raise RuntimeError(path)
            group.set_evaluate_world_position_offset(True)
            group.set_world_position_offset_disable_distance(wind)
            if folder==TREES:
                group.set_forced_lod_model(1)
        u.log(f'HEARTH VERGE {folder}: {sum(map(len,batches[folder].values()))}')
