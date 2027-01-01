"""The winter settlement, in metres. The lodges face local -Y, the sun court -X.

The five collections are separate building masters in Titans.blend. Keep the
front step and the court threshold at their original pivots when exporting.
"""
from math import cos, pi, sin, tau
from random import Random

import bpy
from mathutils import Vector

from chapel_blender import PALETTE, Section


class Lodge(Section):
    def __init__(self, label):
        super().__init__(label)
        self.scatter = Random(label).uniform

    def sweep(self, rows, finish='Wood', light=.8):
        self.solid([[(100*x,100*y,100*z) for x,y,z in row] for row in rows], finish, light)

    def timber(self, a, b, r, finish='Wood', tip=1., n=8):
        # The small variation in radius follows each log from end to end.
        axis = (Vector(b)-Vector(a)).normalized()
        u = axis.orthogonal().normalized()
        v = axis.cross(u)
        ring = []
        for j in range(n):
            t = (j+.5)*tau/n
            w = self.scatter(.935,1.04) if finish=='Wood' else 1.
            ring.append((u*cos(t)+v*sin(t))*r*w)
        profile = ((0,.84),(.031,1.),(.94,tip),(1,.85*tip)) if r>.115 else ((0,1.),(1,tip))
        self.sweep([[Vector(a).lerp(Vector(b),t)+k*d for d in ring] for t,k in profile],
                   finish,self.scatter(.58,.96))

    def strap(self, points, r=.038, finish='Rust'):
        for a,b in zip(points,points[1:]):
            self.timber(a,b,r,finish,n=6)

    def stone(self, p, x, y, z, w, d, h, finish='Granite'):
        # Eight arrises, chipped individually. Recess the two bedding faces.
        corners = [(-.5,-.33),(-.39,-.5),(.35,-.5),(.5,-.31),
                   (.5,.36),(.39,.5),(-.42,.5),(-.5,.32)]
        self.sweep([[p(x+w*(u*k+self.scatter(-.023,.023)),
                       y+d*(v*k+self.scatter(-.027,.027)),z+h*(t+self.scatter(-.021,.021)))
                     for u,v in corners] for t,k in ((0,.86),(.12,1.),(.87,.97),(1,.88))],
                   finish,self.scatter(.48,.98))

    def course(self, p, left, right, depth, z, rise, span):
        x = left
        while x<right-.01:
            w = min(right-x,span*self.scatter(.65,1.22))
            if right-x-w<span*.47:
                w = right-x
            self.stone(p,x+w*.5,0,z,w+.039,depth*self.scatter(.93,1.09),rise,
                       'Granite' if self.scatter(0,1)>.18 else 'Archivolt')
            x += w


def plane(x,y,angle):
    # U along the facade, V towards the viewer.
    a,b = cos(angle),sin(angle)
    return lambda u,v,z: (x+u*a+v*b,y+u*b-v*a,z)


def shutter(part,p,c,z,lit,w=.55):
    # Oiled horn lights behind a grille of crossed copper straps.
    def panel(y,left,right,height,finish):
        part.sweep([[p(c+x,v,z+t) for x,t in ((left,-height),(right,-height),
                    (right,height),(left,height))] for v in (y-.08,y)],finish)
    panel(.24,-w-.12,w+.12,.53,'Dark')
    panel(.251,-w,w,.39,'Ember' if lit else 'Wood')
    for sign in (-1,1):
        part.timber(p(c+sign*w,.28,z-.53),p(c+sign*w,.28,z+.53),.085)
        part.timber(p(c-w-.23,.31,z+sign*.44),p(c+w+.23,.31,z+sign*.44),.102)
        part.strap([p(c+sign*w,.282,z),p(c,.282,z-.39),
                    p(c-sign*w,.282,z),p(c,.282,z+.39)],.027)
        if not lit or sign==1:
            for j in range(3):
                u = sign*(w+.16+.125*j)
                panel(.271,u-.059,u+.059,.39,'Wood')
            for t in (-.24,.24):
                part.timber(p(c+sign*(w+.06),.311,z+t),p(c+sign*(w+.52),.311,z+t),.034,'Rust')
    part.timber(p(c,.312,z-.44),p(c,.312,z+.44),.052)
    part.timber(p(c-w-.22,.295,z+.55),p(c+w+.16,.302,z+.56),.072,'Snow',.63)


