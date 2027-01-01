"""The dry well and the unlit door beneath Blackspire. Blender, local cm."""
from math import cos, sin, pi, tau, radians, hypot
from chapel_blender import jitter, rng, divisions
from hearth_blender import timber, panel
from hall_masonry import flags, spoil, archivolt
from hall_plan import STAINS
from vespers_furniture import turned, foliate_boss


def polar(angle,r,z):
    return r*cos(angle),r*sin(angle),z


def ring(p,a,b,r,R,z,h,mat,shade=.77):
    p.solid([[polar(t,q,v) for q,v in [(r,z),(R,z),(R,h),(r,h)]]
             for t in (a,b)],mat,shade)


def crossing(p):
    flags(p,-1200,-447,-800,800)
    flags(p,447,1200,-800,800)
    flags(p,-447,447,-800,-447)
    flags(p,-447,447,447,800)
    for i in range(96):
        a,b=i*pi/48,(i+1)*pi/48
        def edge(t):
            r=447/max(abs(cos(t)),abs(sin(t)))
            return [polar(t,q,v) for q,v in [(360,-21),(r,-21),(r,0),(360,0)]]
        p.solid([edge(a),edge(b)],'Paving',jitter(.51,.91))
        for r,w,mat in [(362,6,'Iron'),(381,4,'Brass'),(397,15,'Shale'),(419,4,'Gold')]:
            ring(p,a,b,r,r+w,-1,1,mat)
        if i%4==0:
            x,y,_=polar(a,405,0)
            foliate_boss(p,lambda d,u,v:(x+u,y+v,d+1),9,'Brass')


def lid(p,side):
    start = 0 if side==1 else pi
    for i in range(48):
        a=start+i*pi/48
        b=a+pi/48
        ring(p,a,b,.04,359.8,-11,-.36,'Iron')
        for r,R,mat in [(1,98,'Shale'),(98,104,'Brass'),(104,229,'Paving'),(229,244,'Iron'),
                        (244,246,'Gold'),(246,322,'Dressed'),(322,327,'Brass'),(327,359,'Shale')]:
            ring(p,a,b,r,R,-2,.44,mat,jitter(.55,.95))
        if i%3==0:
            def frame(d,u,v):
                return (286+u)*cos(a)-v*sin(a),(286+u)*sin(a)+v*cos(a),.52+d
            foliate_boss(p,frame,25,'Rust')
        if i%6==0:
            ring(p,a,b,328,355,-1,1.5,'Brass')
    for i in range(8):
        a=start+pi*(i+.5)/8
        for s in (-1,1):
            panel(p,lambda d,u,v:((u*cos(a)-v*sin(a)),u*sin(a)+v*cos(a),d),
                  [(15,0),(95,18*s),(218 if i%2 else 165,0),(97,7*s)],.5,1.34,'Gold')
    p.box(-356,356,min(.1*side,4*side),max(.1*side,4*side),-.3,1.4,'Brass')


def rail(p):
    # The east quadrant leads onto the first flight. A short return along
    # the split guards the drop on the other side of that landing.
    def upright(x,y):
        turned(p,x,y,[(-123,8),(-104,8),(-98,10),(-94,6),(-85,7),(-81,4),(-24,4),
                      (-22,6),(-16,7),(-8,6)],'Rust',10)
        turned(p,x,y,[(-27,5),(-25,7),(-21,7)],'Brass',10)
    for i in range(73):
        t=pi*.5+i*pi/48
        if i%2==0:
            upright(*polar(t,374,0)[:2])
        if i<72:
            ring(p,t,t+pi/48,367,381,-14,-1,'Rust')
            ring(p,t,t+pi/48,370,378,-84,-78,'Iron')
    # The return rises as a single truss from the sockets on the centre
    # pier and outer wall. The stanchions land in its lower chord.
    for x in [104,153,202,251,300,364]:
        upright(x,0)
    p.box(99,375,-7,7,-14,-1,'Rust')
    p.box(91,383,-10,10,-127,-110,'Rust')
    p.box(91,383,-6,6,-111,-104,'Iron')
    for x in (104,364):
        turned(p,x,0,[(-152,12),(-116,12),(-114,15),(-106,15),(-102,10)],'Brass',12)


