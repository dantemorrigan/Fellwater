"""Fellwater's exposed ridgelines, sheltered woods and outlying pasture bands."""
from bisect import bisect_right
from collections import Counter, defaultdict
from functools import lru_cache
from math import atan, cos, degrees, hypot, radians, sin
import csv
import random
import unreal as u
import dale
from topography import land_axes, surface, stream, wall, width, smooth

X,V=land_axes()
C=[stream(x) for x in X]
OAK='/Game/Dale/Broadleaf/tree_small_02_1k'
ROCKS=list(map(dale.scan,['IcelandicBoulder','IcelandicMossyRocks','HovsBeachRock']))
FOLDERS=('Highland woods','Hill pasture','Fell outcrops','Mountain scrub','Heather and rushes')
SUMMIT=(82,-66,1.68,68,-8)


def interval(axis,d):
    i=min(len(axis)-2,max(0,bisect_right(axis,d)-1))
    return i,(d-axis[i])/(axis[i+1]-axis[i])


def centre(x):
    i,a=interval(X,x)
    return C[i]+a*(C[i+1]-C[i])


@lru_cache(maxsize=120000)
def height(i,j):
    return surface(X[i],V[j]+C[i],C[i])


def grade(x,y):
    # Intersect the same diagonal and skewed grid as UDaleEditing::ImportGrid.
    i,a=interval(X,x)
    v=y-C[i]-a*(C[i+1]-C[i])
    j,b=interval(V,v)
    z=height(i,j)
    far=height(i+1,j+1)
    if a>b:
        mid=height(i+1,j)
        dx,dy=mid-z,far-mid
    else:
        mid=height(i,j+1)
        dx,dy=far-mid,mid-z
    slope_y=dy/(V[j+1]-V[j])
    slope_x=(dx-slope_y*(C[i+1]-C[i]))/(X[i+1]-X[i])
    return z+a*dx+b*dy,slope_x,slope_y


def view(name):
    x,y,h,yaw,pitch={
        'Summit':SUMMIT,'Reverse':(5,1,1.69,172,-3),
        'Ledge':(82,-66,1.68,68,-8),'Brow':(-49,-52,1.68,36,-11),
        'Topside':(120,-69,1.68,92,-9),'Crossing':(-89,123,1.68,-37,-12),
        'North':(-42,61,2.,62,4),'South':(-29,-33,2.,-98,7),
        'Wood':(-163,-87,1.72,28,-8),'Above':(-190,-35,150,10,-33),
        'Crags':(164,51,1.72,72,9),'West':(-235,52,8,174,-5),
        'Hollow':(-102,-35,1.71,177,7),'East':(295,27,1.7,37,4)
    }[name]
    dale.actors.set_selected_level_actors([])
    dale.levels.editor_set_game_view(True)
    dale.editor.set_level_viewport_camera_info(dale.xyz(x,y,grade(x,y)[0]+h),dale.Rot(0,pitch,yaw))


# Axes in metres. The pines follow the windward side of each fold, with a few
# isolated trees above the sheltered hollows. Keep light between the stands.
GROVES=[
    # Behind the two trees at the beck
    (-117,124,28,11,32,22),(-77,138,21,15,-32,23),(-48,159,30,8,51,19),
    (-17,179,19,14,62,20),(11,192,21,10,14,18),(53,181,25,13,-31,19),
    (78,210,39,14,74,30),(111,182,25,16,-26,31),(162,171,16,12,3,15),
    # Western divide and the glen behind the start
    (-41,8,11,6,48,9),(-83,2,23,8,11,15),(-96,-26,26,12,23,24),
    (-129,-41,15,6,10,12),(-145,-98,38,17,17,25),(-71,-92,32,14,-54,29),
    (-121,73,26,14,31,31),(-161,114,25,13,-37,18),(-202,-32,40,15,31,51),
    # Stone terraces above the long wall
    (68,-94,18,9,20,13),(110,-82,16,9,-41,12),(153,-94,27,13,14,20),
    (142,-136,46,16,51,32),(232,-119,27,10,36,14),(261,-45,21,8,-52,15),
    (43,-139,23,11,76,18),(14,-84,23,7,12,17),(-17,-65,14,9,-22,13),
    # Eastern gorge and upper reaches of the stream
    (145,19,21,9,-7,16),(176,33,15,5,11,12),(211,81,22,11,21,15),
    (187,139,18,8,21,11),(242,167,38,11,39,29),(253,29,45,11,-3,40),
    (311,91,33,14,62,30),(339,11,43,17,26,33),(417,116,48,19,-56,36),
    (53,255,62,23,-16,39),(-129,222,53,31,-35,44),(-114,-209,68,24,-11,54)]
