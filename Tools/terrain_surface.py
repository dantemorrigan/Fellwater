"""Local edits to the six saved trail and road materials. No extra texture reads."""
import unreal as u
from dale import assets
from footing import custom
from moonfall_materials import graph, link, node, props

# The paint channels have different meanings on the forest and valley surveys.
# Only the fourth channel is shared. White is undisturbed, black is a 4 cm cut.
DRAINAGE = """
float up = saturate(normalize(GroundUp).z);
float still = smoothstep(.954,.996,up);
float steep = 1.-smoothstep(.69,.923,up);
float chips = smoothstep(.055,.235,Stone.r+.21*Broad.g);
float humus = smoothstep(.033,.145,Broad.g);
float tread = smoothstep(.025,.60,1.-Uncut+.065*(humus-.5));
float wet = Original.z * lerp(.37,1.,still);
"""

VERGES = {
    'M_DaleRainwash': """
// The compressed centre wears down to earth. Keep shingle at the beck.
float soil = lerp(Original.x,LeafCover*(.62+.32*humus),tread);
float rock = max(Original.y,ShaleCover*tread*(.12+.26*chips));
wet = max(wet,Damp*tread*still*(.10+.29*(1.-humus)));
""",
    'M_HearthRainwash': """
// Fine dark grit in the wheel hollows, angular chips on the crown.
float soil = lerp(Original.x,LeafCover*(.35+.4*humus),tread);
float rock = lerp(Original.y,ShaleCover*(.18+.32*chips),tread);
wet *= lerp(.34,.82,tread)*(1.-.24*humus);
float rut = Damp*tread*(.14+still*(.18+.50*(1.-humus)));
wet = min(.56,max(wet,rut));
""",
    'M_MoonfallRainwash': """
// Washed shale on the walk line. Retain damp leaves beneath the mossy banks.
float soil = Original.x*(1.-.64*tread);
float rock = max(Original.y,ShaleCover*tread*(.45+.46*chips));
wet *= 1.-.33*tread*chips;
"""}

RAINWASH = """
rock = max(rock,steep*ShaleCover*(.18+.57*chips));
float nearField = 1.-smoothstep(1600.,4900.,RangeCm);
return saturate(float3(soil,rock,wet))*nearField + Original*saturate(1.-nearField);
"""

WOOD = """
float peat = max(Original.x,tread*(.79+.16*humus));
float rock = max(Original.y,tread*(.21+.39*chips));
rock = max(rock,steep*(.18+.5*chips));
float hollows = Damp*tread*still*(1.-humus)*(.83-.61*chips);
return saturate(float3(peat,rock,max(wet,hollows)));
"""

# Bend all maps of each scan by the same amount in metres. The maximum
# gradient is low so tangent-space relief still follows the photographed grit.
GRAIN = """
float2 p = Survey * {metres};
float2 q = float2(dot(p,float2(.51,.32)),dot(p,float2(-.31,.44)));
float2 bend = .185*sin(q)+.063*sin(q.yx*1.61+q*.45);
return Survey + bend / {metres};
"""


def expression_tree(material):
    pending = [graph.get_material_property_input_node(material,key)
               for key in (props.MP_BASE_COLOR,props.MP_NORMAL,props.MP_ROUGHNESS)]
    seen = set()
    while pending:
        expr = pending.pop()
        if not expr or expr.get_name() in seen:
            continue
        seen.add(expr.get_name())
        pending.extend(graph.get_inputs_for_material_expression(material,expr))
        yield expr


def drift_scans(mat, expressions, forest):
    offsets = {}
    for sample in expressions:
        if not isinstance(sample,u.MaterialExpressionTextureSample):
            continue
        tex = sample.get_editor_property('texture')
        if not tex or not tex.get_name().startswith(('rock_ground_02_', 'brown_mud_leaves_01_')):
            continue
        inputs = graph.get_inputs_for_material_expression(mat,sample)
        uv = inputs[0] if inputs else None
        if not isinstance(uv,u.MaterialExpressionTextureCoordinate):
            continue  # Shared world-space strip at the lay-by, or already finished.
        tile = uv.get_editor_property('u_tiling')
        if tile < .6 or abs(tile-uv.get_editor_property('v_tiling')) > .001:
            continue
        key = uv.get_name()
        if key not in offsets:
            x = uv.get_editor_property('material_expression_editor_x')
            y = uv.get_editor_property('material_expression_editor_y')
            uv.set_editor_property('material_expression_editor_x',x-310)
            code = GRAIN.format(metres=f'{(1. if forest else 2.45)/tile:.7f}')
            drift = custom(mat,'Grain across the slope',code,dict(Survey=uv),x-78,y)
            drift.set_editor_property('output_type',u.CustomMaterialOutputType.CMOT_FLOAT2)
            offsets[key] = drift
        link(offsets[key],sample,'Coordinates')
    return len(offsets)


