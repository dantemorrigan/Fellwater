"""Hearth chapel furnishings. Coordinates in centimetres from the west door."""
from math import cos, pi, radians, sin, tau

from chapel_blender import Section, jitter


def turned(part, x, y, profile, material, sides=48):
    angles = [(k + .5) * tau / sides for k in range(sides)]
    part.solid([[(x + r*cos(a), y + r*sin(a), z) for a in angles]
                for z, r in profile], material, jitter(.76, 1))


def plinth(part, x, y, courses, material):
    rings = []
    for z, w, d in courses:
        c = min(w, d) * .14
        rings.append([(x + u, y + v, z) for u, v in
                      ((-w+c,-d), (w-c,-d), (w,-d+c), (w,d-c),
                       (w-c,d), (-w+c,d), (-w,d-c), (-w,-d+c))])
    part.solid(rings, material, jitter(.78, 1))


def foliate_boss(part, frame, radius, material):
    """A quatrefoil in low relief, repeated on the pew ends and the altar."""
    for angle in (0, pi/2, pi, -pi/2):
        part.solid([[frame(depth,
                           r*cos(angle) - width*side*sin(angle),
                           r*sin(angle) + width*side*cos(angle))
                     for depth, side in ((-.6,-1), (.6,-.96), (1.7,0), (.6,.96), (-.6,1))]
                    for r, width in ((.09*radius,.12*radius), (.62*radius,.38*radius),
                                     (.85*radius,.26*radius), (radius,.04*radius))],
                   material, .95)
    part.solid([[frame(depth, size*radius*cos(k*pi/5), size*radius*sin(k*pi/5))
                 for k in range(10)] for depth,size in ((-.2,.27), (1.9,.31), (2.5,.18))],
               material, .88)


def cross(part):
    # Rolled brass edging and a circular nimbus over the carved oak.
    x, z = 1135, 241
    turned(part, x, 0, [(113.7,21), (116,21), (119,17), (120,15), (124,15),
                         (128,10), (133,9), (135,11), (137,10)], 'Iron')
    turned(part, x, 0, [(119,16.5), (121,16.5)], 'Brass')
    for start in range(4):
        angles = [start*pi/2 + k*pi/80 for k in range(41)]
        part.solid([[(x + dx, r*cos(a), z + r*sin(a)) for dx, r in
                     ((-2.5*cos(t*tau/24),30+3*sin(t*tau/24)) for t in range(24))]
                    for a in angles], 'Brass', .78)

    for a in (0, pi, pi/2, -pi/2):
        def ray(d, radius, across):
            return x + d, radius*cos(a) - across*sin(a), z + radius*sin(a) + across*cos(a)

        profile = [(-.4,7), (12,7), (15,6.8), (17,6.2), (20,5.5)]
        if a < 0:
            profile += [(95,6), (100,7), (110,7)]
        else:
            profile += [(39,5.5),(42,5.7),(44,6.3),(45,7),(45.8,9.4),(46.6,10),(49,10),
                        (50,9.6),(51,8.8),(53,10.4),(55,11),(57,10.4),(58.4,9.1),
                        (59.4,7.2),(60,5.2),(62,4.4),(65,3),(67,1.8),(68,.6)]
        rim = [(sx*(3+cos(i*pi/12)),sy*(.82+.18*sin(i*pi/12)))
               for sx,sy in ((1,1),(-1,1),(-1,-1),(1,-1))
               for i in (range(7) if sx==sy else range(6,-1,-1))]
        part.solid([[ray(d, r, s*w) for d,s in rim]
                    for r,w in profile], 'Oak', .84)
        for sign in (-1, 1):
            part.solid([[ray(d, r, sign*.68*w + h) for d,h in
                         ((-4.65,-.42), (-4.65,.42), (-3.8,.42), (-3.8,-.42))]
                        for r,w in profile[1:-1]], 'Brass', .89)
        if a >= 0:
            foliate_boss(part, lambda d,u,v: ray(-4-d,54+u,v), 5.8, 'Brass')
    part.solid([[(x+dx, r*cos(k*pi/40), z+r*sin(k*pi/40)) for k in range(80)]
                for dx,r in ((1,13), (-5,13), (-6,12), (-6.5,10))], 'Iron')
    foliate_boss(part, lambda d,u,v: (x-6.5-d,u,z+v), 10, 'Brass')


