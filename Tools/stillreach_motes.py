"""Install the Watcher's local wake in the open Stillreach level."""
from random import Random

import unreal as u

from blackspire import custom
from dale import actors, editor, spawn, transform
from moonfall_materials import graph, node, props
from stillreach_materials import DEST, cloud_noise, material, point, save


# Keep the suspension in phase with the moving Watcher. The local billboards
# are unrotated metre planes, so each corner can recover its own emitter.
SUSPENSION = """
float t = Seconds;
float3 sway = float3(900.*sin(.39*t), 1650.*sin(.34*t),
                     4200.*sin(.66*t) + 570.*sin(1.31*t));
float3 corner = Local.xyz * Scale;
float3 source = P.xyz - corner;
float side = sign(source.y + 600.);
float high = step(91000., source.z);
float gesture = fmod(t+20.,24.);
float fold = smoothstep(5.45,9.88,gesture)*(1.-smoothstep(16.85,22.78,gesture));
float3 palm = float3(224000.,side*7300.,94100.+(62500.-source.z)*.42);
sway += (1.-high)*fold*(palm-source);
float phase = 53.3*Seed;
"""

LIFETIME = """
float age = frac(19.23*Seed + Seconds*(.083 + .063*Seed));
"""

DUST_MOTION = SUSPENSION + LIFETIME + """
float curl = phase + age*6.28;
float3 path = float3(2800. + 4900.*sin(phase),
                     side*(5800. + 3200.*cos(phase)) + 2200.,
                     lerp(-6300.,4900.,high) + 4700.*sin(1.7*phase));
float3 gust = float3(1560.*cos(curl), 1390.*sin(curl),
                     1130.*sin(curl*1.6)) * sin(age*3.14159);
float3 offset = sway + path*age + gust;
float3 eye = normalize(EyeWS.xyz - source - offset);
float3 axis = abs(eye.z)<.99 ? float3(0,0,1) : float3(0,1,0);
float3 right = normalize(cross(eye,axis));
float3 up = cross(right,eye);
return offset + right*corner.x + up*corner.y - corner;
"""

DUST_ALPHA = LIFETIME + """
float2 p = UV*2.-1.;
float a = 34.6*Seed + Seconds*(.38 + Seed);
float2 q = float2(dot(p,float2(cos(a),sin(a))),dot(p,float2(-sin(a),cos(a))));
q.y *= 1.48;
q.x += .21*q.y;
float radius = lerp(.23,.57,frac(9.72*Seed));
float grain = 1.-smoothstep(.34*radius,radius+.16,length(q));
float fade = smoothstep(.015,.19,age) * (1.-smoothstep(.48,.97,age));
return .81*grain*fade*step(frac(Seed*16.83),Coverage);
"""

WISP_MOTION = SUSPENSION + """
float a = phase + .46*t;
float slope = lerp(-.82,.53,high) + .24*sin(a);
float3 along = normalize(float3(.31,side,slope));
float3 eye = normalize(EyeWS.xyz - source - sway);
float3 across = normalize(cross(eye,along) + float3(0,0,.0001));
float runCm = corner.x*(1.37 + .25*cos(phase));
float3 curl = across*(.43*corner.y + 680.*cos(a)*(1.+.00015*runCm));
return sway + along*(runCm + 5240.) + curl - corner;
"""

WISP_ALPHA = """
float2 p = UV*2.-1.;
float3 wind = float3(.26*p.x-.047*Seconds,.083*p.y+Seed,.014*Seconds+Seed);
float3 roll = Texture3DSampleLevel(Cloud,CloudSampler,frac(wind),.47).gba;
float3 fray = Texture3DSampleLevel(Cloud,CloudSampler,frac(wind*3.6+roll*.23),.73).gba;
float y = p.y + .25*sin(4.4*p.x-.67*Seconds+Seed*17.)
          + .51*(roll.y-.48) + .26*(fray.y-.48);
float thread = .58*exp(-19.*y*y) + .27*exp(-65.*(y-.23)*(y-.23));
float gaps = smoothstep(.16,.69,.64*roll.x+.36*fray.x);
float ends = (1.-smoothstep(.45,1.,abs(p.x)))*(1.-smoothstep(.71,1.,abs(p.y)));
return (.38+.21*Coverage)*thread*ends*(.16+.84*gaps)*(.76+.24*cos(.73*Seconds+Seed*27.));
"""


