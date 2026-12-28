"""Install the Vespers chapel in the open, authored Hearth Vale level. UE 5.9."""
from collections import defaultdict
from math import atan, cos, degrees, hypot, radians, sin
from pathlib import Path
from random import Random
import sys

sys.dont_write_bytecode = True
sys.path.insert(0,str(Path(__file__).resolve().parent))
import unreal as u
from dale import actors, editor, levels, plant_paths, scan, spawn, transform, xyz, Rot
from hearth import MAP, model
from moonfall import prop
from vespers_site import grade, ground, verge, world
from vespers_surfaces import canopy_mist, finishes
import vespers_dust
from weather_polish import soften_road_light

TAG = 'Vespers'
OUTDOOR_FILLS = [
    ('Break in the canopy',(-3.01,-4.68,8.74),(.69,.86,1.),1.35,10.7,77.),
    ('Light grazing the slates',(6.35,-7.4,8.37),(.55,.79,1.),2.65,9.8,77.),
    ('Cold path',(-5.52,-5.13,4.62),(.52,.73,.91),2.1,8.25,62.),
]
ARCHITECTURE = {'Portal':'The worn west porch', 'Nave':'Four lancets and a broken east window',
                'Belfry':'The empty bellcote', 'Timbers':'Hammerbeams and a hanging door',
                'Slates':'The slipped slates', 'Lights':'Leaded lights',
                'Paving':'Stone paths and the star pavement', 'Furnishings':'Pews, font and altar'}
OAK = '/Game/Dale/Broadleaf/tree_small_02_1k'
IVY = '/Game/Megascans/3D_Plants/CreeperIvy/SM_CreeperIvy_'
MOSS = scan('IcelandicMossClusters_02')


def place(kind,name,folder,pos):
    obj = spawn(kind,name,'Vespers/'+folder,xyz(*world(*pos)))
    obj.set_editor_property('tags',[TAG])
    return obj


def clear_site(level):
    # Keep existing edits along the road. Only lift the planted instances
    # within the walls, steps or walking lines. Ignore other artists' groups.
    count = 0
    for actor in level:
        folder = str(actor.get_folder_path())
        if folder == 'Paddocks' and isinstance(actor,u.StaticMeshActor):
            if actor.static_mesh_component.static_mesh.get_name() != 'Fence':
                continue
            # Reinstate the split rails below the adjoining croft, leaving
            # the turnout and the approach from the high road both open.
            p = actor.get_actor_location()
            for i in range(3):
                x0 = 85+(i+.5)*2.96*cos(radians(-30))
                y0 = -7-(i+.5)*1.48
                if hypot(p.x-100*x0,p.y-100*y0) < 5:
                    x,y = 73.8+i*2.96,-9.4
                    slope = (ground(x+1.48,y)-ground(x-1.48,y))/2.96
                    actor.modify()
                    actor.set_actor_location(xyz(x,y,ground(x,y)),False,False)
                    actor.set_actor_rotation(Rot(0,degrees(atan(slope)),0),False)
                    actor.set_actor_scale3d(u.Vector(hypot(1,slope),1,1))
                    u.log(f'VESPERS reset split rail {i+1} beside croft')
        if folder not in ('Pasture','Wild verge','Shale','Thorn brakes','Copses',
                          'Ridge groves','Ground detail/Stone and sedge','Bent grass'):
            continue
        comp = actor.get_component_by_class(u.InstancedStaticMeshComponent)
        if not comp:
            continue
        indices = []
        for index in comp.get_instances_overlapping_sphere(xyz(87,-10,2.3),1850,True):
            p = comp.get_instance_transform(index,True).translation
            x,y = -9.65-.01*p.y,.01*p.x-87.1
            building = -1.04<x<13.15 and abs(y)<4.38
            steps = -2.67<x<0 and abs(y)<1.88
            path = -13<x<-1 and verge(x,y) < (1.52 if folder=='Thorn brakes' else .96)
            if building or steps or path:
                indices.append(index)
        if indices:
            comp.modify()
            if not comp.remove_instances(indices):
                raise RuntimeError('Failed to clear '+actor.get_actor_label())
            count += len(indices)
    u.log(f'VESPERS cleared {count} instances at the chapel and paths')


