"""Add player contact to the existing Fellwater materials in Unreal Editor."""
from pathlib import Path

import unreal as u
from breeze import WIND, TREE, PINES, FROST, _load, _save, assets, graph

# Frostscape already reads two collections (wind and seasons), Unreal's limit.
# Append to the wind collection without disturbing any existing parameter IDs.
PARAMS = ('Boots', 'Stride', 'Trail', 'Motion')
SOLES = ('LeftSole','RightSole')
LABEL = 'Fellwater | Brush contact'
OUTPUT = 'Fellwater | Wind and contact'
SHADER = Path(__file__).with_name('brush_contact.hlsl')
PLANTS = '/Game/Materials/Masters/M_FoliageCustomWind'
FROST_MASTER = FROST + '/Materials/MasterMaterials/'
MW_MASTER = '/Game/MWLandscapeAutoMaterial/Materials/MASTER/MTL_MWAM_CoverFoliage_MASTER'
SPRUCE = PINES + '/MasterMaterials/MA_Summer'

# Local height pins the roots, including the pivots of upside-down ivy.
HERBS = """
float anchor = smoothstep(0.2, 15.0, ModelPoint.z);
float4 soles[2] = { LeftSole, RightSole };
float depth = 0.;
[unroll] for (int side=0; side<2; ++side)
{
    float3 blade = PointWS - soles[side].xyz;
    float2 sole = blade.xy - Motion.zw * clamp(dot(blade.xy, Motion.zw), -5., 15.);
    float patch = 1. - smoothstep(5.*5., 13.*13., dot(sole,sole));
    depth = max(depth, patch * soles[side].w * clamp(blade.z,0.,42.));
}
float3 pressed = float3(travel*.17,-.55)*depth;
float3 parted = float3(away*21. + travel*4.5, -5.) * influence;
return lerp(pressed, parted, smoothstep(58.,110.,offset.z))*anchor;
"""
CANOPY = """
float reach = length(ModelPoint.xy);
float anchor = ANCHOR;
float lift = 24.0*shoulder - 13.0*pressure - 3.5;
bend = float3(away*29.0 + travel*5.5, lift) * anchor;
"""
# Trunk material includes the first forks. Keep the central wood aligned
# with the fitted collision, while tips yield more than inner branches.
OAK = CANOPY.replace('ANCHOR', 'smoothstep(22.0, 100.0, reach)')
PINE = CANOPY.replace('ANCHOR', 'smoothstep(16.0, 62.0, reach)*smoothstep(0.0, 24.0, ModelPoint.z)')
TWIG = """
float contact = 1.0 - smoothstep(6.0,30.0,offset.z);
float relief = clamp(offset.z + 1.0, 0.0, 6.0);
bend = float3(away*(11.0-8.0*contact) + travel*2.0, shoulder*8.0 - relief*0.68*pressure);
"""
MOSS = """
float tips = smoothstep(0.0, 12.0, ModelPoint.z);
bend = float3(away*2.5, -min(4.0,max(0.0,offset.z)*0.5)*pressure + shoulder*2.0)*tips;
"""


def wind_collection():
    wind = _load(WIND)
    existing = list(wind.get_editor_property('vector_parameters'))
    names = {str(p.get_editor_property('parameter_name')) for p in existing}
    for name in PARAMS + SOLES:
        if 'Brush'+name not in names:
            v = u.CollectionVectorParameter()
            v.set_editor_property('parameter_name', 'Brush'+name)
            existing.append(v)
    if len(existing) > len(names):
        wind.set_editor_property('vector_parameters', existing)
        _save(wind)
    return wind


def contact_node(mat, wind, code, x, y):
    def node(cls, dx, dy, **props):
        expr = graph.create_material_expression(mat, cls, x+dx, y+dy)
        for key,value in props.items():
            expr.set_editor_property(key,value)
        return expr

    inputs = {
        'PointWS': node(u.MaterialExpressionWorldPosition, -530, 0,
                        world_position_shader_offset=u.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS),
        'ModelPoint': node(u.MaterialExpressionPreSkinnedPosition, -530, 164)
    }
    for i,name in enumerate(PARAMS + (SOLES if 'LeftSole' in code else ())):
        inputs[name] = node(u.MaterialExpressionCollectionParameter, -530, 310+146*i,
                            collection=wind, parameter_name='Brush'+name)
    pins = []
    for key in inputs:
        pin = u.CustomInput()
        pin.set_editor_property('input_name', key)
        pins.append(pin)
    response = node(u.MaterialExpressionCustom, -204, 0, inputs=pins, code=code,
                    description=LABEL, output_type=u.CustomMaterialOutputType.CMOT_FLOAT3)
    for pin, source in inputs.items():
        link(source, '', response, pin)
    return response


