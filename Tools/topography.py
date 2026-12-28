"""Survey coordinates in metres. X follows the valley, Y crosses the fields."""
from math import sin, cos, exp, sqrt, hypot, floor
from bisect import bisect_right
from pathlib import Path
from struct import Struct, pack

# Control points for the beck and the two pasture boundaries.
BECK = [(-550, 27),(-165, 33),(-73, 19),(-39, 8),(-26, 7),(-9, 11),
        (2, 7.6),(7, 7.3),(12, 9.15),(16, 9.6),(23, 7.6),(30, 8.8),
        (43, 15),(59, 14),(77, 20),(91, 34),(127, 29),(165, 56),(260, 60),(530, 93)]
WALL = [(-49,-28),(-34,-19),(-13,-4.5),(-5,-2.1),(0,-1.56),(6,-1.3),(14,-0.37),
        (21,-1.4),(32,-5.2),(44,-5.5),(57,1.9),(67,2.1),(77,-4.9),
        (91,-8.7),(118,-4.3),(140,-12),(169,-29),(198,-33)]
CROSS = [(-120,138),(-83,125),(-47,109),(-31,110),(-16,115),(1,118),(16,115),(29,110)]
BANK = [(0, -0.30),(.42,-.26),(.75,-.17),(1,0),(1.13,.105),(1.32,.21),
        (1.56,.29),(1.92,.39),(2.6,.48),(3.5,.54)]

def curve(points, x):
    i = max(0, min(len(points)-2, bisect_right(points, (x, 1e9))-1))
    a,b,c,d = points[max(i-1,0)],points[i],points[i+1],points[min(i+2,len(points)-1)]
    span = c[0]-b[0]
    t = max(0,min(1,(x-b[0])/span))
    m = (c[1]-a[1])/(c[0]-a[0])
    n = (d[1]-b[1])/(d[0]-b[0])
    return b[1]+(c[1]-b[1])*t*t*(3-2*t) + span*t*(1-t)*(m*(1-t)-n*t)

def smooth(a,b,x):
    t = max(0,min(1,(x-a)/(b-a)))
    return t*t*(3-2*t)

def stream(x): return curve(BECK,x)
def wall(x): return curve(WALL,x)
def level(x): return -.009*x-.017*sin(x*.4)
def width(x): return 1.68+.24*cos(x*.51)+.22*sin(x*.83)+.083*sin(x*2.7)

# Broad shoulders, saddle and stepped far skyline. Centre, radii, relief and skew.
FELLS = [
    (38,-24,29,15,4.2,-.28), (69,-41,38,22,6.7,-.3), (31,42,20,19,2.6,.29),
    (110,80,51,33,12,.08), (104,-99,83,53,24,.28),
    (190,-108,66,55,33,-.5), (232,-63,50,53,31,.56),
    (281,-21,71,44,24,-.36), (300,101,67,65,43,-.46),
    (201,138,49,68,51,-.28), (181,144,27,32,12,.28),
    (113,212,100,72,52,.49), (236,246,68,99,42,.15),
    (341,-173,106,95,71,-.42), (380,16,70,98,32,.39),
    (-53,-67,49,36,17,.32), (-147,-122,88,71,65,-.5),
    (-170,33,86,89,32,.44), (-80,147,64,59,46,.21),
    (50,-254,134,94,71,.26), (-8,282,111,88,61,.14)
]

def pasture(x,y):
    return .48+.22*sin(x*.19+y*.08)+.32*sin(.102*x-.137*y)+.16*cos(y*.21+x*.11)

def surface(x,y,axis=None):
    if axis is None: axis=stream(x)
    cross = abs(y-axis)
    ratio = cross/width(x)
    water = level(x)
    shell = .026*sin(3.6*x+3.72*y)*cos(2.96*y)+.016*cos(6.08*y-x*2.03)+.016*sin(4.03*x)
    shore = curve(BANK,ratio) + shell + .06*sin(1.5*y+x*.76)*smooth(.8,1.48,ratio)
    blend = smooth(2.5,7.0,cross)
    if blend==0: return water+shore
    relief = 0
    for px,py,rx,ry,h,k in FELLS:
        a = (x-px)/rx
        if abs(a)>2.7: continue
        b = (y-py)/ry+a*k
        if abs(b)<2.7: relief += h*exp(-(a*a+b*b))
    # Fine bedding breaks along the contour, stronger on the distant escarpments.
    weather = sin(x*.21+.13*y)+cos(y*.375-.07*x)+.53*sin(x*.67+y*.33)+.26*sin(y*1.2-x*.59)
    ridge = .48*weather+1.1*sin(x*.117-y*.18)+.52*cos(y*.48-x*.23)
    rough = smooth(4,26,relief)
    base = pasture(x,y) + .043*weather + shell*.42
    valley = smooth(2, 29+smooth(76,199,abs(x))*75, cross)
    heights = (relief+rough*ridge)*valley*(1-.30*smooth(50,170,hypot(x,y)))
    return water+shore*(1-blend)+blend*(base+heights)

def weights(x,y,z,d):
    coarse = sin(.42*x+.17*y)+.63*cos(y*.62-.16*x)+.5*sin(.87*x+.91*y)
    shingle = 1-smooth(1.2,1.67,d+.07*coarse)
    straw = smooth(2.75,14,z+1.25*coarse+1.75*sin(x*.17-y*.117))
    dry = .5+.17*sin(x*.24-.11*y)+.18*cos(.32*y+.21*x)+.094*coarse
    scree = smooth(12,36,z)*smooth(-.32,1.7,coarse+sin(x*.21-y*.1))
    return max(shingle,scree), straw, max(0,min(1,dry)), 1.0

def axis_samples(bands):
    values=[bands[0][0]]
    for stop,step in bands[1:]:
        start=values[-1]
        n=round((stop-start)/step)
        values.extend(start+(stop-start)*i/n for i in range(1,n+1))
    return values

def land_axes():
    xs=axis_samples([(-490,0),(-82,3),(-18,1.45),(50,.235),(105,.74),(330,1.55),(510,4)])
    ys=axis_samples([(-490,0),(-115,3.5),(-27,1.55),(-6,.52),(6,.138),(26,.51),(122,1.55),(510,3.5)])
    return xs,ys


def write_grid(directory, water):
    if water:
        xs=axis_samples([(-299,0),(-40,1),(90,.23),(420,1)])
        ys=[-3.25,-1.65,0,1.65,3.25]
    else:
        xs,ys=land_axes()
    name='SM_Beck' if water else 'SM_Dale'
    entry=Struct('<9f')
    with (directory/(name+'.grid')).open('wb') as f:
        f.write(pack('<ii',len(xs),len(ys)))
        for x in xs:
            cx=stream(x)
            for v in ys:
                y = v+cx
                if water:
                    z=level(x)
                    uv=(x,v)
                    mask=(1,1,1,1)
                else:
                    z=surface(x,y,cx)
                    uv=(x/2.45,y/2.45)
                    mask=weights(x,y,z,abs(v)/width(x))
                f.write(entry.pack(100*x,100*y,100*z,*uv,*mask))
    print(name,len(xs),len(ys),f'{2*(len(xs)-1)*(len(ys)-1):,} tris')

if __name__=='__main__':
    path=Path(__file__).resolve().parents[1]/'Saved/Work'
    path.mkdir(exist_ok=True,parents=True)
    write_grid(path, False)
    write_grid(path, True)
