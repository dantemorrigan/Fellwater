"""Finish one saved landscape in the Unreal Editor. The caller saves the map."""
from bisect import bisect_right
from math import hypot
from topography import curve, smooth
import blackwater_survey
import hearth_survey
import moonfall_survey

# Station, centre offset and half-width in metres, then depth in centimetres.
# The first route follows the foot of the wall towards the oak. Keep the track
# within the common part of the two valley grids, clear of the impact pool.
FORD = [
    (-2.8,.38,.78,0), (-.9,.19,.72,.9), (.8,.17,.75,1.95), (2.2,.5,.81,2.3),
    (3.6,.64,.82,2.45), (5.5,1.22,.73,1.9), (6.8,1.47,.85,1.1),
    (8.2,1.52,.75,1.65), (10.15,2.05,.86,2.25), (12.1,2.92,.72,1.54),
    (13.7,3.11,.82,1.93), (15.6,3.05,.71,1.2), (17.7,3.86,.77,1.58),
    (19.2,4.23,.68,0)]
# A narrow scrape on the inside of the curve. Stop before the porch incline.
CHAPEL = [
    (-.72,0,.3,0), (1.3,.07,.36,1.68), (2.6,-.11,.29,1.18),
    (4.25,.08,.38,2.18), (5.6,.16,.28,.64), (7.5,-.09,.31,1.78),
    (8.64,-.13,.35,1.94), (10.4,.02,.28,.53), (11.28,.1,.32,1.46),
    (12.85,-.07,.32,1.82), (14.12,.05,.26,.85), (15.63,.04,.34,1.8),
    (16.68,-.08,.26,0)]
# Water collects at the bend, below the two windfalls and in the hollow.
# Leave the shared road seam and the Hollow's final approach alone.
WOOD = [
    (.3,0,.34,0), (2.18,-.09,.54,1.4), (3.96,.12,.45,2.56), (6.4,.05,.38,.69),
    (7.3,-.11,.32,1.46), (9.55,.16,.52,1.24), (11.4,.09,.4,.52),
    (13.9,-.17,.53,2.17), (16.5,.09,.34,.84), (19.1,.19,.41,1.5),
    (21.4,.05,.33,.84), (23.65,-.18,.52,2.38), (26.32,.11,.42,2.61),
    (28.4,.05,.38,1.18), (30.58,-.11,.52,1.93), (33.9,-.19,.31,.44),
    (36.2,.1,.39,1.58), (38.8,.19,.45,.8), (40.77,-.1,.32,.53),
    (43.36,.12,.48,1.31), (45.22,-.07,.57,2.44), (47.5,0,.38,0)]
# The upper grid changes from 27 cm to 64 cm along X. Broader, shallower
# ruts survive that spacing. Cross both Vespers paths on the original grade.
CART = [
    (-4,0,.33,0), (2,.06,.36,1.79), (14,.01,.38,2.31), (22,-.14,.35,1.05),
    (31,-.12,.42,2.76), (39,.04,.37,1.92), (49,.08,.43,2.87), (62,.04,.35,1.5),
    (69,-.08,.4,2.84), (74,0,.34,0), (97,0,.34,0), (103,.12,.42,1.72),
    (124,.04,.51,2.23), (151,-.12,.48,1.5), (176,.04,.53,.82),
    (202,.11,.49,1.37), (215,-.03,.54,2.27), (246,-.07,.51,1.6),
    (263,.01,.58,2.12), (302,-.05,.5,.88), (323,-.13,.52,1.69),
    (347,.11,.52,1.05), (367,.05,.55,1.76), (384,.07,.48,.82),
    (405,-.08,.53,1.56), (418,.02,.49,.83), (433,.09,.51,2.11),
    (449,-.1,.5,1.72), (459,0,.47,0)]


def stations(kind):
    marks, centre = {
        'SM_Dale': (FORD, []), 'SM_HearthVale': (CART, hearth_survey.LANE),
        'SM_Moonfall': (CHAPEL, moonfall_survey.BEND),
        'SM_Blackwater': (WOOD, blackwater_survey.LINE),
        'SM_GreenThreshold': (WOOD, blackwater_survey.LINE)
    }[kind]
    offset = [(x,y) for x,y,_,_ in marks]
    points = []
    for (a,_,w,h),(b,_,r,d) in zip(marks, marks[1:]):
        n = max(1,round((b-a)/(.32 if marks is CART else .12)))
        for i in range(n):
            x = a+(b-a)*i/n
            t = smooth(a,b,x)
            y = curve(offset,x)+(curve(centre,x) if centre else 0.)
            points.append((x,y,w+(r-w)*t,h+(d-h)*t))
    x,y,w,h = marks[-1]
    points.append((x,y+(curve(centre,x) if centre else 0.),w,h))
    return points


def place(group, edits):
    group.modify()
    for i,(index,pose) in enumerate(edits):
        if not group.update_instance_transform(index,pose,True,i==len(edits)-1,True):
            raise RuntimeError('Cannot place '+group.static_mesh.get_name())


def comb_meadow(group, points):
    """Lay down only the existing blade clumps on the footpath."""
    import unreal as u
    tag = 'FellwaterFordTrack'
    tags = list(group.get_editor_property('component_tags'))
    if tag in map(str,tags):
        return 0
    root = group.static_mesh.get_bounds().origin
    root.z = 0.
    edits = []
    for index in group.get_instances_overlapping_sphere(u.Vector(830,220,0),1340,True):
        pose = group.get_instance_transform(index, True)
        p = pose.transform_location(root)
        x,y = p.x*.01,p.y*.01
        j = bisect_right(points,(x,float('inf')))
        if not 0 < j < len(points):
            continue
        a,b,w,h = points[j-1]
        c,d,r,k = points[j]
        t = (x-a)/(c-a)
        margin = abs(y-b-t*(d-b))/hypot(1,(d-b)/(c-a))
        span = w+t*(r-w)
        weight = (1.-smooth(.19*span,span+.24,margin))*smooth(0.,1.56,h+t*(k-h))
        if weight < .008:
            continue
        scale = pose.scale3d
        scale.z *= 1.-.9*weight
        pose.scale3d = scale
        edits.append((index,pose))
    if edits:
        place(group,edits)
        group.set_editor_property('component_tags', tags+[u.Name(tag)])
    return len(edits)


