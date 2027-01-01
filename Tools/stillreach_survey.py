"""Shared metre survey for the Stillreach landscape, water and lookouts."""
from bisect import bisect_right
from math import atan, cos, degrees, exp, pi, sin, tan, radians

# The 1376-line portrait sits inside the game's 64-degree vertical field.
FOCAL = 688 / tan(radians(32))
PITCH = atan(122 / FOCAL)
EYE = 1.66
WATER = -3.64
WATCHER = (2490, -6, 511)
SCALE = 6.65
VIEWS = {
    'Strand': (0, 0, degrees(PITCH), 0),
    'Shallows': (10.2, -.9, 3.8, -.4),
    'Wash': (1340, 278, 26, -14),
    'Cleft': (1850, -54, 44, 4),
}

# Negative elevations continue below the approach. Short terraces catch
# the grazing light before the long, steady descent to the central cleft.
BENCHES = [(-4600, 195),(-1900,84),(-510,28),(-248,2),(-95,4),(-41,1.5),
           (-14,.27),(-4,.06),(0,0),(2,-.16),(4,-.52),(5.4,-.81),
           (7,-1.36),(9,-1.83),(11.7,-2.77),(14.6,-3.54),(15.8,-3.78),
           (17,-3.85),(18.6,-3.52),(20,-3.48),(24,-4.63),(35,-7.12),
           (71,-14.4),(116,-22.9),(173,-32.8),(261,-47.3),(382,-68),
           (574,-99),(810,-133),(985,-155),(1290,-197),(1530,-231),
           (1860,-271),(2060,-295),(2310,-311),(2600,-323),(2900,-330),
           (3470,-295),(3900,-226),(5000,-192),(7200,-108)]
DISTANCE = [p[0] for p in BENCHES]


def ramp(a,b,x):
    u = max(0., min(1., (x-a)/(b-a)))
    return u*u*(3.-2.*u)


# Ground control points for the folded banks. Easting, northing, half
# widths, rise and the run of the crest across the shore, all in metres.
SPURS = [
    (28,-15,5,10,1.6,-.32),(36,20,6,12,1.6,.57),
    (46,-35,9,28,3.3,.28),(65,38,10,24,3.5,-.46),
    (84,-19,14,18,2.5,-.61),(126,71,19,51,6.6,.33),
    (152,-61,28,64,7,-.37),(235,106,39,91,11,-.43),
    (277,-145,50,104,18,.68),(388,79,34,85,9,.35),
    (460,-261,76,211,24,-.26),(551,291,83,207,29,.42),
    (688,-129,68,133,16,.44),(836,390,106,306,39,-.48),
    (962,-524,160,343,57,.39),(1192,618,123,246,62,.71),
    (1406,-465,152,328,44,-.47),(1538,542,115,278,54,-.18),
    (1790,-281,121,217,32,.32),
    # Small staggered lips across the gap between the great lateral ridges.
    (32,2,5,9,.62,.45),(54,-7,8,21,.83,-.24),(92,16,13,34,1.56,.46),
    (187,-7,22,68,3.1,-.31),(325,14,48,135,4.9,.29),
    (527,-35,46,138,6.7,-.38),(867,56,87,187,9.1,.37),
    (1134,-88,115,240,11.8,-.47),(1473,153,92,158,8.5,.33),
    # Banks visible looking back from the ford or across the headlands.
    (-57,86,32,72,9,.42),(-88,-127,47,110,16,-.38),(-179,14,55,131,14,.32),
    (68,-302,140,91,38,-.61),(116,347,170,99,42,.57),
    (354,-619,196,186,65,.35),(433,688,208,165,71,-.38),
    (777,-785,187,218,76,.48),(935,926,325,210,94,-.13),
]


def relief(x,y):
    if x>2130 or x < -520 or abs(y)>1530: return 0.
    ford = ramp(21.,28.,x) if x>0 else ramp(12.,35.,-x)
    mask = max(ford,ramp(39.,87.,abs(y)))
    # Keep the old abutments and the two survey cameras seated exactly.
    mask *= ramp(0.,360.,2130.-x)
    mask *= ramp(18.,97.,((x-1340.)**2+(y-278.)**2)**.5)
    mask *= ramp(16.,81.,((x-1850.)**2+(y+54.)**2)**.5)
    if mask<=0.: return 0.
    z = 0.
    for cx,cy,w,d,h,skew in SPURS:
        if abs(y-cy)>2.5*d: continue
        q = (y-cy)/d
        s = (x-cx+skew*(y-cy))/w
        if abs(s)>2.7: continue
        # A steeper back and an eroded, fissured crest on each ridge.
        s += .135*sin(4.1*q+cy)
        cap = exp(-q*q-s*s*(1.47 if s>0. else .85))
        z += h*cap*(.94+.09*cos(5.9*q-1.1*s)+.049*sin(12.4*q+3.6*s))
    return z*mask


def height(x,y):
    # Keep a flat bed beneath the meandering, ankle-deep braid.
    bend = 1.9*sin(.18*y) + .73*sin(.66*y) + .19*sin(1.87*y)
    braid = ramp(10,14,x)*(1.-ramp(18.5,23,x))
    along = x + bend*.52*braid
    i = max(1,min(len(BENCHES)-1,bisect_right(DISTANCE,along)))
    a,h = BENCHES[i-1]
    b,k = BENCHES[i]
    z = h + (k-h)*(along-a)/(b-a)
    # A narrow gravel bar closes each end before the water mesh terminates.
    z += braid*(.16*sin(.57*y) + .43*ramp(29,37,abs(y)) + .03*cos(3.8*y))
    z += (.07*sin(.54*x+.42*y) + .044*sin(1.7*x-.3*y) +
          .016*sin(2.87*x+1.31*y))*ramp(0,6,abs(y)+abs(x))*(1.-.76*braid)*(1.-ramp(26,65,abs(x)))
    def bank(cx,cy,w,d,h,skew):
        return h*exp(-((x-cx+skew*(y-cy))/w)**2-((y-cy)/d)**2)
    z += bank(113,-72,42,62,1.42,.18) + bank(315,154,98,142,4.9,-.26)
    z += bank(501,-343,230,146,19,-.23) + bank(744,429,180,170,13,.66)
    z += bank(1174,-246,197,140,9,-.48) + bank(1279,576,236,195,29,.43)
    z += bank(1530,-483,328,245,37,.24) + bank(1890,307,190,170,31,-.47)
    z += bank(2155,-181,192,124,17,.56) + bank(2310,168,285,85,22,-.67)
    z += bank(3875,-1624,1000,764,115,-.45) + bank(4512,2298,925,812,59,.32)
    z += bank(-1002,31,351,842,92,-.42) + bank(-2711,-234,629,835,140,.61)
    return z+relief(x,y)


def from_frame(px,py,depth):
    dz = (688-py)/FOCAL
    d = depth/(cos(PITCH)-dz*sin(PITCH))
    return depth,(px-512)*d/FOCAL,EYE+d*(sin(PITCH)+dz*cos(PITCH))
