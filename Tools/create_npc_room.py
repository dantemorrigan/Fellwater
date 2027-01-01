"""One-time editor authoring pass for Rowan's lane. Coordinates are metres."""
import sys
from collections import defaultdict
from math import cos, radians, sin
from pathlib import Path
from random import Random

import unreal as u

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
from dale import (V, Rot, actors, assets, editor, groups, levels, plant_paths,
                  scan, spawn, transform, xyz)
from moonfall import lighting, prop
from village_banks import eaves


MAP = '/Game/Lab/NPCRoom'
OAK = '/Game/Dale/Broadleaf/tree_small_02_1k'


def place(name, folder, path, point, yaw=0, scale=(1, 1, 1), solid=False):
    obj = prop(name, folder, u.load_asset(path), xyz(*point), yaw, solid)
    obj.set_actor_scale3d(V(*scale))
    return obj


def lane():
    # The ruts pass through (46, -6.54, -.13) in Hearth Vale. Keep the
    # survey's vertex paint and UVs, compress its relief to a few mm and
    # support both characters on one continuous collision plane at Z=0.
    earth = place('Cart track', 'Lane', '/Game/Dale/SM_HearthVale',
                  (-46, 6.54, .00065), scale=(1, 1, .005))
    earth.static_mesh_component.set_material(0, u.load_asset('/Game/Footing/M_HearthRainwash'))
    for name, pos, size in [
        ('Footing', (0, 0, -.5), (20, 20, 1)),
        ('East yards', (8, 0, 1.5), (.4, 17, 4)),
        ('West yards', (-8, 0, 1.5), (.4, 17, 4)),
        ('North wall', (0, -8.24, 1.5), (16, .54, 4)),
        ('South rail', (0, 8.27, 1.5), (16, .36, 4)),
    ]:
        block = place(name, 'Collision', '/Engine/BasicShapes/Cube', pos, scale=size, solid=True)
        comp = block.static_mesh_component
        comp.set_visibility(False)
        comp.set_cast_shadow(False)
        comp.set_visible_in_ray_tracing(False)

    # The fence closes the view into the two kitchen gardens. The bellcote
    # beyond it is visible through the break in the roofs.
    for i in range(6):
        place('Paddock', 'Lane', '/Game/Hearth/Fence', (2.96*i-7.4, 8.22, -.03))
    for x, y, yaw in [(8.16, 2.29, 89), (-8.11, 5.24, 92), (-8, 8.19, 90),
                      (-8.23, -7.48, 78)]:
        place('Garden gate', 'Lane', '/Game/Hearth/Fence', (x, y, .01), yaw)
    stone = u.load_asset(scan('MossyStoneWallC_01'))
    bounds = stone.get_bounds()
    pivot, half = bounds.origin, bounds.box_extent
    for i, height in enumerate((1.32, 1.51, 1.46, 1.22, 1.37)):
        scale = V(168/half.x, 36/half.y, 50*(height+.19)/half.z)
        center = xyz(3.18*(i-2), -8.35, (height-.19)/2)
        offset = V(pivot.x*scale.x, pivot.y*scale.y, pivot.z*scale.z)
        wall = prop('Fold wall', 'Lane', stone, center - offset, solid=False)
        wall.set_actor_scale3d(scale)


def pool(label, point, rgb, cd, reach, radius, shadows=False):
    obj = spawn(u.PointLight, label, 'Lamplight', xyz(*point))
    lamp = obj.get_component_by_class(u.PointLightComponent)
    lamp.set_mobility(u.ComponentMobility.MOVABLE)
    lamp.set_light_color(u.LinearColor(*rgb, 1))
    lamp.set_editor_properties(dict(
        intensity_units=u.LightUnits.CANDELAS, intensity=cd, attenuation_radius=reach*100,
        source_radius=radius, soft_source_radius=radius*1.35, cast_shadows=shadows,
        specular_scale=.72 if shadows else .39, volumetric_scattering_intensity=.14))


