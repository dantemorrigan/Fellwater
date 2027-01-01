"""Author the Court of Eight in a new UE level. Leave existing maps intact.

Open FellwaterEditor with -ExecutePythonScript=<project>/Tools/create_duel_arena.py.
The saved level is editable and has no dependency on Python at runtime.
"""
import sys
from math import cos, radians, sin, tan
from pathlib import Path

import unreal as u

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
from dale import V, Rot, actors, assets, editor, levels, plant_paths, scan, spawn, transform, xyz
from moonfall import lighting, prop


MAP = '/Game/Duel/Duel'
INNER = 8.30  # Distance from the star to the inside of each parapet, metres.
THICKNESS = .84
COURSE = INNER + THICKNESS / 2
HALF = COURSE * tan(radians(22.5))


def polar(angle, distance, offset, z):
    c, s = cos(radians(angle)), sin(radians(angle))
    return distance*c - offset*s, distance*s + offset*c, z


def mesh(name, folder, path, point, yaw=0, scale=(1, 1, 1)):
    item = prop(name, folder, u.load_asset(path), xyz(*point), yaw, solid=False)
    item.set_actor_scale3d(V(*scale))
    return item.static_mesh_component


def block(name, point, yaw, size):
    # Keep Chaos bodies on a single bed, including across chipped paver joints.
    # Only the scan and the cut stones render. Both collision shapes are simple.
    shape = mesh(name, 'Collision', '/Engine/BasicShapes/Cube', point, yaw, size)
    shape.set_visibility(False)
    shape.set_cast_shadow(False)
    shape.set_visible_in_ray_tracing(False)
    shape.set_collision_profile_name('BlockAll')
    return shape


def court():
    # VespersPaving's central brass star is 5.41 m from its local threshold.
    # Its raised choir begins 9.475 m east of the star, beyond the wall.
    mesh('Eight-point inlay', 'Court', '/Game/Hearth/VespersPaving',
         (-5.41*2.5, 0, 0), scale=(2.5, 2.5, .66))
    floor = block('Stone bed', (0, 0, -.5), 0, (20, 20, 1))
    floor.set_editor_property('component_tags', [u.Name('DuelFloor')])

    wall = scan('MossyStoneWallC_01')
    bounds = u.load_asset(wall).get_bounds()
    half, pivot = bounds.box_extent, bounds.origin
    # Each pair overlaps through the mitre, including on the outer face.
    for face, height in enumerate((1.42, 1.58, 1.35, 1.63, 1.41, 1.57, 1.36, 1.61)):
        angle = 45*face
        block(f'Parapet {face+1}', polar(angle, COURSE, 0, .62), angle,
              (THICKNESS, 2*HALF+.54, 1.64))
        for side in (-1, 1):
            scale = ((HALF+.37)*50/half.x, THICKNESS*50/half.y, (height+.21)*50/half.z)
            yaw = angle + side*90
            pivot_x, pivot_y, _ = polar(yaw, pivot.x*scale[0]*.01, pivot.y*scale[1]*.01, 0)
            x, y, _ = polar(angle, COURSE, side*HALF*.5, 0)
            z = height - (pivot.z+half.z)*scale[2]*.01
            section = mesh(f'Course {face+1} {side:+}', 'Court/Parapet', wall,
                           (x-pivot_x, y-pivot_y, z), yaw, scale)
            section.set_collision_profile_name('BlockAll')

    # Debris collects against the wall, leaving a clean lane for footwork.
    for face, offset, width, kind in [
        (0, -2.64, 1.24, 'Scree'), (0, 2.01, 1.61, 'Fall'), (45, 2.6, 1.2, 'Loam'),
        (90, -.74, 2.34, 'Fall'), (135, -2.64, 1.36, 'Fall'), (180, .92, 1.57, 'Scree'),
        (225, .15, 1.51, 'Loam'), (270, 2.3, 2.04, 'Fall'), (315, 1.9, 1.36, 'Scree'),
    ]:
        mark = spawn(u.DecalActor, kind, 'Court/Leeward', xyz(*polar(face, 8.03, offset, 0)))
        mark.set_actor_rotation(Rot(0, -90, face), False)
        decal = mark.get_component_by_class(u.DecalComponent)
        decal.set_decal_material(u.load_asset('/Game/Footing/M_Drift'+kind))
        decal.set_editor_properties(dict(decal_size=V(4, width*66, width*42), fade_screen_size=.004))