def porch(part,p,c,high):
    def f(x,y,z):
        return p(x+c,y,z)
    for j in range(9):
        x = (j-4)*.15
        part.sweep([[f(x+dx,y,t) for dx,t in
                     ((-.071,.09),(.071,.09),(.071,2.26),(-.071,2.26))]
                    for y in (.15,.36)],'Wood',.48+j%4*.14)
    for z in (.44,1.24,2.02):
        part.timber(f(-.71,.387,z),f(.53,.387,z+.021),.055,'Rust')
        for x in (-.5,-.27,.16,.45):
            part.timber(f(x,.4,z),f(x,.47,z),.036,'Brass')
    for s in (-1,1):
        part.timber(f(s*.79,.36,-.58),f(s*.79,.36,2.5),.16)
        part.timber(f(s*1.12,1.62,-.61),f(s*1.12,1.62,2.42),.151,tip=.82)
        part.timber(f(s*1.12,1.62,1.41),f(s*.58,1.62,2.28),.094)
        part.timber(f(s*1.12,1.62,1.57),f(s*1.12,.82,2.34),.081)
        for z in (.24,1.65,2.12):
            part.timber(f(s*1.12,1.62,z),f(s*1.12,1.62,z+.105),.156,'Rust')
        top = 3.98 if high else 3.47
        part.timber(f(s*1.47,1.95,2.04),f(-s*.31,1.95,top+.31),.109)
        for finish,lift,depth in (('Wood',0,.17),('Snow',.13,.27)):
            part.sweep([[f(s*u,d,top+.01*d+z+lift)
                         for u,z in ((0,0),(1.48,-top+2.),(1.48,-top+2.+depth),
                                     (1.32,-top+2.+depth+.17),(.12,depth-.08),(0,depth))]
                        for d in (-.92,.27,1.72,1.94)],finish)
    part.timber(f(-1.34,1.66,2.22),f(1.34,1.66,2.22),.143)
    part.timber(f(0,1.76,2.22),f(0,1.76,top),.091)
    for j in range(3):
        part.stone(f,0,.54+j*.42,-.41,1.88+.11*j,.56,.83-.138*j)


def shell(part, kind, half, span, plate):
    # A battered boulder base with lime packing behind the rough courses.
    footing = 1.08 if kind=='StoneCroft' else .89
    part.sweep([[ (s*(half+w), t*(span+w), z) for s,t in ((-1,-1),(1,-1),(1,1),(-1,1))]
                for z,w in ((-1,.12),(footing,-.05),(plate,-.095))],'Dark')
    for side in (-1,1):
        long = plane(0,side*span,0 if side<0 else pi)
        end = plane(side*half,0,side*pi/2)
        for p,extent in ((long,half),(end,span)):
            z = -.54
            for h in (.54,.39,.35,footing-.74):
                part.course(p,-extent,extent,.69-z*.19,z,h+.024,.97)
                z += h
        layers = round((plate-footing)/.27)
        rise = (plate-footing)/layers
        for row in range(layers+1):
            z = footing+row*rise
            for p,extent,off in ((long,half,0.),(end,span,-.113)):
                a,b = part.scatter(.25,.49),part.scatter(.29,.46)
                part.timber(p(-extent-a,0,z+off),p(extent+b,.009,z+off+.012),
                            rise*.61,tip=part.scatter(.87,1.),n=11)
        for row in range(1,5 if kind=='Smokehouse' and side>0 else 3):
            z = plate+row*.238
            part.timber(long(-half-.17,0,z),long(half+.15,0,z),.151,n=10)
        for x in (-half+.42,half-.42):
            part.timber(long(x,.206,.81),long(x,.186,plate+.07),.155)
            for z in (1.16,plate-.26):
                part.timber(long(x,.212,z),long(x,.212,z+.128),.17,'Rust')
        shutter(part,end,0,1.79,side<0 or kind=='WolfLodge',.65)
        shutter(part,long,-2.52,1.78,side<0)
        if kind!='Smokehouse':
            shutter(part,long,2.48,1.76,True,.44)
        if side<0:
            porch(part,long,-.17,kind=='WolfLodge')