def wake_material(name, size, motion, alpha, smoky=False):
    mat = material(name)
    mat.set_editor_properties(dict(two_sided=True, blend_mode=u.BlendMode.BLEND_TRANSLUCENT,
        shading_model=u.MaterialShadingModel.MSM_UNLIT, max_world_position_offset_displacement=65500.))
    graph.set_base_material_usage(mat, u.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES, True)
    time = dict(Seconds=node(mat,'Time',-1110,-283), Seed=node(mat,'PerInstanceRandom',-1110,-70))
    offset = custom(mat,'Hover and crosswind',-500,-50,motion,dict(time, P=point(mat),
        EyeWS=node(mat,'CameraPositionWS',-1110,132), Local=node(mat,'PreSkinnedPosition',-1110,343),
        Scale=node(mat,'Constant',-1110,541,r=size)))
    inputs = dict(time, UV=node(mat,'TextureCoordinate',-1110,-751),
                  Coverage=node(mat,'ScalarParameter',-1110,-530,parameter_name='AshCoverage',default_value=1.))
    if smoky:
        inputs['Cloud'] = cloud_noise(mat,-1060)
    opacity = custom(mat,'Breakup',-520,-609,alpha,inputs,scalar=True)
    ink = node(mat,'Constant3Vector',-523,-895,constant=u.LinearColor(.006,.009,.016,1.))
    return save(mat,{props.MP_WORLD_POSITION_OFFSET:offset, props.MP_EMISSIVE_COLOR:ink,
                     props.MP_OPACITY:opacity})


def install():
    if not editor.get_editor_world().get_path_name().startswith(DEST+'/Stillreach.'):
        raise RuntimeError('Open Stillreach before installing the wake')
    tag = 'StillreachWake'
    if any(a.actor_has_tag(tag) for a in actors.get_all_level_actors()):
        raise RuntimeError('The Watcher already has a wake')

    # Fingertips, outer wrists and the two roots of the trailing filaments.
    # Spawn just behind the skin so the effect never veils the face.
    rng = Random(739)
    grains, trails = [], []
    dust_size, smoke_size = 13., 98.
    for x,y,z,count in [
            (2478,-125,577,24), (2498,85,569,21),
            (2485,-124,707,14), (2502,80,689,12),
            (2525,-71,982,20), (2531,60,1018,18)]:
        trails.append(transform(x,y,z,0,smoke_size,smoke_size,smoke_size))
        for _ in range(count):
            grains.append(transform(x+rng.uniform(-5,9), y+rng.uniform(-8,8),
                                    z+rng.uniform(-19,19),0,dust_size,dust_size,dust_size))

    dust = wake_material('M_WatcherAsh',dust_size,DUST_MOTION,DUST_ALPHA)
    smoke = wake_material('M_WatcherWisps',smoke_size,WISP_MOTION,WISP_ALPHA,smoky=True)
    plane = u.load_asset('/Engine/BasicShapes/Plane')
    owner = spawn(u.Actor,'Ash in the wind','Cleft')
    owner.set_editor_property('tags',[tag])
    for poses, coat in ((grains,dust),(trails,smoke)):
        group = u.DaleEditing.plant_group(owner,plane,poses,0,False,False)
        if not group:
            raise RuntimeError('Could not attach '+coat.get_name())
        group.set_material(0,coat)
        group.set_evaluate_world_position_offset(True)
    u.log(f'Stillreach: {len(grains)} grains and {len(trails)} wisps')
