"""Tree groups, windfalls and planting beds for the four trail compositions."""
from math import radians, sin, cos, degrees, atan
from collections import defaultdict
from random import Random
import unreal as u
import dale
from blackwater import clear
from blackwater_survey import ground, edge, LINE, WIDTH, curve

P = dale.plant_paths()
SPRUCE, FIR = P['trees']
PINE = FIR[:-1]+'2'
FAR = FIR.replace('/high/','/low/')+'_low'
SEEDLING = FIR.split('/half/')[0]+'/small/spruce_small_02'
OAK = '/Game/Dale/Broadleaf/tree_small_02_1k'
HEIGHT = {SPRUCE:9.75,FIR:16.72,PINE:14.65,FAR:16.95,OAK:4.53,SEEDLING:1.2}
IVY = '/Game/Megascans/3D_Plants/CreeperIvy/SM_CreeperIvy_'
TWIG = '/Game/Megascans/3D_Plants/DeadBranches/SM_DeadBranches_'

# Ground contact, desired height, azimuth, lateral scale and roll.
STAND = [
    (FIR, 1.8,-2.05,25,128,1.41,-3), (SPRUCE,3.85,-4.34,12.7,54,1.,7),
    (PINE,5.25,-3.44,21.4,77,1.34,3), (FIR,7.84,-4.38,26,-108,1.19,4),
    (PINE,10.38,-4.86,18.7,-45,1.11,2), (SPRUCE,11.78,-5.15,14.7,84,1.1,-9),
    (FIR,2.65,2.67,23.1,-20,1.56,3), (SPRUCE,4.3,5.25,14,159,.86,-7),
    (FIR,7.16,3.12,27,21,1.85,-1), (PINE,7.91,3.9,22,66,1.35,7),
    (OAK,8.4,4.35,9.45,154,.86,-8), (SPRUCE,10.08,5.98,15,18,1.09,4),
    (PINE,12,4.8,19,89,1.32,0), (FIR,13.75,-3.23,23,179,1.07,-4),
    (FIR,15.23,5.05,22.5,-32,1.36,8), (SPRUCE,17.7,6.16,13.3,-56,1.1,2),
    (FIR,18.6,-3,22,114,1.1,-4), (PINE,20,-3.55,21,60,1.3,4),
    (OAK,20.81,5.15,7.7,85,.85,-13), (PINE,22.61,3.68,24.3,21,1.38,1),
    (SPRUCE,23.67,-5.38,13.25,-23,1.13,5), (FIR,26.83,-5.68,21,-28,1.03,-2),
    (PINE,27.13,1.02,20.4,133,1.19,1), (SPRUCE,30.45,2.07,13.4,60,.85,-5),
    (FIR,30.35,-5.38,24.2,-17,1.47,-3), (SPRUCE,33.88,-6.14,10.37,162,1.02,7),
    (FIR,36.79,-4.69,22,95,1.27,-7), (PINE,37.67,1.79,18.4,54,1.11,4),
    (FIR,40.77,3.46,24.3,166,1.39,-3), (OAK,41.03,-5.32,8.35,21,.92,5),
    (PINE,43.17,-3.24,19,68,1.49,6), (FIR,46.94,4.54,27,-126,1.51,-5),
    (SPRUCE,48.1,-2.58,11.9,-78,1.2,3), (SPRUCE,51.74,6.31,14,44,1.01,5),
    (PINE,54.93,-2.92,19.7,-47,1.2,1), (FIR,56.28,4.17,22.7,-63,1.23,-8),
    (PINE,59.46,-4.3,18.1,170,1.3,2), (FIR,61.68,2.88,16.67,-130,1.4,1),
    (OAK,-2.3,-3.46,8.75,39,.98,2), (FIR,-3.4,3.6,21,-12,1.3,-5),
    (SPRUCE,-6.72,-2.48,13.7,-11,1.3,-2), (PINE,-8.6,4.8,19.4,-93,1.3,4)]

