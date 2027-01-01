"""The shared fire at the saddle, the woodcutters' way and the sun market.

Call install(Ground()) in the open TitanCliff level. Positions and lengths
below are metres. The caller owns the level save.
"""
from collections import defaultdict
from math import atan2, cos, degrees, hypot, radians, sin
from random import Random

import unreal as u
from dale import V, Rot, actors, editor, scan, spawn, transform, xyz
from moonfall import prop
from titan_survey import lane


FOLDER = 'Winter stores/'
TAG = 'TitanWinterStores'
ICE = '/Game/Titans/Treeline/'


def install(ground):
    if not editor.get_editor_world().get_path_name().startswith('/Game/Titans/TitanCliff.'):
        raise RuntimeError('Open TitanCliff before dressing the market')

    def fetch(path):
        item = u.load_asset(path)
        if not item:
            raise RuntimeError('Missing winter detail '+path)
        return item

    log = fetch(scan('MossyLog'))
    stump = fetch(scan('BrokenPineStump'))
    twigs = [fetch(scan(f'Branch_{i:02d}')) for i in range(3)]
    willow = [fetch('/Game/Frostscape/Meshes/SM_Bush_'+i) for i in ('A','C')]
    chips = [fetch(scan(f'MossyStonesPack_{i:02d}')) for i in range(4)]
    gneiss = fetch('/Game/Titans/MI_Gneiss')
    frost = {mesh:[fetch(ICE+mesh.get_material(i).get_name())
                   for i in range(len(mesh.get_editor_property('static_materials')))]
             for mesh in (log,stump,*twigs,*willow)}
    stone = fetch('/Game/Titans/M_SnowLine')
    bank = fetch('/Game/Titans/CorniceBank')
    ash = fetch('/Game/Footing/M_DriftScree')
    boot = fetch('/Game/Dale/Knight/M_Bootprint')
    pier = fetch('/Game/Hearth/Watch/WallPier')
    colours = fetch('/Game/Blackspire/Standard')
    cresset = fetch('/Game/Blackspire/Cresset')
    goods = {name:fetch('/Game/Hearth/Supplies/'+name)
             for name in ('Cask','StavedCask','RopeChest','SplitCask')}
    for item in ('Felloe','WaysideChest','SpiltCask','CiderDray'):
        goods[item] = fetch('/Game/Hearth/Roadside/'+item)

    old = [a for a in actors.get_all_level_actors()
           if str(a.get_folder_path()).startswith(FOLDER) and a.actor_has_tag(TAG)]
    if old:
        actors.destroy_actors(old)
    rng = Random(1781)
    rand = rng.uniform
    batches = defaultdict(list)
    bounds = {m:m.get_bounding_box() for m in (log,stump,*twigs,*willow,*chips)}

    def own(actor):
        actor.set_editor_property('tags',[TAG])
        return actor

    def grade(x,y,yaw,r):
        a,b = cos(radians(yaw))*r,sin(radians(yaw))*r
        pitch = degrees(atan2(ground(x+a,y+b)-ground(x-a,y-b),2*r))
        roll = degrees(atan2(ground(x+b,y-a)-ground(x-b,y+a),2*r))
        return pitch,roll

    def piece(group,label,mesh,x,y,z,angle,scale,solid=False,pitch=0,roll=0):
        obj = own(prop(label,FOLDER+group,mesh,xyz(x,y,z),angle,solid))
        obj.set_actor_scale3d(V(*scale))
        if pitch or roll:
            obj.set_actor_rotation(Rot(roll,pitch,angle),False)
        obj.static_mesh_component.set_cull_distance(14700.)
        return obj.static_mesh_component

    def fit(group,mesh,x,y,z,yaw,l,w,h,pitch=0,roll=0):
        # The scans have different local axes and off-centre pivots. Fit the
        # longest horizontal axis to the measured timber or shingle bed.
        box = bounds[mesh]
        size = (box.max-box.min)*.01
        if size.x<size.y:
            l,w,yaw,pitch,roll = w,l,yaw-90,roll,-pitch
        pose = transform(x,y,z,yaw,l/size.x,w/size.y,h/size.z,pitch,roll)
        centre = (box.min+box.max)*.5
        pose.translation -= pose.transform_location(centre)-pose.translation
        batches[group,mesh].append(pose)

    def stockade(ax,ay,bx,by,heights):
        # Stagger the torn tops and bury the feet. Two continuous rails tie
        # the stakes together behind the cut face.
        length = hypot(bx-ax,by-ay)
        az = degrees(atan2(by-ay,bx-ax))
        pitch = degrees(atan2(ground(bx,by)-ground(ax,ay),length))
        for i,h in enumerate(heights):
            t = i/(len(heights)-1)
            x = ax+(bx-ax)*t
            y = ay+(by-ay)*t
            width = rand(.23,.34)
            fit('Stockade',log,x,y,ground(x,y)+h*.5-.21,az+rand(-23,23),
                h+.5,width,width*1.06,rand(86,94))
        for h in (.32,.79):
            x = (ax+bx)*.5-.115*sin(radians(az))
            y = (ay+by)*.5+.115*cos(radians(az))
            fit('Rails',log,x,y,(ground(ax,ay)+ground(bx,by))*.5+h,az,
                length+.36,.16,.165,pitch)

    def marker(x,y,yaw,height):
        # The bronze rod of the banner is its pivot. Hang it just beyond
        # the 46 cm apothem, below the projecting cap of the pier.
        z = ground(x,y)-.08
        s = height/2.52
        comp = piece('Watch','Cairn',pier,x,y,z,yaw,(s,s,s),True)
        for i in range(comp.get_num_materials()):
            comp.set_material(i,stone)
        a = radians(yaw)
        piece('Watch','The drowned crown',colours,x+.493*s*cos(a),y+.493*s*sin(a),
              z+2.11*s,yaw,(.38*s,.401*s,.335*s))

    def fire(x,y,k,angle):
        z = ground(x,y)-.055
        piece('Watch','Sheltered brazier',cresset,x,y,z,angle,(k,k,k))
        source = own(spawn(u.PointLight,'Light on the rime',FOLDER+'Watch',xyz(x,y,z+2.49*k)))
        lamp = source.get_component_by_class(u.PointLightComponent)
        lamp.set_mobility(u.ComponentMobility.MOVABLE)
        lamp.set_light_color(u.LinearColor(1.,.40,.128,1.))
        lamp.set_editor_properties(dict(intensity_units=u.LightUnits.CANDELAS,intensity=56.,
            attenuation_radius=620.,source_radius=19.,soft_source_radius=31.,cast_shadows=False,
            volumetric_scattering_intensity=.27,max_draw_distance=6900.,max_distance_fade_range=1600.))

    # At the saddle the first fire faces the sheltered flank. The eastern
    # line is broken where the old wheel and its load have come to rest.
    marker(3.71,-4.07,134,2.64)
    fire(5.08,-3.33,.76,22)
    stockade(4.46,-4.46,6.9,-4.87,[1.32,1.56,1.37,1.21,.92,1.05,.74,.43])
    stockade(5.64,3.92,7.74,4.19,[.82,1.14,1.25,1.11,.84,.59,.39])
    stockade(14.9,-5.44,18.8,-6.64,[1.1,1.46,1.25,1.54,1.27,1.41,1.2,1.17,.72,.67,.42])
    marker(52.4,lane(52.4)+3.64,-127,1.91)
    fire(74.86,lane(74.86)-3.38,.59,147)
    marker(141.8,lane(141.8)-3.95,116,2.21)
    marker(263.3,lane(263.3)+3.93,-162,2.08)
    fire(312.76,lane(312.76)-3.44,.79,56)

    # The cut in the village windbreak is wider than the street. Never
    # continue either arm across the road or the processional steps.
    stockade(361.6,19.44,361.14,14.6,[1.26,1.78,2.05,1.96,1.91,2.14,1.83,
                                      1.66,1.85,1.66,1.41,1.29,1.03])
    stockade(362.7,31.2,363.57,36.65,[1.52,2.,1.9,1.96,1.82,2.1,1.74,1.92,
                                        1.44,1.18,1.28,1.03,1.16,.78])
    marker(361.94,20.84,179,3.21)
    marker(362.39,29.92,194,2.73)
    stockade(403.81,18.62,407.15,18.1,[.78,1.09,1.38,1.17,1.58,1.42,1.06,1.19,.97,.65])
    stockade(428.03,29.52,432.32,30.29,[.61,.91,.84,1.14,1.33,1.27,1.19,1.28,1.31,1.16,1.01,.92])
    marker(406.91,19.46,135,2.81)
    marker(422.48,18.66,117,2.33)
    fire(401.82,20.97,.68,-32)
    fire(419.51,17.78,.73,51)
    stockade(477.62,32.11,478.1,36.22,[1.22,1.45,1.17,1.59,1.85,1.44,1.23,1.06,.83,1.12,.78])

    # The lids have different heights despite nearly identical cask silhouettes.
    # Widths leave the iron hoops, rope lashings and straps exposed.
    lids = {'Cask':(.9168,.48,.43),'StavedCask':(.9199,.44,.45),
            'RopeChest':(.3496,.45,.32),'WaysideChest':(.466,.6,.37)}
    # The road crew, carts at the west entrance, coopers and the provisions
    # set aside for the court. Pivots are at the base of each individual prop.
    for name,x,y,angle,k in [
            ('StavedCask',5.86,-3.3,67,.96),('RopeChest',6.48,-3.29,13,1.2),
            ('SplitCask',6.25,-4.07,86,.91),('WaysideChest',5.96,3.08,-26,1.08),
            ('Felloe',7.15,3.01,35,1.04),('SpiltCask',15.52,-4.71,62,1.01),
            ('CiderDray',19.3,lane(19.3)+3.98,-27,1.04),
            ('RopeChest',17.2,lane(17.2)+3.34,-24,.99),
            ('StavedCask',52.8,lane(52.8)+4.49,163,1.07),
            ('Felloe',75.36,lane(75.36)-4.56,47,.86),
            ('WaysideChest',142.61,lane(142.61)-3.46,121,.95),
            ('SplitCask',312.16,lane(312.16)-4.38,37,.92),
            ('CiderDray',365.4,30.71,5,1.07),('Cask',364.14,29.02,161,1.16),
            ('RopeChest',365.,29.3,103,1.08),('StavedCask',365.83,29.31,10,.87),
            ('SplitCask',377.,18.72,-42,1.),('Felloe',378.11,18.05,134,.91),
            ('WaysideChest',398.83,21.28,13,1.),
            ('Cask',399.84,21.03,32,.96),('StavedCask',400.61,20.94,-11,.84),
            ('RopeChest',400.4,21.64,10,.92),('SplitCask',403.25,20.44,-35,1.13),
            ('Cask',408.1,19.39,68,1.03),('RopeChest',408.85,19.22,33,1.13),
            ('WaysideChest',411.38,18.95,-12,1.19),('SpiltCask',411.98,20.17,66,1.),
            ('StavedCask',421.29,18.37,15,1.14),('Cask',420.6,18.78,-18,.94),
            ('RopeChest',420.9,19.61,-14,1.02),('Felloe',423.29,19.57,52,.81),
            ('RopeChest',427.2,29.41,65,.94),('SpiltCask',426.4,29.77,13,1.),
            ('WaysideChest',448.72,19.62,144,1.),('StavedCask',449.81,19.51,63,1.08),
            ('Cask',450.26,20.21,13,1.02),('RopeChest',450.73,19.39,17,1.),
            ('SplitCask',471.43,30.88,122,.96)]:
        cart = name=='CiderDray'
        pitch,roll = grade(x,y,angle,.85 if cart else .32)
        z = ground(x,y)-.029
        piece('Cooperage',name,goods[name],x,y,z,angle,(k,k,k),
              name not in ('Felloe','SplitCask'),pitch,roll)
        if name in lids:
            top,width,depth = lids[name]
            pose = transform(x,y,z,angle,k,k,k,pitch,roll)
            cap = pose.transform_location(xyz(.022,.024,top-.016))*.01
            batches['Frosted lids',bank].append(transform(cap.x,cap.y,cap.z,angle,
                width*k/7,depth*k/2.5,.057*k,pitch,roll))

    def cordwood(x,y,az,l,n,rows):
        a = radians(az)
        z = ground(x,y)
        for row in range(rows):
            for j in range(n-row):
                offset = (j-(n-row-1)*.5)*.263
                shift = rand(-.094,.095)
                fit('Cordwood',log,x+shift*cos(a)-offset*sin(a),y+shift*sin(a)+offset*cos(a),
                    z+.094+.209*row,az+rand(-3,3),l*rand(.91,1.06),.31,.294,rand(-2,2))
        if rows>=3:
            batches['Powder',bank].append(transform(x,y,z+.209*rows+.024,az+88,
                (n-rows+1)*.25/7,l*.33,.147))

    cordwood(404.97,19.65,91,1.41,9,4)
    cordwood(430.07,29.01,-79,1.21,8,3)
    cordwood(376.81,31.92,4,1.48,6,3)
    cordwood(460.1,17.6,117,2.16,11,5)
    cordwood(455.63,31.1,16,1.3,6,2)
    cordwood(373.46,4.71,17,2.2,11,4)
    for x,y,h,angle in [(4.07,3.04,.45,-17),(6.76,-4.15,.53,163),
                         (403.77,21.16,.54,96),(406.21,20.38,.41,173),
                         (411.06,20.12,.46,21),(432.21,29.21,.63,171),
                         (452.14,20.21,.5,51),(458.49,18.39,.79,-44)]:
        fit('Splitting blocks',stump,x,y,ground(x,y)+h*.26,angle,1.04,.86,h*1.53)
        for i in range(5):
            fit('Kindling',log,x+rand(-.44,.44),y+rand(-.46,.47),ground(x,y)+.05,
                angle+rand(-56,17),rand(.37,.61),.14,.12,rand(-8,10))

    def wash(mesh,label,x,y,az,width,length,pressure=None):
        a = radians(az)
        dx = (ground(x+.22,y)-ground(x-.22,y))/.44
        dy = (ground(x,y+.22)-ground(x,y-.22))/.44
        pose = u.MathLibrary.make_rot_from_xz(V(dx,dy,-1.),V(cos(a),sin(a),0))
        actor = own(spawn(u.DecalActor,label,FOLDER+'Tread',xyz(x,y,ground(x,y))))
        actor.set_actor_rotation(pose,False)
        component = actor.get_component_by_class(u.DecalComponent)
        component.set_decal_material(mesh)
        component.set_editor_properties(dict(decal_size=V(9.,width*50,length*50),
            fade_screen_size=.005 if pressure else .014,sort_order=2 if pressure else 0))
        if pressure:
            component.set_editor_property('decal_color',pressure)

    # Each crossing tells one short journey. The prints stray from the track
    # to a store or the steps, never continuing as a dotted line up the pass.
    for start,az,n in [((2.07,.56),-31,8),((395.84,25.82),-13,11),
                       ((407.08,21.73),38,9),((415.87,23.81),-87,12),
                       ((427.81,28.75),-132,9),((447.24,21.),17,8)]:
        x,y = start
        for j in range(n):
            a = radians(az)
            side = (-1 if j%2==0 else 1)
            wash(boot,'Worn sole',x-side*.095*sin(a),y+side*.095*cos(a),
                 az+side*rand(3,12),.173,.41,u.LinearColor(float(j%2),rand(.26,.48),.61,1.))
            stride = rand(.54,.73)
            x,y = x+stride*cos(a),y+stride*sin(a)
            az += rand(-4,4)

    # Snow catches first in the brush, then between the larger shale chips.
    # Scatter only the fine edges of individually surveyed pockets.
    sites = [(2.7,-2.82), (3.1,2.53), (5.16,-2.74), (6.8,2.66), (10.8,-3.24),
             (16.35,-4.48),(19.86,1.07),(22.41,-7.31),(358.52,29.),(363.92,20.65),
             (376.3,21.03),(383.19,28.92),(392.11,29.73),(395.18,20.91),
             (398.63,20.87),(402.56,21.38),(405.06,20.42),(407.93,19.14),
             (411.88,18.63),(417.19,29.52),(421.43,20.24),(426.02,29.13),
             (430.14,19.62),(436.21,29.69),(452.5,20.38),(468.2,29.22),(475.8,20.62)]
    for x,offset in [(26,3.42),(31,-3.16),(36,3.21),(48,-3.8),(52,3.12),(56,3.64),
                    (65,-3.55),(75,-3.4),(92,-3.2),(103,3.31),(122,-3.34),(138,3.55),
                    (147,-3.71),(161,-3.21),(172,3.44),(191,-3.66),(206,3.2),(214,3.5),
                    (242,-3.32),(263,3.42),(279,-3.73),(290,-3.7),(312,-3.46),
                    (317,3.53),(327,3.85),(333,-3.45),(340,3.76),(348,-3.6)]:
        sites.append((x,lane(x)+offset))
    for i,(x,y) in enumerate(sites):
        yaw = degrees(atan2(lane(x+1)-lane(x-1),2))+rand(-18,18)
        a = radians(yaw)
        side = 1 if y>lane(x) else -1
        if i%3!=1:
            wash(ash,'Exposed shale',x,y-.51*side,yaw,rand(.76,1.7),rand(1.46,3.1))
        for j in range(19):
            u1,v1 = rand(-2.17,2.17),rand(-1.24,1.31)
            px = x+u1*cos(a)-v1*sin(a)
            py = y+u1*sin(a)+v1*cos(a)
            if abs(py-lane(px))<(3.1 if 353<px<483 else 2.12):
                continue
            z = ground(px,py)
            if j<4:
                length = rand(.35,1.21)
                fit('Brushwood',rng.choice(twigs),px,py,z+.012,yaw+rand(-45,121),
                    length,length*.42,length*.17,rand(-7,7))
            else:
                length = rand(.15,.73)
                fit('Stone chips',rng.choice(chips),px,py,z-.004,yaw+rand(-82,119),
                    length,.81*length,.32*length,rand(-10,10))

    # Frostscape willow shells use the already winterised cutout materials.
    for x,y,h in [(2.78,-3.61,.63),(4.11,3.88,.91),(6.86,4.23,.81),(9.78,-4.14,.94),
                  (15.3,-6.07,.96),(357,20,1.2),(361.2,29.94,1.14),(374.13,19.31,.72),
                  (395.17,19.92,.83),(401.79,18.42,.94),(406.27,17.13,.81),
                  (409.93,14.54,1.2),(421.34,15.86,.91),(427.91,16.48,.89),
                  (432.81,30.26,1.19),(438.37,17.82,.71),(455.9,19.14,1.17),(474.41,32.79,1.21)]:
        for dx,dy,k in [(0,0,1),(-.61,.12,.6),(.36,-.43,.41)]:
            px,py = x+dx,y+dy
            size = k*h
            fit('Ice willow',rng.choice(willow),px,py,ground(px,py)+size*.39,
                rand(0,360),1.36*size,1.28*size,size)

    for (label,mesh),poses in batches.items():
        tiny = label in ('Stone chips','Brushwood','Kindling','Frosted lids')
        solid = label in ('Stockade','Cordwood')
        obj = own(spawn(u.Actor,mesh.get_name(),FOLDER+label))
        comp = u.DaleEditing.plant_group(obj,mesh,poses,5400 if tiny else 15000,not tiny,solid)
        if mesh in frost:
            for j,surface in enumerate(frost[mesh]):
                comp.set_material(j,surface)
            comp.set_world_position_offset_disable_distance(3500)
        elif mesh in chips:
            for j in range(comp.get_num_materials()):
                comp.set_material(j,gneiss)
    u.log(f'Titans: {len(batches)} winter store groups, {sum(map(len,batches.values()))} instances')