def plants():
    paths = plant_paths()
    trees, rock, shrubs, ivy, moss, herbs, chips = (defaultdict(list) for _ in range(7))
    rng = Random(7312)
    def add(batch,key,x,y,z,yaw,k,sy=None,sz=None,pitch=0,roll=0):
        batch[key].append(transform(*world(x,y,z),yaw-90,k,sy or k,sz or k,pitch,roll))

    # Old trees break the outlines of the neighbouring roofs. Leave a wedge
    # of open sky around the cross as seen from the bend in the main road.
    for x,y,angle,h,kind in [
        (-6.9,-10.6,137,13.1,0),(-2.5,-13.4,73,16.8,2),(3.9,-8.3,101,12.9,1),
        (15.5,-6.3,-81,17.8,0),(17.9,-1.12,64,15.3,1),(18.3,3.8,-71,21.,2),
        (21.8,9.3,115,17.5,0),(23.,-9.6,189,19.1,2),(15.2,7.1,154,15.,1),
        (2.3,7.2,-63,13.4,0),(-1.87,9.6,33,15.7,0),
        (1.38,13.79,115,18.2,1),(5.61,16.25,53,19.4,0),(14.07,13.3,24,22.3,0),
        (16.7,17.15,98,23.6,2),(18.5,-13.6,93,21.2,0),(24.31,-3.77,184,24.6,0)]:
        k = h/(4.53,9.75,16.72)[kind]
        add(trees,[OAK,*paths['trees']][kind],x,y,grade(x,y)-.032*h,angle,k*.92,k*.92,k)

    def bed(batch,key,marks,sink):
        for x,y,angle,k,stretch in marks:
            a,b = .4*k*cos(radians(angle)),.4*k*sin(radians(angle))
            slope = degrees(atan((grade(x+a,y+b)-grade(x-a,y-b))/(.8*k)))
            bank = degrees(atan((grade(x+b,y-a)-grade(x-b,y+a))/(.8*k)))
            add(batch,key,x,y,grade(x,y)-sink*k,angle,k,k,stretch*k,slope,bank)

    bed(rock,scan('IcelandicMossyRocks'),[
        (-8.53,-8.96,31,.64,1.16),(-7.27,-7.84,48,.87,1.31),(-6.08,-6.54,170,.49,1.24),
        (-4.9,-5.28,82,.56,1.),(-2.52,-3.34,110,.48,1.04),(-1.41,-3.38,73,.55,1.4),
        (-1.82,2.86,136,.65,1.),(-3.23,4.68,-36,.65,1.1),(-.96,4.25,0,.39,.92),
        (3.42,-4.96,-28,.47,1.54),(6.08,-5.15,17,.44,1.2),
        (12.95,-2.75,87,.85,1.85),(13.36,.55,76,.91,1.9),(12.81,3.08,72,.74,1.3)],.2)
    bed(rock,scan('MossyEmbankmentB'),[(-4.3,-4.54,27,.59,.8),
        (-1.73,3.91,90,.57,.84),(10.02,4.65,2,.6,1.1),(8.91,-4.72,-18,.6,1.)],.19)
    bed(rock,scan('ForestRootsB'),[(-6.83,-9.86,-44,1.25,.95),(-2.9,-3.95,-63,.72,.79),
        (-2.34,4.87,72,.73,.8),(4.5,-6.14,160,.73,.67)],.093)
    bed(rock,scan('BrokenPineStump'),[(-5.47,-6.25,44,.67,1.),(-.74,5.5,88,.8,1.)],.15)
    for i,(x,y,k) in enumerate([(-8.1,-9.9,.8),(-7.21,-8.6,1.07),(-4.73,-6.52,.99),
            (-1.35,-4.17,.94),(.4,-5.4,.85),(2.3,-5.3,.72),(5.,-5.89,.86),
            (-7.47,-2.36,.77),(-8.37,.25,.79),(-6.84,2.1,.61),(-1.78,4.76,1.04),
            (-2.69,6.31,.91),(-.04,4.5,.91),(7.2,4.91,.95),(13.9,1.,1.17)]):
        add(shrubs,paths['shrubs'][i%2],x,y,grade(x,y)-.16*k,i*67,k)

    # Pendants trace the sloping stones and accumulate in damp corners.
    # Sparse over the hood, deep at the northern buttress and missing tiles.
    def trail(x,y,z,length,angle,width=1.6):
        key = IVY+rng.choice(('02','06','02','05','09'))
        add(ivy,key,x,y,z,angle+rng.uniform(-12,12),width,1.36,-length*1.43,rng.uniform(-6,6),rng.uniform(-4,4))

    for y,length in [(-4.06,2.4),(-3.84,3.21),(-3.62,2.34),(-3.44,3.7),(-3.16,4.9),
                     (-2.98,3.2),(-2.79,2.65),(-2.52,2.22),(-2.33,.76),(-2.09,1.42),
                     (-1.91,2.12),(-1.7,.93),(-1.35,1.64),(-1.18,1.16),(-.68,.56),
                     (.52,.94),(.8,.67),(1.52,.76),(2.26,1.45),(2.44,.72),
                     (3.49,1.6),(3.73,2.44),(3.88,1.18)]:
        z = 8.27-.891*abs(y)
        trail(-.15,y,z,length,90,2.26)
        add(moss,MOSS,-.055,y,z+.04,0,.61,.58,.67,roll=41 if y>0 else -41)
    for y,length in [(-1.26,2.31),(-1.1,1.86),(-.84,1.23),(-.63,.97),(-.48,1.1),
                     (-.29,.62),(.11,.48),(.64,1.08),(.9,1.78),(1.14,2.07),(1.29,1.29)]:
        trail(-.31,y,8.14,length,90,2.1)
        add(moss,MOSS,-.22,y,8.22,0,.52)
    for y,length in [(-3.92,4.81),(-3.71,4.42),(-3.12,5.78),(-2.81,4.34),
                     (-2.58,3.27),(-2.22,2.67),(-1.73,4.23),(-1.41,2.83),
                     (-1.21,2.31),(-.98,2.05),(.78,1.26),(1.65,2.07),(3.91,3.25)]:
        trail(-.12,y,8.24-.891*abs(y),length,90,2.84)
        trail(-.11,y+.09,8.21-.891*abs(y),length*.67,86,2.38)
    for y in (-3.15,-2.91,-2.64,-2.23,-1.89,1.88,2.21,2.76,3.12):
        add(ivy,IVY+'06',-.06,y,-.86,93,2.61,1.94,rng.uniform(2.14,5.75))
    for y in (-3.68,3.68):
        for z,x,length in [(4.35,-.39,1.71),(3.26,-.58,1.85),(1.93,-.79,2.36),(.52,-.93,.94)]:
            for dy in (-.27,-.03,.19):
                if y<0 or dy>0:
                    trail(x,y+dy,z,length*rng.uniform(.69,1.32),90)
            add(moss,MOSS,x+.08,y,z+.02,12,.95,.78,.67)
    for side in (-1,1):
        for x,length in [(.4,2.8),(.66,3.5),(.82,2.1),(1.08,4.6),(1.25,3.63),(1.61,2.72),
                 (1.85,2.1),(2.03,2.48),(2.46,1.36),(2.78,.93),(3.09,1.),(3.7,.6),
                 (4.22,.91),(4.69,2.38),(4.91,2.87),(5.32,3.75),(5.48,4.1),(5.82,3.48),
                 (6.12,2.9),(6.27,3.68),(6.68,2.18),(7.11,1.1),(7.34,.83),(8.92,1.34),
                 (9.41,3.2),(9.61,2.39),(10.18,1.9),(11.22,2.41),(11.64,3.58),(12.07,3.13)]:
            trail(x,4.43*side,4.28,length,0 if side<0 else 180,2.26)
            add(moss,MOSS,x,4.22*side,4.44,0,.92,.76,.64,roll=side*41)
        for x in (1.2,1.52,2.,5.04,5.6,6.18,8.27,9.26,9.87,11.34):
            for y in (3.76,3.22,2.79):
                if rng.random()<.76:
                    add(moss,MOSS,x,y*side,8.06-.86*y,0,1.05,1.12,.71,roll=side*41)

    # Remnants of the roof fall inside, away from the boot line and font.
    for side,x,z,length in [(1,6.8,5.54,2.76),(1,7.06,5.56,3.42),(1,7.22,5.47,1.73),
            (1,7.56,5.49,2.1),(-1,8.06,3.2,2.44),(-1,8.31,3.05,1.35),
            (-1,8.66,3.2,1.7),(1,3.21,3.21,2.94),(1,3.48,3.05,1.4)]:
        trail(x,side*(2.91 if z>4 else 3.48),z,length,0 if side>0 else 180)
    for x,y,z,h in [(1.3,3.37,4.37,3.92),(1.61,3.38,4.31,2.23),(5.01,-3.43,4.41,1.85),
                     (5.32,-3.4,4.44,3.41),(5.46,-3.39,4.46,2.39),
                     (9.47,3.39,4.37,3.6),(9.72,3.36,4.39,2.31),(10.18,3.38,4.42,1.67)]:
        trail(x,y,z,h,0 if y>0 else 180,1.95)

    for index,(x,y,k) in enumerate([(-9.98,-9.04,.93),(-9.36,-8.87,1.39),(-9.19,-8.29,.84),
            (-8.37,-7.16,1.14),(-7.16,-6.83,.96),(-6.03,-5.42,1.17),(-5.46,-4.38,.85),
            (-5.05,-3.3,.74),(-4.16,-2.82,.88),(-3.55,-2.18,.87),(-2.26,-1.98,.7),
            (-1.15,-2.06,1.23),(-1.8,-2.48,1.05),(-.51,-2.9,.97),(-.86,-4.08,1.18),
            (-1.66,2.02,.9),(-2.17,2.3,.76),(-3.21,2.75,.72),(-3.86,3.72,.86),
            (-7.12,-2.49,.98),(-6.95,-1.28,.73),(-6.73,1.12,.96),(-5.19,5.86,.57),
            (.74,-4.98,1.16),(2.25,-4.7,1.04),(4.62,-4.85,.77),(5.43,-4.89,1.06),
            (.88,4.95,1.13),(5.2,4.87,.96),(9.42,4.72,.89),(12.98,2.02,.86),
            (1.18,3.17,.76),(1.36,2.81,.47),(2.27,3.19,.41),(3.86,3.1,.56),
            (2.43,1.95,.79),(2.89,1.51,.66),(3.93,-1.54,.54),(4.26,-1.75,.43),
            (6.99,1.47,.63),(7.27,1.18,.46),(8.11,1.84,.77),(8.32,2.08,.58),
            (9.03,-1.68,.64),(9.67,-1.72,.55),(10.14,-2.14,.88),(10.56,1.49,.62),
            (6.72,2.83,.74),(7.18,3.04,.51),(8.66,3.22,.73),(9.14,2.71,.53),
            (10.23,3.11,.77),(11.35,2.97,.98),(11.64,1.89,.59),(11.42,-2.51,.84),
            (8.73,-3.06,.67),(8.51,-2.54,.48),(5.47,-3.17,.62),(2.4,-3.12,.54),
            (.8,-3.19,.69),(.99,-2.57,.43)]):
        indoor = .6<x<12.1 and abs(y)<3.52
        z = (.16 if x>9.2 else 0) if indoor else grade(x,y)
        add(herbs,paths['ferns'][index%2],x,y,z-.045*k,67*index,k)
        add(moss,MOSS,x-.1,y,z-.026,87*index,k*1.15,k,.64*k)
        for n in range(5):
            a,b = x+rng.uniform(-.52,.52),y+rng.uniform(-.39,.39)
            h = (.16 if a>9.2 else 0.) if indoor else grade(a,b)
            r = k*rng.uniform(.18,.54)
            add(herbs,paths['grass'][n%3],a,b,h-.026,n*39,r,r,r*.86)
            if n<3 and abs(b)>1.32:
                add(chips,scan('MossyStonesPack_0'+str(n)),a,b,h-.036*r,index*31,r,r,r*.72)
    for i,(x,y,k) in enumerate([(1.52,2.42,.43),(4.13,-2.81,.55),(7.47,1.47,.49),
                                (8.08,2.1,.62),(9.98,-1.72,.49),(11.73,2.21,.64)]):
        add(chips,scan('Branch_00'),x,y,.148 if x>9.2 else -.016,i*43,k)

    # Broken strip between the paving stones and the bank.
    for x,y in [(-9.84,-7.2),(-8.8,-6.44),(-8.13,-4.37),(-7.39,-5.21),
                (-6.64,-4.65),(-6.14,-2.12),(-5.8,-3.32),(-5.14,-2.87),
                (-4.75,-1.92),(-4.02,-1.37),(-3.27,-1.4),(-3.23,1.51),(-4.16,2.55)]:
        for j in range(6):
            a,b = x+rng.uniform(-.47,.47),y+rng.uniform(-.43,.43)
            k = rng.uniform(.19,.54)
            add(chips,scan('MossyStonesPack_0'+str(j%4)),a,b,grade(a,b)-.049*k,j*135,k,k,k*.71)
    for batch,end,solid in ((trees,0,True),(rock,8500,True),(shrubs,7500,False),
                            (ivy,7100,False),(moss,5600,False),(herbs,4100,False),(chips,3100,False)):
        for key,poses in batch.items():
            mesh = u.load_asset(key)
            if not mesh:
                raise RuntimeError(key)
            obj = place(u.Actor,mesh.get_name(),'Churchyard' if solid else 'Overgrowth',(0,0,0))
            if not u.DaleEditing.plant_group(obj,mesh,poses,end,batch is not moss and batch is not chips,solid):
                raise RuntimeError(key)
            u.log(f'VESPERS {mesh.get_name()} x {len(poses)}')


