"""Broken outcrops on the windward side of Stillreach's gravel terraces."""
from collections import defaultdict
from math import atan2, cos, degrees, hypot, radians, sin
from random import Random

import unreal as u

from dale import actors, editor, scan, spawn, transform, xyz
from stillreach_survey import VIEWS, height


FOLDER = 'Basin/Outcrops'
BOULDER, BLOCK, MOSS = 'IcelandicBoulder', 'HovsBeachRock', 'IcelandicMossyRocks'

# Signed dip of each bed, height/length ratio and individual exposures
# (x, y, length in metres). Gaps between exposures stay open. The outcrops
# cross the line of sight at different angles rather than framing a road.
BEDS = [
    # On the far bank, a low broken lip just above the water on the left.
    (7, .42, [(21,-18,1.6),(22,-15.9,2.4),(23.6,-13,1.1),(24,-11.8,.8)]),
    (-4,.36, [(20.3,8.1,.84),(21,9.4,1.5),(21,12,.56)]),
    (12,.68, [(24,-24,2.9),(26,-18,4.7),(28,-15,3.1),(29,-12.1,1.8)]),
    (4, .31, [(31,-9.5,1.4),(32,-8.4,.88),(32.8,-7.6,.62)]),
    (-8,.47, [(28,28,2.5),(33,22,4.2),(35,19,2.3),(38,15,1.4)]),
    (3, .29, [(31,6.9,1.3),(30,8.5,.81),(30.5,10,1.1)]),
    # Leave the south end of the long western spur grassed over.
    (14,.79, [(41,-31,6.3),(44,-36,9.1),(47,-39,5.2),(50,-46,2.7)]),
    (-5,.32, [(45,-25,3.4),(43,-21,2.3),(42,-16,1.6)]),
    (-6,.45, [(52,-7.4,1.4),(52,-10.1,2.6),(55,-11.5,1.8)]),
    (9, .52, [(55,21,3.9),(60,25,6.4),(62,30,3.4),(65,32,2.1)]),
    (-9,.30, [(62,45,4.3),(69,51,2.1),(76,64,3)]),
    (8, .39, [(72,-25,2.8),(79,-20,3.3),(81,-17,4.6),(85,-15,2.4)]),
    (-5,.27, [(92,12,3.9),(91,16,2.7),(87,19,1.4)]),
    # Slabs dipping into the first fog bank and two isolated dark tors.
    (-13,.85, [(86,-71,8.5),(91,-68,13),(96,-58,6.2)]),
    (7, .43, [(109,91,5.4),(112,82,9.2),(115,78,7.5),(118,73,3.7)]),
    (3, .28, [(127,51,6.1),(131,44,3.2),(133,36,4.7)]),
    (-8,.62, [(131,-102,7.4),(137,-82,14),(149,-65,18),(154,-53,8.2)]),
    (8, .36, [(161,-41,6.2),(158,-34,3.5),(158,-30,2.1)]),
    (5, .31, [(174,8,2.6),(173,15,4.1),(169,21,1.5)]),
    (-6,.34, [(197,-31,2.9),(192,-25,6),(190,-16,3.1)]),
    (12,.67, [(184,171,14),(189,157,21),(195,141,9)]),
    (-7,.43, [(201,69,7.1),(208,78,12),(211,88,7),(220,92,4)]),
    (4, .25, [(241,109,8),(245,118,11.5),(249,124,6.2)]),
    (13,.89, [(219,-81,11),(233,-97,19),(245,-110,9.6)]),
    (-8,.57, [(261,-131,23),(269,-146,30),(279,-156,22),(302,-182,11)]),
    (11,.35, [(304,56,6),(310,42,7),(323,28,4.1)]),
    (-7,.33, [(355,-66,11),(347,-51,8),(338,-45,4.5)]),
    (8, .46, [(369,121,7),(378,96,17),(391,56,8.2)]),
    # Mid-distance. Long gaps expose the sloping beds under the mist.
    (-8,.62, [(389,-372,23),(412,-333,37),(439,-310,19),(445,-297,14)]),
    (13,.80, [(444,-252,47),(455,-231,32),(491,-193,13)]),
    (-6,.38, [(506,-88,8),(523,-59,15),(532,-44,5)]),
    (6, .28, [(534,361,21),(548,304,35),(576,248,23)]),
    (-5,.42, [(579,169,19),(599,144,10),(605,124,7.5)]),
    (9, .58, [(623,-88,12),(645,-106,22),(661,-141,33),(658,-166,19)]),
    (-7,.32, [(721,83,9),(761,72,17),(767,61,7)]),
    (13,.67, [(753,274,25),(786,319,52),(799,355,44),(804,378,16)]),
    # Outer flanks frame the spires. Leave the valley floor in front of
    # the cleft open and keep the rock fans below the Watcher independent.
    (7, .44, [(871,-349,29),(908,-428,42),(931,-478,31)]),
    (-12,.81, [(938,-529,88),(965,-585,54),(996,-619,41),(1032,-648,23)]),
    (4, .25, [(1004,189,23),(1041,148,11),(1061,113,17)]),
    (-7,.41, [(1087,-61,16),(1123,-92,25),(1152,-121,8)]),
    (9, .72, [(1085,733,64),(1140,648,94),(1171,613,58)]),
    (-9,.53, [(1220,492,44),(1256,471,21),(1271,425,32)]),
    (10,.51, [(1263,-618,66),(1312,-556,81),(1351,-482,35)]),
    (-6,.33, [(1448,-375,36),(1490,-293,42),(1514,-278,13)]),
    (6, .27, [(1457,171,14),(1469,153,21),(1483,136,10)]),
    (9, .44, [(1510,489,55),(1512,562,73),(1528,606,24)]),
    (-8,.61, [(1661,762,49),(1720,707,79),(1744,649,33)]),
    (6, .44, [(1732,-219,28),(1762,-271,52),(1777,-314,39)]),
    (-6,.32, [(1872,231,24),(1898,199,19),(1928,181,9)]),
    # The reverse view from the ford and the broken rim of the basin.
    (-8,.52, [(-7,26,3.2),(-9,33,6.8),(-8,39,2.7)]),
    (12,.74, [(-14,-21,3.5),(-9,-26,4.6),(4,-38,1.7)]),
    (6, .31, [(-46,12,4.2),(-42,23,7),(-38,29,4.7)]),
    (-5,.38, [(-67,-49,6),(-54,-42,9),(-46,-38,4)]),
    (8, .55, [(-71,112,13),(-61,91,21),(-51,76,11)]),
    (9, .61, [(-98,-162,19),(-81,-114,25),(-78,-86,10)]),
    (-5,.45, [(-164,53,16),(-158,24,12),(-153,15,4)]),
    (11,.68, [(-192,-67,29),(-182,-46,14),(-171,-35,7)]),
    (8, .45, [(42,-279,31),(78,-242,49),(125,-208,21)]),
    (-6,.53, [(67,397,28),(117,341,45),(148,319,28),(185,257,15)]),
    (8, .68, [(314,-559,65),(331,-617,77),(372,-688,46)]),
    (-9,.48, [(332,731,41),(411,683,72),(466,641,46)]),
    (6, .65, [(761,-757,78),(786,-712,43),(813,-683,19)]),
    # Eroded edges on the central ridges, with small fragments tapering
    # across the view from the ford. Keep the walking line between them.
    (6, .39, [(26.3,-6.2,1.41),(27.6,-4.9,.71),(27.9,-4.3,.34)]),
    (-9,.42, [(37,11,1.9),(39,9.6,3.8),(42,6.1,1.4),(43,4.2,.53)]),
    (-8,.37, [(51,-15,2.9),(55,-9.4,3.7),(58,-6.4,2.1)]),
    (14,.62, [(69,17,4.5),(71,15.2,3.1),(73,12.8,1.7)]),
    (4, .54, [(82,-10.6,3.1),(84,-8.1,2.4),(85,-6.2,1.3)]),
    (8, .38, [(94,32,5.6),(98,26,4.2),(102,20,2.3)]),
    (-6,.61, [(137,-24,7.2),(143,-17,5.8),(151,-13,3.3)]),
    (10,.52, [(173,36,4.5),(184,34,8.6),(188,26,6.1)]),
    (4, .38, [(201,19,3.4),(204,16,4.1),(209,14,2.1)]),
    # Flank the exposed shoulder at the eastern lookout, keeping the
    # sight line to the cleft and the first few strides unobstructed.
    (-7,.42, [(1347,270,1.6),(1349,267,3.2),(1352,265,1.2)]),
    (4, .66, [(1351,282,3.1),(1353,284,4.8),(1357,288,6.9),(1359,292,3.2)]),
    (-9,.52, [(1359,262,2.4),(1361,256,7.6),(1367,251,5.1)]),
    (7, .45, [(1373,291,13.2),(1374,283,7.7),(1379,280,4.8)]),
    (-6,.72, [(1408,249,12.3),(1412,244,7.6),(1414,233,4.1)]),
    (9, .63, [(1417,318,14.6),(1423,339,23.),(1439,356,8.3)]),
    # Cross the low saddle on the right of the strand, then break off
    # beneath the crest. Keep the shoulder above the water visible.
    (-8,.49, [(255,243,12),(242,231,18),(223,226,7)]),
    (10,.55, [(316,-329,12),(339,-308,26),(351,-281,9)]),
    (9, .64, [(1005,732,28),(970,760,52),(938,783,31)]),
    (-5,.43, [(877,737,24),(840,746,35),(799,771,43),(763,772,17)]),
    # Slabs along the side slope seen from the eastern lookout.
    (-6,.40, [(1375,277,2.8),(1379,279,4.1),(1384,279,1.5)]),
    (12,.57, [(1389,298,6.3),(1396,294,10.2),(1401,287,5.1),(1402,282,2.8)]),
]

