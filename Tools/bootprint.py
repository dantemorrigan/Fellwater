"""Rebuild the knight's editable DBuffer impression in the Unreal editor."""
from pathlib import Path
import sys

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import unreal as u
from footing import custom, sample
from moonfall_materials import assets, graph, node, link, props, save


# U points along the shoe. Centimetres from the back of SK_Harness's heel.
# The raised arch barely touches the mud and the tip curves off the floor.
SOLE = """
float x = (UV.x - .5) * 38. + 17.275;
float y = (UV.y - .5) * 16. * (2. * Boot.r - 1.);
float grain = clamp(5. * (Earth.r - .068), -.3, .45);
float crumb = grain + .4 * (Packed.r - .78) + .06 * sin(7.*x + 3.*y);
float heel = length(float2((x - 5.55) * .88, y)) - 4.25;
heel = max(heel, x - 8.85 + .035 * y * y);
float arch = max(abs(y - .65) - 3.45, abs(x - 11.8) - 3.55);
float across = y + .14 + 1.12 * smoothstep(19., 32., x);
float toe = 5.46 - .037 * (x - 20.7) * (x - 20.7);
float pad = max(abs(across) - toe, max(14.32 - x + .059 * y*y, x - 32.45));
float d = min(heel, pad) + crumb * 1.24;
float press = 1. - smoothstep(-.72, .55, d);
float bridge = (1. - smoothstep(-.8, .65, arch)) * .46 * Boot.b;
float ridge = (1. - smoothstep(.08, .92, abs(d - .48))) * saturate(.51 + 1.5 * crumb);
float seam = 1. - smoothstep(.035, .24, abs(d + .68));
float bed = max(press, bridge) * clamp(.91 - .32 * crumb, .55, 1.);
float height = (.14 * ridge - bed * (.34 + .09 * seam - .12 * grain)) * Boot.b;
return float3(height, bed, ridge);
"""

# Recover the two height slopes in boot space, even on a bank.
NORMAL = """
float2 a = ddx(UV) * float2(38., 16.);
float2 b = ddy(UV) * float2(38., 16.);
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
    relief = custom(mat, 'Heel, arch and tapered sole', SOLE,
                    dict(UV=uv, Boot=boot, Earth=earth, Packed=packed), -935, -170)
    save(mat, {
        props.MP_BASE_COLOR: custom(mat, 'Darkened earth and displaced grit', """
            float3 bed = float3(.008,.005,.003) + .19 * Earth;
            float3 lip = float3(.042,.028,.015) + .64 * Earth;
            return lerp(bed, lip, saturate(1.2 * Relief.z));""",
            dict(Relief=relief, Earth=earth), -475, -475),
        props.MP_NORMAL: custom(mat, 'Pressed edge', NORMAL, dict(UV=uv, Relief=relief), -475, -230),
        props.MP_ROUGHNESS: custom(mat, 'Wet heel and toe',
            'return .83 - .52 * Relief.y * Boot.b;', dict(Relief=relief, Boot=boot), -475, 5, True),
        props.MP_OPACITY: custom(mat, 'Contact pressure and age',
            'return Age * Boot.g * saturate(.94 * Relief.y + .96 * Relief.z);',
            dict(Relief=relief, Boot=boot, Age=life), -475, 255, True)
    })
    u.log('BOOTPRINT saved ' + mat.get_path_name())


if __name__ == '__main__':
    build()