def arcade(part):
    """Blind lancets across the west face of the table tomb."""
    for i in range(-3, 4):
        y = 28*i
        for side in (-1, 1):
            # Two centres, meeting in a point rather than a semicircle.
            part.solid([[(1060+dx, y+side*(r*cos(a)-14), 69+r*sin(a))
                         for dx,r in ((2,25.5), (-3,25.5), (-5,27), (-5,29),
                                      (-3,30.5), (2,30.5))]
                        for a in (k*pi/30 for k in range(11))], 'Dressed', .87)
        if i not in (-3, 2):
            foliate_boss(part, lambda d,u,v: (1061-d,y+u,63+v), 9, 'Dressed')
    for y in range(-98, 99, 28):
        turned(part, 1059, y, [(34,5), (38,5), (40,3), (42,3.7), (44,3),
                               (63,3), (65,4), (67,4), (68,5), (70,5)], 'Dressed')


def candle(part, x, y, base, wick, stem):
    if stem:
        turned(part, x, y, [(base-.2,9), (base+1,9), (base+2,7), (base+3,7),
                             (base+5,3), (base+6,2), (base+stem*.53,2),
                             (base+stem*.61,4), (base+stem*.69,2), (base+stem-4,2),
                             (base+stem-2,6), (base+stem,7), (base+stem+.6,6.6),
                             (base+stem+.2,5)], 'Brass')
        base += stem
    top = wick - 1.2
    r = 3.5 if stem else 2.7
    # The uneven wax rim folds into a shallow pool around the charred wick.
    angles = [k*tau/56 for k in range(56)]
    profile = [(base-.25,r+.16,0),(base+.16,r+.28,0),(base+.5,r+.11,0),
               (top-1.4,r,0),(top-.52,r+.04,.8),(top-.15,r,1),(top,r-.22,1),
               (top-.04,r-.51,1),(top-.82,r-1,.42),(top-1,r-1.44,.08),(top-1.08,.62,0)]
    part.solid([[(x+rad*cos(a),y+rad*sin(a),h+wave*(.38*sin(3*a+x)+.2*cos(5*a+y)))
                 for a in angles] for h,rad,wave in profile], 'Dressed', .98)
    part.solid([[(x+dx+radius*cos(a),y+radius*sin(a),h) for a in angles[::4]]
                for h,dx,radius in ((top-1.23,0,.22),(top+.14,.12,.18),(wick-.21,.43,.16),
                                    (wick,.65,.2),(wick+.04,.72,.12))], 'Soot')
    for theta, length in ((.5,.42), (2.6,.57), (3.15,.84), (4.1,.35)):
        a = theta + sin(x+y)
        low = top - max(1.7, length*(top-base))
        turned(part, x+(r-.14)*cos(a),y+(r-.14)*sin(a),
               [(low,.12),(low+.09,.32),(low+.3,.51),(low+.54,.54),(low+.74,.48),
                (top-.78,.33),(top-.65,.26)],'Dressed',20)


def sanctuary(part):
    plinth(part, 1107, 0, [(14,59,117), (25,59,117), (30,54,112),
                            (32,54,112), (35,51,109)], 'Fellstone')
    plinth(part, 1107, 0, [(34,46,105), (99,46,105)], 'Lime')
    arcade(part)
    plinth(part, 1107, 0, [(95,48,108), (97,52,111), (100,53,111),
                            (102,58,117), (104,58,117)], 'Dressed')
    plinth(part, 1107, 0, [(103,60,120), (111,60,120), (114,57,117)], 'Dressed')
    cross(part)
    candle(part, 1080, 72, 114, 159, 25)
    for x,y,wick,stem in ((1102,91,146,22), (1098,-88,151,25),
                          (1074,-74,122,0), (1085,-63,132,0), (1084,53,126,0)):
        candle(part, x, y, 114, wick, stem)

    # Votive stand just below the sill facing the village.
    plinth(part, 364, -315, [(-1,42,28), (8,42,28), (12,38,24)], 'Greenstone')
    for x in (336, 393):
        turned(part, x, -315, [(11,16), (19,16), (23,12), (101,12), (103,14),
                               (107,12), (111,14), (113,15), (118,18)], 'Fellstone')
    plinth(part, 364, -315, [(117,43,25), (121,46,27), (128,46,27), (130,44,25)], 'Dressed')
    candle(part, 365, -310, 130, 162, 16)
    for x,y,wick in ((342,-322,145), (336,-316,140), (346,-308,136),
                     (380,-304,142), (392,-321,137)):
        candle(part, x, y, 130, wick, 0)