def mantle(part,kind,half,span,plate,peak):
    # A convex roof on the lodge and an off-centre hipped ridge on the kiln.
    lodge = kind=='WolfLodge'
    kiln = kind=='Smokehouse'
    ridge = .68 if kiln else 0
    reach = half+.84
    def roof(x,t,sign):
        # t runs from the ridge to the fascia. Hip both ends of the kiln.
        cut = (1-abs(t))*1.68 if kiln else 0
        sag = (.24 if lodge else .095)*(1-(x/reach)**2)
        bend = (.23 if kiln else -.27 if lodge else -.14)*sin(t*pi)
        return (x*(1-cut/reach),ridge+t*(sign*(span+.89)-ridge),
                peak+(plate-peak-.64)*t+bend-sag)

    for s in (-1,1):
        # The eaves have real thickness, icicles and snow hanging beyond
        # individually pegged rafters. Dark slate shows through the lip.
        for j in range(28):
            x = (j/14-1)*reach
            part.sweep([[Vector(roof(u,t,s))+Vector((0,0,z)) for u,z in
                         ((x,-.159),(x+reach/14,-.159),(x+reach/14,.019),(x,.019))]
                        for t in (0,.26,.51,.74,1.)],'Roof',part.scatter(.53,.91))
        snow = []
        for j in range(49):
            x = (j/24-1)*(reach-.035)
            lit = sin(2.21*x+.87*s)*.047+cos(3.9*x)*.041
            lip = 1.004+.012*sin(4*x)+.005*cos(9*x)
            drift = .29+lit-.066*s
            row = []
            for t,z in ((-.007,-.046),(-.007,.28),(.042,.36),(.27,drift+.05),
                        (.57,drift-.04),(.79,drift),(.948,drift+.09),(lip-.019,drift+.02),
                        (lip,drift-.04),(lip+.004,.05),(lip,-.093),(.83,-.12),(.45,-.12)):
                u,v,w = roof(x,t,s)
                row.append((u,v,w+z))
            snow.append(row)
        part.sweep(snow,'Snow')
        for j in range(15):
            x = (j/7-1)*(reach-.16)
            def rib(t):
                u,v,w = roof(x,t,s)
                return u,v,w-.183
            part.strap([rib(t) for t in (0,.27,.55,.77,1.052)],.113,'Wood')
            tail = rib(1.021)
            part.timber(tail,Vector(tail)+Vector((0,.037*s,0)),.091,'Brass')
            if j%4 in (1,2):
                for i in range(4):
                    u,v,w = roof(x+part.scatter(-.27,.26),.996,s)
                    part.timber((u,v,w+.08),(u+.002,v+.032*s,w-part.scatter(.17,.68)),
                                part.scatter(.022,.069),'Snow',.038,6)
        u,v,w = roof(-reach,.965,s)
        part.timber((u,v,w-.31),(-u,v,w-.31),.122)
        # End grain, boarded gables and the raised crossed verge timbers.
        if kiln:
            gx = s*(reach-1.68)
            part.sweep([[(s*reach,-span-.89,plate-.64+dz),(gx,ridge,peak+dz),
                         (s*reach,span+.89,plate-.64+dz)] for dz in (-.17,.21)],'Snow')
            part.sweep([[(s*u,v,z) for v,z in [(-span,plate-.2),(span,plate-.2),
                        (2.18,plate+1.62),(-1.71,plate+1.62)]] for u in (half-.42,half)],'Wood')
            for sign in (-1,1):
                part.timber((gx,ridge,peak+.17),(s*reach,sign*(span+.89),plate-.51),.161)
        else:
            end = plane(s*half,0,s*pi/2)
            for j in range(-17,18):
                u = j*span/17
                top = roof(half,abs(u)/(span+.89),s)[2]
                if top>plate+.01:
                    part.sweep([[end(t,d,z) for t,z in ((u-.10,plate-.28),(u+.10,plate-.28),
                                (u+.10,top),(u-.10,top))] for d in (-.102,.06)],'Wood',part.scatter(.39,.84))
            part.timber(end(0,.19,plate-.19),end(0,.19,peak),.16)
            part.timber(end(-span-.42,.19,plate),end(span+.42,.19,plate),.19)
            for sign in (-1,1):
                part.timber(end(sign*(span-.01),.22,plate-.11),end(0,.22,plate+1.81),.121)
                x = s*(reach-.069)
                part.strap([roof(x,t,sign) for t in (1.02,.73,.48,.22,.02)],.14,'Wood')
                start = roof(x,.26,sign)
                part.timber(start,(x,-sign*.71,peak+.94),.137,tip=.66)
                part.timber((x,-sign*.68,peak+.9),(x,-sign*.84,peak+1.08),.088,'Brass',.64)
            if lodge:
                shutter(part,end,0,plate+1.43,True,.44)
    length = reach-(1.68 if kiln else 0)
    part.timber((-length-.36,ridge,peak+.27),(length+.36,ridge,peak+.27),.21)
    for q in (-1,1):
        x = q*length
        part.timber((x-.081,ridge,peak+.27),(x+.081,ridge,peak+.27),.23,'Rust')
        if lodge:
            part.strap([(x,ridge,peak+.26),(x+q*.42,ridge,peak+.36),
                        (x+q*.71,ridge,peak+.78),(x+q*.68,ridge,peak+1.27),
                        (x+q*.49,ridge,peak+1.52)],.127,'Wood')
            part.timber((x+q*.52,ridge,peak+1.48),(x+q*.18,ridge,peak+1.67),.133,'Brass',.11)