# Edge of each exposed seam. Strike, length and breadth vary independently.
SEAMS=[
    (-131,158,61,16,27,9),(-102,132,43,12,-18,7),(-82,145,40,12,21,8),
    (-35,157,48,12,15,7),(-12,187,54,11,5,8),(23,173,55,18,16,10),
    (74,181,43,14,-7,7),(106,210,61,10,37,13),(130,215,44,17,16,11),
    (200,137,69,21,58,14),(165,160,38,14,-41,9),(217,94,49,9,-59,9),
    (47,-165,73,14,-28,10),(15,-223,59,17,-36,11),(-27,-198,47,16,15,9),
    (77,-135,39,9,6,8),(103,-95,39,8,-21,7),(164,-102,45,11,1,11),
    (-128,-118,54,18,14,12),(-145,-92,66,14,26,8),(-81,-93,47,15,36,9),
    (-48,-51,44,7,28,4),(-183,-45,62,16,-35,8),(-169,63,61,18,41,11),
    (-126,48,59,15,-8,6),(-102,99,33,13,33,5),(275,110,65,22,-26,14),
    (314,68,58,14,17,8),(290,222,61,17,48,9),(391,-69,93,17,-25,12),
    (376,-132,87,22,-39,12),(351,-186,88,31,14,13),(446,11,57,18,42,8)]


def open_ground(x,y,margin=0):
    v=y-centre(x)
    if not (-489<x<509 and -489<v<509): return False
    if abs(v)<width(x)+.55+margin: return False
    if -48<x<197 and abs(y-wall(x))<.62+margin: return False
    if hypot(x-97,y+74)<2.+margin: return False
    return True