def pool(label, point, colour, cd, reach, radius):
    obj = spawn(u.PointLight, label, 'Light', xyz(*point))
    lamp = obj.get_component_by_class(u.PointLightComponent)
    lamp.set_mobility(u.ComponentMobility.MOVABLE)
    lamp.set_light_color(u.LinearColor(*colour, 1))
    lamp.set_editor_properties(dict(intensity_units=u.LightUnits.CANDELAS, intensity=cd,
        attenuation_radius=reach*100, source_radius=radius, soft_source_radius=radius*1.6,
        cast_shadows=False, volumetric_scattering_intensity=.21, specular_scale=.48))


def watchfires():
    flames, smoke = [], []
    for face, offset, h in [(0, -2.26, 1.53), (0, 2.26, 1.53), (45, 1.8, 1.62),
                            (135, -1.68, 1.64), (225, 1.69, 1.59), (315, -1.83, 1.64)]:
        # The forged plate sits 35 cm behind the wick. Seat it slightly
        # inside the rough surface rather than against the scan's outermost lip.
        point = polar(face, INNER-.28, offset, h)
        mesh('Iron brand', 'Court/Brands', '/Game/Moonfall/Chapel/SM_ChapelBrand', point, face+180)
        pool('Pitch light', polar(face, INNER-.43, offset, h+.15), (1., .31, .065), 8.7, 5.35, 12.)
        x, y, z = point
        # M_Flame uses PerInstanceRandom for independent playback of the
        # fire plate. Cross the two sheets so the wick reads along the wall.
        flames.extend([transform(x, y, z+.21, face+68, .33, .64, 1, 0, 90),
                       transform(x, y, z+.15, face-41, .25, .49, 1, 0, 90)])
        smoke.append(transform(x, y, z+.56, face+90, .42, .91, 1, 0, 83))
    plane = u.load_asset('/Engine/BasicShapes/Plane')
    for label, poses in [('Flame', flames), ('Smoke', smoke)]:
        owner = spawn(u.Actor, label, 'Court/Brands')
        sheets = u.DaleEditing.plant_group(owner, plane, poses, 0, False, False)
        sheets.set_material(0, u.load_asset('/Game/Dale/Fire/M_'+label))


def skyline():
    # From the west mark the citadel sits left of the rival, leaving the
    # moonrise to the right. The chapel gives the reverse view a warm axis.
    mesh('Blackspire', 'Eastern spur', '/Game/Hearth/Blackspire',
         (62, -21, -16), -18, (.28, .28, .28))
    for part in ['Portal', 'Nave', 'Belfry', 'Timbers', 'Slates', 'Lights', 'Furnishings']:
        mesh(part, 'West shrine', '/Game/Hearth/Vespers'+part, (-13.3, 0, -.86), 180)
    pool('Vigil', (-15, -.6, 1.75), (1., .335, .087), 18, 6.3, 31)
    pool('Quatrefoil', (-10.7, 2., 6.1), (.39, .63, 1.), 46, 11, 57)

    pine, fir = plant_paths()['trees']
    oak = '/Game/Dale/Broadleaf/tree_small_02_1k'
    for asset, x, y, z, yaw, size in [
        (fir, 18, -19, -8, 42, 1.08), (pine, 15, -13, -5, 122, 1.35),
        (fir, 29, -31, -5.9, 217, 1.21), (oak, 11.6, 9, -2.3, -34, 1.49),
        (pine, 14, 15, -7.4, 105, 1.43), (fir, 13, 21, -6, -53, 1.13),
        (oak, 1, 14, -3.5, 72, 2.25), (pine, -4.5, 17, -4.2, 140, 1.58),
        (fir, -12, 12, -8.4, 77, 1.32), (oak, -15, 8.3, -2, 33, 1.88),
        (pine, -26, 15, -4.3, 16, 1.29), (pine, -24, -13, -7, 63, 1.44),
        (oak, -16.2, -9.2, -2.9, 125, 1.61), (fir, -9, -16, -9, 95, 1.18),
        (pine, -4, -13, -5.7, 161, 1.31), (fir, 7, -27, -10, 28, 1.22),
    ]:
        mesh('Windbreak', 'Below the walls', asset, (x,y,z), yaw, (size, size, size))

    for label, x,y,z, radius, glow in [
        ('East gorge', 34, -6, -4, 21, .055), ('Fir bank', 8, 22, -1, 11, .023),
        ('North scarp', -3, -24, -2, 13, .035), ('Belfry', -19, 10, -.8, 8.1, .017),
    ]:
        bank = spawn(u.LocalFogVolume, label, 'Air', xyz(x,y,z))
        bank.set_actor_scale3d(V(1,1,1)*(radius/5))
        bank.set_editor_property('tags', [u.Name('ValeMist')])
        fog = bank.get_component_by_class(u.LocalFogVolumeComponent)
        fog.set_mobility(u.ComponentMobility.MOVABLE)
        fog.set_editor_properties(dict(radial_fog_extinction=.25, height_fog_extinction=1.6,
            height_fog_falloff=515., fog_albedo=u.LinearColor(.54,.72,1.,1), fog_phase_g=.24,
            fog_emissive=u.LinearColor(.52*glow,.77*glow,1.42*glow,1.)))


