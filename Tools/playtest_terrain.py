"""Refit an open playtest map. The caller owns map loading and saving."""
from collections import defaultdict
from math import atan2, cos, degrees, hypot, radians, sin
from random import Random

import unreal as u
import dale
import topography
from footing import custom, sample
from hearth_veil import HEATHER
from moonfall_materials import graph, link, node, props, save

MAPS = {
    '/Game/Dale/Fellwater': 'SM_Dale',
    '/Game/Moonfall/Moonfall': 'SM_Moonfall',
    '/Game/Hearth/Hearth': 'SM_HearthVale',
    '/Game/Blackwater/GreenForest': 'SM_GreenThreshold',
    '/Game/Blackwater/Blackwater': 'SM_Blackwater',
}
ROCKS = ('IcelandicBoulder', 'HovsBeachRock', 'MossyStonesPack')
SHEETS = {'SM_IcelandicMossyRocks': 'IcelandicBoulder', 'SM_MossyEmbankmentB': 'HovsBeachRock'}
GROUND = ('M_DaleRainwash', 'M_MoonfallRainwash', 'M_RainSoakedTrail', 'M_GreenThreshold')
TAG = 'FellwaterSlopeDetail'


def rock_material(key):
    # Use the scan directly. The source landscape's virtual texture is
    # unavailable on the mesh surveys. Retain the original scan UVs and add
    # a second, much finer scale of grain on the enlarged Blackspire cliffs.
    name = 'M_Field' + key
    path = '/Game/Footing/' + name
    if dale.assets.does_asset_exist(path):
        return u.load_asset(path)
    mat = u.AssetToolsHelpers.get_asset_tools().create_asset(name, '/Game/Footing', u.Material, u.MaterialFactoryNew())
    graph.set_base_material_usage(mat, u.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES, True)
    graph.set_base_material_usage(mat, u.MaterialUsage.MATUSAGE_NANITE, True)
    scan = f'/Game/Megascans/3D_Assets/{key}/T_{key}_'
    grain = '/Game/Moonfall/Chapel/rock_01_'
    uv = node(mat, 'TextureCoordinate', -1390, -540)
    colour = sample(mat, u.load_asset(scan+'A'), uv, -1110, -630)
    normal = sample(mat, u.load_asset(scan+'N'), uv, -1110, -330, True)
    if key == 'MossyStonesPack':
        rough = sample(mat, u.load_asset(scan+'R'), uv, -1110, 40)
    else:
        tiled = node(mat, 'TextureCoordinate', -1390, 110, u_tiling=10.8, v_tiling=10.8)
        rock = sample(mat, u.load_asset(grain+'diff_4k'), tiled, -1110, 40)
        pores = sample(mat, u.load_asset(grain+'nor_dx_4k'), tiled, -1110, 390, True)
        rough = sample(mat, u.load_asset(grain+'rough_2k'), tiled, -1110, 750)
        colour = custom(mat, 'Mineral veins', """
float luma = dot(Grain.rgb, float3(.2126,.7152,.0722));
return Stone.rgb * clamp(.79 + 1.36*luma,.78,1.38);
""", dict(Stone=colour, Grain=rock), -540, -580)
        normal = custom(mat, 'Fracture grain', """
return normalize(float3(Bed.xy + .53*Grain.xy, max(.15,Bed.z)*max(.65,Grain.z)));
""", dict(Bed=normal, Grain=pores), -540, -170)
    finish = custom(mat, 'Weathered stone', 'return clamp(.23+.67*Scan.r,.38,.94);',
                    dict(Scan=rough), -540, 390, True)
    return save(mat, {props.MP_BASE_COLOR:colour, props.MP_NORMAL:normal, props.MP_ROUGHNESS:finish})


def distant_turf(terrain):
    mat = terrain.get_material(0)
    if not mat or mat.get_name() not in GROUND:
        return  # The Hearth material already carries the distant pasture.
    base = graph.get_material_property_input_node(mat, props.MP_BASE_COLOR)
    wrapper = None
    if isinstance(base, u.MaterialExpressionCustom) and base.get_editor_property('description') == 'Litter and gravel':
        wrapper = base
        base = graph.get_inputs_for_material_expression(mat, wrapper)[0]
    label = 'Meadow beyond the grass cards'
    if isinstance(base, u.MaterialExpressionCustom) and base.get_editor_property('description') == label:
        return
    inputs = dict(BaseTint=base, Paint=node(mat,'VertexColor',-1420,3290),
                  Place=node(mat,'WorldPosition',-1420,3530), RangeCm=node(mat,'PixelDepth',-1420,3760),
                  Clock=node(mat,'Time',-1420,3980))
    fade = '2200.,8200.' if mat.get_name() == 'M_DaleRainwash' else '1100.,3900.'
    colour = custom(mat, label, HEATHER.replace('3400.,10600.',fade), inputs, -750, 3380)
    if wrapper:
        link(colour, wrapper, 'Original')
    save(mat, {props.MP_BASE_COLOR:wrapper if wrapper else colour})