def build():
    dale.require_level()
    rng=random.Random(38377)
    rand,choose=rng.uniform,rng.choice
    p=dale.plant_paths()
    spruce,fir=p['trees']
    woods,pasture,stone,scrub,herbs=[defaultdict(list) for _ in FOLDERS]
    planted=set()
    def tree(x,y,h,pine):
        if not open_ground(x,y,1.1):return
        cell=int(x//2.6),int(y//2.6)
        if cell in planted:return
        z,gx,gy=grade(x,y)
        if hypot(gx,gy)>.87:return
        planted.add(cell)
        key=choose([spruce,spruce,fir]) if pine else OAK
        k=h/{OAK:4.53,spruce:10.52,fir:16.72}[key]
        w=k*rand(.88,1.24)
        woods[key].append(dale.transform(x,y,z-.035*h,rand(0,360),w,w,k,rand(-3,3),rand(-4,4)))

    def outcrop(x,y,span,yaw):
        if not open_ground(x,y,span*.35):return
        idx=choose([0,0,1,2])
        k=span/(2.56,3.02,1.24)[idx]
        z,gx,gy=grade(x,y)
        dip=(.16,.056,.16)[idx]
        stone[ROCKS[idx]].append(dale.transform(x,y,z-span*dip,yaw,k*rand(.8,1.23),k,
                                      k*rand(.61,1.24),rand(-14,14),rand(-14,14)))

    def bush(x,y,k):
        if not open_ground(x,y,.2):return
        z,gx,gy=grade(x,y)
        scrub[choose(p['shrubs'])].append(dale.transform(x,y,z-.11*k,rand(0,360),
                              k*rand(.86,1.29),k,k*rand(.48,.97),rand(-7,7),rand(-6,6)))

    for x,y,length,w,yaw,size in SEAMS:
        a=radians(yaw)
        for m in range(round(length*.34)):
            t=rand(-length*.5,length*.5)
            b=rand(-w*.5,w*.5)
            xx=x+t*cos(a)-b*sin(a)
            yy=y+t*sin(a)+b*cos(a)
            d=rand(.28,1.11)*size
            for _ in range(rng.randint(2,5)):
                outcrop(xx+rand(-.59,.59)*d,yy+rand(-.53,.53)*d,d*rand(.32,1.03),yaw+rand(69,114))
            for _ in range(3):
                bush(xx+rand(-w,w),yy+rand(-w,w),rand(.55,1.33))
    for x,y,rx,ry,yaw,count in GROVES:
        a=radians(yaw)
        mix=rng.random()
        for _ in range(count):
            l,r=rng.gauss(0,.58)*rx,rng.gauss(0,.54)*ry
            xx=x+l*cos(a)-r*sin(a)
            yy=y+l*sin(a)+r*cos(a)
            pine=rng.random()<mix
            h=rand(4.5,12.4) if pine else rand(3.9,8.1)
            tree(xx,yy,h,pine)
            for _ in range(2):
                bush(xx+rand(-4,4),yy+rand(-4,4),rand(.44,1.05))

    # Each cell is in river coordinates. Continuous fields carry meadow, scree
    # and tree cover across the boundaries. Avoid a uniform rank of trees.
    for i in range(100):
        for j in range(100):
            cx,cv=i*10-485,j*10-485
            x=cx+rand(-3.97,3.97)
            y=centre(x)+cv+rand(-3.97,3.97)
            d=hypot(max(-10-x,x-49,0),max(abs(y-2)-13,0))
            z,gx,gy=grade(x,y)
            crag=smooth(3,24,z)+smooth(.14,.61,hypot(gx,gy))
            edge=smooth(429,481,max(abs(cx-10),abs(cv-10)))
            wood=sin(x*.024+y*.031)+cos(y*.051-x*.021)+.63*sin(x*.081+y*.034)+.34*cos(x*.177-y*.121)
            grove=smooth(.52,2.43,wood)+edge*1.25
            if d>38:
                for _ in range(int((grove*1.44+.035)*smooth(38,86,d)+rng.random())):
                    xx,yy=x+rand(-3.4,3.4),y+rand(-3.4,3.4)
                    pine=rng.random()<.28+.25*crag+.20*edge
                    tree(xx,yy,rand(4.2,10.3)*(1+.35*edge+(.22 if pine else 0)),pine)
            if d>23:
                if rng.random()<.32+.29*crag+.42*edge:
                    span=rand(.55,1.98)+rand(.36,2.48)*crag+edge*rand(1,4)
                    strike=rand(-21,41)+45*sin(x*.02+y*.012)
                    outcrop(x,y,span,strike)
                    for _ in range(rng.randrange(3)):
                        outcrop(x+rand(-1,1)*span,y+rand(-1,1)*span,span*rand(.25,.72),strike+rand(-18,18))
                for _ in range(int(rand(.27,2.95)+grove+crag*.62)):
                    bush(x+rand(-3.7,3.7),y+rand(-3.7,3.7),rand(.43,1.12)+.22*crag)
            if d<18:continue
            # Place the low grass and seed heads on the mesh tangent plane.
            for n in range(int(rand(8,17)+crag*2)):
                xx=cx+rand(-4.98,4.98)
                yy=centre(xx)+cv+rand(-4.98,4.98)
                if not open_ground(xx,yy): continue
                z,sx,sy=grade(xx,yy)
                a=rand(-3.14,3.14)
                pitch=degrees(atan(sx*cos(a)+sy*sin(a)))
                roll=degrees(atan(sx*sin(a)-sy*cos(a)))
                if n<3:
                    key=choose(p['dry'][:3] if crag>.54 else p['grass'][:2]+p['herbs'][2:])
                    k=rand(.88,1.83)
                    herbs[key].append(dale.transform(xx,yy,z-.043,degrees(a),k,k,k*.75,pitch*.7,roll*.7))
                else:
                    k=rand(1.64,2.97)
                    pasture[choose(p['meadow'])].append(dale.transform(xx,yy,z-.046,degrees(a),
                                k,k*rand(.87,1.23),rand(.94,2.07),pitch,roll))

    for folder in FOLDERS: dale.clear(folder)
    dale.groups(FOLDERS[0],woods,solid=True)
    dale.groups(FOLDERS[1],pasture,11300,False)
    dale.groups(FOLDERS[2],stone,solid=True)
    dale.groups(FOLDERS[3],scrub,31000,True)
    dale.groups(FOLDERS[4],herbs,10500,False)
    height.cache_clear()
    view('Summit')


def audit():
    """Survey authored world positions, independently of placement or camera culling."""
    dale.require_level()
    cells=defaultdict(Counter)
    species=dale.plant_paths()
    kind={k:'trees' for k in species['trees']+[OAK]}
    kind.update({k:'scrub' for k in species['shrubs']})
    kind.update({k:'rock' for k in ROCKS})
    for obj in dale.actors.get_all_level_actors():
        for group in obj.get_components_by_class(u.InstancedStaticMeshComponent):
            key=group.get_editor_property('static_mesh').get_path_name().split('.')[0]
            layer=kind.get(key,'rock' if 'MossyStonesPack' in key else 'understory')
            for n in range(group.get_instance_count()):
                loc=group.get_instance_transform(n,world_space=True).translation
                x,y=loc.x*.01,loc.y*.01
                i,j=int((x+490)//10),int((y-centre(x)+490)//10)
                if 0<=i<100 and 0<=j<100:
                    cells[i,j][layer]+=1
    totals=Counter()
    empty=[]
    with (dale.ROOT/'Saved/Profiling/FellCoverage.csv').open('w',newline='') as f:
        writer=csv.writer(f)
        columns=['trees','scrub','rock','understory']
        writer.writerow(['x_min_m','cross_stream_min_m',*columns])
        for i in range(100):
            for j in range(100):
                tile=cells[i,j]
                if not tile:empty.append((i*10-490,j*10-490))
                totals.update(tile)
                writer.writerow([i*10-490,j*10-490,*[tile[k] for k in columns]])
    u.log(f'DALE map survey {totals} / empty cells {len(empty)} {empty[:12]}')


def walking_detail():
    """Bind the close grass to the existing terrain, and save a distant profile stop."""
    dale.require_level()
    folder='Upper pasture'
    terrain=next(a for a in dale.actors.get_all_level_actors() if str(a.get_folder_path())=='Terrain')
    a,b=map(u.load_asset,dale.plant_paths()['meadow'])
    dale.clear(folder)
    cover=dale.spawn(u.FellGroundcover,'Hillside grass',folder)
    cover.set_editor_property('terrain',terrain)
    cover.set_editor_property('grass_a',a)
    cover.set_editor_property('grass_b',b)
    x,y,h,yaw,pitch=SUMMIT
    mark=dale.spawn(u.CameraActor,'Summit',folder,dale.xyz(x,y,grade(x,y)[0]+h),pitch,yaw)
    mark.set_editor_property('tags',[u.Name('Summit')])
    cam=mark.get_component_by_class(u.CameraComponent)
    dale.options(cam,field_of_view=78.,constrain_aspect_ratio=False)


def needles():
    """Restore a cool pine green to balance the new warm key light."""
    graph=u.MaterialEditingLibrary
    for path,tone in zip(dale.plant_paths()['trees'],[(.575,1.02,1.34),(.68,1.05,1.24)]):
        mesh=u.load_asset(path)
        for i in range(len(mesh.get_editor_property('static_materials'))):
            mat=mesh.get_material(i)
            if not mat or not mat.get_name().endswith('_leaf'): continue
            graph.set_material_instance_vector_parameter_value(mat,'Leaf Tint',u.LinearColor(*tone,0))
            for key,val in {'Leaf Specular':.66, 'Leaf Roughness':.95, 'Leaf Normal':-.84,
                            'Leaf Saturation':.86,'Leaf SS Saturation':.73,'Leaf Brightness':1.28}.items():
                graph.set_material_instance_scalar_parameter_value(mat,key,val)
            graph.update_material_instance(mat)
            dale.assets.save_loaded_asset(mat,False)


def banks():
    """Lay shingle, reeds and riparian thickets above and below the main walk."""
    rng=random.Random(48319)
    rand,choose=rng.uniform,rng.choice
    p=dale.plant_paths()
    gravel,sedges,trees,boulders=[defaultdict(list) for _ in range(4)]
    shingle=[dale.scan(f'MossyStonesPack_0{i}') for i in range(4)]

    def spurs(x,y,span,yaw):
        z=grade(x,y)[0]
        k=span/2.56
        boulders[ROCKS[0]].append(dale.transform(x,y,z-.14*span,yaw,k,k*rand(.81,1.43),
                                                k*rand(.55,1.02),rand(-17,15),rand(-12,13)))

    # Break the exposed face above the return walk, then follow the cut upstream.
    for x,y,size,angle in [(-29,-27,3.2,29),(-42,-35,6,31),(-55,-38,7.9,15),(-72,-48,5.3,11),
            (-33,-23,1.5,0),(-59,-29,4,-16),(-58,-13,1.9,8),(-81,-31,3.7,-5),
            (18,-58,4.1,32),(-15,41,2.4,12),(24,48,2.2,-33),(66,64,3.4,-14),
            (128,80,4.2,25),(142,97,4.5,-41),(220,67,4.5,-12),(252,50,6.3,-32)]:
        for _ in range(12):
            xx=x+rand(-1.24,1.24)*size
            yy=y+rand(-.62,.62)*size
            spurs(xx,yy,size*rand(.21,1.19),angle+rand(-24,25))
            k=rand(.48,1.1)
            xx+=rand(-4,4)
            yy+=rand(-4,4)
            sedges[choose(p['shrubs'])].append(dale.transform(xx,yy,grade(xx,yy)[0]-.10,
                                              rand(0,360),k,k*1.3,k))

    for i in range(-489,509):
        # Retain the intricate original bank in front of the wall.
        if -15<i<50:continue
        x=i+rng.random()
        extent=width(x)
        for side in [-1,1]:
            reach=rand(.89,1.5)
            for _ in range(rng.randrange(2,9)):
                xx=x+rand(-.6,.6)
                yy=centre(xx)+side*width(xx)*(reach+rand(-.3,.25))
                z=grade(xx,yy)[0]
                idx=rng.randrange(4)
                d=rand(.09,.41)
                k=d/(.22,.29,.24,.157)[idx]
                gravel[shingle[idx]].append(dale.transform(xx,yy,z-.18*d,rand(0,360),k,k,k*.86,
                                                           rand(-18,18),rand(-12,12)))
            bank=extent*rand(1.58,2.34)
            for _ in range(rng.randrange(3,10)):
                xx=x+rand(-.7,.7)
                yy=centre(xx)+side*(bank+rand(-.36,.49))
                z=grade(xx,yy)[0]
                k=rand(.54,1.19)
                key=choose(p['ferns']+p['dry'][:2]+p['grass'][:2]+p['meadow']*3)
                sedges[key].append(dale.transform(xx,yy,z-.033,rand(0,360),k,k,k*rand(.73,1.32)))
            if rng.random()<.21:
                y=centre(x)+(extent+rand(-.35,.91))*side
                spurs(x,y,rand(.38,1.72),rand(-180,180))
        if abs(i+299)<6 or abs(i-420)<6:
            # Rocky spring and swallow hole over the ends of the surface ribbon.
            for _ in range(4): spurs(x,centre(x)+rand(-4,4),rand(1.6,4.6),rand(-34,49))

    for xx,side,length in [(-450,-1,72),(-381,1,28),(-308,-1,47),(-290,1,33),(-267,1,27),
             (-237,-1,14),(-193,-1,48),(-152,1,22),(-115,-1,52),(-76,1,20),(-59,-1,15),
             (106,1,19),(136,-1,16),(164,1,27),(193,-1,19),(236,1,35),(281,-1,43),
             (313,1,28),(351,-1,52),(392,1,38),(427,-1,52),(444,1,52),(477,-1,36)]:
        for n in range(length):
            x=rand(-.5,.5)*length+xx
            y=centre(x)+side*(width(x)+rand(1.54,12.7))
            if not open_ground(x,y,1):continue
            k=rand(.58,1.48)
            if n%4:
                sedges[choose(p['shrubs'])].append(dale.transform(x,y,grade(x,y)[0]-.12,rand(0,360),k,k,k*.77))
            else:
                trees[OAK].append(dale.transform(x,y,grade(x,y)[0]-.21,rand(0,360),k*1.3,k*1.3,k*1.48))
    folder='Outer banks'
    dale.clear(folder)
    dale.groups(folder,gravel,7800,False)
    dale.groups(folder,sedges,12700,False)
    dale.groups(folder,trees,solid=True)
    dale.groups(folder,boulders,solid=True)


def west_face():
    # The inner face of the saddle is hidden from the starting view.
    folder='West fold'
    dale.clear(folder)
    p=dale.plant_paths()
    rng=random.Random(666)
    rand,choose=rng.uniform,rng.choice
    grass,stones,trees,bushes=[defaultdict(list) for _ in range(4)]
    for x,y,h in [(-39,-6,4.2),(-48,-10,6.5),(-52,-8,4.6),(-64,-3,5.8),(-56,.2,3.6),
                  (-88,3,6.1),(-58,-18,5.9),(-30,-13,3.6),(-52,25,5.4),(-58,27,4.1)]:
        k=h/4.53
        trees[OAK].append(dale.transform(x,y,grade(x,y)[0]-.15,rand(0,360),k,k,k))
    for x,y,s in [(-30,-7,2.6),(-34,-9,1.7),(-48,-8,3.7),(-47,-6,2.9),(-50,-3,1.4),
                  (-52,1,2.5),(-43,-13,4.1),(-38,-12,2.7),(-59,-4,3.3),(-68,-4,4.8),
                  (-62,-12,3.9),(-24,-9,1.9),(-54,28,3.3),(-71,33,2.1),(-115,5,4.6)]:
        for n in range(8):
            xx=x+rand(-.72,.72)*s
            yy=y+rand(-.57,.57)*s
            k=rand(.13,.45)*s
            stones[ROCKS[0]].append(dale.transform(xx,yy,grade(xx,yy)[0]-.34*k,rand(54,113),
                                        k,k*1.2,k*rand(.47,.98),rand(-19,12),rand(-7,14)))
        for n in range(11):
            xx,yy=x+rand(-5,5),y+rand(-3,3)
            k=rand(.29,.88)
            bushes[choose(p['shrubs'])].append(dale.transform(xx,yy,grade(xx,yy)[0]-.12*k,
                                                          rand(0,360),k,k,k*.72))
    for _ in range(2640):
        x,y=rand(-78,-26),rand(-22,3)
        if not open_ground(x,y): continue
        z,dx,dy=grade(x,y)
        a=rand(-3.14,3.14)
        key=choose(p['meadow']*4+p['dry'][:1]+p['grass'][:2])
        k=rand(1.09,2.17)
        grass[key].append(dale.transform(x,y,z-.041,degrees(a),k,k,rand(.68,1.57),
                     degrees(atan(dx*cos(a)+dy*sin(a))),degrees(atan(dx*sin(a)-dy*cos(a)))))
    dale.groups(folder,trees,solid=True)
    dale.groups(folder,bushes)
    dale.groups(folder,stones,solid=True)
    dale.groups(folder,grass,10600,False)
    view('Reverse')
