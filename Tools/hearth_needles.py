"""Match Hearth's spruce foliage and last LOD to the distant oak crowns."""
from pathlib import Path
import sys

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import unreal as u
from breeze import PINES
from dale import actors, assets, editor, save
from moonfall_materials import graph, link, node, props, save as save_material

DEST = '/Game/Hearth/Canopy/'
LABEL = 'Hearth | Distant needles'


def shade(master):
    # The same spruce scans also line the daylight road. Leave their shared
    # parents intact, including the branch, bark and pivot painter passes.
    path = DEST + master.get_name()
    if assets.does_asset_exist(path):
        mat = u.load_asset(path)
        base = graph.get_material_property_input_node(mat, props.MP_BASE_COLOR)
        if base.get_editor_property('desc') != LABEL:
            raise RuntimeError('Unexpected canopy graph ' + path)
        return mat
    mat = assets.duplicate_asset(master.get_path_name().split('.')[0], path)
    distance = node(mat, 'Distance', -1580, 3140)
    link(node(mat, 'CameraPositionWS', -1900, 3060), distance, 'A')
    link(node(mat, 'WorldPosition', -1900, 3210), distance, 'B')
    fade = node(mat, 'SmoothStep', -1350, 3130, const_min=8000., const_max=20500., desc=LABEL)
    link(distance, fade, 'Value')
    outputs = {}
    for prop, far, y in ((props.MP_BASE_COLOR, .43, 2850),
                         (props.MP_SUBSURFACE_COLOR, .16, 3060),
                         (props.MP_SPECULAR, .35, 3270)):
        source = graph.get_material_property_input_node(mat, prop)
        if not source:
            continue
        name = graph.get_material_property_input_node_output_name(mat, prop)
        gain = node(mat, 'LinearInterpolate', -1060, y, const_a=1., const_b=far)
        link(fade, gain, 'Alpha')
        result = node(mat, 'Multiply', -805, y, desc=LABEL)
        link(source, result, 'A', name)
        link(gain, result, 'B')
        outputs[prop] = result
    if props.MP_BASE_COLOR not in outputs:
        raise RuntimeError('No colour input on ' + path)
    u.log(f'Hearth needles {path} inputs {list(outputs)}')
    return save_material(mat, outputs)


def local_surface(source):
    if isinstance(source, u.Material):
        return shade(source)
    path = DEST + source.get_name()
    if assets.does_asset_exist(path):
        return u.load_asset(path)
    # Keep the species-specific static switches and texture overrides.
    parent = local_surface(source.get_editor_property('parent'))
    result = assets.duplicate_asset(source.get_path_name().split('.')[0], path)
    graph.set_material_instance_parent(result, parent)
    graph.update_material_instance(result)
    if result.get_editor_property('parent') != parent or not assets.save_loaded_asset(result, False):
        raise RuntimeError('Could not save ' + path)
    return result


def fit():
    if not editor.get_editor_world().get_path_name().startswith('/Game/Hearth/Hearth.'):
        raise RuntimeError('Open Hearth Vale first')
    pending = []
    surfaces = {}
    for actor in actors.get_all_level_actors():
        for group in actor.get_components_by_class(u.InstancedStaticMeshComponent):
            mesh = group.get_editor_property('static_mesh')
            if not mesh or mesh.get_name() not in ('spruce_full_01', 'spruce_half_01'):
                continue
            for i in range(group.get_num_materials()):
                mat = group.get_material(i)
                if not mat or not mat.get_path_name().startswith(PINES + '/MaterialInstances/'):
                    continue
                if not mat.get_name().endswith(('_leaf', '_imposter')):
                    continue
                if mat not in surfaces:
                    surfaces[mat] = local_surface(mat)
                pending.append((group, i, surfaces[mat]))
    for group, i, mat in pending:
        group.modify()
        group.set_material(i, mat)
    u.log(f'Hearth needles updated {len(pending)} spruce slots from {len(surfaces)} sources')
    return len(pending)


if __name__ == '__main__' and fit():
    save()