def font(part):
    x, y = 182, -211
    turned(part, x, y, [(-2,49), (7,49), (11,43), (14,43), (19,33),
                         (22,33), (25,27)], 'Greenstone')
    turned(part, x, y, [(24,23), (28,23), (32,18), (51,18), (54,21),
                         (56,20), (59,22), (63,27)], 'Fellstone')
    # Keep the chip on the lip of the dry bowl.
    angles = [k*tau/96 for k in range(96)]
    part.solid([[(x+r*cos(a), y+r*sin(a), z - (max(0,6-abs(i-90)*2) if z>88 else 0))
                 for i,a in enumerate(angles)]
                for z,r in ((61,25), (66,34), (71,42), (87,42), (89,44),
                            (94,44), (96,41), (96,34), (93,32), (75,24), (71,18))],
               'Dressed', .84)
    for i in range(8):
        a = i*pi/4
        turned(part, x+19*cos(a), y+19*sin(a),
               [(24,6), (28,6), (32,4), (53,4), (56,5), (59,6), (63,7)], 'Dressed')
        def facet(d, u, v):
            return x+(41.8+d)*cos(a)-u*sin(a), y+(41.8+d)*sin(a)+u*cos(a), 79+v
        foliate_boss(part, facet, 7, 'Fellstone')


def pew(part, x, y, yaw, broken=False, fallen=False):
    a = radians(yaw)

    def point(u, v, z):
        if fallen:
            u,z = -z+34,u+37
        return x+u*cos(a)-v*sin(a), y+u*sin(a)+v*cos(a), z

    def board(profile, left, right, shade):
        part.solid([[point(u,v,z) for u,z in profile] for v in (left,right)], 'Oak', shade)

    # Poppyhead ends, with a scalloped foot and a raked rear stile.
    cheek = [(-34,-.8), (-15,-.8), (-12,6), (-6,10), (5,10), (11,6), (14,-.8),
             (29,-.8), (30,6), (25,10), (23,39), (25,48), (21,52), (12,53),
             (5,58), (1,66), (-6,69), (-13,72), (-17,78), (-17,87),
             (-13,91), (-13,96), (-18,100), (-23,101), (-24,106), (-28,110),
             (-32,106), (-33,101), (-38,99), (-41,94), (-40,91), (-36,87),
             (-35,80), (-30,45), (-30,10), (-34,7)]
    for side in (-1,1):
        v = 74*side
        board(cheek, v-3.5, v+3.5, jitter(.64,.93))
        foliate_boss(part, lambda d,u,h: point(-27+u, v+side*(3.5+d), 94+h),
                     8, 'Oak')
        for u,z in ((-3,20), (-21,43), (-25,74)):
            part.solid([[point(u+r*cos(k*pi/4), v+side*t, z+r*sin(k*pi/4))
                         for k in range(8)] for r,t in ((1.5,3), (1.4,4), (.7,4.7))],
                       'Iron', .78)
    board([(-6,15), (1,15), (1,24), (-6,24)], -79, 79, .64)
    board([(-24,39), (-2,39), (-1,40), (-1,45), (-23,45), (-24,44)], -72,72,.79)
    board([(-29,46), (-24,46), (-27,62), (-32,62)], -72,72,.66)
    if broken:
        # Matching split surfaces on the rail and the torn-out section.
        part.solid([[point(u, v, z) for u,v in
                     ((-34,-72),(-28,-72),(-28,-14),(-30,-24),(-31,-16),(-34,-19))]
                    for z in (67,80)], 'Oak', .58)
        part.solid([[point(58+u, v, z) for u,v in
                     ((-3,-19),(0,-16),(1,-24),(3,-14),(3,72),(-3,72))]
                    for z in (-.2,12.8)], 'Oak', .6)
        board([(1,39),(22,39),(23,44),(22,45),(1,45)], -72,-12,.79)
        board([(-20,34),(18,34),(18,39),(-20,39)], -27,-21,.65)
        board([(29,-.6),(49,-.6),(49,5),(28,5)], -11,72,.74)
    else:
        board([(-34,66),(-28,66),(-30,80),(-36,80)], -72,72,.76)
        board([(-37,79),(-27,79),(-27,82),(-29,84),(-36,84),(-37,83)], -72,72,.91)
        board([(0,39),(22,39),(23,44),(22,45),(0,45)], -72,72,.8)


def build():
    part = Section('VespersFurnishings')
    sanctuary(part)
    font(part)
    pew(part, 330, -190, -3)
    pew(part, 474, -194, 4, broken=True)
    pew(part, 607, -189, 0)
    pew(part, 748, -192, -2)
    pew(part, 341, 202, -9, fallen=True)
    pew(part, 474, 192, 2)
    pew(part, 609, 189, 0)
    pew(part, 738, 198, 6, broken=True)
    return part
