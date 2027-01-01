"""Blackspire's ceremonial furniture. Local centimetres, the throne faces -X."""
from math import cos, pi, sin, tau
from random import Random

from hearth_blender import panel, timber
from vespers_furniture import foliate_boss, plinth, turned


def crown(part, frame, metal, inset):
    """The drowned crown. A broken circlet reflected below three blades."""
    def shape(outline, material, depth=0):
        panel(part, frame, outline, depth-.6, depth+.65, material)

    shape([(0,126), (13,85), (7,67), (9,44), (23,37), (22,30), (9,31),
           (0,5), (-9,31), (-22,30), (-23,37), (-9,44), (-7,67), (-13,85)], metal)
    shape([(0,103), (4,85), (0,62), (-4,85)], inset, .95)
    for s in (-1, 1):
        def side(points):
            shape([(s*y,z) for y,z in points], metal)
        side([(3,7), (14,22), (29,30), (41,61), (28,58), (37,76),
              (57,93), (53,62), (63,57), (46,28), (40,10), (20,15)])
        side([(2,1), (20,9), (46,3), (53,12), (50,-5), (25,-29), (27,-17), (4,-10)])
        side([(9,-29), (20,-37), (42,-24), (29,-54), (9,-75), (19,-53)])
    shape([(0,-16), (11,-55), (5,-75), (0,-118), (-5,-75), (-11,-55)], metal)


def lancet(part, frame, half, spring, rise, width):
    """Paired pointed arches with a raised fillet on the face of each rib."""
    for s in (-1, 1):
        for material, depth, thick in (('Oak', 0, width), ('Gold', width*.7, width*.17)):
            rows = []
            for i in range(13):
                t = i/12
                rows.append([frame(depth+d*thick, s*(1-t*t)*(half+u*thick),
                                   spring+t*(rise+u*thick*1.35))
                             for d,u in ((-.5,-.55), (.42,-.55), (.68,-.27), (.68,.27),
                                         (.42,.55), (-.5,.55))])
            part.solid(rows, material, .87)


