"""Final dressing for the west causeway and the settlement on the glacier."""
from collections import defaultdict
from math import atan, cos, degrees, radians, sin
from random import Random

import unreal as u
from dale import Rot, V, actors, scan, spawn, transform, xyz
from moonfall import prop


def dress(meshes, palette, ground):
    tag = 'TitanWinterDebris'
    folder = 'Winter wreckage/'
    old = [a for a in actors.get_all_level_actors() if a.actor_has_tag(tag)]
    if old:
        actors.destroy_actors(old)
    rng = Random(724)
    rand = rng.uniform
    piles = defaultdict(list)
    bridge = 'Last crossing'
    court = 'Sun court'
    yard = 'Broken sheds'
    drifts = meshes['CorniceBank']
    stones = [u.load_asset(scan(key)) for key in ('HovsBeachRock','IcelandicBoulder','IcelandicMossyRocks')]
    wall = u.load_asset(scan('MossyStoneWallC_01'))

    def mark(a):
        a.set_editor_property('tags',[tag])
        return a

    def piece(site, name, asset, pos, yaw, size, pitch=0, roll=0, finish=None):
        mesh = u.load_asset('/Game/Hearth/'+asset) if isinstance(asset,str) else asset
        a = mark(prop(name,folder+site,mesh,xyz(*pos),yaw,False))
        a.set_actor_scale3d(V(*size))
        a.set_actor_rotation(Rot(roll,pitch,yaw),False)
        comp = a.static_mesh_component
        if finish:
            for i in range(comp.get_num_materials()):
                comp.set_material(i,palette[finish])
        comp.set_cull_distance(21500.)
        return comp

    def hill(site,x,y,z,angle,length,width,height,pitch=0):
        piles[site,drifts,'Snow'].append(transform(x,y,z,angle,length/7,width/2.5,height,pitch))

    def rock(site,x,y,z,span,angle,kind,aspect,tilt):
        k = span/(1.24,2.56,3.02)[kind]
        piles[site,stones[kind],'Granite'].append(transform(x,y,z-span*.17,angle,
            k,k*rand(.69,1.1),k*aspect,tilt,rand(-19,19)))

    rise = 33/204
    pitch = degrees(atan(rise))
    def deck(x,y):
        return 192+(x-816)*rise + .065*max(0,abs(y+80)-2)

    # A lost parapet and its displaced quoins. Keep the centre walkable up
    # to the final course. Heavier fragments lie beyond both broken ends.
    for x,y,yaw,length,h,dip,lean in [
        (825,-83.86,16,3.9,1.13,6,-23),(843,-75.86,-21,3.,1.25,-19,25),
        (856,-76.28,5,3.7,.87,-7,14),(863.4,-83.72,17,3.8,1.36,18,27),
        (865.7,-83.,-29,2.9,.89,31,-31),(868.1,-76.27,-13,3.32,1.14,5,47),
        (873.6,-76.25,14,4.62,1.8,25,19),(876.45,-82.91,-24,3.83,1.21,-28,-17),
        (876.51,-76.84,53,3.9,1.39,-31,23),(959.61,-82.96,-14,4.95,2.3,28,17)]:
        piles[bridge,wall,'Granite'].append(transform(x,y,deck(x,y)-.22,yaw,length/3.48,1.38,h,dip,lean))
    for x,y,span,height,tilt in [
        (862.8,-83.1,1.47,.92,-32),(865.8,-82.87,1.24,1.21,18),
        (866.2,-76.78,1.35,.91,21),(867.5,-77.18,1.93,1.03,-12),
        (869.64,-83.3,2.91,1.12,4),(870.12,-82.55,1.47,.87,18),
        (873.1,-77.09,1.9,.81,26),(874.6,-76.61,2.31,.74,-22),
        (876.45,-76.23,2.5,1.12,-28),(876.88,-77.85,1.53,.81,-35),
        (876.75,-82.,1.2,.62,-23),(877.73,-83.42,2.93,.64,-27),
        (878.44,-77.03,2.42,.85,-48),(879.1,-83.3,1.87,.77,-51)]:
        rock(bridge,x,y,deck(x,y)-max(0,x-877)*.61,span,rand(0,180),rng.randrange(3),height,tilt)

    for x,y,length,width,height,angle in [
            (820,-76.42,7.3,2.6,.87,-5),(830,-83.7,10,2.9,1.03,7),
            (848,-76.6,6.,2.8,.54,2),(855,-83.45,6.,2.1,.64,13),
            (861.88,-76.42,7.91,3.03,.87,-7),(864.13,-83.3,6.7,2.3,.82,14),
            (866.2,-82.29,4.64,1.53,.31,31),(870.17,-76.73,5.61,2.74,.64,-16),
            (872.2,-83.34,6.91,2.81,.75,9),(875.7,-77.41,3.41,2.93,.43,-19)]:
        hill(bridge,x,y,deck(x,y)-.09,angle,length,width,height,pitch)
    # A low rift across the edge, where the shattered deck is exposed through
    # the crust. Flat chips are kept below the walker's ankle.
    for x,y,dx,dy,n,r in [(826,-83.4,4.1,.91,29,.41),(847,-76.6,5.,.99,26,.43),
            (864.5,-82.7,4.6,1.43,64,.55),(866.3,-77.,3.41,1.84,53,.81),
            (869.6,-78.13,2.8,.94,27,.26),(871.8,-82.3,3.6,1.45,72,.69),
            (875.1,-77.2,1.91,1.6,59,.93),(875.5,-80.16,1.36,3.86,67,.47)]:
        for j in range(n):
            a,b = x+rand(-dx,dx),y+rand(-dy,dy)
            if abs(b+80)>4.41 or a>876.97:
                continue
            span = .07+r*rng.random()**2
            if abs(b+80)<1.24:
                span = min(span,.18)
            rock(bridge,a,b,deck(a,b),span,rand(-180,180),rng.randrange(3),rand(.41,.87),rand(-28,26))

    # The last footprints leave the shelter of the parapet and stop short
    # of the gap. Use the knight's actual boot impression and pressure mask.
    sole = u.load_asset('/Game/Dale/Knight/M_Bootprint')
    for i,(x,y,yaw) in enumerate([(860.3,-81.3,12),(861,-81.05,3),(861.68,-81.21,-4),
            (862.42,-80.92,14),(863.05,-81.07,1),(863.81,-80.78,16),
            (864.57,-80.86,5),(865.29,-80.46,18),(866.03,-80.37,12),
            (866.62,-79.87,17),(867.38,-79.94,5),(868.11,-79.58,6),
            (868.71,-79.76,-8),(869.34,-79.61,1),(870.06,-79.97,-11),
            (870.79,-79.91,-4),(871.43,-80.33,-22),(872.17,-80.18,2),
            (872.77,-80.51,-19),(873.44,-80.46,3),(874.08,-80.68,-9),
            (874.74,-80.31,21),(875.02,-80.66,-31)]):
        a = mark(spawn(u.DecalActor,f'Last steps {i+1}',folder+bridge,xyz(x,y,deck(x,y)+.016),
                       pitch-90,yaw))
        decal = a.get_component_by_class(u.DecalComponent)
        decal.set_decal_material(sole)
        decal.set_editor_properties(dict(decal_size=V(9,8.7,20.),fade_screen_size=.001,
            decal_color=u.LinearColor(float(i%2),rand(.26,.58),.86,1)))

    # Snow banks flank the radial wall, leaving the six steps exposed.
    for x,y,z,angle,l,w,h in [(411.11,3.1,31.97,47,4.75,1.13,.62),
            (411.3,10.43,31.96,113,4.34,1.87,.88),(419.91,2.11,31.89,36,3.1,1.8,.75),
            (413.54,14.27,32.33,8,1.12,1.08,.28),(418.55,14.76,32.24,17,1.67,.82,.24),
            (409.1,12.1,31.87,12,5.21,2.22,.9),(411.9,15.7,31.91,13,5.1,2.,.68),
            (407.37,5.8,31.91,6,5.1,2.9,.82),(420.,15.15,31.93,-34,4.9,2.2,.68)]:
        hill(court,x,y,z,angle,l,w,h)
    for x,y,angle,s,h in [(405.2,16.7,-42,.81,1.24),(407.51,14.58,-24,.75,.73),
                          (404.4,7.63,108,1.22,1.27),(422.97,14.38,67,.74,.86)]:
        piles[court,wall,'Granite'].append(transform(x,y,ground(x,y)-.23,angle,s,.97,h,-7,14))

    wreck = piece(yard,'Buried kiln',meshes['Smokehouse'],(422.7,37.41,29.87),
                  14,(.86,.93,.75),-13,32)
    for i,slot in enumerate(meshes['Smokehouse'].get_editor_property('static_materials')):
        if str(slot.material_slot_name).startswith('Ember'):
            wreck.set_material(i,palette['Dark'])
    piece(yard,'Broken traces','Roadside/BrokenAxle',(418.6,30.94,32.52),138,(1.17,)*3,6,54)
    piece(yard,'Loose wheel','Roadside/Felloe',(416.4,29.79,32.04),48,(1.11,)*3,3,10)
    piece(yard,'Broken barrel','Supplies/SplitCask',(417.8,29.13,31.97),13,(1.08,)*3)
    piece(yard,'Fallen rail','Fence',(420.96,30.85,32.24),-28,(1.05,)*3,4,73)
    for x,y,a,l,w,h in [(417.8,31.47,28,3.8,2.03,.65),(421.7,35.6,32,6.2,3.4,1.35),
            (424.6,33.39,-12,5.2,2.6,.91),(428.,30.91,14,3.8,1.74,.61),
            (406.7,30.68,14,5.,1.76,.52),(402.15,19.73,-26,4.6,2.58,.68)]:
        hill(yard,x,y,ground(x,y)-.09,a,l,w,h)

    # Stack split trunks by the north court wall with the ends pointing
    # into the road. Offset the upper courses so that the logs nest.
    log = u.load_asset(scan('MossyLog'))
    box = log.get_bounding_box()
    size = (box.max-box.min)*.01
    centre = (box.min+box.max)*.005
    for j,count in enumerate((7,6,5,3)):
        for i in range(count):
            a = 85+rand(-6,6)
            dx,dy = rand(1.66,2.24),rand(.27,.33)
            if size.x<size.y:
                dx,dy,a = dy,dx,a-90
            sx,sy,sz = dx/size.x,dy/size.y,.295/size.z
            c,s = cos(radians(a)),sin(radians(a))
            x = 409.93+(i-(count-1)*.5)*.268-centre.x*sx*c+centre.y*sy*s
            y = 16.96+rand(-.23,.16)-centre.y*sy*c-centre.x*sx*s
            piles[court,log,'Wood'].append(transform(x,y,32.1+.207*j-centre.z*sz,a,sx,sy,sz))
    hill(court,409.88,16.88,32.75,4,1.46,1.34,.21)
    for site,x,y,dx,dy,r in [(court,410,17.3,2.43,1.35,.57),(court,405,15.4,1.7,2.3,.66),
            (court,417,16.14,3.4,1.2,.28),(court,426,19.2,2.1,2.3,.57),
            (yard,411.3,29.74,3.68,1.2,.47),(yard,420,30.1,3.5,1.35,.64),
            (yard,435.8,29.83,2.9,1.31,.39),(yard,401,20.46,4.1,1.22,.54)]:
        for i in range(32):
            a,b = x+rand(-dx,dx), y+rand(-dy,dy)
            if abs(b-25)<3.12 or (414.15<a<417.9 and b<18):
                continue
            rock(site,a,b,ground(a,b),.08+r*rng.random()**3,rand(0,360),rng.randrange(3),
                 rand(.42,.91),rand(-11,18))

    for (site,mesh,key),poses in piles.items():
        a = mark(spawn(u.Actor,mesh.get_name()+' - '+key,folder+site))
        group = u.DaleEditing.plant_group(a,mesh,poses,16500,True,False)
        for slot in range(group.get_num_materials()):
            group.set_material(slot,palette[key])
    u.log(f'Titans: {sum(map(len,piles.values()))} winter details in {len(piles)} groups')
