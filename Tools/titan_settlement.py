"""Place the sun court, winter lodges, Crownfall and the split viaduct."""
from math import atan2, cos, degrees, hypot, radians, sin

import unreal as u
from dale import V, spawn, transform, xyz
from moonfall import prop
from titan_survey import LANDMARKS


HEARTH = '/Game/Hearth/'

# The inner street is interrupted by the sun court. Keep three paths
# through the back yards and a turning space for the cart at the east end.
# x, y, bearing, footprint, height, building master
CROFTS = [
    (374,11,193, .98,1.07,'Smokehouse'),
    (387,37,0, 1.,1.,'StoneCroft'),
    (391,12,171, 1.09,1.06,'WolfLodge'),
    (403,39,12, 1.,1.,'Smokehouse'),
    (435,12,191, 1.,1.,'WolfLodge'),
    (451,12,151, .94,1.04,'Smokehouse'),
    (466,39,-17, .99,1.03,'StoneCroft'),
    (432,40,-9, .94,1.04,'StoneCroft'),
    (448,38,4, 1.09,1.06,'WolfLodge'),
    (466,10,214, 1.,1.02,'StoneCroft'),
    (378,54,27, .95,1.03,'Smokehouse'),
    (400,58,-29, .92,1.05,'StoneCroft'),
    (421,55,64, 1.08,1.05,'WolfLodge'),
    (440,65,-32, .97,1.03,'Smokehouse'),
    (387,-7,107, .94,1.,'WolfLodge'),
    (405,-13,163, .97,1.02,'Smokehouse'),
    (429,-14,217, .94,1.04,'StoneCroft'),
    (452,-10,149, 1.02,1.09,'StoneCroft'),
]


def furnishings(name, folder, label, position, yaw, scale=(1.,1.,1.), solid=True, materials=None):
    actor = prop(label,'Pilgrim village/'+folder,u.load_asset(HEARTH+name),xyz(*position),yaw,solid)
    actor.set_actor_scale3d(V(*scale))
    comp = actor.static_mesh_component
    if materials:
        for i,slot in enumerate(comp.static_mesh.get_editor_property('static_materials')):
            key = str(slot.material_slot_name).split('.')[0].split('_')[0]
            if key in materials:
                comp.set_material(i,materials[key])
    return actor


def glow(name, pos, power, radius):
    lamp = spawn(u.PointLight,name,'Pilgrim village/Candlelight',xyz(*pos))
    light = lamp.get_component_by_class(u.PointLightComponent)
    light.set_mobility(u.ComponentMobility.MOVABLE)
    light.set_light_color(u.LinearColor(1,.385,.12,1))
    light.set_editor_properties(dict(intensity_units=u.LightUnits.CANDELAS,intensity=power,
        attenuation_radius=radius,source_radius=23.,soft_source_radius=37.,
        cast_shadows=False,volumetric_scattering_intensity=.16,specular_scale=.35,
        max_draw_distance=5800.,max_distance_fade_range=1800.))


