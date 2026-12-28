"""Moonfall planting and exposed rock, with spacing in metres."""
from collections import defaultdict
from math import cos, sin, hypot, radians
from random import Random
import unreal as u
import dale
from moonfall import clear, prop
from moonfall_survey import ground, foundation, verge, curve, BEND, WIDTH, smooth

p=dale.plant_paths()
oak='/Game/Dale/Broadleaf/tree_small_02_1k'

# Individually placed trees that form the two wings of the opening.
# X, Y, height, yaw, crown width, lean towards the path.
TREES=[
    ('The bow',6.9,-4.19,8.66,166,1.08,11),
    ('The fork',9.47,-6.51,6.6,42,.84,-6),
    ('West hedge',13.37,-7.41,6.3,-52,1.03,1),
    ('The high oak',17.8,-9.22,9.25,124,1.12,5),
    ('Leaning oak',13.9,7.79,9.37,-101,1.13,-6),
    ('Low bough',17.71,8.4,6.36,47,1.02,5),
    ('Hollow',22.15,10.6,10.13,103,.96,-8),
    ('East verge',8.2,6.85,6.3,86,.87,-3),
    ('The split trunk',3.6,5.75,7.6,-165,1.05,4),
    ('The turn',1.05,-5.31,7.13,-32,1.05,-5),
    ('The old snag',-3.92,2.1,8.2,65,.89,-2),
    ('Lower crown',-6.5,-6.34,7.22,114,.86,4),
    ('The gate',-9.4,-1.57,6.4,97,1.05,-6),
    ('Hearth tree',24.2,-8.4,6.54,68,1.12,2),
    ('Behind the lancets',30.25,4.96,6.7,-145,.83,-1),
    ('North wood',32.88,-5.72,6.36,-94,1.,3)
]

def woodland():
    clear('Old oaks','Canopy','Undergrowth','Leaf fall')
    rng=Random(2457)
    rand=rng.uniform
    model=u.load_asset(oak)
    leaf=u.load_asset('/Game/Dale/Wildlife/SM_BirchLeaf')
    for i,(name,x,y,h,angle,spread,lean) in enumerate(TREES):
        z=ground(x,y)-.023*h
        tree=prop(name,'Old oaks',model,dale.xyz(x,y,z),angle)
        k=h/4.53
        tree.set_actor_scale3d(u.Vector(k*spread,k*spread,k))
        a=radians(angle)
        tree.set_actor_rotation(u.Rotator(lean*cos(a),-lean*sin(a),angle),False)
        if i in (0,1,4,5,7,9,13):
            fall=dale.spawn(u.FellWildlife,name+' leaves','Leaf fall',dale.xyz(x,y,z+.68*h))
            fall.set_editor_properties(dict(group=u.FellGroup.LEAVES,radius=155.,count=3,seed=3077+i,leaf_mesh=leaf))
    batches=defaultdict(list)
    spruce,fir=p['trees']
    def trunk(x,y,h,kind):
        k=h/{oak:4.53,spruce:9.75,fir:16.72}[kind]
        w=k*rand(.83,1.19)
        batches[kind].append(dale.transform(x,y,ground(x,y)-.032*h,rand(-180,180),w,w,k,rand(-4,4),rand(-4,4)))
    # A staggered outer tree line, with low crowns behind the roof ridge.
    for cx,cy,rx,ry,n,height in [
        (5,-16,16,6,22,11), (5,15.8,14,5,19,10),(-8,-11,5,5,10,9),
        (-13,2,4,9,11,10),(-18,-10,4,10,10,9),(-6,19,8,5,9,11),
        (29,-14,11,5,13,8.5),(28,15,9,5,16,10),(37,1,5,10,12,5.4),
        (9,-26,25,3,23,12),(11,25,22,4,21,11),(38,20,8,6,9,10),
        (42,-15,6,7,8,8),(-18,10,5,8,10,10),(40,-2,3,7,7,4.6)]:
        for i in range(n):
            x,y=rand(cx-rx,cx+rx),rand(cy-ry,cy+ry)
            kind=oak if abs(y)<13 or rng.random()<.68 else rng.choice([spruce,fir])
            trunk(x,y,height*rand(.68,1.14),kind)
    dale.groups('Canopy',batches,solid=True)

    batches=defaultdict(list)
    # Hawthorn against the west gable, a low gap beyond the right jamb.
    for x,y,h,count in [(6.3,-3.32,1.19,3),(8.33,-3.24,1.68,4),(9.72,-3.27,1.04,3),
            (12.12,-4.19,2.6,6),(15.5,-4.87,1.93,4),(19.6,-3.33,1.64,6),
            (20.5,-1.38,1.51,4),(20.84,.32,.83,4),(18.79,.84,.67,2),
            (12.26,5.72,1.62,5),(15.33,6.49,2.16,5),(18.43,6.5,1.65,5),
            (21.88,6.95,1.39,4),(24,6.52,1.96,4),(28.2,4.26,1.42,3),
            (5.38,3.16,1.42,5),(1.66,3.13,1.17,3),(-2,-4,1.43,3),
            (23.2,-5.46,.89,4),(29.4,-3,1.34,5),(31,-1.3,1.58,4)]:
        for i in range(count):
            xx,yy=x+rand(-.91,.91),y+rand(-.63,.63)
            if foundation(xx,yy,.22): continue
            k=h*rand(.61,1.17)/1.76
            batches[rng.choice(p['shrubs'])].append(dale.transform(xx,yy,ground(xx,yy)-.057,
                rand(-180,180),k*rand(.9,1.4),k,k,rand(-8,8),rand(-8,8)))
    for _ in range(510):
        x,y=rand(-19,42),rand(-27,27)
        if -8<x<32 and abs(y)<7.4 or verge(x,y)<.9: continue
        k=rand(.48,1.67)
        batches[rng.choice(p['shrubs'])].append(dale.transform(x,y,ground(x,y)-.07,rand(-180,180),k,k,k))
    dale.groups('Undergrowth',batches,7200)


