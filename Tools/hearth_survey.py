"""Hearth Vale survey in metres. The castle threshold is at station 470."""
from math import sin, cos, hypot, exp, sqrt, radians
from pathlib import Path
from struct import Struct, pack
from topography import curve, smooth, axis_samples

LANE=[(-75,-22),(-20,-10),(0,0),(12,4),(33,-5),(49,-6),(68,4),(85,1),
      (121,-19),(165,15),(218,-24),(268,23),(317,-27),(363,18),(402,-15),
      (438,10),(462,0),(480,0)]
PROFILE=[(-100,17),(-20,11),(0,8),(20,2.8),(36,.3),(55,0),(84,2),
         (115,1),(156,6),(200,15),(255,36),(312,63),(364,84),
         (401,104),(445,123),(468,129),(575,129),(790,12)]
# Centre, orientation, terrain pad scale and foundation level.
PLOTS=[(16,-8,164,.93,4.1),(31,10,-18,1.06,1.4),(44,-18,196,.86,.9),
       (48,6,8,.77,.4),(58,18,-60,1.19,1.6),(62,-10,156,1.04,.9),
       (75,-20,210,1.18,2.4),(78,15,17,.94,2.2),(91,8,-27,.75,2.6),
       (98,-21,148,.86,2.5),(40,26,68,.88,2.8),(28,-27,128,.78,3.1)]

# Footprint and height in plot order. Keep the survey pads unchanged. The
# Cottage lintel starts at 221 cm, 195 cm above the top step. Even the
# narrowest plots need 2 m of headroom for the knight's 180 cm capsule.
CROFT_SCALES=[(.93,1.04),(1.06,1.06),(.93,1.03),(.95,1.035),
              (1.19,1.16),(1.04,1.12),(1.18,1.09),(.96,1.045),
              (.92,1.03),(.93,1.03),(.94,1.05),(.91,1.03)]

def window_lights():
    for i,(x,y,yaw,_,z) in enumerate(PLOTS):
        k,h=CROFT_SCALES[i]
        a,b=cos(radians(yaw)),sin(radians(yaw))
        if i not in (2,5,6,10):
            yield 'Window wash',(x-5.59*k*a,y-5.59*k*b,z+1.62*h)
        if i in (0,1,3,4,7):
            # Only the window towards the chimney is lit on the +Y wall.
            along,side=(1.81,4.75) if i==4 else (-.45,-4.75)
            yield 'Candle spill %02d'%(i+1),(x+k*(a*along-b*side),y+k*(b*along+a*side),z+1.71*h)

def lane(x):
    return curve(LANE,x)

def offset(x,y):
    return abs(y-lane(x))/hypot(1,lane(x+.5)-lane(x-.5))

def ground(x,y):
    d=offset(x,y)
    summit=max(0,abs(y)-52,470-x,x-571)
    width=abs(y+8*sin(x*.04))
    ridge=curve(PROFILE,x)
    drop=smooth(145,450,x)*smooth(34,210,width)*130
    field=(3*sin(.074*x+.021*y)+5*cos(.06*y-.015*x)+1.3*sin(.15*y+.062*x))
    hills=16+field+14*sin(x*.019-y*.027)+11*cos(.03*x+.012*y)
    hills+=49*smooth(150,420,abs(y))+42*smooth(50,300,-x)
    z=max(ridge-drop,hills-32) if x>170 else ridge
    z+=(hills-z)*smooth(24,142,abs(y))* (1-smooth(120,320,x))
    z+=(hills-z)*smooth(116,240,width)*smooth(120,320,x)
    z+=smooth(2,28,d)*(.44*field+smooth(150,420,x)*(6*sin(y*.16+x*.12)+3*cos(.3*y-.16*x)))
    z+=smooth(1,6,d)*(.15*sin(.9*y+.33*x)+.09*cos(x*1.48-y*.34))
    z+=.019*sin(3*x+.43*y)*cos(2*y)+.075*smooth(1,2,d)
    if x<110 and abs(y)<40:
        for a,b,_,scale,h in PLOTS:
            edge=hypot(x-a,y-b)-5.9*scale
            if edge<3:
                z+=(h-z)*(1-smooth(0,3,edge)) * smooth(1.6,3.8,d)
    return 129+(z-129)*smooth(0,16,summit)

def terrain_axes():
    xs=axis_samples([(-540,0),(-30,5),(-6,.9),(105,.27),(471,.64),(600,1.6),(1000,5)])
    ys=axis_samples([(-640,0),(-115,5),(-39,1.5),(39,.27),(115,1.5),(640,5)])
    return xs,ys

def write():
    xs,ys=terrain_axes()
    target=Path(__file__).resolve().parents[1]/'Saved/Work/SM_HearthVale.grid'
    target.parent.mkdir(exist_ok=True,parents=True)
    vertex=Struct('<9f')
    with target.open('wb') as f:
        f.write(pack('<ii',len(xs),len(ys)))
        for x in xs:
            for y in ys:
                d=offset(x,y)
                width=1.66-.39*smooth(85,184,x)+.14*sin(x*.41)+.09*cos(4*y+2*x)
                path=(1-smooth(width-.32,width+.21,d))*smooth(-58,-25,x)*(1-smooth(471,477,x))
                path*=.67+.33*smooth(.05,.48,d)
                moss=.32+.18*sin(.47*x+y)+.12*cos(.8*y-x*.28)
                tone=.48+.18*sin(.32*x-y*.21)+.16*cos(.71*y+x*.56)+.12*sin(2*y-1.2*x)
                f.write(vertex.pack(100*x,100*y,100*ground(x,y),x/2.45,y/2.45,path,moss,tone,1))
    print(len(xs),len(ys),max(abs(ground(x+.5,lane(x+.5))-ground(x,lane(x)))*2 for x in range(470)))

if __name__=='__main__':
    write()
