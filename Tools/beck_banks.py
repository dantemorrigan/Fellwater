"""Small banks of vegetation and stone around the wall, ford and upper beck."""
from collections import defaultdict
from math import atan, cos, degrees, radians, sin

import unreal as u
import dale
from topography import stream, wall, width
from trail_verges import terrain

TAG = 'FellwaterBeckBanks'
FOLDER = 'Ground detail/Beck banks'


def install():
    dale.require_level()
    old = [a for a in dale.actors.get_all_level_actors()
           if a.actor_has_tag(TAG) and str(a.get_folder_path()) == FOLDER]
    paths = dale.plant_paths()
    ground = terrain('Dale')
    canopy, shelf, under, fringe = (defaultdict(list) for _ in range(4))

    # Keep the long view through the fold. The oak shades the coping,
    # while the two broken stands on the far shore frame the silver bend.
    oak = '/Game/Dale/Broadleaf/tree_small_02_1k'
    spruce, fir = paths['trees']
    for kind,x,y,h,spread,yaw,lean in [
            (oak,4.12,-3.36,8.45,1.04,118,9), (spruce,7.32,-5.42,12.7,.89,-52,2),
            (fir,10.44,-7.19,16.3,.91,167,-3), (spruce,13.1,-5.86,8.7,.86,42,3),
            (oak,16.52,-2.96,7.7,1.16,-48,-6), (fir,21.47,-12.31,14.65,1.,131,3),
            (oak,6.82,10.13,7.46,1.09,13,-8), (fir,9.41,12.89,15.3,1.,85,4),
            (spruce,10.91,15.83,11.65,1.08,142,1), (spruce,13.24,14.92,8.96,.96,-73,-4),
            (fir,18.37,16.7,17.17,.94,-14,2), (oak,29.22,12.1,6.7,.96,89,6),
            (spruce,32.4,16.6,11.2,1.05,146,1), (fir,37.65,18.31,15.4,.96,24,-2),
            (spruce,41.23,20.7,9.85,.98,-26,-3), (oak,38.86,-8.27,8.78,1.,170,6),
            (fir,47.1,-11.32,17.8,.92,128,-2), (spruce,50.1,-10.2,12.4,.96,-12,2)]:
        k = h / {oak:4.53,spruce:9.75,fir:16.72}[kind]
        canopy[kind].append(dale.transform(x,y,ground(x,y)-.033*h,yaw,k*spread,k*spread,k,0,lean))

    def on_bank(batch, path, x, y, yaw, k, height, depth):
        r = .39*k
        a,b = r*cos(radians(yaw)),r*sin(radians(yaw))
        pitch = degrees(atan((ground(x+a,y+b)-ground(x-a,y-b))/(2*r)))
        roll = degrees(atan((ground(x+b,y-a)-ground(x-b,y+a))/(2*r)))
        batch[path].append(dale.transform(x,y,ground(x,y)-depth*k,yaw,k,k,k*height,pitch,roll))

    # Signed distances beyond the water line. Leave both banks of the ford
    # open at the Brook waypoint and keep the meadow clear for the duel.
    for x,offset,yaw,k,h in [
            (2.78,-.52,164,.61,.91), (3.89,-.37,-23,.42,.82), (5.2,.27,4,.67,1.13),
            (6.34,.63,18,.49,.92), (7.94,.34,74,.79,1.27), (8.17,-.33,174,.45,.77),
            (9.18,-.55,-8,.6,.84), (11.4,.16,-17,.44,1.02), (12.1,.62,1,.8,.89),
            (14.61,-.41,13,.54,.93), (15.42,-.39,154,.35,.85), (17.54,.7,34,.86,1.18),
            (21.85,.58,156,.71,.82), (28.33,-.51,39,.62,.85), (32.06,.54,139,.76,.84),
            (35.45,-.71,116,.85,.94), (36.8,-.73,31,.56,.8), (41.4,.7,26,.88,1.09)]:
        y = stream(x) + (width(x) if offset>0 else -width(x)) + offset
        on_bank(shelf,dale.scan('IcelandicMossyRocks'),x,y,yaw,k,h,.19)
    for x,y,yaw,k in [(4.78,9.82,18,.64),(7.18,9.96,-4,.89),(10.84,5.98,179,.54),
                      (14.9,12.43,18,.75),(16.45,6.82,172,.51),(24.25,10.41,34,.72),
                      (34.27,7.62,191,.62),(37.42,15.13,44,.78)]:
        on_bank(shelf,dale.scan('MossyEmbankmentB'),x,y,yaw,k,.89,.13)
    for x,y,yaw,k in [(3.89,-2.66,19,.77),(5.73,9.98,77,.91),(6.89,9.46,146,1.18),
                      (9.63,11.78,19,.84),(16.16,-2.43,-42,.93),(29.07,11.61,87,1.06)]:
        on_bank(shelf,dale.scan('ForestRootsA'),x,y,yaw,k,.93,.09)
    for x,y,yaw,k in [(4.1,10.12,26,.75),(13.52,12.48,-8,.91),(31.78,14.41,41,.86)]:
        on_bank(shelf,dale.scan('MossyLog'),x,y,yaw,k,1.,.22)

    # Fallen pieces fan out into the grass in front of the dry stone wall.
    for x,d,yaw,k in [(1.94,.49,-71,.18),(2.41,.53,41,.23),(2.83,.47,7,.17),
                      (5.33,.41,66,.23),(5.87,.5,134,.19),(6.18,.61,46,.11),
                      (9.34,.51,-26,.28),(11.46,.48,-75,.13),(18.78,.55,17,.25),
                      (27.62,.5,26,.32),(28.39,.6,123,.19),(33.41,.55,41,.21)]:
        on_bank(shelf,dale.scan('HovsBeachRock'),x,wall(x)+d,yaw,k,.91,.13)
    for x,y,yaw,k in [(2.31,-.91,37,1.04),(2.73,-.83,63,.78),(3.22,-.91,-23,.69),
                      (5.13,-.86,98,1.23),(5.91,-.73,42,.85),(9.66,-.19,-88,1.07),
                      (3.17,4.91,32,.8),(4.1,5.1,177,.98),(5.89,9.97,95,1.31),
                      (6.84,10.05,-119,.87),(7.75,4.47,-17,.78),(8.58,4.6,143,1.16),
                      (10.8,5.48,153,1.11),(11.68,5.75,182,.8),(12.41,12.68,61,1.17),
                      (14.6,6.64,-31,1.16),(20.15,11.23,-28,1.21),(23.66,10.84,36,.91),
                      (26.39,4.68,9,.92),(30.3,11.7,38,.8),(32.8,6.76,31,1.11)]:
        on_bank(under,paths['ferns'][0],x,y,yaw,k,1.07,.044)
        on_bank(fringe,paths['herbs'][4],x+.22,y-.08,yaw+38,.86*k,1.,.024)
        on_bank(fringe,paths['ferns'][1],x-.31,y+.15,yaw-91,.68*k,1.12,.04)
    for x,y,yaw,k in [(1.88,-.72,73,1.35),(2.1,-.51,82,1.08),(2.56,-.76,-47,1.21),
                      (3.96,2.32,22,1.15),(4.42,2.67,-91,1.36),(4.62,2.89,16,1.18),
                      (5.86,3.94,141,1.37),(6.48,3.82,64,1.09),(6.89,3.7,137,1.21),
                      (9.21,1.12,33,1.35),(9.9,1.4,-87,1.17),(11.47,3.95,39,1.38)]:
        on_bank(fringe,paths['herbs'][2],x,y,yaw,k,1.08,.021)
        on_bank(fringe,paths['herbs'][3],x+.17,y-.14,yaw+39,.8*k,1.13,.017)
    for x,y,yaw,k in [(3.13,-2.41,67,.82),(5.61,-2.92,122,1.25),(7.23,-2.3,88,.77),
                      (10.63,-2.05,43,1.13),(6.1,10.48,113,.93),(8.3,11.82,-32,1.47),
                      (8.87,11.46,42,.82),(12.24,13.74,-17,1.16),(14.66,13.73,31,.92),
                      (15.82,-2.21,48,1.3),(20.4,12.76,148,1.23),(30.31,13.42,51,1.18)]:
        under[paths['shrubs'][1]].append(dale.transform(x,y,ground(x,y)-.13*k,yaw,k,k,.94*k))

    if old:
        dale.actors.destroy_actors(old)
    total = 0
    for batch,end,shadow,wind in [(canopy,0,True,8200),(shelf,8100,True,0),
                                  (under,4600,True,3500),(fringe,2900,False,2100)]:
        for path,points in batch.items():
            mesh = u.load_asset(path)
            if not mesh:
                raise RuntimeError(path)
            obj = dale.spawn(u.Actor,mesh.get_name(),FOLDER)
            obj.set_editor_property('tags',[TAG])
            comp = u.DaleEditing.plant_group(obj,mesh,points,end,shadow,False)
            if mesh.get_name() == 'SM_ForestRootsA':
                comp.set_material(0,u.load_asset('/Game/Blackwater/M_WetForestRootsA'))
            if wind:
                comp.set_evaluate_world_position_offset(True)
                comp.set_world_position_offset_disable_distance(wind)
            total += len(points)
    u.log(f'Beck banks: {total} instances')
