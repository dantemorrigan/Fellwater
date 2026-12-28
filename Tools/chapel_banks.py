"""Moonfall trail margins. The caller opens and saves the existing level."""
from math import atan, cos, degrees, radians, sin

import unreal as u
import dale
import moonfall
from moonfall_survey import ground

TAG = 'MoonfallWoodlandBanks'
FOLDER = 'Ground detail/Chapel banks'


def install():
    moonfall.require_map()
    plants = dale.plant_paths()
    previous = [a for a in dale.actors.get_all_level_actors()
                if a.actor_has_tag(TAG) and str(a.get_folder_path()) == FOLDER]
    count = 0

    def bed(path, marks, sink, distance, shadow=True, material=None, upright=False):
        """Each mark in metres specifies x, y, yaw, scale and vertical proportion."""
        nonlocal count
        mesh = u.load_asset(path)
        if not mesh:
            raise RuntimeError(path)
        points = []
        for x,y,yaw,k,h in marks:
            pitch = roll = 0.
            if not upright:
                # Fit the local plane across the footprint so long roots sit in the bank.
                r = max(.055, .34*k)
                dx,dy = r*cos(radians(yaw)), r*sin(radians(yaw))
                pitch = degrees(atan((ground(x+dx,y+dy)-ground(x-dx,y-dy))/(2*r)))
                roll = degrees(atan((ground(x+dy,y-dx)-ground(x-dy,y+dx))/(2*r)))
            points.append(dale.transform(x,y,ground(x,y)-k*sink,yaw,k,k,k*h,pitch,roll))
        owner = dale.spawn(u.Actor,mesh.get_name().removeprefix('SM_'),FOLDER)
        owner.set_editor_property('tags',[TAG])
        group = u.DaleEditing.plant_group(owner,mesh,points,distance,shadow,False)
        if not group:
            raise RuntimeError(path)
        if material:
            finish = u.load_asset(material)
            if not finish:
                raise RuntimeError(material)
            group.set_material(0,finish)
        count += len(points)

    # The first slab sits alone to the left of the trail. Continue the seam
    # around its back, break it under the oak and pick it up above the bend.
    bed(dale.scan('IcelandicMossyRocks'),[
        (3.48,-2.96,38,.46,.87), (4.63,-2.72,11,.36,.7), (5.98,-3.34,-18,.59,1.12),
        (2.78,1.76,-31,.43,.86), (6.73,3.56,64,.51,.94), (8.26,4.65,31,.64,1.15),
        (9.72,-1.13,158,.67,.96), (10.92,-.81,24,.47,.66), (14.88,5.95,16,.61,.94),
        (16.72,1.02,-22,.52,.8), (18.36,5.86,-42,.42,.96), (22.56,-3.47,64,.72,.92),
        (28.92,-2.52,-55,.47,.74), (-1.52,2.8,-28,.59,1.1)],.19,4200)
    bed(dale.scan('MossyEmbankmentB'),[
        (5.42,-3.01,16,.65,.91), (7.96,4.05,201,.74,.87),
        (13.26,-.49,-13,.77,.95), (16.78,6.25,167,.68,.91),
        (19.21,.35,-13,.58,.84), (23.56,-3.98,18,.78,.84)],.15,3800)
    bed(dale.scan('MossyLog'),[
        (6.98,-3.21,12,.78,1.), (11.22,5.31,161,.84,.87),
        (15.43,-1.21,-24,.67,.91), (23.37,6.46,-22,.73,.92)],.23,3500)
    bed(dale.scan('BrokenPineStump'),[
        (3.36,2.16,131,.83,.93), (10.36,-1.63,-16,.98,.91),
        (16.68,6.42,-117,.77,1.1), (20.23,-4.08,66,.93,1.)],.14,3400)

    # Use the mesh-terrain finishes, without updating Blackwater's assets.
    bed(dale.scan('ForestRootsA'),[
        (3.57,-1.95,43,.79,.91), (6.52,-2.18,-44,.89,1.),
        (8.24,3.58,89,.81,1.), (13.38,4.51,-32,.76,.95),
        (16.32,1.96,52,.77,.94), (18.82,5.52,-41,.68,.85)],
        .086,2700,material='/Game/Blackwater/M_WetForestRootsA')
    bed(dale.scan('ForestRootsB'),[
        (2.63,.93,-17,.72,1.), (4.85,-1.52,47,.64,.95),
        (7.43,2.94,-51,.81,.9), (10.25,.41,73,.91,.86),
        (14.51,1.73,-33,.82,.88), (17.29,5.27,143,.63,.89),
        (22.84,-3.22,49,.91,.98)],.084,2700,material='/Game/Blackwater/M_WetForestRootsB')

    # Uneven silhouettes at the edges of the opening. The chimney, moon,
    # porch and the route around the back to the torch stay clear.
    bed(plants['trees'][0],[
        (5.17,-4.62,41,.44,1.23), (5.54,-3.97,-113,.19,.94),
        (4.19,4.66,-27,.24,1.09), (4.51,3.29,98,.16,.89),
        (9.67,5.36,57,.55,1.17), (10.87,5.68,-92,.25,1.11),
        (12.87,-3.21,122,.37,1.15), (14.11,-2.03,19,.21,.94),
        (18.42,7.17,-121,.32,1.13), (21.12,-5.68,72,.41,1.07)],.26,6600,upright=True)
    bed(plants['ferns'][0],[
        (2.42,-2.14,-13,.87,.9), (3.17,-2.59,153,.79,1.17), (4.45,-2.12,-69,.56,.84),
        (2.06,1.09,104,.95,1.07), (2.97,1.39,-37,.66,.71), (3.42,2.53,169,.83,1.06),
        (5.51,2.47,-77,.76,.97), (6.43,-2.78,51,.92,1.12), (7.56,-1.95,-135,.72,.92),
        (8.57,3.27,-66,.84,1.), (10.51,-.52,45,.93,.89), (11.48,4.18,81,.68,.79),
        (14.01,4.79,-7,.88,1.03), (15.82,1.48,26,.98,1.), (16.63,5.74,171,.71,1.09),
        (18.83,1.59,-74,.81,.93), (19.68,5.67,69,.72,.96), (22.98,-2.57,14,.78,1.),
        (24.1,4.51,85,.81,.96), (28.94,-1.69,54,.74,.79), (-1.32,1.86,117,.73,1.)],
        .047,3000,upright=True)
    bed(plants['ferns'][1],[
        (2.78,-2.04,173,.51,.84), (3.79,-2.44,72,.59,.92), (4.99,-1.96,-32,.71,1.15),
        (1.97,.61,-72,.64,.82), (3.17,1.96,9,.82,1.23), (4.18,1.13,-23,.6,.74),
        (5.83,-1.36,92,.55,.89), (7.13,3.18,128,.92,.96), (9.79,-.39,8,.66,.82),
        (10.39,4.44,-84,.81,.91), (12.73,.88,22,.85,1.12), (13.61,1.36,116,.5,.69),
        (15.93,5.29,34,.86,.97), (17.65,1.37,12,.68,.93), (18.65,5.12,98,.58,.86),
        (19.38,1.26,61,.71,.93), (19.91,5.32,-29,.6,.79), (21.73,-2.84,78,.79,.95),
        (24.7,4.19,111,.76,.98), (29.42,-2.22,124,.91,.87)],.044,2900,upright=True)

    # Moss pillows trap sticks and low rosettes on the inside of each turn.
    bed(dale.scan('IcelandicMossClusters_06'),[
        (2.56,-1.87,52,.61,.69), (3.09,-2.11,97,.76,.86), (3.62,-2.24,-67,.72,.61),
        (3.88,-1.76,34,.5,.79), (4.09,-1.93,91,.68,.91), (4.6,-1.53,-9,.64,.68),
        (2.82,.48,-52,.68,.86), (3.79,.81,11,.57,.82), (4.12,1.51,54,.79,.95),
        (5.63,-1.09,108,.57,.69), (7.35,2.57,87,.78,.73), (9.63,.86,-53,.6,.88),
        (11.12,3.49,124,.67,.74), (14.95,1.81,67,.73,.9), (17.88,5.21,-59,.6,.77),
        (18.78,2.18,71,.62,.72), (19.22,1.87,-41,.79,.88), (19.49,5.11,73,.58,.69),
        (20.02,5.28,-134,.78,.81)],.046,2200,False)
    bed(plants['herbs'][-1],[
        (2.18,-1.97,94,.73,.91), (2.92,-1.81,-22,.9,1.), (3.23,-1.69,71,.86,1.14),
        (3.89,-1.43,31,.62,.93), (4.28,-1.42,124,.8,.91), (2.07,.54,-61,.92,1.08),
        (3.38,.6,85,.99,.91), (3.85,.43,-54,.69,1.03), (5.12,1.21,133,.92,1.),
        (5.32,1.32,77,.78,1.13), (5.67,-.76,32,.96,.89), (6.72,2.17,-9,.81,1.12),
        (7.95,.53,154,.99,.98), (9.14,2.98,84,.92,1.), (9.81,3.08,26,.83,1.08),
        (12.36,1.76,165,.7,.8), (13.81,4.09,89,.91,.93), (16.83,2.44,-57,.88,.95),
        (18.45,2.29,19,.72,1.09), (18.92,4.77,76,.84,.97), (19.34,4.91,-84,.97,.89),
        (19.6,1.69,73,.82,1.08)],.018,1900,False)
    bed('/Game/Megascans/3D_Plants/DeadBranches/SM_DeadBranches_01',[
        (2.55,-1.62,68,.73,1.), (3.08,-1.81,119,.95,1.), (3.23,-1.54,-113,.58,.88),
        (3.59,-1.53,24,.76,.99), (4.29,-1.16,21,.61,.93), (2.73,-.19,-7,.71,1.),
        (3.31,.13,52,.81,1.), (4.56,.47,93,.75,.91), (5.12,-.93,62,.88,.91),
        (6.06,1.61,-15,.82,1.), (8.33,.95,43,.88,.97), (10.31,3.12,126,.94,1.),
        (14.83,2.41,92,.72,.87), (16.94,4.27,21,.81,.95), (18.55,2.62,-29,.76,.94),
        (19.41,4.41,34,.58,.91)],.009,1700,False)

    if previous:
        dale.actors.destroy_actors(previous)
    u.log(f'Moonfall banks: {count} decorative instances in {FOLDER}')
