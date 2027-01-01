"""Balance Hearth oak crowns. Run directly for the material only."""
import sys
from pathlib import Path

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import unreal as u
from dale import actors, assets, editor
from moonfall_materials import graph, link, node, props, save

OAK = '/Game/Dale/Broadleaf/tree_small_02_1k'
LEAVES = '/Game/Dale/Broadleaf/M_Tree_Leaves'
CANOPY = '/Game/Hearth/M_OakCanopy'
LABEL = 'Hearth oak leaves, 35 to 95 m'
NIGHT = 'Hearth | Moonlit leaf'
RIDGE = 'Hearth | Ridge specular'


def canopy_material():
    spec = None
    if assets.does_asset_exist(CANOPY):
        mat = u.load_asset(CANOPY)
        base = graph.get_material_property_input_node(mat,props.MP_BASE_COLOR)
        if not base or base.get_editor_property('desc') != LABEL:
            raise RuntimeError('Unexpected oak material at '+CANOPY)
        spec = graph.get_material_property_input_node(mat,props.MP_SPECULAR)
        if spec:
            if spec.get_editor_property('desc') == RIDGE:
                return mat
            if spec.get_editor_property('desc') != NIGHT:
                raise RuntimeError('Preserving custom specular input at '+CANOPY)
        # Reuse the original distance ramp and the existing wind/contact graph.
        gain = graph.get_inputs_for_material_expression(mat,base)[1]
        if not isinstance(gain,u.MaterialExpressionLinearInterpolate):
            raise RuntimeError('Missing oak distance ramp')
        fade = next(x for x in graph.get_inputs_for_material_expression(mat,gain)
                    if isinstance(x,u.MaterialExpressionSmoothStep))
        distance = next(x for x in graph.get_inputs_for_material_expression(mat,fade)
                        if isinstance(x,u.MaterialExpressionDistance))
        if not spec:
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
    # The outer stands have no self-shadow and the moon shines through
    # several layers of leaves. Preserve the lane's original response,
    # then soften only the far lobes as detailed shadowing drops away.
    ridge = node(mat,'SmoothStep',-1080,-400,const_min=8000.,const_max=20500.,
                 desc='Hearth | Outer woods, 80 to 205 m')
    link(distance,ridge,'Value')

    def blend(near,far,y,label):
        ramp = node(mat,'LinearInterpolate',-510,y,const_b=far,desc=label)
        link(near,ramp,'A')
        link(ridge,ramp,'Alpha')
        return ramp

    link(blend(gain,.26,-680,'Ridge albedo'),base,'B')
    transmitted = graph.get_material_property_input_node(mat,props.MP_SUBSURFACE_COLOR)
    if not transmitted or transmitted.get_editor_property('desc') != LABEL:
        transmitted = node(mat,'Multiply',-35,-455,desc=LABEL)
        transmission = node(mat,'Constant',-780,-350,r=.43,desc='Transmission')
    else:
        transmission = graph.get_inputs_for_material_expression(mat,transmitted)[1]
    link(base,transmitted,'A')
    link(blend(transmission,.12,-435,'Ridge transmission'),transmitted,'B')
    rough = graph.get_material_property_input_node(mat,props.MP_ROUGHNESS)
    if not spec:
        spec = node(mat,'Constant',-780,-130,r=.23,desc=NIGHT)
        rough.set_editor_property('r',.76)
    for expr,y in ((transmission,-360),(spec,-145),(rough,70)):
        expr.set_editor_properties(dict(material_expression_editor_x=-780,material_expression_editor_y=y))
    return save(mat,{props.MP_BASE_COLOR:base,props.MP_SUBSURFACE_COLOR:transmitted,
                     props.MP_SPECULAR:blend(spec,.055,-220,RIDGE),
                     props.MP_ROUGHNESS:blend(rough,.93,0,'Ridge roughness')})


def install():
    import hearth_needles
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
          f'{existing} already assigned, outer woods transition 80 to 205 m')
    hearth_needles.fit()


if __name__ == '__main__':
    canopy_material()