def drifts():
    for x,y,size,angle,key in [
            (-9.7,-6.67,1.67,52,'Loam'),(-8.45,-5.47,1.74,43,'Fall'),
            (-7.19,-4.3,1.84,30,'Scree'),(-5.9,-2.64,2.05,53,'Loam'),
            (-4.86,-1.53,1.65,29,'Fall'),(-3.72,-.27,2.13,0,'Scree'),
            (-4.71,1.93,1.56,45,'Fall'),(-5.8,3.59,1.83,65,'Loam'),
            (-5.86,5.2,1.67,82,'Scree'),(-2.69,.68,1.44,21,'Loam'),
            (1.08,-.84,1.87,10,'Fall'),(1.86,1.74,1.61,33,'Loam'),
            (2.85,2.69,1.68,63,'Fall'),(5.48,-2.67,1.86,73,'Fall'),
            (6.62,2.5,2.23,34,'Loam'),(7.02,1.57,1.63,114,'Scree'),
            (7.86,1.9,1.94,-18,'Fall'),(8.21,-2.64,2.08,-48,'Fall'),
            (9.98,-1.98,1.32,68,'Loam'),(11.23,2.1,2.14,0,'Fall')]:
        z = grade(x,y) if x<0 else (.16 if x>9.2 else 0)
        mark = place(u.DecalActor,key+' on the flags','Floor',(x,y,z))
        dx = (grade(x,y+.24)-grade(x,y-.24))/.48 if x<0 else 0.
        dy = (grade(x-.24,y)-grade(x+.24,y))/.48 if x<0 else 0.
        tangent = u.Vector(sin(radians(angle)),-cos(radians(angle)),0.)
        mark.set_actor_rotation(u.MathLibrary.make_rot_from_xz(u.Vector(dx,dy,-1.),tangent),False)
        comp = mark.get_component_by_class(u.DecalComponent)
        comp.set_decal_material(u.load_asset('/Game/Footing/M_Drift'+key))
        comp.set_editor_properties(dict(decal_size=u.Vector(11 if x<0 else 4,size*44,size*58),
                                        fade_screen_size=.011,sort_order=1 if key=='Fall' else 0))