def throne(part):
    # Green-veined lower course, two pale treads, recessed oak seat box.
    plinth(part, 0, 0, [(-1,101,121), (8,101,121), (12,97,117)], 'Greenstone')
    plinth(part, 0, 0, [(11,92,112), (19,92,112), (22,88,108)], 'Dressed')
    plinth(part, 0, 0, [(21,81,104), (24,81,104), (28,76,100)], 'Dressed')
    plinth(part, 0, 0, [(27,62,78), (33,62,78), (37,56,73), (76,56,73),
                        (78,61,77), (82,61,77), (84,57,74)], 'Oak')
    plinth(part, 0, 0, [(78,61.4,77.5), (80,61.4,77.5)], 'Brass')
    for y in (-40,-20,0,20,40):
        part.box(-57,-56,y-7,y+7,40,61,'Iron')
        lancet(part, lambda d,u,z: (-57-d,y+u,z), 7,61,12,2)
        foliate_boss(part, lambda d,u,v: (-57-d,y+u,54+v), 5.5, 'Brass')

    # Piping around a collapsed cushion and a high padded back.
    plinth(part, -7, 0, [(83,49,60), (86,52,62), (90,51,61), (93,45,56)], 'Velvet')
    plinth(part, -7, 0, [(85,52.3,62.4), (86,52.7,62.5), (87,52.2,62.2)], 'Brass')
    def back(d,y,z):
        return 37+(z-90)*.066-d,y,z
    panel(part, back, [(-84,68), (84,68), (84,342), (0,423), (-84,342)], -20,0,'Oak')
    panel(part, back, [(-51,88), (51,88), (51,230), (39,260), (0,303),
                       (-39,260), (-51,230)], -1,6,'Velvet')
    for i in range(6):
        for j in range(-3,4):
            y = 14*j + 7*(i%2)
            if abs(y) < 45:
                z = 109+15*i
                part.solid([[back(d,y+r*cos(a*pi/4),z+r*sin(a*pi/4)) for a in range(8)]
                            for d,r in ((5,2.2), (7,1.7), (7.5,1.1))], 'Brass')
    crown(part, lambda d,u,v: back(7+d,.57*u,237+.45*v), 'Gold','Sable')
    lancet(part, lambda d,u,z: back(5+d,u,z), 53,229,82,8)
    lancet(part, lambda d,u,z: back(3+d,u,z), 72,259,98,9)
    foliate_boss(part, lambda d,u,v: back(2+d,u,335+v), 13, 'Brass')

    for s in (-1,1):
        for y,z in ((53,229), (71,259)):
            timber(part, back(6,s*y,92), back(6,s*y,z), 8)
            timber(part, back(10,s*y,93), back(10,s*y,z), 1.5, surface='Gold')
        # Cut-away cheeks leave the armrest supported on two carved uprights.
        def cheek(d,x,z):
            return x,s*(66+d),z
        panel(part, cheek, [(-61,80), (-39,80), (-39,104), (-30,113), (13,113),
                            (22,106), (23,78), (49,78), (49,163), (23,133),
                            (-48,133), (-61,122)], -7,7,'Oak')
        panel(part, cheek, [(-72,122),(-66,118),(-47,126),(26,126),(42,149),
                            (16,138),(-43,138),(-55,145),(-68,141)], -10,10,'Oak')
        for face in (-1,1):
            foliate_boss(part, lambda d,u,v: cheek(face*(10+d),-58+u,133+v), 9, 'Gold')
            timber(part, cheek(face*10,-47,133), cheek(face*10,16,133), 2, surface='Brass')

        # Bundled canopy shafts. The shorter pinnacles retain their brass caps.
        for x,peak in ((-47,451),(52,478)):
            y = 87*s
            turned(part,x,y,[(27,16),(38,16),(44,12),(60,12),(67,9),(302,9),
                             (312,14),(318,14),(333,11),(363,11),(374,17),
                             (382,17),(386,13),(peak-19,2.5)],'Oak',10)
            for z,r in ((46,13),(71,10),(296,10),(310,14),(379,17),(peak-23,4)):
                turned(part,x,y,[(z,r),(z+1,r+1),(z+4,r+1),(z+5,r)],'Brass',10)
            turned(part,x,y,[(peak-22,3),(peak-15,6),(peak-.2,.4)],'Gold',8)
            for dx,dy in ((-8,-6),(-8,6),(5,s*8)):
                turned(part,x+dx,y+dy,[(66,4),(73,3),(292,3),(303,5)],'Oak',8)
        lancet(part,lambda d,u,z: (2+u,s*(88+d),z),49,315,59,11)
        for x in (-29,0,29):
            foliate_boss(part,lambda d,u,v: (x+u,s*(92+d),390+v),8,'Brass')

    # Open tracery under a steep folded tester. The silhouette reads down the nave.
    lancet(part,lambda d,u,z: (-47-d,u,z),87,311,116,15)
    for y in (-41,41):
        lancet(part,lambda d,u,z: (-47-d,y+u,z),40,313,51,6)
    turned(part,-47,0,[(282,1),(302,6),(307,4),(318,6),(322,4),(423,4)],'Brass',8)
    for s in (-1,1):
        def slope(d,y,z):
            return d,s*y,z
        panel(part,slope, [(-2,459),(89,376),(98,390),(51,423),(2,477)],-67,75,'Oak')
        for x in (-66,-34,0,34,73):
            timber(part,(x,0,476),(x,s*52,422),4,surface='Brass')
            timber(part,(x,s*52,422),(x,s*98,389),4,surface='Brass')
        timber(part,(-66,s*94,386),(75,s*94,386),9,surface='Brass')
    timber(part,(-68,0,474),(77,0,474),10)
    for x,peak in ((-61,540),(64,509)):
        turned(part,x,0,[(464,9),(480,9),(484,6),(peak-18,4),(peak-12,6),
                          (peak,.45)],'Brass',8)