def flue(part,x,y,bottom,top,width):
    # Soot-black vents. Stand the capstone clear on four small shoulders.
    p = plane(x,y,0)
    part.stone(p,0,0,bottom,width,width,top-bottom,'Ashlar')
    for j in range(6):
        part.stone(p,0,0,top-1.5+.25*j,width+.18*(j%2),width+.06,.27)
    for i in (-1,1):
        for j in (-1,1):
            part.stone(p,i*width*.39,j*width*.34,top-.1,.19,.21,.43)
    part.stone(p,0,0,top+.28,width*1.39,width*1.33,.19,'Roof')
    part.stone(p,0,0,top+.45,width*1.33,width*1.27,.135,'Snow')


def home(collection,name,half,span,plate,peak):
    walls = Lodge(name+' | winter timbers')
    shell(walls,name,half,span,plate)
    if name=='StoneCroft':
        flue(walls,-half+.78,.69,3.,peak+.22,.79)
        # Diagonal braces below the projecting, windward end of the ridge.
        for s in (-1,1):
            walls.timber((-half,s*2.21,.17),(-half-.96,s*2.39,plate+.31),.121)
            walls.timber((-half-.91,s*2.39,plate-.3),(-half-.91,s*2.39,plate-.18),.143,'Rust')
    elif name=='Smokehouse':
        flue(walls,half-.82,-1.7,.61,peak+.79,1.38)
        # A small curing rack tight to the south wall.
        for x in (1.57,3.24):
            walls.timber((x,-span-.86,-.32),(x,-span-.79,2.02),.087)
            walls.timber((x,-span-.78,1.71),(x,-span,2.34),.071)
        for z in (.36,1.15,1.97):
            walls.timber((1.45,-span-.77,z),(3.47,-span-.77,z+.06),.094)
        for j in range(7):
            x = 1.79+.192*j
            walls.timber((x,-span-.68,.19),(x+.08,-span-.23,1.57+j%3*.11),.114,tip=.67)
    else:
        flue(walls,half-1.62,1.38,2.9,peak-.45,1.15)
        # The gable frame carries paired, banded tusks above the loft.
        for q in (-1,1):
            x = (half+.32)*q
            for side in (-1,1):
                curve = [(x+.03*q,side*y,z+plate) for y,z in
                         ((1.37,-.12),(1.36,.49),(1.2,1.18),(.96,1.78),(.52,2.28))]
                for j,(a,b) in enumerate(zip(curve,curve[1:])):
                    walls.timber(a,b,.143-.023*j,'Bone',.22 if j==3 else .88)
                walls.timber(curve[0],(curve[0][0],curve[0][1],plate+.19),.171,'Brass')
    walls.finish(collection)
    rafters = Lodge(name+' | snow and split rafters')
    mantle(rafters,name,half,span,plate,peak)
    rafters.finish(collection)


