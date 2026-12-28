"""Plant the outer woods and high road in the open Hearth Vale level."""
import sys
from bisect import bisect_right
from collections import defaultdict
from functools import lru_cache
from math import hypot, sin
from pathlib import Path
from random import Random

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import hearth_verge
from hearth_survey import ground, terrain_axes

MAP = '/Game/Hearth/Hearth'
TAG = 'HearthRidgeWood'
OAK = hearth_verge.OAK
XS, YS = terrain_axes()

# Traces follow crests and the sheltered shelves below them. Half-width,
# spacing along the trace, mature height, conifer share and stations in metres.
WEST = [
    (46, 2.2, 21, .57, [(-270,-381),(-147,-353),(-68,-337),(12,-315),(99,-281)]),
    (49, 2.7, 24, .70, [(-104,-557),(-2,-521),(97,-485),(188,-456),(315,-539),(431,-503)]),
    (39, 1.4, 20, .44, [(54,-403),(146,-398),(233,-363),(298,-332),(340,-335),(394,-298)]),
    (43, 1.3, 23, .61, [(333,-423),(406,-435),(458,-413),(536,-385),(575,-377),(641,-359)]),
    (42, 1.6, 25, .62, [(618,-452),(740,-434),(815,-411),(879,-395),(965,-368)]),
    (32, 2.2, 15, .52, [(-34,-171),(56,-204),(133,-237),(207,-262),(271,-285)]),
    (47, 2.1, 18, .36, [(159,-187),(231,-206),(319,-239),(430,-215),(535,-264),
                           (622,-232),(693,-260),(789,-225),(867,-315),(957,-298)]),
    (28, 2.0, 14, .33, [(109,-117),(218,-125),(284,-124),(351,-98),(418,-111),
                           (486,-99),(573,-113),(632,-141),(727,-72)]),
]
EAST = [
    (39, 2.1, 21, .48, [(-268,240),(-166,275),(-60,312),(27,331),(114,346)]),
    (45, 2.0, 23, .64, [(-152,369),(-44,402),(29,427),(95,441),(163,467),(259,484)]),
    (44, 1.5, 19, .43, [(75,230),(119,246),(193,258),(278,291),(327,302),(394,262)]),
    (40, 1.4, 22, .62, [(161,347),(252,368),(306,387),(367,396),(421,428),(496,416)]),
    (43, 1.5, 24, .55, [(396,314),(479,326),(538,331),(604,377),(686,392),(765,374)]),
    (51, 2.1, 23, .71, [(396,504),(502,528),(624,567),(763,492),(834,513),(943,454)]),
    (49, 1.8, 18, .39, [(317,192),(394,211),(521,199),(602,238),(703,268),
                           (771,283),(859,325),(920,343),(973,323)]),
    (29, 2.2, 14, .38, [(97,122),(202,101),(289,102),(378,106),(465,114),
                           (554,97),(598,119),(670,84),(789,145)]),
]
BACK = [
    (55, 2.8, 19, .38, [(-147,-272),(-185,-167),(-138,-113),(-151,-22),(-108,84),(-159,188),(-99,248)]),
    (62, 2.8, 21, .54, [(-346,-438),(-302,-297),(-353,-171),(-363,-89),(-312,21),
                           (-281,133),(-312,226),(-359,406),(-272,469)]),
    (66, 3.4, 22, .67, [(-208,-452),(-473,-417),(-487,-207),(-450,11),(-446,293),(-411,512),(-133,478)]),
    (41, 2.5, 15, .46, [(770,-246),(709,-103),(634,-24),(633,49),(701,122),(742,254)]),
    (64, 3.5, 19, .58, [(930,-331),(866,-199),(881,-53),(817,127),(900,308)]),
]


@lru_cache(maxsize=65536)
def vertex(i, j):
    return ground(XS[i], YS[j])


