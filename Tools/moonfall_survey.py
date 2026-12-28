"""Moonfall in metres, X uphill, Y right from the trailhead."""
from math import sin, cos, hypot, exp
from pathlib import Path
from struct import Struct, pack
from topography import curve, smooth, axis_samples

# Survey centreline, half width, and trail altitude. The lip of the last
# sandstone step is 5 cm above the grass at the arch.
BEND = [(-26,-8),(-13,-6),(-5,-3),(-1,-1.58),(2.55,-1.04),(4,-.62),
        (5.3,.08),(7.7,1.46),(9.7,2.11),(12.8,2.72),(15.5,3.36),
        (17.25,3.56),(19.1,3.50),(20.6,3.1),(23,2.22),(30,-.33)]
WIDTH = [(-20,.25),(-6,.55),(1,.46),(4.8,.51),(8,.50),(11.5,.47),
         (14,.53),(17.6,.39),(20.6,.87),(24,.92)]
RISE = [(-45,3),(-28,.22),(-11,-.86),(-4,-.34),(0,0),(3.2,.09),
        (6,.24),(10,.36),(13.1,.47),(16,.61),(17.7,1.01),
        (19.35,1.62),(20.6,1.93),(24,1.85),(30,1.74),(40,-1.8),(73,-2.4)]

def chapel_space(x,y):
    return .939693*(x-20.6)-.342020*(y-3.1), .342020*(x-20.6)+.939693*(y-3.1)

def foundation(x,y,pad=0):
    a,b = chapel_space(x,y)
    return (-pad<a<2.4+pad and abs(b)<1.65+pad or
            2.15-pad<a<8.35+pad and -3.52-pad<b<1.95+pad or
            6-pad<a<8.3+pad and -5.25-pad<b<-3.3+pad)

def verge(x,y):
    rough=.038*sin(x*8.51-y*6.75)+.048*cos(x*4.21+y*3.42)+.056*sin(x*2.67-y*7.2)
    return abs(y-curve(BEND,x))-curve(WIDTH,x)+rough

def ground(x,y):
    # Raise the bank under the west wall and carve away the two outside
    # hollows. Hold the cut under the building independent of rock relief.
    rise=curve(RISE,x)
    d=abs(y-curve(BEND,x))
    slope=smooth(.1,3.8,d)
    crease=.062*sin(x*1.65+y*.75)+.042*sin(y*3.12-x*1.15)+.052*cos(y*.96-x*2.36)
    chips=.015*sin(5.35*x+y*7.9)*cos(5.39*y-2.7*x)+.012*sin(9.1*x-1.27*y)
    west=1.03*exp(-((x-16.8)/4.2)**2-((y+.85)/3.8)**2)
    bank=.42*exp(-((x-10.3)/3.1)**2-((y+2.65)/2.7)**2)
    edge=hypot((x-10)*.82,y)
    hills=(.87*sin(.17*x+.2*y)+.88*cos(.22*y-.14*x)+.31*sin(.53*x-y*.35)+
           .15*cos(.66*x+y*1.18)+1.14)
    z=rise+chips+slope*(crease+.05+west+bank)
    z+=hills*smooth(6,19,abs(y))+1.95*smooth(14,30,edge)
    z-=1.06*exp(-((x-19)/5)**2-((y-8.8)/2.4)**2)
    # A steep, broken rim beyond the tree line keeps the player on terrain.
    z+=4.5*smooth(30,32.1,edge+1.3*sin(.26*y+.34*x)+.6*cos(.88*y-.86*x))
    a,b=chapel_space(x,y)
    cut=min(max(0,abs(b)-1.8,-a,a-2.4),max(0,abs(b+1.55)-3.7,2.05-a,a-8.5))
    apron=1.89-.055*smooth(0,3,a)+.024*sin(1.17*x+.9*y)
    return z+(apron-z)*(1-smooth(0,1.32,cut))

def write():
    xs=axis_samples([(-56,0),(-13,.87),(-3,.31),(31,.106),(43,.34),(78,.91)])
    ys=axis_samples([(-54,0),(-15,.81),(-6,.3),(9,.083),(15,.21),(54,.78)])
    directory=Path(__file__).resolve().parents[1]/'Saved'/'Work'
    directory.mkdir(exist_ok=True,parents=True)
    vertex=Struct('<9f')
    with (directory/'SM_Moonfall.grid').open('wb') as f:
        f.write(pack('<ii',len(xs),len(ys)))
        for x in xs:
            for y in ys:
                z=ground(x,y)
                d=verge(x,y)
                path=(1-smooth(-.2,.19,d))*(1-smooth(21.2,24,x))*smooth(-21,-11,x)
                moss=.41+.19*sin(x*1.15+.71*y)+.19*cos(1.91*y-.41*x)+.15*cos(x*3.52+1.6*y)
                tone=.51+.2*sin(x*.39-y*.67)+.17*cos(y*1.41+x*.76)+.09*sin(y*2.4-x*2.61)
                f.write(vertex.pack(100*x,100*y,100*z,x/2.45,y/2.45,path,moss,tone,1))
    print(f'Moonfall survey: {len(xs)} x {len(ys)} samples')

if __name__ == '__main__':
    write()