def stone():
    clear('Granite outcrops','Loose flint','Trail gravel')
    rng=Random(1738)
    rand=rng.uniform
    batches=defaultdict(list)
    rock,flat,slab=[dale.scan(n) for n in ['IcelandicBoulder','HovsBeachRock','IcelandicMossyRocks']]
    def bed(kind,x,y,size,angle,dip=.16,h=.74):
        k=size/{rock:2.56,flat:1.24,slab:3.02}[kind]
        batches[kind].append(dale.transform(x,y,ground(x,y)-size*dip,angle,
            k*rand(.79,1.11),k,k*h,rand(-14,11),rand(-16,19)))
    for x,y,w,az in [(2.46,.34,.69,38),(2.77,-.48,.43,-42),(3.24,1.1,.68,24),
        (3.65,.14,.52,-126),(4.92,.91,.72,98),(5.64,1.76,.47,-35),
        (6.82,-.48,.31,46),(7.63,3.41,.72,46),(8.3,-1.51,.52,64),
        (9.81,.24,.46,12),(11.71,-.55,.39,64),(12.76,1.59,.38,18),
        (14.41,-1.59,.51,124),(16.62,2.15,.37,38),(17.9,5.04,.88,96),
        (20.24,1.31,.51,36),(20.62,4.99,.54,15)]:
        bed(flat,x,y,w,az,.17 if x<4 else .15,.52 if x<4 else .57)
        bed(slab,x+w*.12,y-w*.36,w*.81,az-23,.19,.81)
    dale.groups('Loose flint',batches,4600,True,False)
    batches.clear()
    for x,y,w,az in [(4.2,-2.97,1.6,25),(7.8,-4.66,1.95,101),(10.85,-4.1,1.31,32),
        (12.04,6.06,2.19,71),(17.7,-6,1.51,-169),(24.3,7.2,1.25,-35),
        (29.8,-5.46,2.57,121),(-.44,4.11,1.25,-19),(-3.65,-5.4,2.4,68),
        (33.1,3.8,2.36,61),(32.85,2.84,1.43,102),(10.3,9,3.55,17),
        (-13.8,-6.42,3.3,21),(-11.82,-4,2.8,-12),(-10,-5.9,1.42,83)]:
        bed(rock,x,y,w,az,.24)
        bed(slab,x+w*.52,y-w*.27,w*.89,az+18,.21)
    for cx,cy,w,n in [(35,-10,7,31),(-17,-4,8,29),(0,17,9,22),(14,-17,11,31),
          (26,18,9,24),(-3,-18,8,18),(-16,10,7,19),(32,12,6,14)]:
        for _ in range(n):
            x,y=cx+rand(-w,w),cy+rand(-.5*w,.5*w)
            if abs(y)>7.3 or x<-12 or x>32:
                bed(rng.choice([rock,rock,slab]),x,y,rand(.74,4.55),rand(-180,180),rand(.16,.34))
    dale.groups('Granite outcrops',batches,solid=True)
    batches.clear()
    chips=[dale.scan('MossyStonesPack_0'+str(i)) for i in range(4)]
    for _ in range(2220):
        x=rand(-9.6,20.37)
        y=curve(BEND,x)+rand(-1.12,1.12)*curve(WIDTH,x)
        i=rng.randrange(4)
        size=rand(.016,.081)*(1+.65*smooth(-.21,.04,verge(x,y)))
        k=size/[.22,.29,.24,.157][i]
        batches[chips[i]].append(dale.transform(x,y,ground(x,y)-.01,rand(-180,180),
                              k*rand(.5,1.23),k,k*rand(.39,.81),rand(-24,19),rand(-13,12)))
    dale.groups('Trail gravel',batches,2500,True,False)