def lathe(part,x,y,profile,finish,n=16):
    part.sweep([[(x+r*cos(i*tau/n),y+r*sin(i*tau/n),z) for i in range(n)]
                for z,r in profile],finish)


def terrace(collection):
    floor = Lodge('Processional steps and cairn wall')
    # Continuous walking core. Each step rises 15 cm to the ring.
    lathe(floor,6.6,0,[(-1.2,5.82),(.71,5.62),(.88,5.47)],'Ashlar',32)
    for j in range(6):
        u = -2.43+.49*j
        l = 2.53-.066*j
        z = .143+j*.15
        floor.sweep([[(x,y,t) for x,y in ((u,-l),(3.2,-l),(3.2,l),(u,l))]
                     for t in (-.59,z)],'Granite')
        for i in range(5):
            y = (i-2)*.4*l
            floor.stone(plane(u+.25,y,0),0,0,z-.087,.547,.4*l,.098,'Archivolt')
    for i in range(32):
        a = i*tau/32
        def arc(t,r,z):
            return 6.6+r*cos(a+t),r*sin(a+t),z
        for low,high,z,mat in [(1.2,3.6,.915,'Granite'),(3.6,3.73,.923,'Brass'),
                              (3.73,5.44,.94,'Archivolt')]:
            floor.sweep([[arc(t,r,h) for r,h in ((low,.82),(high,.82),(high,z),(low,z))]
                         for t in (-.096,.096)],mat,.51+i%5*.105)
        if abs(i-16)>=3:
            p = plane(6.6+5.47*cos(a),5.47*sin(a),a+pi/2)
            floor.stone(p,0,0,-1.1,1.22,1.01,2.25)
            if i not in (4,5,6,7,8,12,18,21,22,23,24):
                floor.stone(p,0,0,1.1,1.15,.81,.78)
                floor.stone(p,0,0,1.83,1.18,.9,.16,'Snow')
    for side in (-1,1):
        p = plane(-1.,side*2.48,0)
        for i in range(5):
            floor.stone(p,-1.12+i*.75,0,-.64,.82,.77,1.61+i*.19)
            floor.stone(p,-1.12+i*.75,0,.95+i*.19,.87,.81,.16,'Snow')
    # Three shallow dishes in the paved centre receive the offerings.
    lathe(floor,6.6,0,[(.86,1.25),(.99,1.23),(1.06,.97)],'Granite')
    for a in (0.,tau/3,2*tau/3):
        x,y = 6.6+.51*cos(a),.51*sin(a)
        lathe(floor,x,y,[(1.06,.21),(1.11,.19),(1.19,.38),(1.26,.41)],'Brass')
        lathe(floor,x,y,[(1.25,.32),(1.274,.34)],'Ember')
    floor.finish(collection)


