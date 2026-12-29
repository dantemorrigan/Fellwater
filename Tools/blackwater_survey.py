"""Blackwater Wood. Trail stations and cross-sections in metres."""
from math import sin, cos, hypot, exp
from pathlib import Path
from struct import Struct, pack
from topography import curve, smooth, axis_samples

LINE = [(-17,4),(-6,1.7),(-2,.1),(0,0),(4,-.32),(8,.18),(12,.95),
        (16,1.7),(19,1.26),(23,-.67),(27,-2.25),(30,-2.56),(34,-1.8),
        (38,-1.53),(42,-.5),(46,1.3),(50,2.05),(54,1.35),(59,-.6),(66,-2.8)]
WIDTH = [(-9,1.05),(0,.84),(3,.64),(6.8,.84),(9,.65),(13,.95),(17,.63),
         (20,.89),(26,.61),(30,.76),(36,.9),(42,.66),(50,1.19),(56,.73),(62,.28)]
GRADE = [(-22,4),(-8,.9),(0,0),(4,-.22),(8,.08),(11,.32),(17,-.23),
         (22,-.79),(26,-.88),(31,-.4),(36,.38),(41,1.47),(47,2.11),
         (51,2.19),(56,2.6),(61,3.85),(71,2.5),(87,-1),(135,3)]
VIEWS = {'Bough':(0,0,2,5), 'Hollow':(14,1.35,-8,0),
         'Windfall':(28,-2.45,6,5), 'Ridge':(45,1.02,1,8)}

def edge(x,y):
    return (abs(y-curve(LINE,x))-curve(WIDTH,x) + .09*sin(2.72*x-3.05*y)
            + .07*sin(5.42*x+3.7*y) + .04*cos(9.5*y+6.6*x))

def ground(x,y):
    dy = y-curve(LINE,x)
    d = abs(dy)
    bed = curve(GRADE,x)
    # Sunken path with a high eastern bank at the entrance and a notch
    # on the opposite side where the incline approaches the windfall.
    bank = .34 + .18*cos(.62*x+.47*y) + .12*sin(1.21*x-1.71*y)
    bank += .76*exp(-((x-6)/4.8)**2-((y-3.8)/3.2)**2)
    bank += .88*exp(-((x-10)/3.4)**2-((y+4.6)/2.75)**2)
    bank += 1.4*exp(-((x-36)/6.4)**2-((dy+5)/3.2)**2)
    bed += bank*smooth(.52,3.1,d)
    bed += smooth(.8,5,d)*(.17*sin(x*1.2+y*1.87)+.09*sin(x*2.11-y*3.76))
    bed += .019*sin(x*4.17+y*2.71)+.013*cos(y*7.5-x*2.35)+.009*cos(y*8.42+x*8.67)
    bed += .055*smooth(.21,.92,d) + .016*sin(9.4*dy)*sin(x*1.07)
    bed += smooth(3,21,d)*(1.65+1.36*sin(.25*x+.31*y)+.6*cos(.47*x-.62*y)+.83*sin(.83*y))
    rim = max(abs(x-24)-38,abs(y)-22)+.93*sin(.48*x-.37*y)+.55*cos(.68*x+.61*y)
    bed += 4.8*smooth(0,2.45,rim)*(1.-smooth(9,21,rim))
    # Two overlapping ridges frame the notch in the far skyline.
    bed += 43*exp(-((x-135)/21)**2-((y+24)/34)**2)
    bed += 35*exp(-((x-157)/29)**2-((y-25)/29)**2)
    bed += smooth(94,123,x)*(3.6*cos(.22*y-.35*x)+1.36*sin(.93*y+.28*x)+.57*sin(1.4*y-1.68*x))
    return bed

def trail_ground(x,y):
    # Feather out the old map's enclosing ridge where the road opens the
    # western edge. Keep the path and windfall survey unchanged.
    z = ground(x,y)
    weight = smooth(5.,11.,abs(y))*(1.-smooth(1.8,15.,x))
    east = x+2.5
    cutting = .69+.118*east+.21*sin(.26*y+.31*east)+.105*cos(.53*y-.42*east)
    cutting += smooth(.5,6.,east)*(.57*cos(.17*y)+.24*sin(.81*y+.63*x))
    return z+(cutting-z)*weight

def wood_vertex(x, y, threshold):
    z = trail_ground(x,y) if threshold else ground(x,y)
    wear = (1-smooth(-.29,.34,edge(x,y)))*smooth(-11,-6,x)*(1-smooth(57,62,x))
    wet = .37+.25*cos(2.53*x-.74*y)+.16*sin(5.21*y+.86*x)+.13*cos(4.61*x+3.24*y)
    shade = .5+.22*sin(.82*x-.73*y)+.13*cos(2.8*y+.31*x)+.12*cos(1.7*x+3.7*y)
    return (100*x,100*y,100*z,x,y,wear,wet,shade,1)

def write(name='SM_Blackwater', stations=None):
    xs = axis_samples([(-84,0),(-15,1.28),(-3,.28),(61,.105),(68,.25),(95,.87),(204,1.62)])
    if name == 'SM_GreenThreshold':
        xs = [-2.5] + [x for x in xs if x > -2.46]
    ys = stations or axis_samples([(-95,0),(-23,1.04),(-7,.31),(7,.083),(23,.31),(95,1.04)])
    file = Path(__file__).resolve().parents[1]/'Saved/Work'/f'{name}.grid'
    file.parent.mkdir(exist_ok=True,parents=True)
    vertex = Struct('<9f')
    with file.open('wb') as stream:
        stream.write(pack('<ii',len(xs),len(ys)))
        for x in xs:
            for y in ys:
                stream.write(vertex.pack(*wood_vertex(x, y, name == 'SM_GreenThreshold')))
    print(f'Blackwater survey {len(xs)} x {len(ys)}')

if __name__ == '__main__':
    write()
