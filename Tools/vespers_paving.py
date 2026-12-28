"""Vespers floor, forecourt and worn tracks. Heights relative to the sill in cm."""
from math import atan2, cos, hypot, pi, sin
from random import Random

from chapel_blender import Section
from vespers_site import LANE, RETURN, grade


def stone(part, rng, bounds, z, finish, depth=11, wear=1, angle=0, slope=(0, 0)):
    x0, x1, y0, y1 = bounds
    x, y = (x0+x1)/2, (y0+y1)/2
    a, b = (x1-x0)/2, (y1-y0)/2
    scale = min(1., min(a,b)/12) * wear
    c, d, e, f = [rng.uniform(.58, 3.65)*scale for i in range(4)]
    # Each paver has a knocked-off corner, a chipped lip and a sloping arris.
    corners = [(-a,-b+c), (-a+c,-b), (a-d,-b), (a,-b+d),
               (a,b-e), (a-e,b), (-a+f,b), (-a,b-f)]
    edge = rng.choice((1,3,5,7))
    u,v = corners[edge]
    du,dv = corners[(edge+1)%8]
    chip = min(.14, 3*scale/hypot(u-du,v-dv))
    corners[edge+1:edge+1] = [((u*(1-t)+du*t)*r, (v*(1-t)+dv*t)*r)
                               for t,r in ((.5-chip,1), (.5,.92), (.5+chip,1))]
    rings = []
    for dz, bevel in ((-depth,0), (-1.1*scale,0), (0,.86*scale)):
        ring = []
        for u,v in corners:
            uu, vv = u*(1-bevel/a), v*(1-bevel/b)
            dx = uu*cos(angle) - vv*sin(angle)
            dy = uu*sin(angle) + vv*cos(angle)
            ring.append((x+dx,y+dy,z+dz+dx*slope[0]+dy*slope[1]))
        rings.append(ring)
    part.solid(rings, finish, rng.uniform(.64,1))


def star(part, x, z):
    # Square bed with an eight-point star. Narrow stone joints reveal the
    # mortar below. Its four long rays align with the door and side walls.
    def tessera(points, finish, height=0):
        cx = sum(u for u,v in points)/len(points)
        cy = sum(v for u,v in points)/len(points)
        part.solid([[(x+cx+(u-cx)*k, cy+(v-cy)*k, z+top) for u,v in points]
                    for top,k in ((-6,.995),(-.55,.995),(height,.96))], finish, .94)

    for i in range(8):
        a = i*pi/4
        def polar(t, r):
            return r*cos(t), r*sin(t)
        def rim(t):
            return polar(t, 66/max(abs(cos(t)),abs(sin(t))))
        left = polar(a-pi/8,18)
        right = polar(a+pi/8,18)
        tip = polar(a,55 if i%2 == 0 else 48)
        tessera([left, tip, right], 'Dressed' if i%2 == 0 else 'Fellstone')
        tessera([left, rim(a-pi/8), rim(a), tip], 'Shale')
        tessera([tip, rim(a), rim(a+pi/8), right], 'Shale')
    tessera([(18*cos(i*pi/4+pi/8),18*sin(i*pi/4+pi/8)) for i in range(8)], 'Brass', .12)


def floor(part, rng):
    for start,end,z in ((53,920,0), (920,1215,16)):
        part.box(start,end,-360,360,-118,z-3.2,'Lime')
        for sign in (-1,1):
            for band,(a,b) in enumerate(((66,82),(82,138),(138,198),(198,247),
                                          (247,303),(303,360))):
                # A dark edging course separates the aisle from the pews.
                span = 55 if band==0 else 76
                bays = max(2, round((end-start)/span))
                x = start
                for j in range(1,bays+1):
                    stop = end if j==bays else start + (end-start)*(j+rng.uniform(-.2,.2))/bays
                    y0,y1 = sorted((a*sign,b*sign))
                    mat = 'Shale' if band==0 else rng.choice(('Fellstone','Dressed','Fellstone'))
                    sink = rng.uniform(-.38,.3)
                    if band>=4 and (x<220 or stop>1050 or rng.random()<.12):
                        mat = rng.choice(('Greenstone','Greenstone','Fellstone'))
                        sink -= rng.uniform(.5,2.9)
                    stone(part,rng,(x+.32,stop-.32,y0+.3,y1-.3),z+sink,mat)
                    x = stop

    # The large inlaid star falls in the gap between the second and third pews.
    star(part,541,0)
    for z, cuts in ((0,(66,138,219,273,341,422,475)),
                    (0,(607,672,746,801,864,920)), (16,(920,994,1060,1138,1215))):
        for n,(x1,x2) in enumerate(zip(cuts,cuts[1:])):
            seam = rng.uniform(-18,18)
            joints = [-66,seam,66] if n%3 else [-66,66]
            for a,b in zip(joints,joints[1:]):
                stone(part,rng,(x1+.29,x2-.29,a+.3,b-.3),z+rng.uniform(-.27,.14),
                      'Dressed' if n%3==0 else 'Fellstone',wear=.68)


