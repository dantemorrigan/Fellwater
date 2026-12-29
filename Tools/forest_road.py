"""Source survey for the Green Forest road. Stations are in metres, in the Blackwater frame."""
from math import sin, cos, hypot
from struct import Struct, pack
from pathlib import Path
from topography import curve, smooth, axis_samples
from blackwater_survey import trail_ground as ground, write as write_wood

ROOT = Path(__file__).resolve().parents[1]
WORK = ROOT / 'Saved/Work'
# Chainage, easting and crown elevation. A cutting, a long left curve, open
# moor, then a descent that levels out just short of the lay-by.
PLAN = [(-1440, -82, 5.6), (-1340, -60, 4.6), (-1260, -57, 2.8),
        (-1160, -82, 1.3), (-1090, -86, 1.9), (-990, -53, 5.4),
        (-902, -21, 7.2), (-828, -29, 6.2), (-739, -60, 3.4),
        (-660, -64, 1.7), (-512, -29, .85), (-434, -32, 1.2),
        (-348, -61, 3.55), (-290, -63, 3.6), (-190, -32, 1.85),
        (-118, -11, .83), (-81, -9.6, .63), (-40, -9.6, .54),
        (-7, -9.6, .44), (10, -9.6, .44), (100, -9.6, 1.6), (195, -48, 6)]
CENTER = [(y, x) for y, x, z in PLAN]
GRADE = [(y, z) for y, x, z in PLAN]
START, FINISH = -1351, 1
# Station, lateral distance, half-length, half-width and depth, all in metres.
REPAIRS = [
    (-1314,-2.45,1.6,.68,-.033),(-1311,-1.28,.94,.5,-.024),(-1266,1.7,.81,.42,-.04),
    (-1190,-1.13,2.6,.83,.029),(-1153,-2.25,1.07,.59,-.048),(-1150,-2.41,1.14,.5,-.027),
    (-1048,-1.84,2.4,2.04,.023),(-1002,-1.08,1.4,.61,-.034),(-951,2.12,1.35,.85,-.039),
    (-857,-2.37,1.86,.77,.035),(-791,-1.44,1.17,.66,-.042),(-788,-2.65,.94,.5,-.031),
    (-730,-.85,1.23,.58,.027),(-608,-2.59,1.4,.55,-.036),(-529,-1.09,1.53,.71,.021),
    (-419,-1.94,2.4,1.45,-.043),(-372,2.16,1.8,1.3,.021),(-341,-2.26,1.3,.85,-.041),
    (-257,-1.28,2.3,.7,-.037),(-163,-1.05,2.6,.95,.037),(-85,-2.38,1.2,.74,-.048),
    (-81,-1.28,1.38,.68,-.032),(-44,1.8,1.17,.65,-.028),(-32,-2.58,1.73,.71,-.036),
    (-19,-2.71,1.16,.76,.028),(-9,-3.31,1.24,.64,-.029)]

def section(y, d):
    # Stations increase southbound (-Y). Negative survey offsets run
    # east, towards the driver's right and the existing trail entrance.
    x = curve(CENTER, y) - d
    crown = curve(GRADE, y) + .012*sin(.43*y) + .005*cos(1.54*y) + .002*sin(3.21*y)
    half = abs(d)
    bed = crown - .014*min(half, 3.75) + .004*cos(.77*y + 1.4*d)
    ditch = smooth(4.1, 6.8, half)
    slope = smooth(5.6, 19, half)
    cut = .45 + .55*smooth(-.3, .9, sin(y*.018))
    wild = bed - .39*ditch + slope*(1.8+2.3*sin(.038*y+d*.14)+1.6*cos(.052*y-.18*d))
    wild += 7.2*smooth(12, 38, half)*cut + ditch*(.18*cos(.77*y+.31*d)+.14*sin(1.35*d))
    wild += smooth(6.9,12.,half)*(.38*sin(.44*y-.58*d)+.21*cos(.83*y+.52*d))
    if d < 0 and abs(y) < 96:
        # Match the original surveyed trail exactly. The wide shoulder leaves
        # room for the door, the driver and the turn onto the path.
        edge_y = max(-95, min(95, -y))
        meeting = ground(-2.5, edge_y)
        # Average the torn rim of the old woodland along the cutting.
        # Retain its exact surface at the path and at the last row.
        avg = sum(ground(-2.5,edge_y+j) for j in (-3,-2,-1,0,1,2,3))/7.
        bank = meeting+(avg-meeting)*smooth(4.,11.,abs(y))*(1.-smooth(6.3,7.1,half))
        # Level the whole swept bay, not only the two final wheel marks.
        # The verge starts beyond the door, boots and body overhang.
        bay = smooth(-76.,-51.,y)*(1.-smooth(8.,18.,y))
        wild += (bank-wild)*smooth(4.25, 7.1, half)
        layby = bed + (meeting-bed)*smooth(5.92,7.1,half)
        wild += (layby-wild)*bay
        # A tight bend beyond the bay leaves a narrower shoulder. Distribute
        # the correction over the full width so columns stay in order.
        if half > 3.75:
            x += (-9.6-curve(CENTER,y))*min(1.,(half-3.75)/3.35)
    return x, -y, wild