def grass():
    clear('Hair grass','Ferns and sedges')
    rng=Random(6894)
    rand=rng.uniform
    bushes=defaultdict(list)
    turf=defaultdict(list)
    for _ in range(28000):
        x,y=rand(-16,37),rand(-17,17)
        if foundation(x,y,.13): continue
        d=verge(x,y)
        if d<rand(-.11,.23): continue
        close=1-smooth(3,13,d)
        if rng.random()>.17+.58*close+.13*sin(x*.61+y*1.9): continue
        height=(.74+.22*cos(.61*x+1.9*y)+.17*sin(x*3.47-2.1*y))*(.59+.5*smooth(.05,1.6,d))
        k=rand(.66,1.16)
        patch=p['meadow'][rng.random()>.74]
        turf[patch].append(dale.transform(x,y,ground(x,y)-.026,rand(-180,180),k,k,height*rand(.61,1.07)))
    dale.groups('Hair grass',turf,4500,False)
    for cx,cy,r,n in [(3.4,.94,.81,9),(4.9,-1.64,.84,9),(7.3,-1.11,1.3,14),(8.22,3.3,1,9),
        (11.6,4.52,1.4,21),(13,-.79,1.6,28),(16,1.16,1.16,12),(18,.23,1.3,22),
        (20,-1.46,1.28,24),(21.38,4.97,.7,18),(23,4.8,1.5,16),(29.22,-1,2.6,42),
        (29,2.41,1.92,20),(26.59,-6.35,2.3,51),(23.26,-4,2.4,46),
        (-1,1.66,2,35),(-4,-4,1.9,33),(-5,.18,2.35,43),(8,-4.5,2.1,44),(11,6.5,2.4,42)]:
        for _ in range(n):
            x,y=cx+rand(-r,r),cy+rand(-r,r)
            if foundation(x,y,.19) or verge(x,y)<.16: continue
            key=rng.choice(p['ferns']*2+p['grass']+p['herbs'][:2]+p['dry'][:2])
            k=rand(.26,.79)
            bushes[key].append(dale.transform(x,y,ground(x,y)-.021,rand(-180,180),k,k,k*rand(.62,1.25)))
    for _ in range(660):
        x=rand(-9.4,20.38)
        y=curve(BEND,x)+rng.choice([-1,1])*(curve(WIDTH,x)+rand(-.06,.69))
        if foundation(x,y,.22): continue
        kind=rng.choice(p['grass']+p['herbs'][:2]+p['dry'][:2])
        k=rand(.15,.41)
        bushes[kind].append(dale.transform(x,y,ground(x,y)-.012,rand(-180,180),k,k,k*rand(.47,.92)))
    dale.groups('Ferns and sedges',bushes,3800,True)