def link(src, output, dst, pin):
    if not graph.connect_material_expressions(src, output, dst, pin):
        raise RuntimeError(f'Cannot wire {src.get_name()}.{output} to {dst.get_name()}.{pin}')


def install(mat, wind, body, radius):
    code = SHADER.read_text().replace('RESPONSE', body).replace('RADIUS', str(float(radius)))
    if body == HERBS:
        code = code.replace('return bend * influence;', '')
    wpo = u.MaterialProperty.MP_WORLD_POSITION_OFFSET
    attributes = mat.get_editor_property('use_material_attributes')
    if attributes:
        # Both Frostscape masters assign wind in the first override of this node.
        target = u.find_object(mat, 'MaterialExpressionSetMaterialAttributes_0')
        inputs = graph.get_inputs_for_material_expression(mat,target)
        old = inputs[1]
        output = graph.get_input_node_output_names_for_material_expression(target)[1]
        pin = graph.get_material_expression_input_names(target)[1]
    else:
        old = graph.get_material_property_input_node(mat,wpo)
        output = graph.get_material_property_input_node_output_name(mat,wpo) if old else ''
    if old and old.get_editor_property('desc') == OUTPUT:
        node = graph.get_inputs_for_material_expression(mat,old)[1]
        if node.get_editor_property('description') != LABEL:
            raise RuntimeError('Unexpected contact input in '+mat.get_name())
        if node.get_editor_property('code') == code:
            return
        if body == HERBS and 'LeftSole' not in node.get_editor_property('code'):
            pins=list(node.get_editor_property('inputs'))
            for name in SOLES:
                extra=u.CustomInput()
                extra.set_editor_property('input_name',name)
                pins.append(extra)
            node.set_editor_property('inputs',pins)
            for i,name in enumerate(SOLES):
                src=graph.create_material_expression(mat,u.MaterialExpressionCollectionParameter,
                    node.get_editor_property('material_expression_editor_x')-340,
                    node.get_editor_property('material_expression_editor_y')+900+i*145)
                src.set_editor_property('collection',wind)
                src.set_editor_property('parameter_name','Brush'+name)
                link(src,'',node,name)
        node.set_editor_property('code',code)
    else:
        x = old.get_editor_property('material_expression_editor_x') + 380 if old else -400
        y = old.get_editor_property('material_expression_editor_y') if old else 1420
        brush = contact_node(mat,wind,code,x-240,y+390)
        combined = graph.create_material_expression(mat,u.MaterialExpressionAdd,x,y)
        combined.set_editor_property('desc',OUTPUT)
        if old:
            link(old,output,combined,'A')
        else:
            combined.set_editor_property('const_a',0.)
        link(brush,'',combined,'B')
        if attributes:
            link(combined,'',target,pin)
        elif not graph.connect_material_property(combined,'',wpo):
            raise RuntimeError('Could not update '+mat.get_name())
    if mat.get_editor_property('max_world_position_offset_displacement') < 48.:
        mat.set_editor_property('max_world_position_offset_displacement',48.)
    graph.recompile_material(mat)
    _save(mat)


def ground_detail(wind, name, master, body, instances):
    # The original parents also shade rigid cliffs, logs and stonework.
    path = '/Game/Dale/Contact/M_'+name
    mat = _load(path) if assets.does_asset_exist(path) else assets.duplicate_asset('/Game/Materials/Masters/'+master,path)
    install(mat,wind,body,63.)
    for suffix in instances:
        mi = _load('/Game/Megascans/'+suffix)
        if mi.get_editor_property('parent') != mat:
            graph.set_material_instance_parent(mi,mat)
            graph.update_material_instance(mi)
            _save(mi)


def apply_herbs():
    wind = wind_collection()
    # The snow and foliage sections of a Frostscape bush share vertices.
    for path in [FROST_MASTER+'M_Foliage', FROST_MASTER+'M_Snow', PLANTS, MW_MASTER]:
        install(_load(path),wind,HERBS,78.)


def apply():
    wind = wind_collection()
    for path in [TREE+'Branches', TREE+'Leaves', TREE+'Trunk','/Game/Hearth/M_OakCanopy']:
        install(_load(path),wind,OAK,104.)
    install(_load(SPRUCE),wind,PINE,95.)
    apply_herbs()
    ground_detail(wind,'WoodlandTwigs','M_StandardMaster',TWIG,
                  ['3D_Assets/Branch/MI_Branch','3D_Plants/DeadBranches/MI_DeadBranches'])
    ground_detail(wind,'SoftMoss','M_BlendMaster',MOSS,
                  ['3D_Assets/IcelandicMossClusters/MI_IcelandicMossClusters'])


if __name__ == '__main__':
    apply()