def surface(x, y):
    # Match the diagonal in DaleEditing::ImportGrid. Between samples on a
    # five-metre cell the continuous survey can miss the rendered slope by metres.
    i, j = bisect_right(XS, x)-1, bisect_right(YS, y)-1
    u = (x-XS[i])/(XS[i+1]-XS[i])
    v = (y-YS[j])/(YS[j+1]-YS[j])
    a, d = vertex(i,j), vertex(i+1,j+1)
    if u > v:
        return (1-u)*a + (u-v)*vertex(i+1,j) + v*d
    return (1-v)*a + (v-u)*vertex(i,j+1) + u*d


def layout(paths, traces, seed):
    rng = Random(seed)
    rand = rng.uniform
    spruce, fir = paths['trees']
    sizes = {OAK:4.53, spruce:9.75, fir:16.72}
    batch = defaultdict(list)
    for width, spacing, peak, pines, line in traces:
        for (a,b),(c,d) in zip(line, line[1:]):
            length = hypot(c-a,d-b)
            dx, dy = (c-a)/length, (d-b)/length
            for _ in range(round(length/spacing)):
                t = rand(0,length)
                across = rng.triangular(-width,width,0)
                x, y = a+dx*t-dy*across, b+dy*t+dx*across
                if not (-524<x<984 and abs(y)<624) or (-90<x<602 and abs(y)<78):
                    continue
                # Thin the outer fringe and let the taller evergreens emerge
                # in uneven stands above the lower deciduous canopy.
                fringe = abs(across)/width
                grove = sin(.077*x+.039*y) * sin(.081*y-.024*x)
                if rng.random() < fringe*(.43-.34*grove):
                    continue
                key = rng.choice([spruce,spruce,fir]) if rng.random()<pines+.22*grove else OAK
                h = peak*rand(.65,1.12)*(1-.31*fringe+.16*grove)
                scale = h/sizes[key]
                span = scale*rand(.91,1.24)
                z = surface(x,y)-.065*h
                batch[key].append((x,y,z,rand(-180,180),span,span,scale))
                if rng.random() < (.46 if abs(y)<200 else .17):
                    bush = rng.choice(paths['shrubs'])
                    for _ in range(rng.randint(3,6)):
                        px, py = x+rand(-7,7), y+rand(-5,5)
                        size = rand(.64,1.83)
                        batch[bush].append((px,py,surface(px,py)-.22*size,rand(-180,180),
                                            size*1.24,size,size*rand(.79,1.08)))
    return batch


def apply():
    import unreal as u
    from dale import actors, editor, levels, plant_paths, save, spawn, transform, xyz, Rot

    if not editor.get_editor_world().get_path_name().startswith(MAP+'.'):
        raise RuntimeError('Load Hearth Vale first')
    paths = plant_paths()
    old = [a for a in actors.get_all_level_actors() if a.actor_has_tag(TAG)]
    if old:
        actors.destroy_actors(old)
    mesh_tools = u.get_editor_subsystem(u.StaticMeshEditorSubsystem)
    for folder, traces, seed in [('West ridges', WEST, 8103), ('East ridges', EAST, 4186),
                                 ('Outer saddles', BACK, 5120)]:
        for path, points in layout(paths,traces,seed).items():
            mesh = u.load_asset(path)
            if not mesh:
                raise RuntimeError(path)
            obj = spawn(u.Actor,folder+' '+mesh.get_name(),folder)
            obj.set_editor_property('tags',[TAG])
            tree = path not in paths['shrubs']
            placements = [transform(*p) for p in points]
            group = u.DaleEditing.plant_group(obj,mesh,placements,0 if tree else 27500,False,tree)
            if not group:
                raise RuntimeError(path)
            group.set_evaluate_world_position_offset(True)
            group.set_world_position_offset_disable_distance(9600 if tree else 5400)
            # Keep a three-dimensional crown on the skyline instead of the last billboard.
            if tree and mesh_tools.get_lod_count(mesh)>=3:
                group.set_forced_lod_model(2)
            u.log(f'HEARTH RIDGE {folder} {mesh.get_name()}: {len(points)}')
    vertex.cache_clear()
    hearth_verge.apply()
    editor.set_level_viewport_camera_info(xyz(0,0,9.68),Rot(0,4,2))
    levels.editor_set_game_view(True)
    save()
    u.log('RIDGE SAVED')


if __name__ == '__main__':
    apply()
