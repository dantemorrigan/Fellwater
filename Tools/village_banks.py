"""Hearth Vale details in survey metres. The caller opens and saves Hearth."""
from collections import defaultdict
from math import atan, cos, degrees, radians, sin

import unreal as u
from dale import actors, editor, plant_paths, scan, spawn, transform
from trail_verges import terrain

FOLDER = 'Village banks'
TAG = 'HearthVillageBanks'
IVY = '/Game/Megascans/3D_Plants/CreeperIvy/SM_CreeperIvy_02'
MOSS = scan('IcelandicMossClusters_02')


def eaves(batch, cottages):
    # Coordinates along the projecting gable rafters of Cottage.blend.
    # The first croft shows its unlit rear gable from the overlook.
    for number, end, trails in [
            (1, 1, [(-3.84,1.45),(-3.66,2.5),(-3.48,1.87),(-3.27,.91),
                     (-2.69,1.15),(-2.58,.66),(-.97,.97),(-.78,1.83),
                     (-.6,.75),(1.6,.84),(1.73,1.6),(1.87,1.22),
                     (2.11,2.34),(2.26,1.7),(2.44,.8),(3.86,.93)]),
            (2,-1, [(-2.34,.92),(-2.18,1.78),(-1.97,1.14),(2.9,.67),
                     (3.09,1.7),(3.31,1.08),(3.48,2.38),(3.61,.95)]),
            (4,-1, [(-3.45,1.23),(-3.31,1.84),(-3.09,.75),(-.64,1.13)]),
            (6, 1, [(2.38,1.2),(2.56,1.81),(2.75,2.4),(2.88,1.5),(3.04,.73)]),
            (11,-1,[(-3.78,1.73),(-3.58,1.14),(-3.33,1.77),(1.5,1.06)])]:
        house = cottages.get(f'Croft {number:02d}')
        if not house:
            continue
        base = house.get_actor_location()
        scale = house.get_actor_scale3d()
        yaw = house.get_actor_rotation().yaw
        c, s = cos(radians(yaw)), sin(radians(yaw))
        for i, (along, length) in enumerate(trails):
            x, y = end*5.62*scale.x, along*scale.y
            z = base.z*.01 + (6.67-abs(along))*scale.z
            a = base.x*.01 + x*c - y*s
            b = base.y*.01 + x*s + y*c
            # Moss wraps the edge of the slate. The ivy scan grows along +Z.
            batch[IVY].append(transform(a,b,z,yaw+82+12*(i%3),1.81,1.42,
                                        -length*scale.z,(-5,8,1,-9)[i%4]))
            if i%2 == 0:
                batch[MOSS].append(transform(a,b,z+.05,yaw,.5,.59,.69,
                                              roll=45 if along>0 else -45))


