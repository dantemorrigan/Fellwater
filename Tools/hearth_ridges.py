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
from hearth_survey import PLOTS, ground, offset, terrain_axes
from topography import smooth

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


def forest_margin(x, y):
    """Clearance from the village, road and Blackspire courts."""
    village = max(-9-x, x-111, abs(y)-37)
    keep = max(455-x, x-578, abs(y)-48)
    margin = min(village, keep)
    if -63 < x < 478 and abs(y) < 58:
        margin = min(margin, offset(x,y)-5.8)
    return margin


class Trunks:
    """Nine neighbouring buckets cover every spacing query up to 8 m."""
    def __init__(self):
        self.cells = defaultdict(list)
        self.count = 0

    def add(self, x, y):
        self.cells[int(x//8),int(y//8)].append((x,y))
        self.count += 1

    def nearby(self, x, y, radius):
        i,j = int(x//8),int(y//8)
        limit = radius*radius
        for m in (i,i-1,i+1):
            for n in (j,j-1,j+1):
                for a,b in self.cells.get((m,n),()):
                    if (x-a)**2+(y-b)**2 <= limit:
                        return True
        return False


def survey(trunks):
    # Independent of the random placement samples. The final four metres
    # at the mesh boundary are reserved for crown and root overhang.
    total = gaps = 0
    for x in range(-536,997,3):
        for y in range(-636,637,3):
            if forest_margin(x,y) <= 0:
                continue
            total += 1
            if not trunks.nearby(x,y,8.):
                gaps += 1
    return f'{trunks.count} trees, {gaps}/{total} forest samples over 8 m from a trunk'


def woodland(paths, trunks):
    """Grow varying stands around existing trunks, then close residual gaps."""
    spruce, fir = paths['trees']
    sizes = {OAK:4.53, spruce:9.75, fir:16.72}
    batches = defaultdict(list)
    rng = Random(72419)
    rand = rng.uniform

    def plant(x,y,gap):
        if trunks.nearby(x,y,gap):
            return
        margin = forest_margin(x,y)
        if margin <= 0:
            return
        # Taller fir ribbons on exposed crests, spreading oak and fuller
        # spruce on lower ground. Keep their crown widths above the spacing.
        z = surface(x,y)
        stand = .5 + .26*sin(.047*x+.018*y) + .24*sin(.072*y-.031*x)
        height = rand(12.4,18.6) + 4.8*stand
        height = min(height, 3.4+margin*1.22)
        if 0 < x < 470 and abs(y)<45:
            # When a hill already hides the threshold, keep a low copse
            # in front of the towers rather than clearing the whole hill.
            height = max(2.6+stand, hearth_verge.crown_limit(x,y,z,height))
        species = rng.random()
        if species < .60-.36*stand or height < 6:
            key,spread = OAK,rand(.97,1.17)
        elif species > .92 and height > 14:
            key,spread = fir,rand(1.43,1.76)
        else:
            key,spread = spruce,rand(1.13,1.44)
        k = height/sizes[key]
        width = k*spread
        batches[key].append((x,y,z-.064*height,rand(-180,180),width,width*rand(.9,1.08),k))
        trunks.add(x,y)

        # Low thorn patches occupy the open space beneath narrow crowns.
        # Anchor each root separately on the actual triangulated hillside.
        if rng.random() < (.79 if key!=OAK else .42):
            for _ in range(1 + int(rng.random()<.36)):
                px,py=x+rand(-4,4),y+rand(-4,4)
                if not (-539 < px < 999 and abs(py)<639) or forest_margin(px,py)<.5:
                    continue
                size = rand(.86,1.97)
                batches[rng.choice(paths['shrubs'])].append((
                    px,py,surface(px,py)-.21*size,rand(-180,180),size*1.25,size,size*.92))

    # Variable-radius Poisson placement. The main valley needs a tighter
    # canopy than the distant saddles. Jitter the second pass so it cannot
    # produce rows, and keep existing artist-placed trees in both passes.
    for _ in range(243000):
        x,y = rand(-536,996),rand(-636,636)
        outer = smooth(0,180,max(-150-x,x-685,abs(y)-310))
        plant(x,y,rand(3.75,4.95)+1.5*outer)
    for x in range(-536,997,3):
        for y in range(-636,637,3):
            if not trunks.nearby(x,y,6.55) and forest_margin(x,y)>0:
                px,py = x+rand(-.85,.85),y+rand(-.85,.85)
                if forest_margin(px,py)<=0:
                    px,py = x,y
                plant(px,py,5.2)

    # The open wedge behind the first cottage is inside the village reserve.
    # Step down from the ridgeline towards the overlook, leaving its view open.
    for key,x,y,h in [
        (spruce,-6,27,16), (OAK,-3,18,13), (OAK,-5,10,9),
        (spruce,1,12,7), (OAK,4,22,11), (spruce,3,32,15),
        (OAK,8,15,7.8), (spruce,10,27,10), (OAK,13,33,13),
        (OAK,14,20,9), (spruce,17,14,6), (OAK,19,28,10),
        (spruce,23,22,8), (OAK,25,33,11), (spruce,31,29,8),
        (OAK,1,-18,10), (spruce,6,-26,14), (OAK,14,-24,9),
        (spruce,49,32,9), (OAK,68,28,8), (OAK,94,22,11),
    ]:
        if trunks.nearby(x,y,3.6):
            continue
        k = h/sizes[key]
        batches[key].append((x,y,surface(x,y)-.06*h,rand(-180,180),1.19*k,1.09*k,k))
        trunks.add(x,y)

    # Thorn brakes run across the exposed banks below the switchbacks.
    # Keep them below the view to the keep, even where the hill hides its base.
    for a,b,length,width in [
        (7,20,15,10), (17,30,11,6), (4,-24,10,9),
        (255,-19,17,8), (284,-18,19,10), (313,-10,22,11),
        (332,5,14,10), (353,4,11,7), (387,-3,16,7),
        (239,76,13,9), (289,105,19,11), (326,98,16,12),
    ]:
        for _ in range(round(length*width*.42)):
            dx,dy = rand(-1,1),rand(-1,1)
            x,y = a+dx*length,b+dy*width
            if dx*dx+dy*dy>1 or offset(x,y)<3.8:
                continue
            if x<110 and any(hypot(x-px,y-py)<5.7*k+2 for px,py,_,k,_ in PLOTS):
                continue
            size=rand(.68,1.64)
            batches[rng.choice(paths['shrubs'])].append((
                x,y,surface(x,y)-.16*size,rand(-180,180),size*1.4,size,size*.81))
    return batches


def fill_clearings():
    """Refresh only the secondary forest. Caller saves the Hearth map."""
    import unreal as u
    import hearth_canopy
    from dale import actors, editor, plant_paths, spawn, transform
    if not editor.get_editor_world().get_path_name().startswith(MAP+'.'):
        raise RuntimeError('Load Hearth Vale first')
    tag = 'HearthOuterHeath'
    old = []
    original, retained = Trunks(), Trunks()
    for actor in actors.get_all_level_actors():
        replacing = actor.actor_has_tag(tag)
        if replacing:
            old.append(actor)
        for group in actor.get_components_by_class(u.InstancedStaticMeshComponent):
            mesh = group.get_editor_property('static_mesh')
            if not mesh or not mesh.get_name().startswith(('tree_small_02','spruce_')):
                continue
            for i in range(group.get_instance_count()):
                p = group.get_instance_transform(i,world_space=True).translation
                original.add(p.x*.01,p.y*.01)
                if not replacing:
                    retained.add(p.x*.01,p.y*.01)
    u.log('HEARTH before: '+survey(original))
    paths = plant_paths()
    batches = woodland(paths,retained)
    u.log('HEARTH after: '+survey(retained))
    if old:
        actors.destroy_actors(old)
    for path,points in batches.items():
        tree = path not in paths['shrubs']
        mesh = u.load_asset(path)
        obj = spawn(u.Actor,'Heath '+mesh.get_name(),'Outer heath')
        obj.set_editor_property('tags',[tag])
        placements = [transform(*point) for point in points]
        group = u.DaleEditing.plant_group(obj,mesh,placements,0 if tree else 65000,False,tree)
        if not group or group.get_instance_count()!=len(points):
            raise RuntimeError(path)
        group.set_world_position_offset_disable_distance(6300 if tree else 3900)
        u.log(f'OUTER HEATH {mesh.get_name()}: {len(points)}')
    hearth_canopy.install()
    vertex.cache_clear()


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
    fill_clearings()
    editor.set_level_viewport_camera_info(xyz(0,0,9.68),Rot(0,4,2))
    levels.editor_set_game_view(True)
    save()
    u.log('RIDGE SAVED')


if __name__ == '__main__':
    apply()
