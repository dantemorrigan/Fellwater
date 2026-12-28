"""Run in Unreal Editor after importing the scenery scans. Keep authored shapes."""
from math import atan2, degrees, dist, hypot

import unreal as u

from dale import assets, scan


# Hull count, vertex limit and V-HACD voxel budget for the original scan.
# The same asset can be a small stone or part of a much larger cliff face.
HULLS = {
    'IcelandicBoulder': (2, 48, 160000),
    'HovsBeachRock': (2, 48, 160000),
    'IcelandicMossyRocks': (5, 48, 240000),
    'MossyEmbankmentB': (5, 40, 180000),
    'MossyLog': (5, 32, 160000),
    'BrokenPineStump': (3, 32, 120000),
    'BrokenPineAssembly': (8, 32, 240000),
    'ForestRootsA': (5, 32, 160000),
    'ForestRootsB': (5, 32, 160000),
    **{f'MossyStonesPack_{i:02d}': (1, 28, 60000) for i in range(4)},
}


# Local centimetres measured on the connected trunk in LOD0. End the oak
# at the upper fork so the flexible branches remain clear of the player.
SPRUCE = '/Game/ThirdParty/PN_interactiveSpruceForest/Meshes/'
TRUNKS = {
    '/Game/Dale/Broadleaf/tree_small_02_1k': [
        ((0, 0, -6), (4, -3, 51), 8.5),
        ((4, -3, 51), (15, 15, 131), 8),
        ((15, 15, 131), (16, 34, 176), 7),
        ((16, 34, 176), (4, 64, 230), 6)],
    SPRUCE + 'full/high/spruce_full_01': [
        ((-3, 0, -8), (-6, 1, 160), 22),
        ((-6, 1, 160), (-7, 2, 430), 18)],
    SPRUCE + 'half/high/spruce_half_01': [
        ((1, 0, -8), (-4, -1, 225), 19),
        ((-4, -1, 225), (-10, -1, 570), 16)],
    SPRUCE + 'half/low/spruce_half_01_low': [
        ((0, 0, -8), (-5, -1, 225), 19),
        ((-5, -1, 225), (-10, -1, 570), 16)],
    SPRUCE + 'half/high/spruce_half_02': [
        ((0, 1, -8), (0, 0, 206), 25),
        ((0, 0, 206), (0, -1, 560), 21)],
}


def capsule(a, b, radius):
    dx, dy, dz = [j-i for i, j in zip(a, b)]
    pitch = -degrees(atan2(hypot(dx, dy), dz))
    yaw = degrees(atan2(dy, dx))
    shape = u.KSphylElem()
    shape.set_editor_properties(dict(center=u.Vector(*[(i+j)/2 for i, j in zip(a, b)]),
                                     rotation=u.Rotator(0, pitch, yaw),
                                     radius=radius, length=dist(a, b)))
    return shape


def fit_trunks():
    for path, sections in TRUNKS.items():
        mesh = u.load_asset(path)
        body = mesh.get_editor_property('body_setup')
        geometry = body.get_editor_property('agg_geom')
        if len(geometry.get_editor_property('sphyl_elems')) > 1:
            continue
        parts = [capsule(*section) for section in sections]
        geometry.set_editor_property('sphyl_elems', parts)
        body.set_editor_property('agg_geom', geometry)
        if not assets.save_loaded_asset(mesh, False):
            raise RuntimeError(f'Cannot save trunk collision for {path}')
        u.log(f'FellSolids {mesh.get_name()}: {len(parts)} trunk sections')


def apply():
    tools = u.get_editor_subsystem(u.StaticMeshEditorSubsystem)
    for name, settings in HULLS.items():
        mesh = u.load_asset(scan(name))
        if not mesh:
            raise RuntimeError(f'Missing scenery asset {name}')
        # The subsystem reports boxes, capsules and spheres separately from hulls.
        if tools.get_simple_collision_count(mesh) or tools.get_convex_collision_count(mesh):
            continue
        tools.set_convex_decomposition_collisions(mesh, *settings)
        if not tools.get_convex_collision_count(mesh):
            # Some imports have no section marked for collision. Fit to the
            # full vertex set in that case, including the underside of the rock.
            tools.add_simple_collisions(mesh, u.ScriptCollisionShapeType.NDOP26)
        count = tools.get_convex_collision_count(mesh)
        if count <= 0 or not assets.save_loaded_asset(mesh, False):
            raise RuntimeError(f'Cannot save solid collision for {name}')
        u.log(f'FellSolids {name}: {count} convex hulls')
    fit_trunks()


if __name__ == '__main__':
    apply()