def crofts():
    roofs = defaultdict(list)
    flame = []
    for name, x, y, yaw, size, height, ivy in [
        ("Rowan's croft", 12.42, -3.65, -87, .985, 1.04, 0),
        ('Bakehouse', 13.51, 7.66, 10, 1.035, 1.09, 2),
        ('The cooper', -12.16, -1.41, 93, .95, 1.03, 0),
        ('Hayloft', -2.43, -14.93, 169, .94, 1.13, 0),
        ("Shepherd's croft", -4.91, 16.16, -14, 1.09, 1.06, 4),
    ]:
        house = place(name, 'Crofts', '/Game/Hearth/Cottage', (x, y, -.035),
                      yaw, (size, size, height), solid=True)
        if ivy:
            eaves(roofs, {f'Croft {ivy:02d}': house})
        c, s = cos(radians(yaw)), sin(radians(yaw))

        def local(a, b, z):
            return x+size*(a*c-b*s), y+size*(a*s+b*c), height*z-.035

        if ivy == 2:
            pool('Bread oven', local(-5.82, -.28, 1.62), (1., .47, .135), 4.8, 4.1, 43)
            continue
        pool('Shutter light', local(-1.86, -4.07, 1.67), (1., .41, .12), 2.8, 3.6, 28)
        if abs(y) > 10:
            continue
        # Fasten the forged shoe to the outside of the porch upright.
        wick = local(-1.17, -5.21-.365/size, 1.79)
        place('Pitch basket', 'Crofts', '/Game/Moonfall/Chapel/SM_ChapelBrand', wick, yaw-90)
        pool('Porch fire', (wick[0]+.12*s, wick[1]-.12*c, wick[2]+.12),
             (1., .36, .08), 7.1, 5.2, 13)
        for turn, width in [(31, .29), (122, .21)]:
            flame.append(transform(wick[0], wick[1], wick[2]+.18, yaw+turn, width, .56, 1, 0, 90))
    groups('Crofts/Eaves', roofs, 4600, False)
    owner = spawn(u.Actor, 'Pitch flames', 'Crofts')
    sheets = u.DaleEditing.plant_group(owner, u.load_asset('/Engine/BasicShapes/Plane'),
                                       flame, 0, False, False)
    sheets.set_material(0, u.load_asset('/Game/Dale/Fire/M_Flame'))
    for part in ('Portal', 'Belfry', 'Slates', 'Nave', 'Timbers', 'Lights'):
        place(part, 'Vespers', '/Game/Hearth/Vespers'+part, (26, 1.89, -.4), -8)
    pool('Vigil', (24.75, 2.89, 1.65), (1., .37, .08), 12, 5, 39)


def verges():
    paths = plant_paths()
    pine, fir = paths['trees']
    trees, beds = defaultdict(list), defaultdict(list)
    for mesh, x, y, yaw, scale in [
        (OAK, 5.89, 9.78, 37, 1.83), (pine, 7.7, 12.3, 115, 1.42),
        (OAK, 6.2, -9.91, -16, 1.73), (fir, 11, -12.35, 62, .91),
        (pine, 18.73, -9.86, 164, 1.32), (fir, 22.6, -6.24, 26, .78),
        (pine, 23.4, 10.52, -60, 1.13), (fir, 19.2, 15.3, 68, .94),
        (OAK, -7.9, 9.6, 36, 2.12), (pine, -12, 8.8, 142, 1.34),
        (fir, -17, -9.97, 82, .87), (pine, -9, -11.8, -20, 1.5),
        (OAK, -6.42, -9.36, 68, 1.55), (pine, 3.49, -21.72, 46, 1.29),
        (fir, 9.36, 21.03, -31, .94), (pine, -17, 4.3, -110, 1.22),
    ]:
        trees[mesh].append(transform(x, y, -.18*scale, yaw, scale, scale, scale))
    groups('Tree line', trees)

    # Keep the centre and the patrol line clear. Grass catches in the lee
    # of the wall, beneath the split rails and around the garden gate.
    rng = Random(217)
    for x, y, spread, depth, count in [
        (4.75, 7.91, 3.69, .84, 89), (-3.22, 8.28, 5.42, 1.03, 136),
        (3.24, -7.67, 5.09, .61, 83), (-5.35, -7.61, 3.52, .51, 62),
        (7.86, 2.71, .67, 2.64, 65), (-7.9, 5.71, .76, 2.86, 52),
        (5.64, -1.94, 1.41, .35, 14), (4.48, 3.53, 1.53, .54, 17),
        (-4.05, 2.15, 1.87, .34, 18), (-3.29, -2.73, 1.08, .46, 12),
    ]:
        for i in range(count):
            px = x + rng.uniform(-spread, spread)
            py = y + rng.uniform(-depth, depth)
            mesh = rng.choice(paths['meadow'] if i % 5 else paths['dry'][:2])
            width = rng.uniform(.66, 1.28)
            height = rng.uniform(.45, 1.14) if count > 20 else rng.uniform(.26, .5)
            beds[mesh].append(transform(px, py, -.025, rng.uniform(-180, 180), width, width, height))
    for x, y, yaw, width, height in [
        (7.51, 1.15, -68, .49, .63), (7.61, 6.04, 136, .31, .45),
        (-4.43, 8.17, 22, .81, .75), (-6.98, -7.49, -51, .56, .89),
        (3.23, -7.77, 18, .41, .52), (1.71, 8.74, -22, .63, .62),
    ]:
        beds[scan('IcelandicMossyRocks')].append(
            transform(x, y, -.17*width, yaw, width, width, height))
    groups('Lane/Verge', beds, 3500, False)
    for kind, x, y, yaw, width, depth in [
        ('Scree', 1.65, -.91, 16, 1.32, .69), ('Loam', -1.34, .9, 9, 1.28, .47),
        ('Fall', 5.12, -1.91, -21, 1.35, .94), ('Fall', 4.66, 4.27, 55, 1.41, .95),
        ('Scree', 6.32, -3.75, -6, 1.28, .55), ('Loam', -3.46, 4.27, 81, 1.61, .76),
        ('Fall', 2.88, 6.49, -6, 1.69, .72), ('Fall', -4.01, -4.65, -32, 1.71, .9),
    ]:
        mark = spawn(u.DecalActor, kind, 'Lane/Litter', xyz(x, y, 0), -90, yaw)
        decal = mark.get_component_by_class(u.DecalComponent)
        decal.set_decal_material(u.load_asset('/Game/Footing/M_Drift'+kind))
        decal.set_editor_properties(dict(decal_size=V(4, width*100, depth*100), fade_screen_size=.004))