def winding(p):
    # One full turn, sixty rises at 14 cm, 25 cm going on the walking line.
    # Open the last quarter of the well below the head of the first flight.
    for i in range(60):
        a=pi*.5+i*tau/60
        b=a+tau/60
        z=-14*(i+1)
        ring(p,a,b,102,363,z-33,z,'Paving',jitter(.51,.91))
        ring(p,a,a+.009,108,353,z-7,z+.1,'Dressed')
        ring(p,a,b,121,124,z-2,z+.38,'Brass')
        ring(p,a,b,334,337,z-2,z+.38,'Brass')
        if i>=45:
            ring(p,a,b,100,362,-42,-12,'Paving')
        low=-522 if i<11 else -852
        # The two seal halves drop into the side pockets. Back the pocket
        # all the way out to the travel stop and tie it into the well lining.
        ring(p,a,b,789,826,-86,-17,'Fellstone')
        ring(p,a,b,358,808,-83,-48,'Fellstone',jitter(.54,.83))
        if i<11:
            # Continue the lintel to the passage roof above the lower exit.
            ring(p,a,b,375,555,-532,-371,'Cave')
        for top in range(-56,low,-72):
            ring(p,a,b,359+jitter(-2,1),408,max(low,top-72),top,'Fellstone',jitter(.5,.93))
        # Leave the top of the well clear for the sliding floor. Even the
        # highest handrail fitting must sit below the lowered slab (-41 cm).
        if i%5==2 and 9<=i<52:
            x,y,_=polar(a,344,0)
            turned(p,x,y,[(z+72,4),(z+76,7),(z+82,8),(z+89,5)],'Brass',10)
        if 9<=i<52:
            timber(p,polar(a,344,z+87),polar(b,344,z+73),7,7,'Iron')
            if i%3==2:
                timber(p,polar(a,344,z+81),polar(a,364,z+66),6,surface='Rust')
    for z in range(-840,-20,70):
        turned(p,0,0,[(z,102),(z+3,107),(z+66,107),(z+70,102)],'Web',32)
    for z in (-730,-480,-250,-105):
        turned(p,0,0,[(z,109),(z+5,117),(z+16,117),(z+22,110)],'Dressed',32)
    turned(p,0,0,[(-910,462),(-873,462)],'Cave',64)
    for i in range(11):
        a=pi*.5+i*tau/60
        ring(p,a,a+tau/60,106,447,-875,-840,'Paving')
        ring(p,a,a+tau/60,353,524,-879,-844,'Cave')


# From the door out to the foot of the stair. The rock cuts in twice where
# builders braced the galleries. The chamber widens around the portal.
BEDS = [(-195,-485,428,448),(5,-632,543,565),(431,-814,719,690),
        (960,-748,762,623),(1402,-603,527,576),(1800,-674,506,462),
        (2130,-502,691,516),(2499,-437,720,553),(2793,-293,729,503),
        (3018,-79,592,399),(3233,32,512,330),(3494,94,403,312),(3600,115,371,305)]


def strata(p):
    # One continuous lining. Its UV seam runs under the floor, away from
    # the player. Scan outcrops pierce this bed along the two water lines.
    from mathutils import Vector
    def curve(points,n):
        for i,(b,c) in enumerate(zip(points,points[1:])):
            a=points[max(0,i-1)]
            d=points[min(len(points)-1,i+2)]
            for j in range(n):
                t=j/n
                yield b+.5*t*((c-a)+t*((2*a-5*b+4*c-d)+t*(3*b-3*c+d-a)))
        yield points[-1]

    arc=[(-1,0),(-1.04,.2),(-.89,.31),(-.98,.54),(-.91,.73),(-.65,.91),
         (-.31,.94),(-.13,1),(.15,.96),(.46,.91),(.65,.97),(.88,.75),
         (.91,.58),(1,.38),(.94,.28),(1.02,0)]
    rows=[]
    for x,l,r,h in curve([Vector(row) for row in BEDS[:10]],13):
        width=(r-l)*.5
        bank=[]
        for u,v in curve([Vector(pair) for pair in arc],6):
            seam=x*.013+v*4+u*2
            cut=17*sin(seam)+9*cos(seam*2.71)+5*sin(.061*x+u*19+v*31)
            y=(l+r)*.5+u*(width+cut)+jitter(-3,3)
            z=(h+cut)*v-49*max(0,1.-v*6)+jitter(-4,4)
            bank.append((x,y,z))
        rows.append(bank+[(x,y+.19*(y-(l+r)*.5),z*1.16) for x,y,z in reversed(bank)])
    p.solid(rows,'Strata',.76)


def dress_strata(mesh):
    from math import atan2
    for face in mesh.polygons:
        if mesh.materials[face.material_index].name!='Strata':
            continue
        face.use_smooth=True
        for i in face.loop_indices:
            x,y,z=mesh.vertices[mesh.loops[i].vertex_index].co
            mesh.uv_layers.active.data[i].uv=(x/202,atan2(y,z+80)*2.74)