def planting(paths):
    trees, banks, shrubs, ferns, litter = (defaultdict(list) for _ in range(5))
    ground = terrain('Hearth')
    spruce, fir = paths['trees']
    # A close left frame, then small groups behind the roofs. Keep the
    # winding road, the moon and Blackspire visible between the crowns.
    for mesh,x,y,yaw,height in [
            (spruce,4.86,-5.34,133,10.8),(spruce,20.1,-16.7,-24,15.1),
            (spruce,23.7,-14.5,83,12.5),(fir,26.4,-11.8,42,13.4),
            (spruce,34.8,-11.9,-95,9.7),(spruce,38.6,16.6,15,11.6),
            (spruce,52.8,12.85,107,13.4),(fir,53.2,-15.83,-84,16.3),
            (spruce,55.8,-17.3,18,10.9),(spruce,88.,17.6,-52,12.7)]:
        k = height/(9.75 if mesh==spruce else 16.72)
        w = k*(.88 if x<6 else 1.13 if mesh==spruce else 1.52)
        trees[mesh].append(transform(x,y,ground(x,y)-.024*height,yaw,w,w,k))

    def bed(batch, mesh, x, y, yaw, size, height, sink):
        # Align the long and short axes with the actual terrain triangles.
        reach = min(.56, .61*size)
        a, b = reach*cos(radians(yaw)), reach*sin(radians(yaw))
        pitch = degrees(atan((ground(x+a,y+b)-ground(x-a,y-b))/(2*reach)))
        roll = degrees(atan((ground(x+b,y-a)-ground(x-b,y+a))/(2*reach)))
        batch[mesh].append(transform(x,y,ground(x,y)-sink*size,yaw,size,size,height,pitch,roll))

    # Broken stone lip in front of the paddock, then shorter, lower
    # shelves on the opposite bends and at the mouth of the high road.
    for x,y,yaw,size,height in [
            (5.62,-1.33,21,.91,1.24),(9.44,.61,11,.66,.8),
            (13.9,6.58,-11,.76,.68),(26.42,1.04,-31,.94,1.14),
            (37.7,-9.08,165,.77,.87),(53.82,-.63,29,.66,.96),
            (73.15,7.1,-3,.84,.56),(213.4,-26.25,159,.76,1.11),
            (451.82,8.16,-34,1.02,.87)]:
        bed(banks,scan('MossyEmbankmentB'),x,y,yaw,size,height,.17)
    for x,y,yaw,size,height in [
            (2.68,-1.49,12,.39,.83),(3.64,-1.34,-67,.62,1.26),
            (4.67,-.57,31,.44,.91),(7.26,.07,84,.59,1.03),
            (5.42,5.65,17,.53,.82),(6.35,6.42,-65,.71,1.12),
            (8.73,6.84,-29,.36,.71),(12.72,6.8,124,.43,.62),
            (22.54,3.03,57,.66,.93),(28.26,-.34,15,.52,.7),
            (39.89,-9.35,-33,.46,.62),(50.25,-8.85,77,.58,1.01),
            (51.18,-8.96,29,.41,.8),(55.47,.14,-42,.54,.86),
            (76.32,1.03,73,.53,.87),(215.31,-26.44,47,.68,1.32),
            (217.17,-21.49,85,.47,.92),(453.42,6.78,38,.62,.83)]:
        bed(banks,scan('IcelandicMossyRocks'),x,y,yaw,size,height,.19)
    for x,y,yaw,size in [(4.8,-2.2,51,.83),(8.83,7.53,17,.8),(51.39,-9.15,82,1.04)]:
        banks[scan('BrokenPineStump')].append(transform(x,y,ground(x,y)-.1,yaw,size,size,size))

    for x,y,yaw,k in [
            (3.87,-2.59,80,.94),(5.61,-2.68,-52,.82),(6.58,-1.78,19,.55),
            (7.48,-2.44,178,.89),(10.35,-1.65,-60,.93),(10.62,-2.8,76,1.02),
            (6.98,6.16,89,.77),(9.96,8.18,4,.51),(10.82,8.63,-48,.84),
            (18.26,6.32,-15,.69),(22.77,4.42,34,.96),(24.63,4.74,148,.68),
            (25.48,4.27,-73,.82),(27.1,2.38,11,.59),(33.23,-9.07,77,1.08),
            (38.57,-10.41,-58,.89),(41.1,-1.45,121,.77),(42.31,-1.19,-5,.62),
            (53.94,.26,22,.85),(56.65,2.42,156,1.07),(63.24,-2.97,20,.67),
            (65.72,-2.79,93,.87),(70.28,10.42,36,.82),(77.86,-.32,168,.63)]:
        shrubs[paths['shrubs'][int(x)%2]].append(transform(x,y,ground(x,y)-.13*k,yaw,k,k,.94*k))

    # Individual fern fans and their lower companions at the foot of the stone.
    for x,y,yaw,k in [
            (1.62,-1.41,32,.87),(2.4,-1.03,64,.62),(3.28,-.59,164,1.04),
            (4.21,-.32,-7,.84),(5.33,.02,17,1.03),(6.74,.49,154,.98),
            (7.89,.95,77,.74),(9.76,1.68,-54,.66),(3.1,3.89,88,.77),
            (4.34,4.51,-176,.92),(5.4,4.85,39,.82),(7.2,5.72,-86,1.12),
            (11.48,6.13,-12,.78),(15.55,5.61,37,.96),(20.57,3.55,81,.85),
            (22.61,2.42,-77,1.04),(25.66,.89,23,.84),(28.18,-.61,48,.8),
            (34.28,-7.89,65,1.12),(38.69,-8.5,42,.78),(43.73,-4.37,62,.93),
            (49.16,-8.31,-22,.84),(50.85,-8.13,52,1.03),(52.96,-1.58,-124,.81),
            (55.71,-.21,24,.74),(61.91,-1.53,93,1.07),(215.16,-25.95,134,.93)]:
        ferns[paths['ferns'][0]].append(transform(x,y,ground(x,y)-.046,yaw,k,k,k))
        a,b = x+.44*k*cos(radians(yaw)), y+.44*k*sin(radians(yaw))
        ferns[paths['ferns'][1]].append(transform(a,b,ground(a,b)-.038,yaw+65,.6*k,.6*k,.71*k))
        bed(litter,MOSS,x-.25,y+.12,yaw,.69*k,.63*k,.047)
    for x,y,yaw,k in [(1.55,-.65,27,.33),(2.42,2.37,62,.23),(3.74,.36,14,.42),
                      (4.93,3.96,-29,.25),(6.57,1.7,7,.37),(8.49,5.11,-16,.46),
                      (17.11,3.72,61,.29),(25.48,.04,-38,.37),(50.74,-6.6,48,.34)]:
        bed(litter,scan('Branch_00'),x,y,yaw,k,k,.016)
    return trees,banks,shrubs,ferns,litter


def install():
    if not editor.get_editor_world().get_path_name().startswith('/Game/Hearth/Hearth.'):
        raise RuntimeError('Open Hearth Vale first')
    level = actors.get_all_level_actors()
    trees,banks,shrubs,ferns,litter = planting(plant_paths())
    roofs = defaultdict(list)
    eaves(roofs, {a.get_actor_label():a for a in level if str(a.get_folder_path())=='Crofts'})
    groups = [(trees,0,True,7000),(banks,9800,True,0),(shrubs,9000,True,4200),
              (ferns,4300,True,3000),(litter,2400,False,0),(roofs,6500,False,0)]
    meshes = {path:u.load_asset(path) for batch, *_ in groups for path in batch}
    for path,mesh in meshes.items():
        if not mesh:
            raise RuntimeError(path)
    old = [a for a in level if a.actor_has_tag(TAG) and str(a.get_folder_path())==FOLDER]
    if old:
        actors.destroy_actors(old)
    for batch,end,shadow,wind in groups:
        for path,points in batch.items():
            mesh = meshes[path]
            obj = spawn(u.Actor,('Eaves ' if batch is roofs else 'Banks ')+mesh.get_name(),FOLDER)
            obj.set_editor_property('tags',[TAG])
            group = u.DaleEditing.plant_group(obj,mesh,points,end,shadow,False)
            if not group:
                raise RuntimeError(path)
            if wind:
                group.set_evaluate_world_position_offset(True)
                group.set_world_position_offset_disable_distance(wind)
    u.log(f'Village banks: {sum(len(p) for b,*_ in groups for p in b.values())} instances, '
          f'including {len(roofs[IVY])} ivy trails')
