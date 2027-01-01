"""The scarlet gate. Only the isolated mountain keep uses these finishes."""
from pathlib import Path
import sys

sys.dont_write_bytecode = True
sys.path.insert(0,str(Path(__file__).resolve().parent))

import unreal as u
from dale import assets
from blackspire import custom
from moonfall_materials import node, graph, props, save
from titan_rime import DEST

BLOODSTONE = """
float3 p = (Point.xyz-float3(112000.,-8000.,22500.))*.01;
float2 b = float2(.73*p.y+.41*p.x,p.z);
float shade = saturate(dot(Masonry.rgb,float3(2.16,3.87,1.52)));
float scar = sin(.31*p.z+.54*p.x-.13*p.y)+.8*sin(.46*p.y-.18*p.z+.24*p.x);
float fault = b.x + b.y*.22 + 1.35*scar + 1.4*sin(.37*b.y+.56*b.x)
              +.26*sin(2.58*b.y+.42*b.x+scar)+1.24*shade;
float stem = abs(sin(fault*.36+.4*sin(.31*p.z)));
float fork = abs(sin(.69*fault-.27*p.z+.45*sin(.77*p.z)));
float split = max(1.-smoothstep(.016,.115,stem),.61*(1.-smoothstep(.01,.087,fork)));
split *= saturate(.52+.51*scar+shade*.74);
float wash = saturate(.32+.49*sin(.21*b.x+.012*b.y)+.39*sin(.68*b.x-.05*b.y));
float tide = smoothstep(.18,.86,wash+shade*.31);
float deep = saturate(.30+shade*.76);
float3 stone = float3(.021,.022,.029)*deep + .048*Masonry.rgb;
float3 oxide = float3(.234,.014,.013)*deep;
float3 stain = lerp(stone,oxide,saturate(tide*.66+Trim*.56));
float3 crimson = float3(.64,.012,.018)*(.49+.72*shade);
return lerp(stain,crimson,saturate(split*.89 + Trim*.42 + tide*.18));
"""


def stone(key):
    dest = DEST+'/M_Scarlet'+key
    if assets.does_asset_exist(dest):
        mat = u.load_asset(dest)
        mix = graph.get_material_property_input_node(mat,props.MP_BASE_COLOR)
        if isinstance(mix,u.MaterialExpressionCustom) and mix.get_editor_property('code')!=BLOODSTONE:
            mix.set_editor_property('code',BLOODSTONE)
            return save(mat,{props.MP_BASE_COLOR:mix})
        return mat
    # Retain the chisel marks, chipped edges and recessed joints of the two cuts.
    mat = assets.duplicate_asset('/Game/Hearth/M_'+key,dest)
    base = graph.get_material_property_input_node(mat,props.MP_BASE_COLOR)
    tint = custom(mat,'Broken veins of iron oxide',-227,-1318,BLOODSTONE,dict(
        Masonry=base,Point=node(mat,'WorldPosition',-732,-1670),
        Trim=node(mat,'Constant',-733,-1838,r=float(key=='Archivolt'))))
    return save(mat,{props.MP_BASE_COLOR:tint})


def finish():
    mesh = u.load_asset(DEST+'/Crownfall')
    trim = {k:stone(k) for k in ('Ashlar','Archivolt')}
    trim['Granite'] = trim['Ashlar']
    trim['Snow'] = u.load_asset(DEST+'/MI_Gneiss')
    for i,slot in enumerate(mesh.get_editor_property('static_materials')):
        key = str(slot.material_slot_name).split('.')[0].split('_')[0]
        if key in trim:
            mesh.set_material(i,trim[key])
        u.log(f'Titans: crown {key} {mesh.get_material(i).get_name()}')
    if not assets.save_loaded_asset(mesh,False): raise RuntimeError('Cannot save Crownfall')


if __name__=='__main__':
    finish()
