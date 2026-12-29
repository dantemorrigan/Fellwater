"""Refit existing Hearth Vale ground cover against the saved terrain in Unreal."""
from pathlib import Path
import sys

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import unreal as u
import dale
from hearth import MAP


def ground_groups(scene, paths):
    # Vespers uses the same grass meshes on paving and the raised chancel.
    # Only the outdoor groups below are rooted in SM_HearthVale.
    from trail_verges import FOLDER as trail_folder
    meadow = set(paths['meadow'])
    blades = set(paths['grass'] + paths['dry'])
    allowed = {
        'Pasture': meadow,
        'Wild verge': blades.union(paths['herbs'], paths['ferns']),
        'Thorn brakes': set(paths['shrubs']),
        trail_folder: blades,
    }
    for actor in scene:
        folder = str(actor.get_folder_path())
        if folder not in allowed:
            continue
        for group in actor.get_components_by_class(u.InstancedStaticMeshComponent):
            mesh = group.static_mesh
            if not mesh or not group.get_instance_count():
                continue
            path = mesh.get_path_name().split('.')[0]
            if path in allowed[folder]:
                yield group, path, folder


def night_grass(mesh):
    # Keep the shared wind, trample graph and texture maps on the source mesh.
    source = mesh.get_material(0)
    path = '/Game/Hearth/MI_Night' + mesh.get_name()[3:]
    if not isinstance(source, u.MaterialInstanceConstant):
        raise RuntimeError('Unexpected meadow material on ' + mesh.get_name())
    if dale.assets.does_asset_exist(path):
        mat = u.load_asset(path)
        if (not isinstance(mat, u.MaterialInstanceConstant) or mat == source
                or mat.get_editor_property('parent') != source.get_editor_property('parent')):
            raise RuntimeError('Preserving unrelated material at ' + path)
    else:
        mat = dale.assets.duplicate_asset(source.get_path_name(), path)
        if not mat:
            raise RuntimeError('Cannot copy meadow material to ' + path)
    graph = u.MaterialEditingLibrary
    for key, value in {'Brightness': 1.32, 'Specular Leafs': .12, 'SSS Amount': .57}.items():
        if not graph.set_material_instance_scalar_parameter_value(mat, key, value):
            raise RuntimeError(path + ' missing ' + key)
    graph.update_material_instance(mat)
    return mat


def hearth_scene():
    if not dale.editor.get_editor_world().get_path_name().startswith(MAP + '.'):
        raise RuntimeError('Open ' + MAP + ' first')
    return dale.actors.get_all_level_actors()


def fit_grass(check_distant_turf=False):
    scene = hearth_scene()
    terrain, = [a.static_mesh_component for a in scene if isinstance(a, u.StaticMeshActor)
                and a.static_mesh_component.static_mesh
                and a.static_mesh_component.static_mesh.get_name() == 'SM_HearthVale']
    if check_distant_turf:
        # The initial weather import runs before the switchback material exists.
        # On a finished map check the material actually assigned to the terrain.
        from hearth_veil import pasture_field, HEATHER
        material = terrain.get_material(0)
        field = pasture_field(material)
        if field.get_editor_property('code').replace('\r\n', '\n').strip() != HEATHER.strip():
            raise RuntimeError('Review the distant turf edits in ' + material.get_path_name())
        u.log('Hearth distant turf verified on ' + material.get_path_name())
    paths = dale.plant_paths()
    groups = list(ground_groups(scene, paths))
    meshes = {path: group.static_mesh for group, path, folder in groups if folder == 'Pasture'}
    if set(meshes) != set(paths['meadow']):
        raise RuntimeError('Incomplete Hearth pasture')

    # Finish tracing every group before writing either material package.
    total = 0
    for group, path, folder in groups:
        if not u.DaleEditing.fit_ground_cover(group, terrain, path in paths['shrubs']):
            raise RuntimeError('Could not fit ' + folder + '/' + group.static_mesh.get_name())
        total += group.get_instance_count()
    overrides = {path: night_grass(mesh) for path, mesh in meshes.items()}
    for group, path, folder in groups:
        if path in overrides:
            group.set_material(0, overrides[path])
            if group.get_material(0) != overrides[path]:
                raise RuntimeError('Could not assign ' + path)
    for mat in overrides.values():
        if not dale.assets.save_loaded_asset(mat, False):
            raise RuntimeError('Cannot save ' + mat.get_path_name())
    u.log(f'Hearth ground cover fitted {total} instances in {len(groups)} groups')


def adjust_lights():
    from vespers import OUTDOOR_FILLS
    from weather_polish import ROAD_FILLS, soften_road_light, village_night
    scene = hearth_scene()
    key, = [a.get_component_by_class(u.DirectionalLightComponent) for a in scene if isinstance(a, u.DirectionalLight)]
    sky, = [a.get_component_by_class(u.SkyLightComponent) for a in scene if isinstance(a, u.SkyLight)]
    volume, = [a for a in scene if isinstance(a, u.PostProcessVolume) and a.get_editor_property('unbound')]
    fills = {}
    for row in ROAD_FILLS + OUTDOOR_FILLS:
        name, peak = row[0], row[3]
        lights = [a for a in scene if isinstance(a, u.PointLight) and a.get_actor_label() == name]
        if len(lights) != 1 or name in fills:
            raise RuntimeError('Expected one outdoor fill named ' + name)
        fills[name] = lights[0].get_component_by_class(u.PointLightComponent), peak

    village_night(key, sky, volume)
    for light, peak in fills.values():
        soften_road_light(light, peak)
    sky.recapture_sky()
    u.log(f"Hearth night: moon={key.get_editor_property('intensity'):.2f}, "
          f"sky={sky.get_editor_property('intensity'):.2f}, fills={len(fills)}")


if __name__ == '__main__':
    # Only the dedicated batch run may leave the editor startup map.
    if ('-ApplyHearthGround' in u.SystemLibrary.get_command_line().split()
            and not dale.editor.get_editor_world().get_path_name().startswith(MAP + '.')):
        if not dale.levels.load_level(MAP):
            raise RuntimeError('Cannot load ' + MAP)
    adjust_lights()
    fit_grass(check_distant_turf=True)
    dale.save()
    u.log('Hearth ground and moonlight saved')