def shrine(collection):
    terrace(collection)
    pylons = Lodge('The broken hour | inclining uprights')
    # Turn the opening towards the pass. A clear aisle runs from the stairs
    # under the ring. Two long horns converge behind it without meeting.
    p = plane(6.6,0,-pi/4)
    for side in (-1,1):
        for u,v,z,w,d,h in [(4.22,0,.16,2.39,2.66,1.51),(4.22,0,1.54,2.13,2.21,1.33),
                            (4.25,0,2.73,2.27,2.32,.45),(4.32,0,3.07,1.61,1.93,3.74),
                            (4.34,0,6.59,2.04,2.14,.48),(4.42,0,6.99,1.86,1.91,2.73)]:
            pylons.stone(p,side*u,v,z,w,d,h)
        for h in (3.11,6.79,7.6,8.41):
            pylons.stone(p,side*4.31,.06,h,2.03,2.18,.18,'Brass')
        crown = [(8.19,4.41,.96),(9.81,4.55,.91),(11.21,4.16,.83),
                 (12.72,3.63,.66),(14.05,2.84,.52),(15.03,1.79,.35),(15.67,.63,.043)]
        if side<0:
            crown = crown[:4]+[(13.11,3.28,.52)]
        pylons.sweep([[p(side*(u+a*w),-.33+b*w,z) for a,b in
                       ((-1,-.65),(-.61,-1),(.81,-1),(1,-.63),(1,.62),(.65,1),(-.66,1),(-1,.56))]
                      for z,u,w in crown],'Granite')
        pylons.strap([p(side*(u+.9*w),-.04,z) for z,u,w in crown],.104,'Snow')
        # A sun mark picked out in driven bronze staples on both uprights.
        for off in (-.39,.39):
            pylons.timber(p(side*4.31+off,1.,3.36),p(side*4.31+off,1.,6.55),.069,'Rust')
        for offset in (3.88,4.88,5.88):
            pylons.strap([p(side*4.31+du,1.047,offset+dz) for du,dz in
                          ((0,-.49),(.38,0),(0,.49),(-.38,0),(0,-.49))],.048,'Brass')
            pylons.timber(p(side*4.31,.96,offset),p(side*4.31,1.08,offset),.122,'Ember')
        for j in range(3):
            h = (1.31,2.75,1.86)[j]
            x = side*(3.47+.51*j)
            pylons.timber(p(x,1.18,6.84),p(x,1.22,6.84-h),.028,'Rust')
            pylons.timber(p(x,1.22,6.9-h),p(x,1.22,6.48-h),.079,'Brass',2.76)
    # Eroded upright stones behind the opening, interrupted to preserve
    # negative space beneath the sun and around the top of the two horns.
    for i,h in [(-89,3.51),(-67,5.45),(-44,5.86),(-17,3.71),(1,4.33),
                (27,5.69),(56,6.72),(81,5.94),(108,3.94),(134,4.51),
                (155,3.67),(205,2.82),(236,3.37)]:
        a = i*pi/180
        q = plane(6.6+5.59*cos(a),5.59*sin(a),a+pi/2)
        pylons.stone(q,0,0,.73,1.05,1.29,h-.61)
        pylons.stone(q,0,0,h,1.47,1.58,.32,'Archivolt')
        pylons.stone(q,0,0,h+.26,1.42,1.59,.21,'Snow')
        pylons.timber(q(0,.69,1.62),q(0,.69,h-.04),.058,'Brass')
    pylons.finish(collection)

    solar = Lodge('Sun wheel | bronze teeth and hanging gnomon')
    def polar(r,a,d):
        return p(r*cos(a),1.19+d,9.04+r*sin(a))
    def hoop(r,w,d,depth,n,mat):
        for j in range(n):
            a,b = (j+.003)*tau/n,(j+.997)*tau/n
            solar.sweep([[polar(r+u*w,t,d+v*depth) for u,v in
                          ((-1,-.75),(-.72,-1),(.72,-1),(1,-.75),(1,.74),(.72,1),(-.72,1),(-1,.74))]
                         for t in (a,(a+b)/2,b)],mat)
    hoop(3.64,.296,0,.21,36,'Rust')
    hoop(3.85,.069,.21,.08,36,'Brass')
    hoop(3.48,.053,.21,.083,36,'Brass')
    hoop(3.61,.029,.221,.044,36,'Ember')
    hoop(2.51,.104,.07,.13,32,'Brass')
    hoop(1.16,.17,.08,.19,24,'Rust')
    hoop(1.16,.074,.26,.09,24,'Brass')
    for i in range(32):
        a = (i+.5)*tau/32
        r = 1.14 if i%4==0 else 1.72 if i%2==0 else 2.31
        solar.sweep([[polar(u,t,v) for u,t in
                      ((3.55,a-.069),(2.49,a-.051),(r,a+.041),(2.44,a+.039),(3.55,a+.068))]
                     for v in (-.12,.15)],'Brass' if i%2==0 else 'Rust')
        solar.timber(polar(3.72,a,.149),polar(3.72,a,.351),.093,'Brass')
        if i%4==0:
            solar.timber(polar(2.56,a,.17),polar(2.56,a,.34),.081,'Ember')
    for side in (-1,1):
        solar.timber(p(0,1.23,9.04),p(.59*side,1.23,9.98),.032,'Brass')
        solar.timber(p(0,1.23,9.04),p(0,1.23,9.04+.79*side),.33,'Ember',.05)
    solar.finish(collection)