def canopy():
    clear('Trail trees','Upper forest','Far silhouettes','Leaf drift')
    rng = Random(137)
    rand = rng.uniform
    batches = defaultdict(list)
    def tree(kind,x,y,h,yaw,width,roll):
        k = h/HEIGHT[kind]
        batches[kind].append(dale.transform(x,y,ground(x,y)-.017*h,yaw,k*width,k*width,k,rand(-4,4),roll))
    for mark in STAND:
        tree(*mark)
    dale.groups('Trail trees',batches,solid=True)
    batches.clear()
    # Leave the open gap above each bend clear of low crowns.
    for x0,y0,rx,ry,n in [
            (1,-9,10,4,16),(3,10,8,4,15),(15,-8.4,6,4,11),(18,10,8,4,11),
            (27,-10.1,8,4,14),(28,6,6,4,12),(40,-9.5,7,4,12),(41,7.6,7,4,12),
            (53,-7,9,4,13),(54,10.4,8,5,14),(65,-8.7,5,7,10),(66,9,6,6,11),
            (-12,0,4,12,17),(-6,15,11,4,12),(-4,-16,12,5,13),
            (19,17,13,5,20),(28,-17,20,5,33),(42,15,12,6,17),(57,-16,11,6,20),
            (61,18,10,4,12)]:
        placed = []
        for _ in range(n*4):
            x,y = rand(x0-rx,x0+rx),rand(y0-ry,y0+ry)
            if edge(x,y)<3.4 and -10<x<62: continue
            if 10<x<28 and -5.35<y<5.25: continue
            if 49<x and -3<y<4: continue
            if any((x-a)**2+(y-b)**2<4.6 for a,b in placed):continue
            placed.append((x,y))
            kind = rng.choice([FIR,PINE,SPRUCE,SPRUCE,FIR,PINE,FIR,OAK])
            h = rand(6,10) if kind==OAK else rand(9.4,16) if kind==SPRUCE else rand(15.1,28.5)
            tree(kind,x,y,h,rand(-180,180),rand(.83,1.35),rand(-8,8))
            if len(placed)>=n:break
    dale.groups('Upper forest',batches,solid=True)
    batches.clear()
    for cx,cy,w,d,n in [(19,-31,54,12,147),(18,31,53,12,156),(-23,1,10,21,54),
                        (79,-18,13,17,62),(81,19,13,17,53),(97,2,9,32,46)]:
        for _ in range(n):
            x,y = rand(cx-w,cx+w),rand(cy-d,cy+d)
            tree(FAR,x,y,rand(10.7,28),rand(-180,180),rand(.88,1.44),rand(-9,9))
    dale.groups('Far silhouettes',batches,0,False)
    leaf = u.load_asset('/Game/Dale/Wildlife/SM_BirchLeaf')
    for i,(x,y,z) in enumerate([(7.2,1.3,4.51),(11.9,-1.58,5.6),(21,2.3,5.35),(38,-2.78,5.4),(49,2.7,7.45)]):
        fall = dale.spawn(u.FellWildlife,'Falling leaves %d'%i,'Leaf drift',dale.xyz(x,y,z))
        fall.set_editor_properties(dict(group=u.FellGroup.LEAVES,radius=124.,count=3,seed=190+i,leaf_mesh=leaf))

def boughs():
    clear('The arch','Deadwood','Moss fringe')
    fir = dale.scan('FallenFirTree')
    moss = dale.scan('IcelandicMossClusters_02')
    # The fir pivot is just inside its torn root end. Its long axis points
    # down local -X. The two ends lodge in the trunks flanking the cut.
    crossed = defaultdict(list)
    crossed[fir] = [dale.transform(7.23,3.38,4.14,84,1.24,.84,.88,8,-13),
                    dale.transform(36.7,-4.76,4.87,-99,1.45,1.32,1.31,17,4)]
    for x,y,z,yaw,s,pitch,roll in [
            (7.1,1.46,4.11,77,.96,12,81),(6.85,-1.45,3.81,110,.48,-14,92),
            (6.82,-.75,3.85,83,.56,21,75),(6.94,1.13,3.87,126,.48,36,94),
            (6.61,-2.49,3.63,-96,.73,-22,56),(7.01,.37,4.16,70,.53,-28,74),
            (7.2,2.45,4.05,79,.58,17,91),(37.16,-1.8,4.53,94,.65,41,79)]:
        crossed[dale.scan('Branch_00')].append(dale.transform(x,y,z,yaw,s,s*.48,s*.48,pitch,roll))
    dale.groups('The arch',crossed)
    rng = Random(3552)
    rand = rng.uniform
    fringe = defaultdict(list)
    for a,b,n in [(-3.56,-2.75,7),(-2.36,-1.73,8),(-1.42,-1.13,5),(-.71,.29,13),(.42,3.15,30)]:
        for i in range(n):
            y = rand(a,b)
            z = 4.29-.14*(3.38-y)
            x = 7.23-.105*(3.38-y)
            k = rand(.45,1.19)
            fringe[moss].append(dale.transform(x-.11,y,z+.06,rand(-180,180),k,k,k,rand(-25,22),rand(-13,13)))
            ivy = IVY+rng.choice(['02','02','05','06','09'])
            fringe[ivy].append(dale.transform(x-rand(.06,.22),y,z,rand(53,131),rand(.78,1.7),1.,-rand(.68,2.42),rand(-14,13),rand(-12,12)))
    for _ in range(30):
        y = rand(-4.25,1.72)
        fringe[moss].append(dale.transform(36.68+.16*(y+4.76),y,5.34-.31*(y+4.76),
                             rand(-180,180),.72,.78,.61,rand(-18,15),rand(-14,13)))
    dale.groups('Moss fringe',fringe,4100)
    logs = defaultdict(list)
    for name,x,y,yaw,s,dip,pitch in [
           ('MossyLog',4.7,-1.99,29,.82,.28,-8),('BrokenPineStump',2.7,1.47,57,.84,.1,5),
           ('MossyLog',9.7,2.78,204,1.09,.19,-4),('MossyLog',18.15,-.83,147,.98,.21,7),
           ('BrokenPineStump',19.48,3.12,175,1.11,.17,-6),('BrokenPineAssembly',22.33,-3.98,156,.91,.08,8),
           ('FallenFirTree',32.63,-5.31,3,.9,.16,7),('BrokenPineStump',34.31,.12,-84,1.32,.08,-2),
           ('MossyLog',39.77,1.86,-156,1.13,.18,7),('BrokenPineAssembly',43,-3.84,38,.78,.15,4),
           ('FallenFirTree',50.47,4.98,-6,1.07,.21,4),('MossyLog',54,-1.25,-7,.97,.23,3),
           ('BrokenPineStump',57.3,2.14,-26,1.4,.09,9),('MossyLog',61.54,.30,173,1.04,.14,-5)]:
        logs[dale.scan(name)].append(dale.transform(x,y,ground(x,y)-dip,yaw,s,s,s,pitch))
    dale.groups('Deadwood',logs,solid=True)
    hanging_ivy()


