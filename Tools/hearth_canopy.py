"""Balance moonlit oak crowns in Hearth Vale. The caller saves the level."""
import unreal as u
from dale import actors, assets, editor
from moonfall_materials import graph, link, node, props, save

OAK = '/Game/Dale/Broadleaf/tree_small_02_1k'
LEAVES = '/Game/Dale/Broadleaf/M_Tree_Leaves'
CANOPY = '/Game/Hearth/M_OakCanopy'
LABEL = 'Hearth oak leaves, 35 to 95 m'
NIGHT = 'Hearth | Moonlit leaf'


def canopy_material():
    if assets.does_asset_exist(CANOPY):
        mat = u.load_asset(CANOPY)
        base = graph.get_material_property_input_node(mat,props.MP_BASE_COLOR)
        if not base or base.get_editor_property('desc') != LABEL:
            raise RuntimeError('Unexpected oak material at '+CANOPY)
        spec = graph.get_material_property_input_node(mat,props.MP_SPECULAR)
        if spec:
            if spec.get_editor_property('desc') != NIGHT:
                raise RuntimeError('Preserving custom specular input at '+CANOPY)
            return mat
        # Reuse the original distance ramp and the existing wind/contact graph.
        gain = graph.get_inputs_for_material_expression(mat,base)[1]
        if not isinstance(gain,u.MaterialExpressionLinearInterpolate):
            raise RuntimeError('Missing oak distance ramp')
        gain.set_editor_properties(dict(const_a=.80,const_b=.64))
    else:
        mat = assets.duplicate_asset(LEAVES,CANOPY)
        if not mat:
            raise RuntimeError('Could not copy '+LEAVES)
        distance = node(mat,'Distance',-1330,-670)
        link(node(mat,'CameraPositionWS',-1660,-750),distance,'A')
        link(node(mat,'WorldPosition',-1660,-560),distance,'B')
        fade = node(mat,'SmoothStep',-1090,-665,const_min=3500.,const_max=9500.)
        link(distance,fade,'Value')
        gain = node(mat,'LinearInterpolate',-790,-665,const_a=.80,const_b=.64)
        link(fade,gain,'Alpha')
        base = node(mat,'Multiply',-245,-680,desc=LABEL)
        link(graph.get_material_property_input_node(mat,props.MP_BASE_COLOR),base,'A',
             graph.get_material_property_input_node_output_name(mat,props.MP_BASE_COLOR))
        link(gain,base,'B')

    # Both sides use the same scan. Full albedo in the transmission channel
    # made backlit oak crowns glow against the night sky.
    transmitted = graph.get_material_property_input_node(mat,props.MP_SUBSURFACE_COLOR)
    if not transmitted or transmitted.get_editor_property('desc') != LABEL:
        transmitted = node(mat,'Multiply',-35,-455,desc=LABEL)
    link(base,transmitted,'A')
    link(node(mat,'Constant',-275,-370,r=.43,desc='Transmission'),transmitted,'B')
    rough = graph.get_material_property_input_node(mat,props.MP_ROUGHNESS)
    rough.set_editor_property('r',.76)
    return save(mat,{props.MP_BASE_COLOR:base,props.MP_SUBSURFACE_COLOR:transmitted,
                     props.MP_SPECULAR:node(mat,'Constant',-250,-200,r=.23,desc=NIGHT)})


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
    mat = canopy_material()
    if pending:
        for group,slot in pending:
            group.modify()
            group.set_material(slot,mat)
    count = sum(group.get_instance_count() for group,_ in pending)
    u.log(f'HEARTH CANOPY {len(pending)} changed oak slots ({count} instances), '
          f'{existing} already assigned, leaf gain 0.80 at 35 m to 0.64 at 95 m')