def beacon(collection):
    part = Lodge('The fire basket | paired struts and kettle')
    lathe(part,0,0,[(-.91,2.36),(.17,2.32),(.74,1.99),(1.89,1.73),(1.96,1.91)],'Ashlar',10)
    for j in range(8):
        a = j*tau/8
        p = plane(0,0,a)
        part.timber(p(0,1.91,.07),p(0,.92,8.91),.234,tip=.81)
        part.timber(p(0,1.68,2.),p(-.93,.93,6.43),.109)
        part.timber(p(0,1.21,5.81),p(0,2.42,7.14),.151)
        part.timber(p(0,2.02,7.13),p(0,1.87,9.22),.156)
        for z in (7.51,8.32):
            part.timber(p(0,1.94,z),p(-1.38,1.38,z),.081)
        part.timber(p(0,1.36,8.93),p(0,2.08,11.56),.105,'Rust')
        part.timber(p(0,1.99,11.21),p(0,2.3,12.56),.155,'Brass',.09)
    lathe(part,0,0,[(6.84,2.01),(7.13,2.51),(7.39,2.39)],'Wood',8)
    lathe(part,0,0,[(7.36,2.4),(7.52,2.31)],'Snow',8)
    lathe(part,0,0,[(7.49,.73),(8.64,.66),(9.32,1.61),(9.44,1.62)],'Rust')
    lathe(part,0,0,[(9.43,1.39),(9.7,1.08),(10.23,.76),(10.63,.15)],'Ember')
    part.finish(collection)


def build():
    PALETTE.update(Granite=(.22,.25,.27),Wood=(.21,.115,.064),Roof=(.12,.13,.17),
                   Dark=(.019,.017,.015),Rust=(.25,.097,.045),Snow=(.76,.84,.94),
                   Brass=(.67,.36,.092),Ember=(1.,.55,.13),Bone=(.49,.42,.33),
                   Archivolt=(.31,.32,.36),Ashlar=(.25,.24,.21))
    for name,profile in [('StoneCroft',(4.39,3.09,2.86,7.76)),
                         ('Smokehouse',(4.16,2.79,2.96,6.57)),
                         ('WolfLodge',(4.72,3.17,3.61,8.88)),
                         ('SunVault',None),('Beacon',None)]:
        collection = bpy.data.collections.new(name)
        bpy.context.scene.collection.children.link(collection)
        if profile:
            home(collection,name,*profile)
        elif name=='SunVault':
            shrine(collection)
        else:
            beacon(collection)