def wall_ends(scene):
    """Stop the uphill arm at the near face of the fold, keeping a T junction."""
    import highlands
    walls = defaultdict(list)
    for actor in scene:
        if str(actor.get_folder_path()) != 'Dry stone walls' or not isinstance(actor,u.StaticMeshActor):
            continue
        name, _, number = actor.get_actor_label().rpartition(' ')
        if number.isdigit() and actor.static_mesh_component.static_mesh.get_name() == 'SM_MossyStoneWallC_01':
            walls[name].append((int(number),actor))
    for segments in walls.values():
        segments.sort(key=lambda pair:pair[0])
    arm = walls['High wall']
    y = -4.3
    for _ in range(4):
        x = topography.curve(topography.CROSS,y)
        y = topography.wall(x)
    corner = (x,y+.21)
    # Preserve the individual wall segments, shortening only the joining one.
    cut = [a for _,a in arm if a.get_actor_location().y*.01 < corner[1]]
    arm = [a for _,a in arm if a not in cut]
    if not cut or len(arm) < 2:
        raise RuntimeError('Check the High wall junction before refitting')
    part = arm[0]
    loc, scale, rot = part.get_actor_location(), part.get_actor_scale3d(), part.get_actor_rotation()
    half = (1.7375*scale.x-.1125)*cos(radians(rot.pitch))
    sign = 1 if sin(radians(rot.yaw))>0 else -1
    a = loc.x*.01 + sign*half*cos(radians(rot.yaw))
    b = loc.y*.01 + sign*half*sin(radians(rot.yaw))
    x,y = corner
    span = hypot(b-y,a-x)
    h,z = highlands.grade(a,b)[0],highlands.grade(x,y)[0]
    part.set_actor_location(dale.xyz((a+x)/2,(b+y)/2,.5*(h+z)-.06),False,False)
    part.set_actor_rotation(dale.Rot(0,degrees(atan2(h-z,span)),degrees(atan2(b-y,a-x))),False)
    part.set_actor_scale3d(u.Vector((hypot(span,h-z)+.225)/3.475,scale.y,scale.z))
    if not dale.actors.destroy_actors(cut):
        raise RuntimeError('Failed to trim High wall')
    u.log(f'Beck: trimmed {len(cut)} uphill pieces, joined at ({x:.1f},{y:.1f})')

    # Displaced coping stones taper into chips at the five exposed ends.
    rubble = defaultdict(list)
    for wall in ('High wall','East meadow','Lambing fold'):
        items = walls[wall]
        for end in ([1] if wall=='High wall' else [-1,1]):
            obj = items[-1 if end==1 else 0][1]
            neighbour = items[-2 if end==1 else 1][1]
            p,q = obj.get_actor_location(),neighbour.get_actor_location()
            yaw = atan2(p.y-q.y,p.x-q.x)
            reach = 1.7375*obj.get_actor_scale3d().x
            for i,(d,c,k,angle) in enumerate([
                    (-.21,.31,.39,52),(.13,-.05,.46,-13),(.37,-.35,.29,35),(.58,.16,.32,106),
                    (.92,-.06,.29,17),(1.12,.35,.19,-61),(1.52,.13,.15,50),(.45,.62,.11,72),
                    (1.97,-.34,.13,-26),(2.16,.23,.08,16),(1.2,-.54,.11,120),(.77,-.8,.1,82)]):
                x = p.x*.01+(reach+d)*cos(yaw)-c*sin(yaw)
                y = p.y*.01+(reach+d)*sin(yaw)+c*cos(yaw)
                z = highlands.grade(x,y)[0]
                name = 'HovsBeachRock' if i<5 else f'MossyStonesPack_0{i%4}'
                s = k/(1.24 if i<5 else (.22,.29,.24,.157)[i%4])
                rubble[name].append(dale.transform(x,y,z-.12*k,degrees(yaw)+angle,s,s*.87,s*.82,i*3-9,16-i))
    return rubble


