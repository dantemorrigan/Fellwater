"""Build Rowan's skeletal materials in UE. Pass -RebuildRowanMaterials to refresh the graphs."""
import runpy
import sys
from pathlib import Path

import unreal as u

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
from dale import ROOT
from footing import custom, sample
from moonfall_materials import graph, node, props, save


SOURCE = ROOT / 'ArtSource/Rowan'
DEST = '/Game/Dale/Rowan'
knight = runpy.run_path(str(ROOT / 'Tools/knight.py'))
knight['import_file'].__globals__['DEST'] = DEST
COACH = '/Game/Dale/Coachwork/'


def atlas(mat, part):
    uv = node(mat, 'TextureCoordinate', -1940, -480)
    mode = u.TextureCompressionSettings
    layers = []
    for suffix, compression, y in [('Color', mode.TC_BC7, -820),
                                   ('Surface', mode.TC_MASKS, -470),
                                   ('Normal', mode.TC_NORMALMAP, -120)]:
        file = SOURCE / (part + suffix + '.jpg')
        tex = knight['existing'](file.stem)
        if not tex:
            tex = knight['import_file'](file, u.Texture2D)
            tex.set_editor_properties(dict(compression_settings=compression,
                srgb=suffix == 'Color', virtual_texture_streaming=False,
                flip_green_channel=suffix == 'Normal'))
            knight['save'](tex)
        layers.append(sample(mat, tex, uv, -1610, y, suffix == 'Normal'))
    return layers


def face(mat):
    dye, surface, normal = atlas(mat, 'Face')
    # Preserve the pores, grey stubble and sunburn in the scan. The ribbed
    # cap occupies the high end of the same roughness map.
    color = custom(mat, 'Complexion', """
float luma = dot(Dye.rgb, float3(.26,.64,.10));
return lerp(Dye.rgb, luma.xxx, .105) * (1.02 + .07*(1.-smoothstep(.01,.14,luma)));
""", dict(Dye=dye), -570, -720)
    rough = custom(mat, 'Skin and knitted cap', """
float skin = clamp(.155 + .54*Surface.g, .44, .68);
return lerp(skin, .91, smoothstep(.82,.94,Surface.g));
""", dict(Surface=surface), -570, -350, True)
    relief = custom(mat, 'Stubble', 'return normalize(float3(Detail.xy * 1.17, Detail.z));',
                    dict(Detail=normal), -570, 30)
    return {props.MP_BASE_COLOR: color, props.MP_ROUGHNESS: rough, props.MP_NORMAL: relief,
            props.MP_SPECULAR: node(mat, 'Constant', -520, -500, r=.34)}


def weave(mat, scarf):
    # One UV unit spans 32 x 25 cm on the neck wrap. The Tunic atlas has
    # about eight texels/cm across the sleeves. Fade unresolved yarns per
    # axis, so folds keep their relief without crawling at a distance.
    size = (86, 72) if scarf else (668, 752)
    tile = node(mat, 'TextureCoordinate', -1690, 315, u_tiling=size[0], v_tiling=size[1])
    repeat = 1. if scarf else 7.2
    uv = node(mat, 'TextureCoordinate', -1940, 640, u_tiling=repeat, v_tiling=repeat)
    grain = sample(mat, u.load_asset(COACH+'T_CoachFinish'), uv, -1610, 540)
    yarn = custom(mat, 'Twill slopes and yarn colour', """
float2 keep = 1.-smoothstep(.23,.59,fwidth(Tile));
float2 phase = 6.2831853*Tile + .16*sin(Tile.yx*.73) + 1.15*(Grain.r-.21);
float rib = cos((phase.x + phase.y)*.25);
float2 weight = keep * float2(.56+.42*rib, .56-.42*rib);
float nap = dot(weight,cos(phase)) + .28*rib*min(keep.x,keep.y);
return float3(weight*sin(phase), nap);
""", dict(Tile=tile, Grain=grain), -1140, 385)
    return yarn, grain, uv