def refine_cover(mat, nodes, forest):
    if forest:
        source = nodes['Worn peat, loose stone and standing water']
        targets = ('Dark humus under hemlocks','Silt below calm pools','Rain film on exposed stone')
        pin = 'Mask'
    else:
        source = nodes['Trail edges, scree and damp hollows']
        targets = ('Litter and gravel','Fragment relief','Damp soil')
        pin = 'Cover'
    inputs = graph.get_inputs_for_material_expression(mat,source)
    paint = inputs[0]
    values = dict(Original=source,Uncut=paint,Broad=inputs[1])
    if forest:
        values.update(Stone=inputs[2],Damp=inputs[5])
        x,y = -1000,-2190
        code = DRAINAGE+WOOD
    else:
        values.update(Stone=inputs[5],RangeCm=inputs[3],LeafCover=inputs[7],
                      ShaleCover=inputs[8],Damp=inputs[9])
        x,y = -525,-3990
        code = DRAINAGE+VERGES[mat.get_name()]+RAINWASH
    values['GroundUp'] = node(mat,'VertexNormalWS',x-340,y-260)
    mask = custom(mat,'Trail drainage',code,values,x,y)
    link(paint,mask,'Uncut','A')
    for label in targets:
        link(mask,nodes[label],pin)


def replace_line(expr, previous, replacement):
    code = expr.get_editor_property('code').replace('\r\n','\n')
    if replacement in code:
        return False
    if code.count(previous) != 1:
        raise RuntimeError('Preserving an edited '+expr.get_editor_property('description'))
    expr.set_editor_property('code',code.replace(previous,replacement))
    return True


def finish(mat):
    kind = mat.get_name()
    expressions = list(expression_tree(mat))
    nodes = {e.get_editor_property('description'):e for e in expressions
             if isinstance(e,u.MaterialExpressionCustom)}
    forest = kind in ('M_RainSoakedTrail','M_GreenThreshold')
    changed = False
    if kind == 'M_WetAsphalt':
        lines = nodes['Worn edges, wet wheel tracks and centre paint']
        changed |= replace_line(lines,
            'float dash = 1.-smoothstep(1.56,1.60,abs(frac(UV.y/8.5)*8.5-4.25));',
            'float along = clamp(.5*fwidth(UV.y),.02,1.55);\n'
            'float dash = 1.-smoothstep(1.58-along,1.58+along,abs(frac(UV.y/8.5)*8.5-4.25));')
        changed |= replace_line(nodes['Weathered tarmac and a soft gravel verge'],
            'float cracks = 1.-smoothstep(.007,width,min(joint,seam));',
            'float pixel = max(fwidth(UV.x),fwidth(UV.y));\n'
            'float cracks = (1.-smoothstep(.007,width,min(joint,seam)))*(1.-smoothstep(.018,.09,pixel));')
    elif forest or kind in VERGES:
        if 'Trail drainage' not in nodes:
            refine_cover(mat,nodes,forest)
            changed = True
        if drift_scans(mat,expressions,forest):
            changed = True
        if forest:
            forest_floor = nodes['Dark humus under hemlocks']
            changed |= replace_line(forest_floor,'float3(.43,.45,.43)*GritArm.r',
                'float3(.59,.56,.50)*lerp(.29,1.,GritArm.r)')
            changed |= replace_line(forest_floor,'(.54+.80*Paint.b)*(1.-.54*Mask.z)',
                '(.67+.69*Paint.b)*(1.-.37*Mask.z)')
            changed |= replace_line(nodes['Rain film on exposed stone'],'.082,Mask.z','.144,Mask.z')
        if kind == 'M_GreenThreshold':
            # Leave both sides of the common 190 m mesh boundary on the same scan.
            changed |= replace_line(nodes['Meadow beyond the grass cards'],'struct Tufts {',
                'mask *= smoothstep(.17,1.74,abs(p.x+2.5));\nstruct Tufts {')
    else:
        raise RuntimeError('Unexpected terrain material '+mat.get_path_name())
    if changed:
        graph.recompile_material(mat)
        if not assets.save_loaded_asset(mat,False):
            raise RuntimeError('Cannot save '+kind)
    u.log(f'Trail material {kind}: changed={changed}')