def rest_forest(group, terrain, tuft=False):
    """Bed the leaves, twigs and loose herbs near the hollows on the actual triangles."""
    import unreal as u
    leaf = group.static_mesh.get_name() == 'SM_BirchLeaf'
    lift = u.Vector(0,0,60)
    edits = []
    for i in range(group.get_instance_count()):
        pose = group.get_instance_transform(i,True)
        p = pose.translation
        if p.x < 30. or p.x > 4750. or abs(p.y) > 490.:
            continue
        hit = terrain.line_trace_component(p+lift,p-lift,True,False,False)
        if not hit:
            continue
        at,normal = hit[:2]
        z = at.z+(-1.8 if tuft else .28 if leaf else -.76)
        if abs(z-p.z) < .04 or abs(z-p.z) > 7.:
            continue
        if leaf or tuft:
            along = pose.transform_location(u.Vector(1,0,0))-p
            pose.rotation = u.MathLibrary.make_rot_from_zx(normal,along).quaternion()
        p.z = z
        pose.translation = p
        edits.append((i,pose))
    if edits:
        place(group,edits)
    return len(edits)


def fit_margins(scene, terrain, points):
    import unreal as u
    import dale
    from trail_verges import FOLDER
    kind = terrain.static_mesh.get_name()
    plants = dale.plant_paths()
    blades = set(plants['meadow']+plants['grass']+plants['herbs']+plants['dry'])
    # Only groups rooted directly in a single terrain can use the full-footprint
    # fitter. The forest at the lay-by spans two different collision meshes.
    beds = {
        'SM_Dale': {'Upland grass','Verge and bank flora','Fell slopes',FOLDER},
        'SM_Moonfall': {'Hair grass','Ferns and sedges',FOLDER},
        'SM_Blackwater': {'Forest bed'},
    }.get(kind,set())
    loose = {FOLDER,'Trail gravel','Scree','Shale','Blackspire debris'}
    stones = grass = combed = litter = 0
    for actor in scene:
        folder = str(actor.get_folder_path())
        if folder not in beds and folder not in loose and folder not in ('Litter','Forest bed'):
            continue
        for group in actor.get_components_by_class(u.InstancedStaticMeshComponent):
            mesh = group.static_mesh
            if not mesh or not group.get_instance_count():
                continue
            name = mesh.get_name()
            if folder in loose and name.startswith('SM_MossyStonesPack_'):
                count = u.DaleEditing.seat_rocks(group,terrain)
                if count < 0:
                    raise RuntimeError('No contact geometry on '+name)
                stones += count
            if folder in beds and mesh.get_path_name().split('.')[0] in blades:
                if kind=='SM_Dale' and folder in ('Upland grass','Verge and bank flora'):
                    combed += comb_meadow(group,points)
                if not u.DaleEditing.fit_ground_cover(group,terrain,False):
                    raise RuntimeError('Cannot seat '+folder+'/'+name)
                grass += group.get_instance_count()
            if folder == 'Litter' and kind in ('SM_Blackwater','SM_GreenThreshold'):
                litter += rest_forest(group,terrain)
            elif folder == 'Forest bed' and kind == 'SM_GreenThreshold':
                grass += rest_forest(group,terrain,True)
    u.log(f'Trail contact {kind}: grass={grass}, pressed={combed}, stones moved={stones}, litter moved={litter}')


def apply_current():
    import unreal as u
    import dale
    import terrain_surface
    from playtest_terrain import MAPS
    level = dale.editor.get_editor_world().get_path_name().split('.')[0]
    kind = MAPS[level]
    scene = dale.actors.get_all_level_actors()
    surfaces = {a.static_mesh_component.static_mesh.get_name():a.static_mesh_component for a in scene
                if isinstance(a,u.StaticMeshActor) and a.static_mesh_component.static_mesh
                and a.static_mesh_component.static_mesh.get_name() in (kind,'SM_GreenHighway')}
    terrain = surfaces[kind]
    points = stations(kind)
    marks = [u.Vector4(*sample) for sample in points]
    targets = [(terrain.static_mesh,terrain)]
    if kind == 'SM_Dale':
        targets.append((u.load_asset('/Game/Dale/SM_DaleCrater'),None))
    changed = False
    for mesh,component in targets:
        count = u.DaleEditing.press_trail(mesh,marks,component)
        if count < 0:
            raise RuntimeError('Cannot fit the trail to '+mesh.get_name())
        if count and not dale.assets.save_loaded_asset(mesh,False):
            raise RuntimeError('Cannot save '+mesh.get_name())
        changed |= count > 0
    terrain_surface.finish(terrain.get_material(0))
    if kind == 'SM_GreenThreshold':
        terrain_surface.finish(surfaces['SM_GreenHighway'].get_material(0))
    tags = list(terrain.get_editor_property('component_tags'))
    tag = u.Name('FellwaterTrailContacts')
    if changed or tag not in tags:
        fit_margins(scene,terrain,points)
        if tag not in tags:
            terrain.modify()
            terrain.set_editor_property('component_tags',tags+[tag])