def worsted(mat):
    yarn, grain, _ = weave(mat, True)
    tint = node(mat, 'VectorParameter', -920, -655, parameter_name='Walnut dye',
                default_value=u.LinearColor(.077, .044, .026, 1))
    color = custom(mat, 'Undyed fibres', """
float variation = clamp(2.1*(Grain.r-.21),-.28,.30);
return Dye.rgb * (1. + variation + .26*Yarn.z);
""", dict(Dye=tint, Grain=grain, Yarn=yarn), -475, -555)
    relief = custom(mat, 'Crossing threads', 'return normalize(float3(.40*Yarn.xy,1.));',
                    dict(Yarn=yarn), -475, 105)
    rough = custom(mat, 'Wool nap', 'return saturate(.885-.044*Yarn.z+.15*(Grain.g-.66));',
                   dict(Yarn=yarn, Grain=grain), -475, -115, True)
    return {props.MP_BASE_COLOR: color, props.MP_ROUGHNESS: rough, props.MP_NORMAL: relief,
            props.MP_SPECULAR: node(mat, 'Constant', -475, -295, r=.21)}


def tunic(mat):
    dye, surface, normal = atlas(mat, 'Tunic')
    yarn, grain, uv = weave(mat, False)
    hide = sample(mat, u.load_asset(COACH+'brown_leather_nor_dx_2k'), uv, -1610, 905, True)
    # Green cape and pale sleeves share a rougher finish than the jerkin.
    # Exclude the hands and buckle before applying either detail normal.
    masks = custom(mat, 'Wool, leather, fittings', """
float3 c = sqrt(saturate(Dye.rgb));
float ratio = c.g / max(c.r,.015);
float metal = smoothstep(.12,.87,Surface.b);
float hand = smoothstep(.54,.72,c.r)*(1.-smoothstep(.62,.76,ratio));
float fabric = smoothstep(.52,.72,ratio)*smoothstep(.81,.94,Surface.g);
float garment = (1.-hand)*(1.-metal);
return float3(fabric*garment,(1.-fabric)*garment,metal);
""", dict(Dye=dye, Surface=surface), -1110, -480)
    color = custom(mat, 'Fulling and worn hide', """
float grain = clamp(2.45*(Scan.r-.21),-.29,.30);
float grit = .18*smoothstep(.68,.92,Scan.b);
float wool = 1.07 + .18*Yarn.z + .43*grain;
float hide = 1. + grain - grit;
float3 coat = Dye.rgb*(1.+Areas.r*(wool-1.)+Areas.g*(hide-1.));
float3 skin = lerp(Dye.rgb,dot(Dye.rgb,float3(.26,.64,.10)).xxx,.15)*float3(.89,.98,1.06);
return lerp(skin,coat,saturate(Areas.r+Areas.g+Areas.b));
""", dict(Dye=dye, Areas=masks, Scan=grain, Yarn=yarn), -565, -695)
    rough = custom(mat, 'Wear along seams', """
float wool = .61+.29*Surface.g-.035*Yarn.z;
float hide = .24+.52*Surface.g + .36*(Scan.g-.66) + .07*(Scan.b-.5);
float metal = .27+.33*Surface.g+.12*(Scan.b-.5);
float hand = .20+.47*Surface.g;
return clamp(hand + dot(Areas,float3(wool,hide,metal)-hand), .32,.97);
""", dict(Surface=surface, Areas=masks, Scan=grain, Yarn=yarn), -565, -105, True)
    relief = custom(mat, 'Weave and leather over folds', """
float2 fine = .30*Yarn.xy*Areas.r + .62*Grain.xy*Areas.g;
return normalize(float3(1.24*Folds.xy+fine*Folds.z,Folds.z));
""", dict(Folds=normal, Areas=masks, Grain=hide, Yarn=yarn), -565, 265)
    metal = custom(mat, 'Tarnished buckle', 'return .94*Areas.b;', dict(Areas=masks), -565, -425, True)
    return {props.MP_BASE_COLOR: color, props.MP_METALLIC: metal, props.MP_ROUGHNESS: rough,
            props.MP_NORMAL: relief, props.MP_SPECULAR: node(mat, 'Constant', -520, -282, r=.31)}


