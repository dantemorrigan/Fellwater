"""Exposed beds in the two cirques. All distances in metres."""
from collections import defaultdict
from math import atan2, cos, degrees, hypot, radians, sin
from random import Random

import unreal as u
from dale import assets, scan, spawn, transform
from titan_survey import lane
from titan_rime import DEST


# Major faults traced along the crest and into the lower bowl. Keep the
# glacial chutes between spurs and the silhouette of the wyrm open.
# Width, dip along strike, survey points from crest to foot.
FAULTS = [
    (140,14,[(-510,-420),(-398,-321),(-322,-116),(-210,88),(-145,134)]),
    (98,26,[(-612,70),(-480,127),(-334,210),(-272,243)]),
    (107,-19,[(-259,-606),(-151,-504),(-73,-438),(-59,-317),(-15,-176)]),
    (124,-10,[(96,-701),(71,-608),(152,-541),(173,-430),(111,-316)]),
    (93,17,[(173,-653),(237,-591),(252,-485),(322,-422),(370,-284)]),
    (151,12,[(436,-915),(390,-754),(383,-596),(446,-502),(440,-369),(530,-255)]),
    (174,-28,[(510,-961),(570,-818),(541,-710),(642,-578),(632,-412)]),
    (96,7,[(748,-856),(733,-713),(694,-613),(734,-417),(821,-386)]),
    (118,-19,[(955,-679),(880,-572),(853,-501),(783,-442),(640,-370)]),
    (153,28,[(1251,-960),(1066,-856),(1011,-680),(1104,-579),(1084,-471)]),
    (173,10,[(1249,-886),(1274,-773),(1400,-650),(1417,-505),(1302,-411)]),
    (178,-16,[(1661,-551),(1550,-406),(1474,-347),(1417,-171)]),
    (192,15,[(1811,279),(1705,143),(1605,139),(1531,41),(1431,-17)]),
    (145,25,[(1811,279),(1659,304),(1570,365),(1375,356)]),
    (158,-24,[(1045,828),(1136,732),(1082,582),(990,491),(965,331)]),
    (123,14,[(968,828),(902,705),(880,601),(819,482),(818,374),(753,263)]),
    (88,22,[(1098,680),(1234,618),(1268,427),(1187,315)]),
    (169,-12,[(310,1212),(269,1090),(330,934),(388,802),(414,682)]),
    (140,-24,[(410,1151),(492,1050),(498,960),(478,852)]),
    (96,17,[(195,1047),(192,930),(289,825),(296,711),(375,546),(404,397)]),
    (127,-21,[(-136,616),(-21,478),(-17,353),(88,297),(124,191)]),
    (116,11,[(-58,666),(53,591),(131,464),(148,371),(185,313),(242,286)]),
    (64,-10,[(236,413),(310,361),(354,312),(375,244)]),
    (50,16,[(495,361),(545,353),(612,319),(671,275),(722,205)]),
    (236,18,[(2694,-58),(2445,-202),(2341,-129),(2164,-166),(2074,-5)]),
    (196,-22,[(2575,104),(2423,49),(2338,154),(2194,182)]),
    (33,8,[(719,-158),(736,-134),(794,-131),(814,-127)]),
    (29,-24,[(817,-39),(783,-31),(746,-3),(706,26)]),
    (24,13,[(684,-45),(652,-44),(633,-59),(616,-63)]),
    (25,-14,[(592,22),(560,19),(550,43),(506,52)]),
    (37,16,[(17,187),(88,157),(113,96),(181,94)]),
]


def nanite_rock(name):
    # Never modify a scan shared with the valley or the hall.
    source = scan(name)
    mesh = u.load_asset(source)
    config = mesh.get_editor_property('nanite_settings')
    if not config.get_editor_property('enabled'):
        path = DEST+'/SM_'+name
        mesh = u.load_asset(path) if assets.does_asset_exist(path) else assets.duplicate_asset(source,path)
        config.set_editor_property('enabled',True)
        mesh.set_editor_property('nanite_settings',config)
        if not assets.save_loaded_asset(mesh,False):
            raise RuntimeError(path)
    return mesh


def scarp(ground,palette):
    rng = Random(6982)
    rand = rng.uniform
    scans = [nanite_rock(name) for name in ('IcelandicBoulder','IcelandicMossyRocks','HovsBeachRock')]
    bounds = [mesh.get_bounding_box() for mesh in scans]
    sizes = [(b.max-b.min)*.01 for b in bounds]
    origins = [(b.max+b.min)*.5 for b in bounds]
    batches = defaultdict(list)

    def cleft(x,y,w,yaw,dip,kind,height,depth,shadow):
        if -60<x<867 and abs(y-lane(x)) < 9+w: return
        if 365<x<525 and -32<y<223: return
        if 800<x<1300 and abs(y+80)<112+w: return
        if 440<x<640 and 340<y<605 and w>50: return
        s = sizes[kind]
        sx,sy,sz = w/s.x,w*depth/s.y,w*height/s.z
        pose = transform(x,y,ground(x,y)-.07*w,yaw,sx,sy,sz,dip,rand(-23,11))
        # The three authored pivots vary from the foot to the side of the rock.
        pose.translation -= pose.transform_location(origins[kind])-pose.translation
        batches[kind,shadow].append(pose)

    for width,dip,points in FAULTS:
        for (a,b),(c,d) in zip(points,points[1:]):
            count = max(2,round(hypot(c-a,d-b)/(.37*width)))
            for j in range(count):
                t = (j+rand(-.23,.26))/count
                x,y = a+(c-a)*t,b+(d-b)*t
                # Strike follows the local contour, so shelves crop out of the
                # slope and the smaller talus runs down the steepest gradient.
                dx = ground(x-16,y)-ground(x+16,y)
                dy = ground(x,y-16)-ground(x,y+16)
                angle = atan2(dy,dx)
                ux,uy = cos(angle),sin(angle)
                az = degrees(angle)+90
                near = width < 60
                reach = width*rand(.64,1.27)
                for i in range(rng.randint(3,6)):
                    along = rand(-.94,.94)*reach
                    fall = rand(-.29,.3)*reach
                    px,py = x+ux*fall-uy*along,y+uy*fall+ux*along
                    w = reach*rand(.34,1.04)
                    cleft(px,py,w,az+rand(-22,23),dip+rand(-9,9),rng.choice((0,0,2)),
                          rand(.68,1.64),rand(.48,.94),near)
                    for k in range(3):
                        offset = rand(-.54,.52)*w
                        apron = (.21+.22*k)*w
                        cleft(px+apron*ux-offset*uy,py+apron*uy+offset*ux,
                              w*rand(.22,.84)/(1+.48*k),az+rand(-33,21),dip+rand(-14,16),
                              rng.choice((1,1,2,0)),rand(.28,.81),rand(.57,1.31),near)
    for (kind,shadow),poses in batches.items():
        mesh = scans[kind]
        actor = spawn(u.Actor,mesh.get_name(),'Moraine/Exposed beds')
        group = u.DaleEditing.plant_group(actor,mesh,poses,0,shadow,False)
        group.set_visible_in_ray_tracing(shadow)
        for i in range(group.get_num_materials()):
            group.set_material(i,palette['Gneiss'])
    u.log(f'Titans: {sum(map(len,batches.values()))} exposed beds')