def bellcote_mist():
    cloud = prop('Drifting through the canopy','Vespers/Air',
                 u.load_asset('/Engine/BasicShapes/Sphere'),xyz(*world(7.5,5.6,13.)),solid=False)
    cloud.set_editor_property('tags',[TAG])
    cloud.set_actor_scale3d(u.Vector(51,51,51))
    comp = cloud.static_mesh_component
    comp.set_material(0,canopy_mist())
    comp.set_cast_shadow(False)
    comp.set_visible_in_ray_tracing(False)
    comp.set_cull_distance(8200.)


def atmosphere():
    # Keep the valley's sky, exposure and key. Moonlight breaks through the
    # canopy above the slate, then crosses the aisle below the two openings.
    def light(label,pos,colour,cd,reach,radius,scatter,target=None):
        actor = place(u.SpotLight if target else u.PointLight,label,'Light',pos)
        lamp = actor.get_component_by_class(u.SpotLightComponent if target else u.PointLightComponent)
        lamp.set_mobility(u.ComponentMobility.MOVABLE)
        if target:
            direction = xyz(*world(*target))-actor.get_actor_location()
            actor.set_actor_rotation(u.MathLibrary.make_rot_from_x(direction),False)
            lamp.set_editor_properties(dict(inner_cone_angle=9.,outer_cone_angle=22.))
        lamp.set_light_color(u.LinearColor(*colour,1))
        lamp.set_editor_properties(dict(intensity_units=u.LightUnits.CANDELAS,intensity=cd,
            attenuation_radius=reach*100,source_radius=radius,soft_source_radius=radius*1.4,
            cast_shadows=False,volumetric_scattering_intensity=scatter,specular_scale=.57,
            max_draw_distance=8400.,max_distance_fade_range=2000.))

        return lamp

    for name,pos,colour,peak,reach,radius in OUTDOOR_FILLS:
        soften_road_light(light(name,pos,colour,peak,reach,radius,0.),peak)
    light('Votive window',(3.64,-4.37,2.16),(1.,.365,.096),4.4,3.47,27.,.63)
    light('The remaining taper',(3.65,-3.07,1.74),(1.,.417,.122),3.71,4.17,9.,.66)
    light('Amber on the altar',(10.58,.7,1.73),(1.,.405,.126),5.83,4.58,12.,.68)
    light('The blue east light',(11.28,-.2,3.84),(.48,.71,1.),23.,6.4,56.,.43)
    light('Reflection off the altar',(9.23,.58,1.46),(1.,.52,.25),4.4,3.78,33.,.38)
    light('Light across the font',(2.82,-.58,2.24),(.68,.79,.92),9.,4.83,52.,.49)
    light('Glimmer under the ridge',(6.43,.15,4.52),(.47,.62,.85),23.,6.6,81.,.21)
    light('Shaft across the choir',(8.35,-3.4,3.43),(.52,.76,1.),106.,8.35,24.,2.75,(6.7,1.,.3))
    light('Shaft at the threshold',(3.65,3.4,3.23),(.63,.78,1.),64.,7.5,21.,2.4,(4.9,0.,.38))
    light('Through the roof',(7.11,2.11,6.06),(.53,.78,1.),114.,8.34,24.,2.8,(6.29,.25,.14))
    # Reserve height fog for the ground. Use a soft, irregular silhouette in the sky.
    bellcote_mist()
    for name,pos,r,radial,height,glow in [
        ('The north yews',(10.8,-5.8,5.8),8.1,.24,.85,(.038,.056,.072)),
        ('Cold steps',(-2.8,-2.63,-.68),4.65,.19,.68,(.013,.024,.031))]:
        obj = place(u.LocalFogVolume,name,'Air',pos)
        obj.set_actor_scale3d(u.Vector(1,1,1)*(r/5))
        fog = obj.get_component_by_class(u.LocalFogVolumeComponent)
        fog.set_editor_properties(dict(radial_fog_extinction=radial,height_fog_extinction=height,
            height_fog_falloff=745.,fog_albedo=u.LinearColor(.62,.79,.86,1),
            fog_phase_g=.27,fog_emissive=u.LinearColor(*glow,1)))