def eyes(mat):
    # Frontal UVs span the globe's 24.4 mm diameter. Use the projected
    # pixel footprint in mm to soften the limbus and filter fine fibres.
    uv = node(mat, 'TextureCoordinate', -1260, -230)
    pupil = node(mat, 'ScalarParameter', -1250, -470, parameter_name='Pupil diameter in mm',
                 default_value=4.94, slider_min=4.6, slider_max=5.2)
    color = custom(mat, 'Hazel iris and sclera', """
float2 p = (UV.xy-.5)*24.4;
float r = length(p);
float pixel = max(length(ddx(p)),length(ddy(p)));
float blur = .48*pixel+.045;
float a = atan2(p.y,p.x+.00001);
float t = saturate((r-.5*Pupil)/(5.75-.5*Pupil));

// Coarse sectors survive at conversation distance. Thin radial striae and
// the irregular amber collarette resolve as the eye fills more pixels.
float3 keep = 1.-smoothstep(.25,.60,pixel*float3(11.,37.,103.)/(6.283*max(r,2.)));
float sector = sin(5.*a+1.1)*cos(2.*a-.5);
float spokes = sin(11.*a + 1.4*sector + .8*t)*keep.x;
float fibres = sin(37.*a + 1.7*spokes + 1.2*t)*keep.y;
float silk = sin(103.*a + 2.7*fibres + 3.*t)*keep.z;
float boundary = .36+.095*sector+.060*spokes+.023*fibres;
float3 amber = float3(.266,.141,.047);
float3 moss = float3(.154,.147,.081);
float3 iris = lerp(amber,moss,smoothstep(boundary-.12,boundary+.19,t));
float ridge = exp2(-115.*(t-boundary)*(t-boundary));
iris *= 1.+.12*sector+.18*spokes+.19*fibres+.12*silk+.24*ridge;
iris *= 1.-.74*smoothstep(.77,.962,t);
iris *= .70+.30*smoothstep(.00,.15,t);
float pupilEdge = r-.5*Pupil;
iris = lerp(float3(.003,.002,.0018),iris,smoothstep(-blur,blur,pupilEdge));

// Fine, winding vessels branch inwards from the corners. Suppress
// subpixel redness rather than thickening the vessels in distant shots.
float side = smoothstep(5.7,11.7,abs(p.x));
float x = abs(p.x) + (p.x<0. ? 1.4 : 0.);
float y = p.y + .21*sin(2.2*x+.7*p.y) + .084*sin(5.1*x+.4*p.y);
float stem = abs(y-.29*x+2.05);
float fork = abs(y+.23*x-2.35)+max(0.,x-8.46);
float lower = abs(y+.18*x+.46+.37*cos(x));
float vessel = min(min(stem,fork),lower);
float width = .065+.38*pixel;
float capillary = exp2(-vessel*vessel/(width*width))*(.065/width);
float3 white = lerp(float3(.33,.292,.238),float3(.151,.108,.087),side);
white *= 1.-.26*smoothstep(5.8,10.6,r);
white *= 1.-float3(.05,.53,.47)*capillary*smoothstep(5.9,8.4,r);
return lerp(iris,white,smoothstep(5.75-blur,5.75+blur,r));
""", dict(UV=uv, Pupil=pupil), -580, -475)
    # Let the key light reflect from the actual curved cornea as the eyes turn.
    wet = custom(mat, 'Corneal gloss', """
float r = length(UV.xy-.5)*24.4;
return lerp(.132,.285,smoothstep(5.2,8.7,r));
""", dict(UV=uv), -580, 45, True)
    return {props.MP_BASE_COLOR: color, props.MP_ROUGHNESS: wet,
            props.MP_SPECULAR: node(mat, 'Constant', -535, -140, r=.43)}


def detail(mat, rgb, roughness, specular):
    color = node(mat, 'Constant3Vector', -450, -470, constant=u.LinearColor(*rgb, 1))
    return {props.MP_BASE_COLOR: color,
            props.MP_ROUGHNESS: node(mat, 'Constant', -450, -85, r=roughness),
            props.MP_SPECULAR: node(mat, 'Constant', -450, -230, r=specular)}


def build_materials():
    result = {}
    refresh = '-RebuildRowanMaterials' in u.SystemLibrary.get_command_line()
    finishes = {
        'Face': face, 'Tunic': tunic, 'Worsted': worsted, 'Eyes': eyes,
        'Tear': lambda mat: detail(mat, (.126, .067, .048), .207, .39),
        'Mouth': lambda mat: detail(mat, (.036, .004, .006), .86, .14),
        'Ivory': lambda mat: detail(mat, (.286, .221, .148), .39, .32),
    }
    for part, build in finishes.items():
        name = 'M_Rowan' + part
        mat = knight['existing'](name)
        if not mat or refresh:
            if mat:
                graph.delete_all_material_expressions(mat)
            else:
                mat = knight['tools'].create_asset(name, DEST, u.Material, u.MaterialFactoryNew())
            for usage in (u.MaterialUsage.MATUSAGE_SKELETAL_MESH, u.MaterialUsage.MATUSAGE_MORPH_TARGETS):
                graph.set_base_material_usage(mat, usage, True)
            mat.set_editor_property('two_sided', part not in ('Face', 'Eyes'))
            save(mat, build(mat))
        result[part] = mat
    return result