def cavern(p):
    strata(p)
    p.box(-208,3630,-900,900,-104,-5,'Web')
    for x0,x1 in divisions(-201,3600,151):
        for y0,y1 in divisions(-844,817,124):
            top=jitter(-.21,.02)
            p.solid([[(x0,y0,z),(x1,y0,z),(x1,y1,z),(x0,y1,z)] for z in (-16,top)],
                    'Cave',jitter(.56,.86))
    p.box(-260,-162,-885,830,-50,749,'Cave')
    # The stair discharges under its own first quarter. Return the two
    # passage walls into the outside of the well, leaving the west mouth open.
    p.box(2990,3249,-300,45,-70,511,'Cave')
    p.box(2990,3570,424,628,-70,434,'Cave')
    p.box(2990,3310,-310,620,302,534,'Cave')
    # Heavy mine timber and a pair of cracked lintels at the mouth of the well.
    for x in (2960,3150):
        for y in (58,411):
            timber(p,(x,y,-6),(x+6,235+(y-235)*.94,285),29,35,'Oak')
            timber(p,(x,y,173),(x,235+(y-235)*.54,279),20,24,'Oak')
            for z in (72,181):
                timber(p,(x+3,y+(6 if y<100 else -6),z),(x+3,y+(6 if y<100 else -6),z+11),39,39,'Iron')
        timber(p,(x,2,288),(x,469,284),38,42,'Oak')


def passage(p):
    # Empty wall brackets retain scorched bindings and charred split staves.
    for x,y,s in [(2915,491,1),(2460,-208,-1),(1898,309,1),(1270,-405,-1),(744,483,1)]:
        for z in (89,135):
            timber(p,(x,y,z),(x,y+s*246,z+18),9,11,'Rust')
        timber(p,(x,y,81),(x,y-23*s,184),9,10,'Oak')
        turned(p,x,y-21*s,[(152,10),(166,15),(173,13),(188,17),(197,12),(202,4)],'Soot',11)
        for z in (160,171,187):
            turned(p,x,y-21*s,[(z,16),(z+4,16)],'Rust',12)
    for x,y in [(2722,328),(2231,-171),(1630,266),(1114,-237),(656,-168),(847,244)]:
        for i in range(73):
            dx,dy=jitter(-180,180),jitter(-79,79)
            w=jitter(1,23)
            spoil(p,x+dx,y+dy,-.08,w,w*.74,w*.41,dx,.11,'Shale')
    # Old iron-brown drag stains and scattered droplets on the stone.
    for x,y,w,d in STAINS:
        for j in range(36):
            dx,dy=jitter(-1.3,1.3),jitter(-1.7,1.7)
            size = (max(0,1.-hypot(dx,dy))**2+.04)*.9
            if j==0:
                dx,dy,size=0,0,1.
            p.solid([[(x+dx*w+w*size*cos(a)*jitter(.53,1.08),y+dy*d+d*size*sin(a)*jitter(.67,1.23),z)
                     for a in [i*pi/10 for i in range(20)]] for z in (-.32,.08+.002*j)],'Blood',jitter(.36,.86))


def portal(p):
    # A blind threshold. No light surface or trigger lives inside the ring.
    f=lambda d,u,z:(d,u,z)
    archivolt(p,f,189,-10,279,235,65,-42,'Soot')
    for s in (-1,1):
        y=s*245
        turned(p,-15,y,[(-18,81),(19,80),(27,73),(33,76),(43,60),(58,48),
                       (280,42),(291,51),(309,55),(323,43),(361,9)],'Web',8)
        for z in (31,68,255,266):
            turned(p,-13,y,[(z,56),(z+6,56)],'Rust',8)
    def wheel(a,r,d):
        return d,r*cos(a),238+r*sin(a)
    for i in range(24):
        a=i*pi/12
        b=a+pi/12
        # Distinct damaged key stones with chased bronze sockets.
        p.solid([[wheel(t,r,d) for r,d in [(168,-74),(221,-74),(229,7),(226,17),
            (209,22),(201,19),(184,24),(171,18),(166,9)]] for t in (a+.004,b-.004)],'Dressed',jitter(.44,.93))
        t=a+pi/24
        for dr in (177,213):
            p.solid([[wheel(c,r,d) for r,d in [(dr-2,12),(dr+2,12),(dr+2,26),(dr-2,26)]]
                     for c in (a,b)],'Rust',.9)
        def rune(u,v):
            return 25,(195+v)*cos(t)-u*sin(t),238+(195+v)*sin(t)+u*cos(t)
        for u,v,m,n in [(0,-14,0,14),(-10,-6,0,7),(0,-4,11,10 if i%2 else -12)]:
            timber(p,rune(u,v),rune(m,n),3,3,'Brass')
    for i in range(11):
        r=165-i*13
        p.solid([[wheel(k*tau/56,q,d) for k in range(56)] for d,q in
                 [(-116+i*3,r),(-85+i*3,r),(-83+i*3,r-4)]],'Soot',.49)
    for i in range(3):
        p.box(0,109-25*i,-231+25*i,231-25*i,16*i-2,16*i+16,'Web')