def night():
    sky = place('Moonrise', 'Blue hour', '/Engine/EngineSky/SM_SkySphere', (0, 0, 0))
    shell = sky.static_mesh_component
    radius = shell.get_editor_property('static_mesh').get_bounds().sphere_radius
    sky.set_actor_scale3d(V(1, 1, 1)*(600000/radius))
    shell.set_material(0, u.load_asset('/Game/Hearth/M_Starlight'))
    shell.set_cast_shadow(False)
    shell.set_visible_in_ray_tracing(False)
    lighting(vale=True)  # Includes Hearth's fixed manual exposure.
    for actor in actors.get_all_level_actors():
        if isinstance(actor, u.DirectionalLight):
            actor.set_actor_rotation(Rot(0, -39, -151), False)
            moon = actor.get_component_by_class(u.DirectionalLightComponent)
            moon.set_light_color(u.LinearColor(.37, .58, 1., 1.))
            moon.set_editor_properties(dict(intensity=4.35, light_source_angle=3.3,
                                             dynamic_shadow_distance_movable_light=4300.))
        elif isinstance(actor, u.ExponentialHeightFog):
            fog = actor.get_component_by_class(u.ExponentialHeightFogComponent)
            fog.set_editor_properties(dict(fog_density=.033, start_distance=510.,
                                           fog_height_falloff=.39, volumetric_fog_distance=4700.))
    pool('West lantern', (-1.82, -1.63, 2.33), (1., .59, .29), 24, 7.2, 48, True)
    pool('Open sky', (-2.38, 2.65, 2.89), (.49, .69, 1.), 15, 9.2, 84)
    pool('Moon through the eaves', (2.56, 1.76, 3.12), (.53, .74, 1.), 17, 8.3, 61)


def create():
    mode = u.load_class(None, '/Script/Fellwater.NPCRoomMode')
    if not mode:
        raise RuntimeError('Build FellwaterEditor with NPCRoomMode first')
    if assets.does_asset_exist(MAP) or not levels.new_level(MAP):
        raise RuntimeError('Cannot create a new level at ' + MAP)
    world = editor.get_editor_world()
    world.get_world_settings().set_editor_property('default_game_mode', mode)
    lane()
    crofts()
    verges()
    night()
    spawn(u.PlayerStart, 'Observer', 'Start', xyz(-2.8, 0, 1))
    actors.set_selected_level_actors([])
    editor.set_level_viewport_camera_info(xyz(-2.8, 0, 1.64), Rot(0, -6, 0))
    if not levels.save_current_level():
        raise RuntimeError('Could not save ' + MAP)
    u.log("Saved Rowan's lane at " + MAP)


create()
