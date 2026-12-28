"""Suspended dust in the two shafts of moonlight and above the chancel."""
from random import Random

import unreal as u
from blackspire import custom
from dale import assets, editor, spawn, transform, xyz
from hearth import DEST, MAP, material
from moonfall_materials import graph, node, props, save
from vespers_site import world


# Unrotated 100 cm planes. Recover each centre before facing the eye, so all
# four corners follow the same draught even as the player walks through it.
SIZE = .024
DRIFT = """
float3 corner = Local.xyz * Scale;
float3 eye = normalize(EyeWS.xyz - PointWS.xyz + corner);
float3 across = normalize(cross(abs(eye.z) < .99 ? float3(0,0,1) : float3(0,1,0), eye));
float3 vertical = cross(eye, across);
float t = Seconds * (.21 + .19*Seed) + 58.4*Seed;
float3 drift = float3(8.*sin(t), 5.*cos(.79*t+Seed), 10.*sin(.47*t-8.*Seed));
return drift + across*corner.x + vertical*corner.y - corner;
"""

SCATTER = """
float2 p = UV*2.-1.;
float r2 = dot(p,p);
float spot = exp(-r2*lerp(27.,8.,Seed)) + .065*exp(-r2*4.);
float fade = smoothstep(38.,115.,RangeCm) * (1.-smoothstep(540.,990.,RangeCm));
float glint = .57 + .43*sin(87.*Seed+Seconds*(.37+.26*Seed));
float3 tint = lerp(float3(.62,.78,1.),float3(1.,.84,.58),frac(Seed*13.));
return tint * Strength * fade * spot * glint;
"""


def dust_material():
    name = 'M_VespersDust'
    if assets.does_asset_exist(DEST+'/'+name):
        return u.load_asset(DEST+'/'+name)
    mat = material(name)
    mat.set_editor_properties(dict(blend_mode=u.BlendMode.BLEND_ADDITIVE, two_sided=True,
        shading_model=u.MaterialShadingModel.MSM_UNLIT, max_world_position_offset_displacement=19.))
    graph.set_base_material_usage(mat, u.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES, True)
    motion = dict(Seconds=node(mat,'Time',-1050,40), Seed=node(mat,'PerInstanceRandom',-1050,210))
    drift = custom(mat,'Air currents',-490,400,DRIFT,dict(motion,
        PointWS=node(mat,'WorldPosition',-1050,395,
            world_position_shader_offset=u.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS),
        EyeWS=node(mat,'CameraPositionWS',-1050,575),
        Local=node(mat,'PreSkinnedPosition',-1050,755),
        Scale=node(mat,'Constant',-1050,930,r=SIZE)))
    light = custom(mat,'Dust in the window light',-490,-400,SCATTER,dict(motion,
        UV=node(mat,'TextureCoordinate',-1050,-550),
        RangeCm=node(mat,'PixelDepth',-1050,-350),
        Strength=node(mat,'ScalarParameter',-1050,-175,parameter_name='Scattering',default_value=.32)))
    return save(mat,{props.MP_WORLD_POSITION_OFFSET:drift, props.MP_EMISSIVE_COLOR:light})


def install():
    if not editor.get_editor_world().get_path_name().startswith(MAP+'.'):
        raise RuntimeError('Open Hearth Vale first')
    mat = dust_material()
    rng = Random(7391)
    poses = []
    # Window, pool on the floor, spread and number of flecks. Keep the sides
    # of the nave darker and leave the passage at the threshold clear.
    for start,end,spread,count in [
            ((8.35,-3.18,3.23),(6.7,1.,.54),.64,126),
            ((3.65,3.2,2.94),(4.9,0.,.45),.54,96),
            ((11.72,.08,3.62),(9.21,-.35,1.03),.72,56)]:
        for _ in range(count):
            t = rng.random()
            width = spread*(.68+.54*t)
            x,y,z = (a+(b-a)*t+rng.triangular(-width,width) for a,b in zip(start,end))
            if abs(y)<3.29 and z>.32 and x<11.84:
                poses.append(transform(*world(x,y,z),0,SIZE,SIZE,SIZE))
    owner = spawn(u.Actor,'Dust in the lancets','Vespers/Air')
    owner.set_editor_property('tags',['Vespers'])
    mesh = u.load_asset('/Engine/BasicShapes/Plane')
    motes = u.DaleEditing.plant_group(owner,mesh,poses,1450,False,False)
    if not motes:
        raise RuntimeError('Cannot place window dust')
    motes.set_material(0,mat)
    motes.set_evaluate_world_position_offset(True)

    haze = spawn(u.LocalFogVolume,'Chancel haze','Vespers/Air',xyz(*world(7.58,-.63,2.45)))
    haze.set_editor_property('tags',['Vespers'])
    haze.set_actor_scale3d(u.Vector(.47,.47,.47))
    fog = haze.get_component_by_class(u.LocalFogVolumeComponent)
    fog.set_editor_properties(dict(radial_fog_extinction=.085,height_fog_extinction=0.,
        fog_albedo=u.LinearColor(.72,.81,.95,1.),fog_phase_g=.24))
    u.log(f'VESPERS {len(poses)} motes in three shafts of light')