def add_group(path, transforms, end, terrain, shrub=False):
    mesh = u.load_asset(path)
    actor = dale.spawn(u.Actor, mesh.get_name(), 'Ground detail/Slope margins')
    actor.set_editor_property('tags',[TAG])
    group = u.DaleEditing.plant_group(actor,mesh,transforms,end,shrub,False)
    if shrub:
        group.set_world_position_offset_disable_distance(3600)
        if not u.DaleEditing.fit_ground_cover(group,terrain,True):
            raise RuntimeError('Could not seat shrubs on '+terrain.static_mesh.get_name())
    return group


def beck_spurs(terrain):
    """Short spits at outer bends. Work in the undeformed survey with the original bank dressing."""
    from highlands import grade
    patches = defaultdict(list)
    # Station, bank, bearing, span, and inset of the leading stone.
    for x,side,yaw,size,inset in [
            (-217,1,22,.92,.26),(-186,-1,-28,1.2,.17),(-133,1,14,1.3,.47),
            (-96,-1,-43,1.22,.24),(-71,1,35,.78,.14),(-57,1,-18,1.6,.29),
            (-45,-1,-38,.96,.32),(-32,1,31,1.12,.45),(-26,-1,-11,.97,.17),
            (-12,1,51,.67,.3),(-5,-1,-35,.84,.15),(31,1,-11,.84,.11),
            (38,-1,48,1.08,.27),(56,1,-24,1.25,.46),(64,-1,22,.78,.12),
            (80,1,57,1.08,.25),(99,1,18,.95,.28),(116,-1,-44,1.52,.35),
            (132,1,25,.87,.17),(167,-1,34,1.31,.37),(215,1,-11,1.12,.23),
            (268,-1,39,1.13,.27),(334,1,17,1.34,.19),(375,-1,-32,1.25,.33)]:
        for i,(along,across,k,turn) in enumerate([
                (0,0,.78,0),(.48,.28,.67,37),(-.33,.25,.53,62),(.77,.04,.27,-28),
                (1.02,-.11,.18,21),(-.72,.33,.3,-43),(.56,-.29,.17,74),
                (.19,-.25,.12,-37),(-.52,-.46,.1,31),(-.86,-.43,.09,99)]):
            a = x+size*along
            b = topography.stream(a)+side*(topography.width(a)+across*size-inset)
            z = grade(a,b)[0]
            key = 'HovsBeachRock' if i<3 else f'MossyStonesPack_0{i%4}'
            s = size*k/(1.24 if i<3 else (.22,.29,.24,.157)[i%4])
            patches[key].append(dale.transform(a,b,z-.18*size*k,yaw+turn,s,s*.76,s*.72,turn*.12,side*11))
    for name,stones in patches.items():
        group = add_group(dale.scan(name),stones,14500,terrain)
        if u.DaleEditing.move_beck_bank(group,terrain) < 0:
            raise RuntimeError('Cannot move river spur '+name)


# Low hawthorn along visible shoulders, slanting across the contour.
# Each line is a pair of endpoints and a lateral spread, in metres.
SLOPES = {
    'SM_Dale': [
        (-24,28,-122,72,7),(-65,-19,-163,-56,11),(-16,-45,49,-60,6),
        (47,33,91,53,6),(74,-17,143,-48,7),(109,69,151,117,10),
        (137,19,196,25,4),(159,77,279,117,12),(174,-72,262,-27,11),
        (281,32,360,16,8),(-146,18,-228,-6,6),(-90,67,-173,98,8),
        (-216,54,-269,64,6),(239,79,318,103,5),(87,-80,148,-118,8)],
    'SM_HearthVale': [
        (336,-52,416,-73,8),(389,52,453,70,8),(481,-61,543,-67,5),
        (478,65,537,58,6),(175,68,281,92,11),(35,-64,90,-78,7),(-26,46,69,61,5)],
    'SM_Moonfall': [(-12,-14,21,-23,3),(-9,14,31,21,3),(35,-17,43,15,3),(-18,-13,-20,17,2)],
    'SM_Blackwater': [(3,-16,59,-23,3),(6,18,61,22,4),(71,-22,84,15,5),(92,-10,130,-37,6),
                      (98,28,144,39,5),(114,-10,127,25,3)]
}


