"""Refit existing Hearth Vale ground cover against the saved terrain in Unreal."""
from pathlib import Path
import sys

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import unreal as u
import dale
from hearth import MAP


def night_grass(mesh):
    # Keep the shared wind, trample graph and texture maps. Other levels still
    # use the daylight instances on the mesh.
    source = mesh.get_material(0)
    path = '/Game/Hearth/MI_Night' + mesh.get_name()[3:]
    mat = (u.load_asset(path) if dale.assets.does_asset_exist(path) else
           dale.assets.duplicate_asset(source.get_path_name(), path))
    graph = u.MaterialEditingLibrary
    for key, value in {'Brightness': 1.32, 'Specular Leafs': .12, 'SSS Amount': .57}.items():
        if not graph.set_material_instance_scalar_parameter_value(mat, key, value):
            raise RuntimeError(path + ' missing ' + key)
    graph.update_material_instance(mat)
    if not dale.assets.save_loaded_asset(mat, False):
        raise RuntimeError('Cannot save ' + path)
    return mat


def fit_grass():
    if not dale.editor.get_editor_world().get_path_name().startswith(MAP + '.'):
        raise RuntimeError('Open ' + MAP + ' first')
    scene = dale.actors.get_all_level_actors()
    terrain, = [a.static_mesh_component for a in scene if isinstance(a, u.StaticMeshActor)
                and a.static_mesh_component.static_mesh
                and a.static_mesh_component.static_mesh.get_name() == 'SM_HearthVale']
    paths = dale.plant_paths()
    grasses = set(paths['meadow'] + paths['grass'] + paths['dry'])
    overrides = {}
    total = 0
    for actor in scene:
        folder = str(actor.get_folder_path())
        for group in actor.get_components_by_class(u.InstancedStaticMeshComponent):
            mesh = group.static_mesh
            if not mesh or not group.get_instance_count():
                continue
            path = mesh.get_path_name().split('.')[0]
            if path not in grasses and folder not in ('Wild verge', 'Thorn brakes'):
                continue
            if not u.DaleEditing.fit_ground_cover(group, terrain, path in paths['shrubs']):
                raise RuntimeError('Could not fit ' + folder + '/' + mesh.get_name())
            total += group.get_instance_count()
            if path in paths['meadow']:
                if path not in overrides:
                    overrides[path] = night_grass(mesh)
                group.set_material(0, overrides[path])
    if set(overrides) != set(paths['meadow']):
        raise RuntimeError('Incomplete Hearth pasture')
    u.log(f'Hearth ground cover fitted {total} instances')


def adjust_lights():
    from vespers import OUTDOOR_FILLS
    from weather_polish import ROAD_FILLS, soften_road_light, village_night
    scene = dale.actors.get_all_level_actors()
    key, = [a.get_component_by_class(u.DirectionalLightComponent) for a in scene if isinstance(a, u.DirectionalLight)]
    sky, = [a.get_component_by_class(u.SkyLightComponent) for a in scene if isinstance(a, u.SkyLight)]
    volume, = [a for a in scene if isinstance(a, u.PostProcessVolume) and a.get_editor_property('unbound')]
    village_night(key, sky, volume)
    fills = {row[0]: row[3] for row in ROAD_FILLS + OUTDOOR_FILLS}
    for actor in scene:
        if isinstance(actor, u.PointLight) and actor.get_actor_label() in fills:
            soften_road_light(actor.get_component_by_class(u.PointLightComponent), fills.pop(actor.get_actor_label()))
    if fills:
        raise RuntimeError('Missing fill lights ' + str(list(fills)))


if __name__ == '__main__':
    fit_grass()
    adjust_lights()
    dale.save()
    u.log('Hearth ground and moonlight saved')