def runner(part):
    """Five torn lengths. The border and the weave share every folded edge."""
    rng = Random(145)
    # Distances from either selvedge. Expand the braid into little lozenges.
    bands = [(0,'Velvet'), (5,'Sable'), (7,'Gold'), (9,'Velvet'), (15,'Sable'),
             (20,'Brass'), (22,'Sable'), (27,'Velvet'), (34,'Brass'), (36,'Velvet')]
    threads = [(q-182,m) for q,m in bands]
    threads += [(y,'Velvet') for y in range(-132,133,22)]
    threads += [(182-q,bands[i-1][1]) for i,(q,m) in reversed(list(enumerate(bands)))]
    for left,right in ((0,842),(881,2014),(2170,2900),(3786,4351),(4467,5400)):
        # The carpet was dragged apart across the warp. Teeth at each tear
        # are much longer than the remaining fringe at the entrance and dais.
        cuts = []
        for y,_ in threads:
            start = left+rng.uniform(0,11 if left==0 else 52)*rng.uniform(.15,1.4)
            end = right-rng.uniform(0,17 if right==5400 else 76)*rng.uniform(.15,1.4)
            cuts.append((start,end))
        count = round((right-left-195)/86)*2
        sections = []
        for i in range(-1,count+2):
            # Leave the sides parallel through the longest cuts. Otherwise
            # the loose threads cross where the border narrows to a point.
            index = max(0,min(i,count))
            station = left+80+(right-left-195)*index/count
            row = []
            for (y,_),(start,end) in zip(threads,cuts):
                x = start if i<0 else end if i>count else station
                s = 1 if y>0 else -1
                notch = max(0, 1-abs(station-(left*.36+right*.64+130*s))/102)
                width = 177-29*notch*notch-2*cos(.039*station+s)
                edge = (abs(y)-146)/36 if abs(y)>146 else 0
                braid = 3.6*(index%2) if abs(y) in (160,162) else 0
                v = (y+s*(1 if abs(y)==162 else -1)*braid)*width/182
                ripple = .10*sin(.044*station+y*.017)+.12*cos(.08*y+station*.01)
                curl = (max(0,1-min(i+1,count+1-i)/2)+edge)*rng.uniform(.15,.31)
                row.append((x,v+3*sin(station*.012),.94+ripple+curl))
            sections.append(row)
        for j,(_,material) in enumerate(threads[:-1]):
            part.solid([[(row[k][0],row[k][1],row[k][2]+dz)
                         for k,dz in ((j,0),(j+1,0),(j+1,-1.92),(j,-1.92))]
                        for row in sections],material,.87)


def banner(part):
    """A lead-weighted swallow point on an iron crossbar. Origin at the rod."""
    rng = Random(902)
    for s in (-1,1):
        for material,profile in (
            ('Iron', [(-.1,3),(115,3),(117,5),(121,5),(124,3),(128,3)]),
            ('Brass', [(124,4),(128,4),(132,8),(149,.4)])):
            part.solid([[(r*cos(i*pi/5),s*y,r*sin(i*pi/5)) for i in range(10)]
                        for y,r in profile],material,.85)
    # Keep the heraldry flat in the centre. Heavier flutes fall from the ends.
    for y in (-102,-75,-41,0,41,75,102):
        part.solid([[(x,d+y,z) for x,z in ((4,0),(4,3),(2,5),(-2,5),(-5,2),
                     (-5,-5),(-3,-20),(3,-20))] for d in (-6,6)],'Velvet')
        for d in (-2.2,2.2):
            turned(part,d,y,[(-22,1.65),(-14,1.65)],'Brass',6)
    selvedge = [(112,'Velvet'),(108,'Sable'),(104,'Brass'),(102,'Velvet'),
                (96,'Sable'), (91,'Gold'), (90,'Velvet'), (84,'Velvet'),(78,'Velvet')]
    warp = [(-y,m) for y,m in selvedge]+[(y,'Velvet') for y in range(-76,77,4)]
    warp += [(y,selvedge[i-1][1]) for i,(y,m) in reversed(list(enumerate(selvedge)))]
    depths = [512-.74*abs(y)-rng.uniform(1,18)-rng.choice([0,0,0,0,21,48]) for y,_ in warp]

    def fold(i,z,d):
        y = warp[i][0]
        edge = max(0,(abs(y)-64)/48)
        x = edge*(7*sin(.23*y+z*.006)+2*cos(z*.03))
        sway = max(0,(z-362)/141)
        return x+d+sway*(11+7*sin(y*.08)), y+4*sway, -z

    for j,(_,mat) in enumerate(warp[:-1]):
        part.solid([[fold(k,depths[k] if z is None else z,d)
                     for k,d in ((j,-.6),(j+1,-.6),(j+1,.6),(j,.6))]
                    for z in (14,37,94,161,224,293,362,None)],mat,.89)
    for s in (-1,1):
        crown(part,lambda d,u,v: (s*(1.05+d),u,v-226),'Sable','Gold')


def hoop(part, profile, material, sides):
    # Close each half separately so both sections have planar end faces.
    for start in (0,pi):
        part.solid([[(r*cos(a),r*sin(a),z) for z,r in profile]
                    for a in (start+i*pi/sides for i in range(sides+1))],material,.84)