def hanging_ivy():
    # The damp underside of the first windfall carries a few longer runners
    # just within reach of the walker, with a clear line of sight to the left.
    clear('Low ivy')
    dale.groups('Low ivy',{
        IVY+'06': [dale.transform(6.89,.41,3.78,83,1.72,1.55,-4.09,-2,-1),
                   dale.transform(6.93,.72,3.84,107,1.6,1.4,-3.22,3,-4)],
        IVY+'02': [dale.transform(6.85,.24,3.75,69,1.86,1.45,-4.32,2,2)]},4100)


def floor():
    clear('Cut banks','Roots','Scree','Bracken','Forest bed','Young spruce','Litter','Leaf mould')
    rng = Random(8214)
    rand = rng.uniform
    banks,roots,small,fallen = (defaultdict(list) for _ in range(4))
    def on_slope(batch,path,x,y,yaw,s,depth=.015,stretch=1.,height=1.):
        angle = radians(yaw)
        a,b = .23*cos(angle),.23*sin(angle)
        pitch = degrees(atan((ground(x+a,y+b)-ground(x-a,y-b))/.46))
        roll = degrees(atan((ground(x+b,y-a)-ground(x-b,y+a))/.46))
        batch[path].append(dale.transform(x,y,ground(x,y)-depth,yaw,s*stretch,s,s*height,pitch,roll))

    # Interrupt the edge of the track with moss shelves, avoiding a pair of parallel kerbs.
    for x,y,az,k,h in [
        (1.42,-1.47,153,.32,1.25),(2.55,2.19,-7,.48,.87),(3.83,-2.71,52,.67,1.23),
        (5.64,2.17,13,.56,.84),(7.35,2.87,14,.84,.94),(8.4,-2.06,-18,.78,1.51),
        (9.44,-2.37,61,.9,1.39),(10.55,-2.71,95,.67,.88),(11.71,3.56,153,.52,.86),
        (13.95,.01,33,.43,.92),(16.61,4.55,88,1.14,1.25),(17.8,-1.87,48,.99,1.05),
        (21.4,2.63,42,.86,.82),(24.54,-3.89,165,.89,1.24),(27.12,-4.66,-27,.53,1.15),
        (28.63,1.17,38,1.16,1.46),(30.37,.67,9,1.02,1.26),(32.17,-4.64,13,.69,.97),
        (34,-5.34,132,1.37,1.7),(36.59,-4.74,93,1.28,1.2),(38.4,1.01,36,.67,.78),
        (41.3,2.47,67,.88,1.43),(43.2,-2.79,-12,1.14,.89),(46.4,-1.07,88,.81,.8),
        (48.2,4.54,61,1.03,1.08),(51.2,-.57,78,.72,1.31),(56.4,3.4,51,.92,.86),
        (60,1.64,57,1.26,1.42),(-3.54,2.89,34,.87,1.1),(-6,-1.33,153,1.21,1)]:
        on_slope(banks,dale.scan('IcelandicMossyRocks'),x,y,az,k,.14*k,.92,h)
        on_slope(banks,dale.scan('IcelandicBoulder'),x+.38*k,y+.31*k,az+22,.69*k,.21*k,.94,h)
    for x,y,yaw,k in [(5.74,2.54,15,.86),(9.33,-2.13,23,.74),(16.9,4.34,-17,.89),
                    (21.2,-2.8,-26,.94),(31.83,.66,182,.93),(36.3,-4.12,12,1.05),
                    (43.7,3.62,41,.97),(53.3,-1.3,-11,1.08),(58.1,2.5,-20,.76)]:
        on_slope(banks,dale.scan('MossyEmbankmentB'),x,y,yaw,k,.11)
    for _ in range(135):
        x,y = rand(-14,63),rand(-16,16)
        if edge(x,y)<4.7:continue
        k = rand(.46,1.8)
        on_slope(banks,dale.scan(rng.choice(['IcelandicBoulder','IcelandicMossyRocks'])),x,y,rand(-180,180),k,.17*k,1.,rand(.61,1.33))
    dale.groups('Cut banks',banks,solid=True)

    for i,(x,y,angle,k) in enumerate([
        (1.54,-1.02,35,.87),(2.81,.68,52,.84),(4.42,-1.17,-36,.87),(6.17,.67,82,1.02),
        (7.86,1.28,-29,.89),(9.6,-.44,-35,.76),(10.67,1.88,-23,1.11),(13.05,.34,84,.63),
        (16.47,2.53,124,.94),(18.96,.18,33,.81),(22.61,.75,102,.83),(25.89,-2.82,154,1.01),
        (28.6,-3.27,-34,.79),(30.3,-1.37,45,1.04),(32.2,-2.85,111,.76),(35.1,-2.74,-22,.95),
        (39.71,.04,-11,1.),(42.11,-1.42,68,1.12),(46,2.26,123,.72),(49.24,.86,-45,.96),
        (53.4,2.41,46,1.09),(56.5,-.76,-92,.81)]):
        on_slope(roots,dale.scan('ForestRootsA' if i%2 else 'ForestRootsB'),x,y,angle,k,.087*k)
    import blackwater_materials
    for path,points in roots.items():
        mesh = u.load_asset(path)
        name = mesh.get_name()[3:]
        owner = dale.spawn(u.Actor,name,'Roots')
        comp = u.DaleEditing.plant_group(owner,mesh,points,4000,True,False)
        comp.set_material(0,blackwater_materials.roots(name))

    bracken,bed,sprouts = (defaultdict(list) for _ in range(3))
    # Individual fern fans in front of each camera and sweeps of taller
    # vegetation on the outsides of the bends.
    for x,y,angle,k in [(1.61,-1.14,4,.78),(1.9,1.19,170,.98),(3.34,.71,-54,.72),
                        (4.46,-1.29,-127,.86),(6.54,1.18,164,.83),(8.44,-.94,35,.63),
                        (15.87,.37,13,.72),(16.32,2.81,90,.82),(29.58,-1.36,141,.74),
                        (30.8,-3.4,39,.65),(47.38,2.87,163,.92),(48.42,.41,21,.86)]:
        bracken[P['ferns'][0]].append(dale.transform(x,y,ground(x,y)-.047,angle,k,k,k))
    for cx,cy,r,n in [
        (2.5,-1.94,1.12,12),(3.17,1.5,1.47,14),(5.29,-2.16,1.31,12),(7.14,2.42,1.9,19),
        (8.87,-1.91,1.46,15),(10.72,2.37,1.32,9),(12.69,-.92,1.26,11),(16.45,3.5,1.88,17),
        (17.66,-.32,1.26,10),(20.9,2.61,1.34,9),(23.11,-2.82,2.57,24),(26.36,.28,2.4,21),
        (30.67,-4.31,1.22,11),(32.1,-.52,1.34,13),(35.88,-3.67,2.18,23),(39.44,1.64,2.,18),
        (42.8,-2.14,1.36,14),(45.2,3.62,1.96,17),(49.6,-.42,1.42,12),(55.23,3.71,2.18,19),
        (57.1,-1.94,1.77,17),(59.58,1.86,1.61,14),(-2.54,2.45,1.37,16),(-4.5,-1.66,1.55,12)]:
        for _ in range(n):
            x,y = rand(cx-r,cx+r),rand(cy-r,cy+r)
            if edge(x,y)<.26:continue
            k = rand(.35,.86)
            bracken[rng.choice(P['ferns'])].append(dale.transform(x,y,ground(x,y)-.035,rand(-180,180),k,k,k*rand(.76,1.28)))
    for _ in range(1400):
        x,y = rand(-11,62),rand(-15,15)
        d = edge(x,y)
        if d<.33:continue
        k = rand(.41,1.16)
        if d>1.67 and rng.random()<.27:
            h = rand(.43,2.2)
            sprouts[SEEDLING].append(dale.transform(x,y,ground(x,y)-.071,rand(-180,180),k,k,h))
        else:
            key = rng.choice(P['shrubs']+P['ferns']*2) if d>1.13 else rng.choice(P['ferns'])
            bracken[key].append(dale.transform(x,y,ground(x,y)-.057,rand(-180,180),k,k,k*rand(.76,1.3)))
    dale.groups('Bracken',bracken,3700)
    dale.groups('Young spruce',sprouts,4700)
    for _ in range(6500):
        x = rand(-8,62)
        side = rng.choice([-1,1])
        margin = rand(-.2,2.48) if rng.random()<.7 else rand(.6,7.2)
        y = curve(LINE,x)+side*(curve(WIDTH,x)+margin)
        rim = edge(x,y)
        if rim<-.18:continue
        k = rand(.19,.65)*(.6 if rim<.12 else 1.)
        key = rng.choice(P['herbs'][:2]+P['herbs'][-1:]*4+P['grass'][:3]+P['dry'][:2])
        bed[key].append(dale.transform(x,y,ground(x,y)-.017,rand(-180,180),k,k,k*rand(.5,1.11)))
    dale.groups('Forest bed',bed,2150,False)

    chips = [dale.scan('MossyStonesPack_0'+str(i)) for i in range(4)]
    for _ in range(2770):
        x = rand(-7,61)
        y = curve(LINE,x)+rand(-1.85,1.85)
        d = edge(x,y)
        k = rand(.11,.39)*(.72 if d<-.23 else 1.45)
        on_slope(small,rng.choice(chips),x,y,rand(-180,180),k,.026*k,rand(.73,1.42),rand(.44,1.07))
    for _ in range(402):
        x = rand(-7,61)
        y = curve(LINE,x)+rng.choice([-1,1])*rand(.64,3.62)
        k = rand(.12,.59)
        on_slope(small,dale.scan(rng.choice(['IcelandicMossClusters_06','IcelandicMossClusters_02','HovsBeachRock'])),
                 x,y,rand(-180,180),k,.036*k,1.,rand(.41,.91))
    dale.groups('Scree',small,2300)
    for _ in range(487):
        x = rand(-6,60)
        y = curve(LINE,x)+rand(-2.53,2.53)
        on_slope(fallen,TWIG+rng.choice(['00','01','02']),x,y,rand(-180,180),rand(.46,1.21),.008)
    for _ in range(82):
        x = rand(-6,60)
        y = curve(LINE,x)+rand(-2.69,2.69)
        on_slope(fallen,dale.scan('Branch_02'),x,y,rand(-180,180),rand(.24,.86),.011)
    for spot in (1.73,2.74,4.2,5.97,8.54,10.2,12.66,16.74,18.51,20.42,24.71,
                 27.81,30.36,32.11,35.88,39.23,42.34,47.6,49.13,53.43,56.48):
        shoulder = rand(-.78,.78)
        for _ in range(rng.randint(13,48)):
            x = rng.gauss(spot,.52)
            y = curve(LINE,x)+rng.gauss(shoulder,.41)
            on_slope(fallen,'/Game/Dale/Wildlife/SM_BirchLeaf',x,y,rand(-180,180),
                     rand(.48,1.09),-.008,rand(.73,1.3))
    dale.groups('Litter',fallen,1950,False)
    leaves = u.load_asset('/Game/Footing/M_DriftFall')
    for i,x in enumerate([.9,1.6,2.3,4.6,6.2,6.48,8.9,10.6,12.31,14.81,16.62,19.23,21.7,24.61,
                          26.23,28.95,29.41,31.67,34.04,36.11,38.47,40.12,42.72,45.56,46.82,49.16,52,54,57]):
        y = curve(LINE,x)+rand(-.77,.77)
        mark = dale.spawn(u.DecalActor,'Leaves %02d'%i,'Leaf mould',dale.xyz(x,y,ground(x,y)),-90,rand(-180,180))
        comp = mark.get_component_by_class(u.DecalComponent)
        comp.set_decal_material(leaves)
        comp.set_editor_properties(dict(decal_size=u.Vector(8.,rand(22,56),rand(27,69)),fade_screen_size=.015))