def plant_shoulders(terrain):
    rng = Random(561)
    meshes = dale.plant_paths()['shrubs']
    kind = terrain.static_mesh.get_name()
    strokes = SLOPES['SM_Blackwater' if kind=='SM_GreenThreshold' else kind]
    batches = defaultdict(list)
    for x,y,a,b,width in strokes:
        for _ in range(round(hypot(x-a,y-b)*width*.21)):
            t = rng.random()
            px = x+t*(a-x)+rng.triangular(-width,width,0)
            py = y+t*(b-y)+rng.triangular(-width,width,0)
            if kind == 'SM_GreenThreshold' and px < .8:
                continue
            if kind == 'SM_Dale' and abs(py-topography.stream(px)) < 5:
                continue
            scale = rng.uniform(.52,1.32)
            batches[rng.choice(meshes)].append(dale.transform(px,py,0,rng.uniform(-180,180),
                                                              scale,scale*1.24,scale*.81))
    for path,poses in batches.items():
        add_group(path,poses,48000,terrain,True)
    u.log(f'{kind}: {sum(map(len,batches.values()))} slope shrubs')


def apply_current():
    level = dale.editor.get_editor_world().get_path_name().split('.')[0]
    scene = dale.actors.get_all_level_actors()
    terrain, = [a.static_mesh_component for a in scene if isinstance(a,u.StaticMeshActor)
                and a.static_mesh_component.static_mesh and a.static_mesh_component.static_mesh.get_name()==MAPS[level]]
    highway = next((a.static_mesh_component for a in scene if isinstance(a,u.StaticMeshActor)
                    and a.static_mesh_component.static_mesh and a.static_mesh_component.static_mesh.get_name()=='SM_GreenHighway'), None)
    valley = level == dale.MAP
    completed = any(a.actor_has_tag(TAG) for a in scene)
    if valley:
        for mesh in (terrain.static_mesh,u.load_asset('/Game/Dale/SM_DaleCrater')):
            if not u.DaleEditing.shape_beck(mesh) or not dale.assets.save_loaded_asset(mesh,True):
                raise RuntimeError('Cannot refit '+mesh.get_name())
    materials = {key:rock_material(key) for key in ROCKS}
    distant_turf(terrain)
    moved = seated = plates = extended = 0
    if not completed:
        plant_shoulders(terrain)
        if valley:
            for key,poses in wall_ends(scene).items():
                add_group(dale.scan(key),poses,12500,terrain)
            beck_spurs(terrain)
    for actor in dale.actors.get_all_level_actors():
        folder = str(actor.get_folder_path())
        roadside = highway is not None and folder.startswith('Highway/')
        for group in actor.get_components_by_class(u.InstancedStaticMeshComponent):
            if not group.static_mesh or not group.get_instance_count():
                continue
            name = group.static_mesh.get_name()
            if valley and not actor.actor_has_tag(TAG):
                count = u.DaleEditing.move_beck_bank(group,terrain)
                if count < 0:
                    raise RuntimeError('Bank move failed for '+name)
                moved += count
            if name in SHEETS:
                target = u.load_asset(dale.scan(SHEETS[name]))
                if not group.set_static_mesh(target):
                    raise RuntimeError('Cannot replace '+name)
                plates += group.get_instance_count()
                name = target.get_name()
            key = 'MossyStonesPack' if name.startswith('SM_MossyStonesPack_') else name[3:]
            if key in materials:
                group.set_material(0,materials[key])
                if key != 'MossyStonesPack' or valley:
                    count = u.DaleEditing.seat_rocks(group,highway if roadside else terrain)
                    if count < 0:
                        raise RuntimeError('Missing rock source geometry for '+name)
                    seated += count
            end = group.get_editor_property('instance_end_cull_distance')
            # FellRoadCanopy identifies the existing bay and verge batches
            # by their original distance before setting the driving ranges.
            if end <= 0 or roadside or (highway and name == 'SM_ThatchingGrass00_V6' and end == 2150):
                continue
            reach = {'Bracken':7300,'Young spruce':11500,'Forest bed':3400,
                     'Ferns and sedges':6400,'Hair grass':8200,'Undergrowth':12500,
                     'Hill pasture':19200,'Heather and rushes':14100,'Mountain scrub':52000,
                     'Fell slopes':18600,'Hill heath':41000,'Pasture':17800}.get(folder,0)
            if name.startswith('SM_Bush_'):
                reach = max(reach,21000)
            if reach > end:
                group.set_cull_distances(round(.72*reach),reach)
                extended += 1
    u.log(f'Land review {level}: {moved} bank moves, {plates} plate replacements, '
          f'{seated} rock contact corrections, {extended} longer draw ranges')