def chandelier(part):
    """An iron chain descends from the central boss to the four brass stays."""
    for j in range(68):
        a = .5*j*pi+.042*j
        rings = []
        for i in range(11):
            t = i*pi/5
            rings.append([((6+dr)*cos(t)*cos(a)-d*sin(a),
                           (6+dr)*cos(t)*sin(a)+d*cos(a),
                           (11.4+dr)*sin(t)-12-j*18+792)
                          for dr,d in ((-1.4,-1.4),(1.4,-1.4),(1.4,1.4),(-1.4,1.4))])
        part.solid(rings,'Iron',.77)
    turned(part,0,0,[(-498,.8),(-479,7),(-474,4),(-463,5),(-454,14),
                     (-436,14),(-433,8),(-428,7)],'Brass',12)
    hoop(part,[(-671,184),(-671,191),(-668,193),(-651,193),(-649,191),(-649,184)],
         'Brass',32)
    for z in (-670,-652):
        hoop(part,[(z,183),(z,194),(z+1,195),(z+3,194),(z+3,183)],'Gold',32)
    for j in range(16):
        a = j*pi/8
        def spoke(r,z):
            return r*cos(a),r*sin(a),z
        if j%4==0:
            timber(part,spoke(9,-442),spoke(187,-656),5,surface='Iron')
            timber(part,spoke(155,-615),spoke(187,-656),7,surface='Brass')
            turned(part,*spoke(188,-650)[:2],[(-707,.6),(-693,6),(-688,3),
                   (-676,4),(-673,9),(-667,9)],'Iron',8)
        else:
            x,y = spoke(188,-650)[:2]
            turned(part,x,y,[(-651,5),(-645,4),(-642,10),(-641,12),
                              (-638,13),(-637,12),(-639,6)],'Brass',12)
            if j not in (5,11):
                top = -624+7*sin(j*2.4)
                part.solid([[(x+r*cos(i*pi/4),y+r*sin(i*pi/4),z+drip*sin(i*2+j))
                             for i in range(8)] for z,r,drip in
                            ((-640,6,0),(top-4,5.5,0),(top,6,1.6),(top-2,3,.4))],'Wax',.8)
                turned(part,x,y,[(top-3,.74),(top+1,.62)],'Iron',5)
        # A riveted diamond strap interrupts the pair of narrow gilt rims.
        part.solid([[((193+d)*cos(a)-u*sin(a),(193+d)*sin(a)+u*cos(a),z)
                     for u,z in ((-8,-660),(0,-645),(8,-660),(0,-675))]
                    for d in (-2,1.5)],'Iron')
        part.solid([[(r*cos(a)-u*sin(a),r*sin(a)+u*cos(a),z)
                     for u,z in ((-4,-660),(0,-655),(4,-660),(0,-665))]
                    for r in (194,197)],'Gold')


def torch(part):
    """Three splayed feet under a wrought fire basket."""
    for j in range(3):
        a = j*tau/3
        part.solid([[(r*cos(a)-u*sin(a),r*sin(a)+u*cos(a),z)
                     for u,z in ((-4,0),(21,0),(36,4),(40,0),(46,0),(46,8),
                                 (41,12),(24,15),(17,23),(11,46),(-4,44))]
                    for r in (-4,4)],'Iron',.76)
    turned(part,0,0,[(7,10),(18,12),(23,9),(37,9),(40,13),(44,13),
                     (51,7),(66,5),(173,5),(181,8),(186,8),(191,6),(205,10),
                     (212,15),(217,15),(220,12)],'Iron',10)
    for z,r in ((43,13),(60,7),(168,6),(184,9),(212,15)):
        turned(part,0,0,[(z-1,r-.5),(z,r+1),(z+3,r+1),(z+4,r-.5)],'Brass',10)
    for j in range(8):
        a = j*pi/4
        part.solid([[((r+d)*cos(a)-u*sin(a),(r+d)*sin(a)+u*cos(a),h)
                     for u,d in ((-2,0),(0,-2),(2,0),(0,2))]
                    for r,h in ((10,210),(18,222),(23,241),(24,247),(27,254))], 'Iron')
    hoop(part,[(239,20),(239,25),(241,26),(245,25),(245,20)],'Brass',12)
    turned(part,0,0,[(216,11),(220,15),(227,16),(230,8)],'Soot',12)
    timber(part,(-11,-3,226),(8,4,231),5,6,'Soot')
    timber(part,(-6,8,231),(5,-7,234),4,6,'Soot')
