"""Balance distant oak crowns in Hearth Vale. The caller saves the level."""
import unreal as u
from dale import actors, assets, editor
from moonfall_materials import graph, link, node, props, save

OAK = '/Game/Dale/Broadleaf/tree_small_02_1k'
LEAVES = '/Game/Dale/Broadleaf/M_Tree_Leaves'
CANOPY = '/Game/Hearth/M_OakCanopy'
LABEL = 'Hearth oak leaves, 35 to 95 m'


def canopy_material():
    if assets.does_asset_exist(CANOPY):
        mat = u.load_asset(CANOPY)
        base = graph.get_material_property_input_node(mat,props.MP_BASE_COLOR)
        if not base or base.get_editor_property('desc') != LABEL:
            raise RuntimeError('Unexpected oak material at '+CANOPY)
        return mat

    mat = assets.duplicate_asset(LEAVES,CANOPY)
    if not mat:
        raise RuntimeError('Could not copy '+LEAVES)
    # Radial distance keeps the tint constant when the player turns in place.
    distance = node(mat,'Distance',-1330,-670)
    link(node(mat,'CameraPositionWS',-1660,-750),distance,'A')
    link(node(mat,'WorldPosition',-1660,-560),distance,'B')
    fade = node(mat,'SmoothStep',-1090,-665,const_min=3500.,const_max=9500.)
    link(distance,fade,'Value')
    gain = node(mat,'LinearInterpolate',-790,-665,const_a=1.,const_b=.71)
    link(fade,gain,'Alpha')
    outputs = {}
    for prop, y in ((props.MP_BASE_COLOR,-680),(props.MP_SUBSURFACE_COLOR,-470)):
        original = graph.get_material_property_input_node(mat,prop)
        if not original:
            if prop == props.MP_BASE_COLOR:
                raise RuntimeError('Missing oak leaf colour')
            continue
        scaled = node(mat,'Multiply',-245,y,desc=LABEL)
        link(original,scaled,'A',graph.get_material_property_input_node_output_name(mat,prop))
        link(gain,scaled,'B')
        outputs[prop] = scaled
    return save(mat,outputs)


def install():
    if not editor.get_editor_world().get_path_name().startswith('/Game/Hearth/Hearth.'):
        raise RuntimeError('Open Hearth Vale first')
    oak = u.load_asset(OAK)
    source = u.load_asset(LEAVES)
    if not oak or not source:
        raise RuntimeError('Missing broadleaf assets')
    pending = []
    existing = 0
    for actor in actors.get_all_level_actors():
        for group in actor.get_components_by_class(u.InstancedStaticMeshComponent):
            if group.get_editor_property('static_mesh') != oak:
                continue
            for slot in range(group.get_num_materials()):
                material = group.get_material(slot)
                if material == source:
                    pending.append((group,slot))
                elif material and material.get_path_name().split('.')[0] == CANOPY:
                    existing += 1
    if pending:
        mat = canopy_material()
        for group,slot in pending:
            group.modify()
            group.set_material(slot,mat)
    count = sum(group.get_instance_count() for group,_ in pending)
    u.log(f'HEARTH CANOPY {len(pending)} changed oak slots ({count} instances), '
          f'{existing} already assigned, leaf gain 1.00 at 35 m to 0.71 at 95 m')