def stair(part,rng):
    part.box(-41,66,-117.5,117.5,-119,-3,'Lime')
    stone(part,rng,(-42,65.8,-117.5,117.5),0,'Dressed',wear=.74)
    # Six rises, with the top landing doubling as the threshold. Continuous
    # backing prevents holes at the risers where stones have fallen away.
    rise = -grade(-2.25,0)*100/6
    for i, joints in enumerate(((-122,-54,42,122), (-129,-77,13,69,129),
                                (-137,-38,40,137), (-143,-81,-9,63,143),
                                (-151,-105,-39,53,151)),1):
        x = -42-i*36.6
        z = -i*rise
        part.box(x+1,x+38,joints[0]+2,joints[-1]-2,-128,z-2.8,'Lime')
        for a,b in zip(joints,joints[1:]):
            crumbled = (i==5 and a < -106) or (i==4 and b>140)
            finish = 'Greenstone' if crumbled else ('Fellstone' if i==3 else 'Dressed')
            stone(part,rng,(x,x+36.6,a+.24,b-.24),z-(2.3 if crumbled else 0),
                  finish,depth=rise+3,wear=1.9 if crumbled else .83)


def track(part, rng, route, start, courses):
    """Survey chainage in centimetres. Each course gives length and half-width."""
    points = [(100*x,100*y) for x,y in route]
    def centre(s):
        for (x,y),(u,v) in zip(points,points[1:]):
            length = hypot(u-x,v-y)
            if s<=length:
                return x+(u-x)*s/length, y+(v-y)*s/length
            s -= length
        return points[-1]

    for length, width in courses:
        if width:
            mid = start+length*.5
            x,y = centre(mid)
            x0,y0 = centre(mid-44)
            x1,y1 = centre(mid+44)
            angle = atan2(y1-y0,x1-x0)
            if width>=65:
                joints = [-width, rng.uniform(-.45,.45)*width, width]
                if width>99:
                    joints = [-width,-40+rng.uniform(-13,9),32+rng.uniform(-9,24),width]
            else:
                joints = [-width,width]
            for left,right in zip(joints,joints[1:]):
                offset = (left+right)/2
                if width<37:
                    offset += rng.uniform(-33,33)
                u,v = x-offset*sin(angle), y+offset*cos(angle)
                a,b = length*rng.uniform(.39,.48), (right-left)*rng.uniform(.42,.48)
                sx,sy = u/100,v/100
                # Each stone is planar, tilted to the local turf rather than
                # bent over individual terrain triangles.
                dx = (grade(sx+.2,sy)-grade(sx-.2,sy))/.4
                dy = (grade(sx,sy+.2)-grade(sx,sy-.2))/.4
                z = grade(sx,sy)*100+rng.uniform(.85,3.55)
                finish = 'Greenstone' if abs(offset)>60 or width<24 else rng.choice(
                    ('Fellstone','Fellstone','Shale','Dressed'))
                twist = .11 if width>=65 else .28
                stone(part,rng,(u-a,u+a,v-b,v+b),z,finish,depth=14,wear=1.75,
                      angle=angle+rng.uniform(-twist,twist),slope=(dx,dy))
        start += length


def build():
    part = Section('VespersPaving')
    rng = Random(2416)
    floor(part,rng)
    stair(part,rng)
    track(part,rng,list(reversed(LANE)),14,[
        (54,139),(48,107),(57,113),(39,82),(44,74),(47,60),(34,76),
        (36,71),(47,54),(31,38),(15,0),(55,76),(40,62),(42,48),
        (34,52),(26,34),(14,0),(49,55),(42,61),(32,32),(43,40),
        (33,0),(35,47),(42,38),(27,28),(14,17),(57,0),(30,32),
        (27,19),(28,27),(38,0),(19,18),(16,11),(62,0),(13,10),(18,14)])
    track(part,rng,RETURN,114,[
        (45,59),(39,43),(28,34),(23,0),(52,41),(35,35),(29,20),
        (28,0),(32,39),(34,31),(25,22),(14,10),(54,0),(23,25),
        (16,11),(18,18),(41,0),(23,19),(19,12)])
    return part