def write(road_only=False):
    # d increases to the left of the driver. In the existing map the
    # western limit of the trail is x=-2.5 from y=-95 to y=95.
    ys = axis_samples([(-1440,0),(-96,.57),(-95,.25),(-23,1.04),(-7,.31),
                       (7,.083),(23,.31),(95,1.04),(96,.25),(195,.65)])
    for y,_,length,_,_ in REPAIRS:
        ys.extend(y+length*i/10 for i in range(-14,15))
    ys.sort()
    distinct = [ys[0]]
    for y in ys[1:]:
        if y-distinct[-1] > .024: distinct.append(y)
    # Keep every station in the shared boundary in both meshes, including
    # extra rows around potholes. This avoids T junctions at the trail.
    ys = distinct
    boundary = [-y for y in reversed(ys) if -95 <= y <= 95]
    assert boundary[0] == -95 and boundary[-1] == 95
    if not road_only: write_wood('SM_GreenThreshold', boundary)
    cross = [-59,-41,-30,-22,-17,-13,-10,-8.5,-7.1,-6.9,-6.7,-6.5,-6.3,-6.1,
             -5.9,-5.7,-5.5,-5.3,-5.1,-4.9,-4.7,-4.5,-4.3,-4.15,-4,-3.75,
             *[i*.15 for i in range(-24,25)],3.75,4,4.35,5,5.6,6.1,6.6,
             7.1,8.5,10,13,17,22,30,41,59]
    # Far edge of the cutting flares to meet the forest instead of folding
    # triangles over the eastern side of the original map.
    assert len(ys) <= 4096
    print('Road mesh',len(ys),'by',len(cross))
    WORK.mkdir(exist_ok=True,parents=True)
    with (WORK / 'SM_GreenHighway.grid').open('wb') as stream:
        stream.write(pack('<ii',len(ys),len(cross)))
        vertex = Struct('<9f')
        for y in reversed(ys):
            repairs = [patch for patch in REPAIRS if abs(y-patch[0]) < 1.4*patch[2]]
            for distance in cross:
                d = distance
                if d < -6.5:
                    # Fan the outer columns into the last 60 cm of the bank.
                    # No rolled-over lip, overlap or open edge at the join.
                    t = (d+6.5)/(-59.+6.5)
                    near = -6.5-.6*t**.57
                    d = near+(d-near)*smooth(95.,129.,abs(y))
                x, _, z = section(y,d)
                if d < -6.5 and abs(y) <= 95.:
                    # Share height and cross-slope with the peat on the
                    # other side. The asphalt and tyre tracks are untouched.
                    border = ground(-2.5,-y)
                    slope = (ground(-2.4,-y)-border)*10.
                    z += (border+slope*(x+2.5)-z)*smooth(6.5,7.05,-d)
                repair = 0.
                for cy,cx,length,width,depth in repairs:
                    r = hypot((y-cy)/length,(d-cx)/width)
                    r *= 1.+.11*sin(6*y+9*d)+.078*cos(7*y-4*d)
                    bowl = 1.-smooth(.24,1.,r)
                    rim = 1.-smooth(0.,.32,abs(r-.94))
                    z += depth*bowl + .008*rim
                    repair = max(repair,.84*bowl+.46*rim)
                bay = smooth(-71.,-37.,y)*(1.-smooth(5.,16.,y)) if d<0 else 0.
                stream.write(vertex.pack(x*100,-y*100,z*100,d,y,
                    smooth(3.56,4.4,abs(d)),smooth(4.7+bay,7.2,abs(d)),repair,1))
    # The physics samples are the same crown profile used by the road mesh.
    folder = ROOT/'Content/Drive'
    folder.mkdir(exist_ok=True,parents=True)
    with (folder/'Highway.bin').open('wb') as stream:
        for index in range((FINISH-START+16)*4+1):
            y = START - 8 + index*.25
            x, _, z = section(y,0.)
            stream.write(pack('<3f',x*100,-y*100,z*100))

if __name__ == '__main__':
    import sys
    write('--road-only' in sys.argv)