def village(meshes, palette):
    def bank(x,y,yaw,length,width,height):
        drift = prop('Spindrift','Pilgrim village/Drifts',meshes['CorniceBank'],
                     xyz(x,y,32),yaw,False)
        drift.set_actor_scale3d(V(length/7,width/2.5,height))

    roof = {'Shale':palette['Roof'],'Amber':palette['Ember']}
    for i,(x,y,yaw,k,h,name) in enumerate(CROFTS,1):
        a,b = cos(radians(yaw)),sin(radians(yaw))
        def local(dx,dy,dz):
            return x+k*(dx*a-dy*b), y+k*(dy*a+dx*b), 31.93+h*dz

        home = prop(f'{name} {i:02d}','Pilgrim village/Houses',meshes[name],
                    xyz(*local(0,0,0)),yaw)
        home.set_actor_scale3d(V(k,k,h))
        if i in (1,2,4,5,8,9):
            glow(f'Lattice {i:02d}',local(-2.52,-3.76,1.76),19.,356.)
        bank(*local(.42,3.86,0)[:2],yaw+4,9.1*k,3.,1.13)
        bank(*local(-5.24,-.66,0)[:2],yaw+89,6.4*k,2.65,.79)
        if i in (1,3,6,7,11,14,16):
            bank(*local(-3.84,-4.,0)[:2],yaw-7,4.3*k,2.81,.65)

    prop('The broken hour','Pilgrim village/Sun court',meshes['SunVault'],xyz(416,13.5,32),-90)
    glow('Three offerings',(416,6.9,33.61),61.,465.)
    glow('Gnomon',(414.64,8.26,41.11),158.,683.)
    glow('West rune',(412.,5.2,36.81),23.,328.)
    glow('East rune',(417.96,11.19,36.81),23.,328.)
    bank(411.6,14.2,11,5.5,3.3,1.21)
    bank(420.6,13.85,-14,5.9,2.94,.87)
    bank(410.,5.6,83,10.2,3.74,1.43)
    bank(422.2,7.7,96,8.7,3.41,1.26)

    for i,(x,y,yaw) in enumerate([(369,36,-42),(458,57,33)],1):
        prop(f'Fire basket {i}','Pilgrim village/Watch',meshes['Beacon'],xyz(x,y,31.88),yaw)
        glow(f'Beacon {i}',(x,y,41.9),340.,894.)
        bank(x-2.82,y-1.23,yaw+90,7.4,3.6,1.4)
    for i,(x,y,yaw) in enumerate([(366,19.8,72),(376,30.2,-69),(392,20.8,97),
            (405,29.4,-93),(424.9,19.2,98),(441,29.36,-111),(455,20.5,64),
            (474,30.2,-98),(408,10.7,146),(425.6,49.5,54)],1):
        furnishings('Watch/Waylamp','Watch',f'Waylamp {i}',(x,y,31.92),yaw,materials=roof)
        glow(f'Waylamp {i}',(x+.84*cos(radians(yaw)),y+.84*sin(radians(yaw)),34.35),62.,630.)

    # Leave openings at each door and at the end of the sun court.
    rails = []
    for run in [[(362,18.7),(364,7),(371,1.5),(379,1)],
                [(379,20),(385,20.5)],[(393,19.4),(401,19),(404,16.1)],
                [(402,12),(401,5),(407,-5)],[(428,18),(426,3),(430,-4.5)],
                [(441,19.8),(446,19.5)],[(462,20.1),(470,19.5),(475,13)],
                [(377,30.8),(384,30.9)],[(391,30.8),(397,30.5)],
                [(410,32),(410,43),(405.4,51)],[(412,58),(411,66),(420,68.2)],
                [(428,30),(422,31.5),(422,40)],[(436,31),(443,30.3)],
                [(455,31.6),(460,32.1)],[(476,32),(474,42),(468,49)],
                [(461,-4),(454,-22),(446,-25)],[(394,-23),(410,-31),(421,-30)]]:
        for (x,y),(u1,v1) in zip(run,run[1:]):
            dx,dy = u1-x,v1-y
            length = hypot(dx,dy)
            n = max(1,round(length/2.96))
            for j in range(n):
                f = (j+.5)/n
                rails.append(transform(x+dx*f,y+dy*f,31.95,degrees(atan2(dy,dx)),length/(2.96*n),1,1))
    fence = spawn(u.Actor,'Fence','Pilgrim village/Split rails')
    group = u.DaleEditing.plant_group(fence,u.load_asset(HEARTH+'Fence'),rails,15100,True,True)
    for slot in range(group.get_num_materials()):
        group.set_material(slot,palette['Wood'])
    for pose in [(382,20.2,3,6.42,2.1,.5),(398,19.2,-7,9.14,2.81,.75),
                 (425.9,16.43,81,7.21,3.65,.99),(443,19.44,1,5.1,2.67,.48),
                 (469,19.6,6,8.51,2.84,.62),(383,30.74,-3,3.91,2.68,.72),
                 (395,30.6,-7,7.14,2.43,.53),(410.31,36.2,79,8.41,3.79,1.28),
                 (422.41,32.3,78,6.12,3.2,.6),(440,30.97,-2,7.8,3.04,.72),
                 (457,32.,14,6.1,2.9,.8),(475,37.,96,9.1,2.5,1.08)]:
        bank(*pose)

    for i,(name,x,y,yaw,k) in enumerate([
            ('Roadside/CiderDray',412.7,31.3,-18,1.07),('Roadside/SpiltCask',414.9,31.7,75,1.),
            ('Roadside/WaysideChest',411.46,33.76,4,.91),('Roadside/BrokenAxle',453,48,17,1.),
            ('Supplies/Cask',390,32.7,36,1.),('Supplies/StavedCask',389.2,32.8,-14,.98),
            ('Supplies/RopeChest',389.4,31.98,21,1.06),('Supplies/Cask',407,35.1,142,.91),
            ('Supplies/StavedCask',406.6,34.45,-2,1.),('Supplies/RopeChest',430,15.8,30,1.),
            ('Supplies/Cask',431,16.,17,1.05),('Supplies/SplitCask',431.6,16.6,-3,1.),
            ('Supplies/Cask',444.75,32.82,42,.96),('Supplies/Cask',445.6,32.81,116,1.12),
            ('Supplies/RopeChest',443.95,32.2,16,1.)],1):
        actor = furnishings(name,'Provisions',f'{name.split("/")[-1]} {i}',
                            (x,y,31.97),yaw,(k,k,k))
        actor.static_mesh_component.set_cull_distance(11800.)


def place(meshes, palette):
    for name in ('Crownfall','SeveredSpan'):
        x,y,z,yaw,k = LANDMARKS[name]
        actor = prop(name,'The broken crossing',meshes[name],xyz(x,y,z),yaw,name=='SeveredSpan')
        actor.set_actor_scale3d(V(k,k,k))
    village(meshes,palette)
    u.log(f'Titans: {len(CROFTS)} winter lodges, sun court and two beacons below Crownfall')
