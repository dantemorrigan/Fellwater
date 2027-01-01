"""Rebuild the knight and traveler's DBuffer impressions in the Unreal editor."""
from pathlib import Path
import sys

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import unreal as u
from footing import custom, sample
from moonfall_materials import assets, graph, node, link, props, save


# U points along the shoe. A=1 keeps the leather welt on placed mountain
# tracks too. A=0 selects the traveler's rubber outsole.
SOLE = """
float2 size = lerp(float2(32.8, 14.6), float2(38., 16.), Boot.a);
float x = (UV.x - .5) * size.x + lerp(6., 17.275, Boot.a);
float y = (UV.y - .5) * size.y * (2. * Boot.r - 1.);
float grain = clamp(5. * (Earth.r - .068), -.3, .45);
float crumb = grain + .4 * (Packed.r - .78) + .06 * sin(7.*x + 3.*y);
float d, bridge = 0.;
if (Boot.a > .5)
{
    // SK_Harness, measured forward from the heel.
    float heel = length(float2((x - 5.55) * .88, y)) - 4.25;
    heel = max(heel, x - 8.85 + .035 * y * y);
    float arch = max(abs(y - .65) - 3.45, abs(x - 11.8) - 3.55);
    float across = y + .14 + 1.12 * smoothstep(19., 32., x);
    float toe = 5.46 - .037 * (x - 20.7) * (x - 20.7);
    float pad = max(abs(across) - toe, max(14.32 - x + .059 * y*y, x - 32.45));
    d = min(heel, pad);
    bridge = (1. - smoothstep(-.6, .46, arch)) * .51 * Boot.b;
}
else
{
    // Traveler.bin, in bind space. Block heel and broad, rolled toe.
    float2 heel = abs(float2(x + 5.1, y + 1.2)) - float2(2.25, 2.65);
    float2 toe = abs(float2(x - 11.5, y - .65)) - float2(3.45, .95);
    float back = length(max(heel, 0.)) - 2.5;
    float front = length(max(toe, 0.)) - 4.85;
    // Incise the tread into the silhouette, including the outer edges.
    float bars = abs(abs(x + 5.1) - 1.55) - .48;
    float chevrons = 3.8 * abs(frac((x + .46 * abs(y - .65)) / 3.8) - .5) - .55;
    float channel = abs(y - .65) - .44;
    d = min(max(back, -bars), max(front, -min(chevrons, channel)));
}
d += crumb * .79;
float aa = clamp(.55 * fwidth(d), .24, .72);
float press = 1. - smoothstep(-aa, aa, d);
float ridge = (1. - smoothstep(.13, .75, abs(d - .44))) * saturate(.79 + .89 * crumb) * lerp(.42, 1., Boot.a);
float seam = Boot.a * (1. - smoothstep(.065, .31, abs(d + .68)));
float bed = max(press, bridge) * clamp(.98 - .27 * crumb, .4, 1.);
float height = (.26 * ridge - bed * (.79 + .12 * seam - .09 * grain)) * Boot.b;
// Exclude empty pixels from every DBuffer target, including the normal
// and roughness targets. Keep the soft opacity ramp inside the edge.
#if PIXELSHADER
clip(max(bed, ridge) - .01);
#endif
return float3(height, bed, ridge);
"""

# Recover the two height slopes in boot space, even on a bank.
NORMAL = """
float2 size = lerp(float2(32.8, 14.6), float2(38., 16.), Boot.a);
float2 a = ddx(UV) * size;
float2 b = ddy(UV) * size;
float det = a.x * b.y - a.y * b.x;
float2 dh = ddx(Relief.x) * float2(b.y, -b.x) + ddy(Relief.x) * float2(-a.y, a.x);
float2 slope = dh * sign(det) / max(1.e-6, abs(det));
return normalize(float3(clamp(-slope, -1.4, 1.4), 1.));
"""


def build():
    folder, name = '/Game/Dale/Knight', 'M_Bootprint'
    if assets.does_asset_exist(folder + '/' + name):
        mat = assets.load_asset(folder + '/' + name)
        graph.delete_all_material_expressions(mat)
    else:
        mat = u.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, u.Material, u.MaterialFactoryNew())
    mat.set_editor_property('blend_mode', u.BlendMode.BLEND_TRANSLUCENT)
    mat.set_editor_property('material_domain', u.MaterialDomain.MD_DEFERRED_DECAL)
    uv = node(mat, 'TextureCoordinate', -1520, -340)
    boot = node(mat, 'DecalColor', -1520, -110)
    life = node(mat, 'DecalLifetimeOpacity', -935, 375)
    position = node(mat, 'WorldPosition', -2140, 275)
    xy = node(mat, 'ComponentMask', -1920, 275, r=True, g=True, b=False, a=False)
    link(position, xy, '')
    coords = node(mat, 'Multiply', -1740, 275, const_b=1./93.)
    link(xy, coords, 'A')
    # World-locked grit breaks up each impression differently.
    root = '/Game/Footing/brown_mud_leaves_01_'
    earth = sample(mat, assets.load_asset(root + 'color_4k'), coords, -1460, 160)
    packed = sample(mat, assets.load_asset(root + 'arm_2k'), coords, -1460, 520)
    relief = custom(mat, 'Leather welt or rubber tread', SOLE,
                    dict(UV=uv, Boot=boot, Earth=earth, Packed=packed), -935, -170)
    normal = custom(mat, 'Pressed edge', NORMAL, dict(UV=uv, Relief=relief, Boot=boot), -475, -230)
    for expression in (relief, normal):
        link(boot, expression, 'Boot', 'RGBA')
    save(mat, {
        props.MP_BASE_COLOR: custom(mat, 'Darkened earth and displaced grit', """
            float3 bed = float3(.003,.002,.001) + .105 * Earth;
            float3 lip = float3(.055,.037,.019) + .74 * Earth;
            return lerp(bed, lip, saturate(Relief.z - .36 * Relief.y));""",
            dict(Relief=relief, Earth=earth), -475, -475),
        props.MP_NORMAL: normal,
        props.MP_ROUGHNESS: custom(mat, 'Wet heel and toe',
            'return .79 - .56 * Relief.y * Boot.b;', dict(Relief=relief, Boot=boot), -475, 5, True),
        props.MP_OPACITY: custom(mat, 'Contact pressure and age',
            'return Age * Boot.g * saturate(1.12 * Relief.y + 1.03 * Relief.z);',
            dict(Relief=relief, Boot=boot, Age=life), -475, 255, True)
    })
    u.log('BOOTPRINT saved ' + mat.get_path_name())


if __name__ == '__main__':
    build()