def moonlight():
    sky = mesh('Moon and moving clouds', 'Air', '/Engine/EngineSky/SM_SkySphere', (0,0,0))
    radius = sky.get_editor_property('static_mesh').get_bounds().sphere_radius
    sky.get_owner().set_actor_scale3d(V(1,1,1)*(600000/radius))
    sky.set_material(0, u.load_asset('/Game/Hearth/M_Starlight'))
    sky.set_cast_shadow(False)
    sky.set_visible_in_ray_tracing(False)
    # Reuse the night's fixed exposure and grade. Side light from the
    # southern opening keeps the visor and both edges of a cut readable.
    lighting(vale=True)
    for item in actors.get_all_level_actors():
        if isinstance(item, u.DirectionalLight):
            item.set_actor_rotation(Rot(0, -43, -113), False)
            key = item.get_component_by_class(u.DirectionalLightComponent)
            key.set_light_color(u.LinearColor(.44, .65, 1., 1.))
            key.set_editor_properties(dict(intensity=6.6, light_source_angle=3.1,
                                           dynamic_shadow_distance_movable_light=4600.))
        elif isinstance(item, u.ExponentialHeightFog):
            fog = item.get_component_by_class(u.ExponentialHeightFogComponent)
            fog.set_editor_properties(dict(fog_density=.025, start_distance=620.,
                                            fog_height_falloff=.38, volumetric_fog_distance=5350.))
    pool('Steel reflection', (-4.9, -3.2, 4.8), (.75, .85, 1.), 72, 14., 106)
    pool('Sill reflection', (4.7, -2.6, 3.6), (.71, .82, 1.), 47, 11.7, 87)


def create():
    if assets.does_asset_exist(MAP) or not levels.new_level(MAP):
        raise RuntimeError('Expected an unused map path at '+MAP)
    court()
    watchfires()
    skyline()
    moonlight()
    spawn(u.PlayerStart, 'West mark', 'Duel', xyz(-3, 0, 1))
    view = spawn(u.CameraActor, 'Duel', 'Duel', xyz(-3, 0, 1.65))
    view.set_editor_property('tags', [u.Name('Duel')])
    view.get_component_by_class(u.CameraComponent).set_editor_properties(
        dict(field_of_view=78., constrain_aspect_ratio=False))
    actors.set_selected_level_actors([])
    editor.set_level_viewport_camera_info(xyz(-6, -3.4, 2.64), Rot(0, -5, 19))
    if not levels.save_current_level():
        raise RuntimeError('Failed to save '+MAP)
    u.log('Duel: saved '+MAP+' with a level stone bed at Z=0 and eight 830 cm half-spaces')


create()