# This part of the eastern ridge lies beyond the playable basin. Allow
# the scree to reach the outer slope only for these beds.
HEADLAND = [
    (7, .58, [(965,894,22),(930,901,41),(879,880,64),(842,862,21)]),
    (-9,.36, [(964,826,35),(925,837,45),(907,845,14)]),
    (12,.53, [(820,838,17),(798,847,33),(766,840,11)]),
    # Follow the exposed ledge into the saddle. Shorter, lower fragments
    # pick up the same strike on the two terraces below.
    (11,.61, [(1083,649,16),(1050,662,47),(1021,663,29),(990,663,11)]),
    (-6,.44, [(951,683,14),(927,658,38),(897,668,23)]),
    (6, .35, [(850,656,15),(825,674,22),(807,681,8)]),
    (-9,.40, [(501,343,9),(493,355,16),(477,367,7)]),
    (4, .29, [(240,182,4.7),(237,194,8.4),(234,201,2.9)]),
]


def install():
    if not editor.get_editor_world().get_path_name().startswith('/Game/Stillreach/Stillreach.'):
        raise RuntimeError('Open Stillreach first')
    if any(str(a.get_folder_path()) == FOLDER for a in actors.get_all_level_actors()):
        raise RuntimeError('The basin outcrops are already installed')

    meshes = {name:u.load_asset(scan(name)) for name in (BOULDER, BLOCK, MOSS)}
    boxes = {name:mesh.get_bounds() for name,mesh in meshes.items()}
    groups = defaultdict(list)
    rng = Random(27609)
    rand = rng.uniform
    world = editor.get_editor_world()
    ignore = [a for a in actors.get_all_level_actors() if a.get_actor_label()!='Outwash plain']
    trace = (u.TraceTypeQuery.ECC_VISIBILITY,True,ignore,u.DrawDebugTrace.NONE,True)

    def bedrock(x,y,z,h):
        # Even a few cm of discrepancy between the survey and the triangles
        # will leave loose gravel in mid-air. Trace only against the floor.
        margin = 2. if abs(x)<240 and abs(y)<95 else 35.
        lo,hi = z-margin,z+margin
        start = xyz(x,y,hi)
        if not u.SystemLibrary.line_trace_single(world,start,xyz(x,y,lo),*trace): return None
        while hi-lo>max(.008,h*.09):
            mid = .5*(hi+lo)
            if u.SystemLibrary.line_trace_single(world,start,xyz(x,y,mid),*trace):
                lo = mid
            else:
                hi = mid
        return lo

    def place(name,x,y,w,d,h,yaw,dip):
        # Reserve the whole rotated box at the route and at the lookouts.
        radius = .5*hypot(w,d,h)
        if abs(y)<radius+3.4 or abs(y)+radius>lateral_limit or x+radius>2060: return
        if 10 < x < 20 and abs(y)<37: return
        for key,(cx,cy,_,heading) in VIEWS.items():
            if hypot(x-cx,y-cy)<radius+5: return
            if key in ('Wash','Cleft'):
                a = radians(heading)
                along = (x-cx)*cos(a)+(y-cy)*sin(a)
                across = (y-cy)*cos(a)-(x-cx)*sin(a)
                clearance = 3.2+.13*along if key=='Wash' else 8+.18*along
                if 0<along<140 and abs(across)<radius+clearance: return

        box = boxes[name]
        e = box.box_extent
        if e.y>e.x:
            yaw -= 90
            w,d = d,w
        a = radians(yaw)
        c,s = cos(a),sin(a)
        # Sample the grade across the footprint. Position the actual scan
        # centre, not its import pivot, just below the inclined ground.
        r = max(.23,.32*w)
        q = max(.23,.32*d)
        rise = height(x+r*c,y+r*s)-height(x-r*c,y-r*s)
        bank = height(x-q*s,y+q*c)-height(x+q*s,y-q*c)
        pitch = degrees(atan2(rise,2*r))+rand(-4,4)
        roll = -degrees(atan2(bank,2*q))+dip
        bed = bedrock(x,y,height(x,y),h)
        if bed is None: return
        z = bed-h*rand(.015,.12)
        pose = transform(x,y,z,yaw,50*w/e.x,50*d/e.y,50*h/e.z,pitch,roll)
        pose.translation -= pose.transform_location(box.origin)-pose.translation
        groups[name,max(w,d)<.78].append(pose)

    def expose(dip,rise,line):
        for i,(x,y,span) in enumerate(line):
            x0,y0,_ = line[max(0,i-1)]
            x1,y1,_ = line[min(i+1,len(line)-1)]
            strike = atan2(y1-y0,x1-x0)
            c,s = cos(strike),sin(strike)
            # Each exposure has one broken face. Smaller slabs and chips
            # collect on that side, spreading into a skewed fan downhill.
            side = 1 if s>0 else -1
            az = degrees(strike)
            stone = BOULDER if rise>.56 else rng.choice((MOSS,BLOCK))
            place(stone,x,y,span,span*rand(.46,.84),span*rise,az,dip)
            for j in range(rng.randint(1,3)):
                size = span*rand(.33,.79)
                a = span*rand(-.51,.51)
                b = span*side*rand(.19,.44)
                place(rng.choice((BOULDER,BLOCK)),x+c*a-s*b,y+s*a+c*b,
                      size,size*rand(.39,.73),size*rise*rand(.81,1.34),
                      az+rand(-16,16),dip+rand(-6,6))
            bend = rand(-.65,.65)
            for count,scale,spread in [(rng.randint(3,6),.31,.72),
                                       (rng.randint(7,11),.14,1.23),
                                       (rng.randint(11,18),.055,1.8)]:
                centre = rand(-.55,.55)
                for j in range(count):
                    t = rng.random()**1.7
                    a = span*(centre+bend*t+rng.gauss(0,.18+.22*t))
                    b = side*span*(.27+t*spread+rand(-.13,.19))
                    size = max(.055,span*scale*rand(.46,1.33)*(1.-.57*t))
                    place(rng.choice((BLOCK,BOULDER,MOSS)),x+c*a-s*b,y+s*a+c*b,
                          size,size*rand(.5,.95),size*rand(.31,.85),
                          az+rand(-108,108),rand(-13,13))

    for lateral_limit,beds in [(832,BEDS),(990,HEADLAND)]:
        for bed in beds:
            expose(*bed)

    for (name,small),poses in groups.items():
        label = ('Wash fragments ' if small else 'Exposed beds ')+name
        owner = spawn(u.Actor,label,FOLDER)
        if small: owner.set_editor_property('tags',['ShoreScree'])
        if not u.DaleEditing.plant_group(owner,meshes[name],poses,78000 if small else 0,True,not small):
            raise RuntimeError('Failed to place '+label)
        u.log(f'Stillreach: {label} {len(poses)}')
    u.log(f'Stillreach: {sum(map(len,groups.values()))} outcrop instances')