def install():
    if not editor.get_editor_world().get_path_name().startswith(MAP+'.'):
        raise RuntimeError('Open Hearth Vale before placing Vespers')
    original = actors.get_all_level_actors()
    if any(a.actor_has_tag(TAG) for a in original):
        raise RuntimeError('Vespers is already installed. Edit the level actors in place.')
    surfaces = finishes()
    parts = {}
    for key in ARCHITECTURE:
        finish = surfaces
        if key == 'Belfry':
            # The distant yoke straps share a Nanite-safe black finish.
            finish = dict(surfaces,Iron=u.load_asset('/Game/Moonfall/Chapel/M_ChapelSoot'))
        parts[key] = model('Vespers'+key,finish,key in ('Nave','Slates','Belfry'))
    for key,mesh in parts.items():
        obj = prop(ARCHITECTURE[key],'Vespers/Building',mesh,xyz(*world(0,0)),-90)
        obj.set_editor_property('tags',[TAG,'VespersPortal'] if key=='Portal' else [TAG])
    clear_site(original)
    plants()
    drifts()
    atmosphere()
    vespers_dust.install()
    editor.set_level_viewport_camera_info(xyz(*world(-12.1,-10,grade(-12.1,-10)+1.63)),Rot(0,15,-55))
    levels.editor_set_game_view(True)
    levels.editor_invalidate_viewports()
    u.log('VESPERS installed. Inspect the level before saving.')


if __name__=='__main__':
    install()
