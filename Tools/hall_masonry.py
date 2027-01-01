"""Blackspire mason's drawings. One editable Blender master per bay or stone group."""
from math import cos, sin, sqrt, pi, tau, radians
from mathutils import Vector
from chapel_blender import divisions, face_x, face_y, jitter, rng
from hall_plan import STANDARDS
from hearth_blender import panel, timber
from vespers_blender import roll
from vespers_furniture import turned, foliate_boss
import keep_blender as keep


def arc(w,low,spring,rise):
    # Segments of two circles sharing the same spring line.
    r = (rise**2+w**2)/(2*w)
    def height(i):
        return spring+sqrt(max(0,r*r-(r-w+abs(i)*w/22)**2))
    return [(-w,low)]+[(w*i/22,height(i)) for i in range(-22,23)]+[(w,low)]


def archivolt(p,frame,w,bottom,spring,rise,thick,depth,glass=None):
    if glass:
        panel(p,frame,arc(w,bottom,spring,rise),depth-4,depth,glass)
    for dr,offset,r in [(.91,.09,.18),(.54,.37,.39),(.19,.76,.18)]:
        path = arc(w+thick*dr,bottom,spring,rise+dr*thick*1.19)
        roll(p,frame,depth+offset*thick,path,thick*r)
    # Jointed stone at the back of the rolls. Avoid treating a whole arch as one block.
    for s in (-1,1):
        for low,high in divisions(bottom,spring,47):
            panel(p,frame,[(s*x,z) for x,z in [(w,low),(w+thick,low),(w+thick,high-.48),(w,high-.48)]],
                  depth-18,depth+thick*.35,'Dressed')
    inner,outer = arc(w,bottom,spring,rise),arc(w+thick,bottom,spring,rise+1.2*thick)
    for i in range(1,45,2):
        panel(p,frame,inner[i:i+3]+outer[i:i+3][::-1],depth-24,depth+thick*.36,'Dressed')


def ashlar(p,f,left,right,low,high,course=42):
    # Outward-facing bevels, with the mortar bed continuous behind the joints.
    panel(p,f,[(left,low),(right,low),(right,high),(left,high)],-56,-2,'Lime')
    for a,b in divisions(low,high,course):
        for c,d in divisions(left,right,course*jitter(1.5,2.6)):
            r = jitter(1,4)
            t = jitter(1,3)
            depth = jitter(.4,3.4)
            p.solid([[f(k,x,z) for x,z in [(c+e,a+r),(c+r,a+e),(d-t,a+e),(d-e,a+t),
                     (d-e,b-r),(d-r,b-e),(c+t,b-e),(c+e,b-t)]]
                     for k,e in [(-6,.12),(depth,.14),(depth+.93,.91)]],
                    'Fellstone' if a>80 or rng.random()<.72 else 'Greenstone',jitter(.44,.98))


def abacus(p,x,y,z,r):
    turned(p,x,y,[(z+h,r*factor) for h,factor in [
        (-57,.67),(-48,.75),(-44,.72),(-41,.77),(-30,.82),(-13,.97),(-9,.99),
        (-6,.96),(-3,1.01),(7,1.01),(10,.95)]],'Dressed',16)
    for i in range(12):
        a=tau*i/12
        def face(d,u,v):
            return x+(.89*r+d)*cos(a)-u*sin(a),y+(.89*r+d)*sin(a)+u*cos(a),z-23+v
        foliate_boss(p,face,12.5,'Dressed')


def clustered(p,broken=False,wall=False):
    # Twelve attached shafts sit on independent scalloped feet. The upper
    # order is slimmer above the walking gallery and ends in a leaf capital.
    scale = .77 if wall else 1.
    def stone(profile,mat='Dressed',n=16):
        turned(p,0,0,[(z,r*scale) for z,r in profile],mat,n)
    stone([(-14,132),(13,132),(17,129),(21,116),(31,116),(36,112)],'Shale',12)
    stone([(33,113),(37,116),(42,114),(49,103),(81,96),(91,92),(95,93),
           (98,101),(109,103),(112,96),(117,97),(124,86)],'Dressed',24)
    stone([(50,104),(58,103)],'Greenstone',24)
    stone([(113,95),(117,97),(119,97)],'Brass',24)
    if broken:
        stone([(119,80),(166,80),(174,78)],'Fellstone')
        profile=[]
        for z,r in [(171,77),(219,76),(292,74)]:
            profile.append([(r*cos(k*pi/10),r*sin(k*pi/10),
                        z+(jitter(-25,32)+36*cos(k*pi/10) if z>220 else 0)) for k in range(20)])
        p.solid(profile,'Fellstone',.59)
        stone([(520,73),(554,74),(584,81)],'Greenstone')
    else:
        for a,b in divisions(117,555,51):
            stone([(a,72),(a+1,73),(b-1,73),(b,72)],'Fellstone')
    for i in range(12):
        a=tau*i/12
        x,y = 68*scale*cos(a),68*scale*sin(a)
        r = (19 if i%3==0 else 13)*scale
        end = 548 if not broken else 260+43*cos(a)+jitter(-36,26)
        turned(p,x,y,[(z,r*w) for z,w in [(119,1.27),(127,1.39),(134,1.31),
                    (137,1.09),(142,1.16),(146,.98),(end,.95)]],'Dressed',12)
        if broken:
            length = 516+jitter(-52,29)
            turned(p,x,y,[(length,r),(554,r)],'Fellstone',12)
        if not wall:
            for low,high in [(585,1047),(1102,1498)]:
                turned(p,x*.84,y*.84,[(low,1.12*r),(low+8,r),(high-9,r*.89),(high,r)],'Dressed',12)
    abacus(p,0,0,575,116*scale)
    if not wall:
        stone([(572,94),(614,67),(1047,65),(1067,74),(1110,72),(1120,61),(1512,60)],'Fellstone')
        stone([(597,91),(606,93),(611,89),(615,84),(622,84),(626,80)])
        stone([(1038,77),(1045,85),(1056,88),(1061,85),(1065,91),(1087,91),
               (1092,94),(1099,94),(1111,79),(1117,81),(1123,76)])
        stone([(1069,92),(1084,92)],'Shale')
        abacus(p,0,0,1547,108)


def profile_rib(p,line,wide):
    # Keel and two rolls on each voussoir. Transport the cross section
    # along the tangent so the springing has the same thickness as the crown.
    path=[Vector(pt) for pt in line]
    across=Vector((path[-1].y-path[0].y,path[0].x-path[-1].x,0)).normalized()
    bed=[]
    for i,pt in enumerate(path):
        tangent = (path[min(len(path)-1,i+1)]-path[max(0,i-1)]).normalized()
        down = tangent.cross(across)
        bed.append([tuple(pt+wide*(u*across+v*down)) for u,v in [
            (-1,-.34),(-1,.41),(-.84,.46),(-.78,.68),(-.51,.65),(-.36,.95),
            (-.21,1.26),(0,1.39),(.21,1.26),(.36,.95),(.51,.65),(.78,.68),(.84,.46),(1,.41),(1,-.34)]])
    for i in range(0,len(path)-1,4):
        p.solid(bed[i:i+5],'Dressed',jitter(.63,.96))


def rise(v):
    return sqrt(max(0,(1-v)*(1+.42*v)))


def transverse(p):
    profile_rib(p,[(0,740*cos(a),1550+980*rise(abs(cos(a)))) for a in
                   (i*pi/64 for i in range(65))],42)


def vault(p,breach=False,aisle=False):
    # Lay the four webs from the spring line to the diagonal groins.
    height,base,span = (528,575,430) if aisle else (980,1550,740)
    def bed(x,y):
        return 500*x,span*y,base+height*rise(min(abs(x),abs(y)))
    for side in (-1,1):
        for swap in [False,True]:
            def point(a,b,d):
                x,y=(a*side,b) if swap else (b,a*side)
                u,v,z=bed(x,y)
                return u,v,z+d
            # Skip the centre of the northern web below the roof failure.
            for i in range(20):
                low = sin(i*pi/40)
                high = sin((i+1)*pi/40)
                for j in range(12):
                    for sign in (-1,1):
                        if breach and side<0 and not swap and i<[0,0,2,3,4,6,6,7,8,6,5,4][j]+sign:
                            continue
                        def course(t):
                            return [point(t+(1-t)*k/12,sign*t,d) for k,d in
                                    [(j,0),(j+1,0),(j+1,44),(j,44)]]
                        p.solid([course(t) for t in (low,min(high,.9998))],'Web',jitter(.68,.88))
        profile_rib(p,[bed(cos(a),side*cos(a)) for a in (i*pi/56 for i in range(57))],18 if aisle else 25)
    turned(p,0,0,[(base+height+h,r) for h,r in [(-86,14),(-68,27),(-57,31),(-49,48),
           (-38,53),(-34,50),(-25,57),(-13,61),(27,54)]],'Dressed',16)
    turned(p,0,0,[(base+height-55,38),(base+height-49,48)],'Brass',16)
    if aisle:
        profile_rib(p,[(-500,430*cos(a),575+528*rise(abs(cos(a)))) for a in
                       (i*pi/48 for i in range(49))],26)

def gallery(p,breach=False):
    f = face_y(0,-1)
    # The aisle's vault meets the inner order here. Cut the spandrel to
    # the arch instead of putting a flat wall inside the opening.
    for s in (-1,1):
        def crown(u):
            return 575+528*rise(u/500)
        for i in range(15):
            a,b = [500*sin(k*pi/30) for k in (i,i+1)]
            panel(p,f,[(s*a,crown(a)),(s*b,crown(b)),(s*b,1150),(s*a,1150)],-45,32,'Web')
    profile_rib(p,[(500*cos(a),0,575+528*rise(abs(cos(a)))) for a in (i*pi/56 for i in range(57))],51)
    for d,z0,z1 in [(64,1098,1120),(78,1120,1135),(70,1135,1155),(85,1155,1171)]:
        p.box(-500,500,-d,44,z0,z1,'Dressed')
    for i in range(-2,3):
        if breach and i in [-1,0,1]:
            continue
        x=183*i
        def light(d,u,z):
            return f(d,u+x,z)
        archivolt(p,light,69,1168,1390,110,22,16)
        for s in (-1,1):
            turned(p,x+81*s,-23,[(1165,22),(1180,21),(1188,15),(1192,17),(1198,11),
                   (1367,10),(1376,14),(1385,18),(1394,18)],'Dressed',12)
        for a in [-1,1]:
            panel(p,light,[(0,1500),(a*54,1462),(a*70,1390),(a*92,1390),
                           (a*92,1549),(0,1549)],-20,19,'Fellstone')
    if breach:
        for x,z in [(-264,1320),(-107,1254),(49,1194),(98,1213),(264,1262)]:
            turned(p,x,-23,[(1164,23),(1188,20),(1190,12),(z,11)],'Greenstone',12)
    if not breach:
        ashlar(p,f,-500,500,1535,2560,72)
        for ext in (38,56):
            p.box(-500,500,-ext,15,1518+ext*.7,1537+ext*.7,'Dressed')
        for x in (-163,0,163):
            top = 2160 if x==0 else 2050
            archivolt(p,lambda d,y,z:f(d,x+y,z),63,1610,top,123,18,8,'Pane')
    else:
        # Two remaining cheeks hold a broken hood above a real opening.
        for s in (-1,1):
            for a,b in divisions(1535,2570,61):
                lip=(302 if a<2170 else 214)+jitter(-60,60)
                panel(p,f,[(s*lip,a),(s*520,a),(s*520,b),(s*(lip+jitter(-50,42)),b)],-58,8,'Web')
    profile_rib(p,[(500*cos(a),-29,1550+980*rise(abs(cos(a)))) for a in
                   (i*pi/56 for i in range(57))],38)


def sidewall(p):
    f=face_y(0,-1)
    ashlar(p,f,-500,500,-30,1550,44)
    for i in [-1,1]:
        def niche(d,u,z):
            return f(d,180*i+u,z)
        archivolt(p,niche,139,48,518,271,29,19,'Shale')
        for x in [-59,59]:
            archivolt(p,lambda d,u,z:niche(d,x+u,z),49,83,510,90,9,26,'Soot')
        keep.part=p
        def lace(d,u,v):
            return 1.8*i+u,-d,v
        keep.roundel(lace,.36,0,6.59,.62,.083,'Dressed',32)
        for j in range(4):
            keep.roundel(lace,.37,.29*cos(j*pi/2),6.59+.29*sin(j*pi/2),.22,.058)
    for z,d in [(4,52),(55,43),(812,31),(1090,68)]:
        p.box(-500,500,-d,20,z-10,z+18,'Dressed')
    for x in (-285,-95,95,285):
        archivolt(p,lambda d,u,z:f(d,x+u,z),66,1138,1620,144,23,27,'Shale')
    p.box(-501,501,-71,5,1532,1828,'Web')


def endwall(p,east=False):
    # The original outer gatehouse is at X=0. Keep the whole inner
    # mortar bed (56 cm) behind its tracery without moving the sill.
    f=face_x(0 if east else 64)
    span = 526 if east else 406
    for l,r in [(-1610,-span),(span,1610)]:
        ashlar(p,f,l,r,-30,2580,63)
    if east:
        # Deep reveals. The five lancets and rose have no backing plane.
        ashlar(p,f,-span,span,-30,177)
        ashlar(p,f,-span,span,1093,1146)
        ashlar(p,f,-span,span,1960,2580)
        for s in (-1,1):
            ashlar(p,f,*sorted([s*425,s*span]),177,1093)
            for i in (0,1):
                ashlar(p,f,*sorted([s*(177*i+71),s*(177*i+106)]),177,1093)
            for j in range(32):
                def corner(k):
                    return s*405*cos(k*pi/32),1552+405*sin(k*pi/32)
                a,b=corner(j-16),corner(j-15)
                panel(p,f,[a,b,(s*span,b[1]),(s*span,a[1])],-55,43,'Web')
    else:
        ashlar(p,f,-span,span,1700,2580,63)
        # Beyond the original buttresses the two exposed returns have
        # their own outside courses, keyed into the gatehouse corners.
        for s in (-1,1):
            ashlar(p,face_x(1,-1),*sorted((1110*s,1610*s)),-30,2580,53)
        # Threshold cap bridges the joint between the survey and the flags.
        flags(p,-47,35,-427,427)
    # Six metres between the last free pier and the wall.
    for s in (-1,1):
        p.box(-10 if east else 30,603,s*740-28,s*740+28,1088,2490,'Web')
        p.box(-5 if east else 30,610,1170*s-455,1170*s+455,1084,1164,'Web')
        for y in (988,1352):
            archivolt(p,lambda d,u,z:f(d,u+s*y,z),130,55,524,258,23,9,'Shale')
        for y in (696,818,1526):
            turned(p,32 if east else 95,s*y,[(-15,69),(60,76),(78,63),(86,68),(93,45),(555,45),
                (572,58),(588,61),(602,50),(1128,50),(1160,69)],'Dressed',12)
    for i in range(64):
        a,b=740*cos(pi*i/64),740*cos(pi*(i+1)/64)
        za,zb=[1550+980*rise(abs(y/740)) for y in (a,b)]
        panel(p,f,[(a,za),(b,zb),(b,zb+61),(a,za+61)],0,604,'Web')
    keep.part=p
    frame=keep.plane(.047,0,0)
    if not east:
        archivolt(p,f,410,0,939,733,72,32)
        opening=arc(410,0,939,733)
        for a,b in zip(opening[1:-2],opening[2:-1]):
            panel(p,f,[a,b,(b[0],1702),(a[0],1702)],-52,4,'Fellstone')
        for s in (-1,1):
            turned(p,42,s*477,[(-5,57),(18,62),(39,48),(48,35),(911,35),(934,51),(947,52)],'Dressed',16)
        return
    archivolt(p,f,526,108,1485,707,54,36)
    for i in range(-2,3):
        def stripe(d,y,z):
            return f(d,y+177*i,z)
        spring=914-56*abs(i)
        archivolt(p,stripe,71,177,spring,164,14,65,'Pane')
        opening=arc(71,177,spring,164)
        for a,b in zip(opening[1:-2],opening[2:-1]):
            panel(p,stripe,[a,b,(b[0],1094),(a[0],1094)],-51,53,'Web')
        for s in (-1,1):
            panel(p,stripe,[(s*70,170),(s*79,170),(s*79,spring+15),(s*70,spring+15)],-55,69,'Dressed')
        p.box(-56,80,177*i-83,177*i+83,160,181,'Dressed')
        for z in range(241,920-56*abs(i),86):
            timber(p,stripe(67,-74,z),stripe(67,74,z),5,5,'Iron')
        for y in (-22,22):
            timber(p,stripe(67,y,174),stripe(67,y,spring+144),5,5,'Iron')
    # The wheel of drowned lights. A leaded glass disc, lancet spokes,
    # alternating foils, and a pair of rolled stone archivolts.
    panel(p,f,[(407*cos(k*tau/80),1552+407*sin(k*tau/80)) for k in range(80)],48,55,'Pane')
    for r,w in [(.62,.1),(1.22,.088),(2.9,.11),(4.01,.18),(4.32,.13),(4.63,.08)]:
        keep.roundel(frame,.63,0,15.52,r,w,'Dressed',96)
    for i in range(16):
        a=tau*i/16
        def radial(r,u):
            return r*cos(a)-u*sin(a),15.52+r*sin(a)+u*cos(a)
        keep.cord(frame,.64,[radial(.56,0),radial(4.02,0)],.061,'Dressed')
        for s in (-1,1):
            keep.cord(frame,.66,[radial(1.26+.81*(1-cos(j*pi/20)),s*.31*sin(j*pi/20))
                                 for j in range(21)],.052,'Dressed')
        keep.roundel(frame,.66,*radial(3.43,.34),.39,.069,'Dressed',24)
        if i%2:
            keep.roundel(frame,.66,*radial(.94,0),.245,.05,'Brass',16)


def flags(p,left=-600,right=600,bottom=-400,top=400):
    # Mortar is recessed below the stone. Worn joints continue under the carpet.
    p.box(left,right,bottom,top,-23,-2,'Lime')
    for a,b in divisions(bottom,top,75):
        for l,r in divisions(left,right,103):
            z=jitter(-.51,.22)
            cut=[jitter(1,9) for i in range(4)]
            rows=[]
            for h,c in [(-6,.34),(z-.77,.4),(z,1.18)]:
                u,v,w,t=cut
                rows.append([(x,y,h) for x,y in [(l+c,a+u),(l+u,a+c),(r-v,a+c),(r-c,a+v),
                                  (r-c,b-w),(r-w,b-c),(l+t,b-c),(l+c,b-t)]])
            p.solid(rows,'Paving',jitter(.48,.99))


def dais(p):
    # One continuous low flight, clipped corners and side returns.
    for n in range(7):
        x=5750+42*n
        w=608-42*n
        z=16*(n+1)
        def step(d):
            return [(x+d,-w+131),(x+131,-w+d),(6880,-w+d),(7000-d,-w+120),
                    (7000-d,w-120),(6880,w-d),(x+131,w-d),(x+d,w-131)]
        p.solid([[(u,v,h) for u,v in step(c)] for c,h in [(3,z-17),(3,z-5),(0,z-4),(0,z-1),(1,z)]],
                'Paving',.84 if n%2 else .73)
        for a,b in zip(step(-.12),step(-.12)[1:]+step(-.12)[:1]):
            timber(p,(*a,z-3),(*b,z-3),2.,1.9,'Brass')
    for r,thick in [(234,3),(248,1),(277,5)]:
        for i in range(64):
            timber(p,*[(6400+r*cos(a),r*sin(a),112) for a in (i*pi/32,(i+1)*pi/32)],thick,.72,'Brass')
    for i in range(24):
        a=i*pi/12
        def ray(d,u,v):
            return 6400+262*cos(a)+u*cos(a)-v*sin(a),262*sin(a)+u*sin(a)+v*cos(a),112+d
        foliate_boss(p,ray,12,'Brass')


def ascent(p):
    # Dressed nosings, solid cheeks, weathered returns. The upper course
    # disappears into the fallen gallery before the last landing.
    for i in range(38):
        x,z=36*i,16*(i+1)
        for a,b in divisions(-306,306,135):
            panel(p,lambda d,u,h:(u,d,h),[(x,-3),(x+36,-3),(x+36,z),(x-2,z),
                  (x-4,z-2),(x-4,z-5),(x,z-6)],a+.18,b-.18,'Paving')
    for s in (-1,1):
        y=310*s
        for i in range(0,38,2):
            x=36*i
            z=i*16
            p.box(x,x+72,y-31,y+31,-15,z+69,'Web')
            timber(p,(x,y,z+71),(x+73,y,z+104),76,18,'Dressed')
        for i in [0,9,19,30,37]:
            x,z=i*36,i*16
            turned(p,x,y,[(z,51),(z+21,50),(z+28,41),(z+120,33),(z+129,43),
                    (z+143,43),(z+150,29),(z+165,28),(z+200,4)],'Dressed',8)
        timber(p,(0,y,125),(1350,y,725),21,23,'Dressed')
    p.box(1368,1450,-347,347,-5,610,'Web')

def spoil(p,x,y,z,w,d,h,angle,tilt=0,mat='Fellstone'):
    # Sheared through the length of the bed with one broken corner.
    a=radians(angle)
    sx,sy=w*.5,d*.5
    ring=[(-sx,-sy*.72),(-sx*.71,-sy),(sx*.9,-sy),(sx,-sy*.68),
          (sx,sy*jitter(.24,.98)),(sx*jitter(.01,.84),sy),(-sx*.81,sy),(-sx,sy*.85)]
    rows=[]
    for height,scale in [(-.21,.87),(.09,1.),(.74,.95),(.92,.76)]:
        row=[]
        for u,v in ring:
            l=u*scale+jitter(-.05,.05)*w
            r=v*scale+jitter(-.045,.045)*d
            row.append((x+l*cos(a)-r*sin(a),y+l*sin(a)+r*cos(a),
                        z+h*(height+jitter(-.08,.08))+tilt*l))
        rows.append(row)
    p.solid(rows,mat,jitter(.38,.92))


def wreckage(p,side):
    # One stair is buried by the gallery face. The other caught the arch
    # itself, still intact in three sections between the jamb and the rail.
    x=4665 if side==1 else 4790
    y=side*1170
    # The largest surviving piece is the width of a stair bay. The
    # exposed face has split into staggered courses along the fall.
    for lane in range(5):
        for course in range(5):
            px=x-96+course*211+lane*12
            py=y+side*(lane-2)*125
            base=16*(px-4150)/36
            layers=(2,4,5,4,3)[course]
            if (lane==0 and side==1) or (lane==4 and side<0):
                layers-=1
            for k in range(layers):
                pitch=jitter(-.36,.35)
                spoil(p,px+34*k+jitter(-29,34),py+jitter(-26,26),
                      base+98*k,jitter(258,335),jitter(148,193),jitter(131,168),
                      jitter(-27,24),pitch,rng.choice(['Fellstone','Dressed','Greenstone']))
    for j in range(118):
        dist = jitter(-272,815)
        top = 16*(x+dist-4150)/36
        size = jitter(47,179)
        spoil(p,x+dist,y+jitter(-304,304),top,size,size*jitter(.48,1.3),
              size*jitter(.47,1.27),jitter(-52,52),jitter(-.62,.68),rng.choice(['Greenstone','Dressed','Fellstone']))
    for i in range(7):
        a=radians(11*i-33)
        spoil(p,x-127+64*sin(a),y+388*sin(a),16*(x-127+64*sin(a)-4150)/36,
              211,87,183,side*17-30*sin(a),side*.43,'Dressed')
    for i in range(71):
        d=jitter(18,x-4170)
        spoil(p,4150+d,y+jitter(-280,280),16*(1+int(d/36)),jitter(9,96),jitter(7,57),
              jitter(5,37),jitter(0,180),jitter(-.18,.24))


def breach_fall(p):
    # A snapped drum, on its side across the foot of the broken bay.
    for x,y,a,segments,radius in [(2570,-501,25,5,73),(2780,-396,13,3,69),
                                  (4510,510,-52,4,76),(4785,468,41,2,56)]:
        for i in range(segments):
            def joint(s,t):
                axis=radians(a)
                r=radius*jitter(.94,1.03)
                return (x+s*cos(axis)-r*sin(axis)*cos(t),y+s*sin(axis)+r*cos(axis)*cos(t),
                        radius*.79+r*sin(t)+s*.096)
            p.solid([[joint(i*46+u,k*pi/10) for k in range(20)] for u in (0,4,40,45)],
                    'Dressed',jitter(.54,.81))
    for x,y,n in [(2610,-636,65),(2910,-517,40),(3150,-845,28),(4590,653,46),(4975,656,19),
                  (1160,1110,28),(6720,946,26),(395,-812,19),(3830,-1520,22),(5300,-1491,14)]:
        for _ in range(n):
            a=jitter(-pi,pi)
            r=jitter(0.,274)
            size=jitter(36,158)*(1.-r/456)
            spoil(p,x+r*cos(a),y+r*sin(a)*.81,0,size*1.65,size*.81,size*jitter(.38,.94),
                  jitter(0,180),jitter(-.32,.28),rng.choice(['Greenstone','Shale','Dressed','Fellstone']))


def spalls(p):
    # Alternating washed and dry areas. All chips here are below boot height.
    for x,y,dx,dy,count in [
        (225,233,204,123,73),(673,-650,232,209,113),(938,311,192,156,82),
        (1130,-92,198,245,81),(1570,677,210,212,101),(1811,-287,210,184,40),
        (2350,-162,239,251,150),(2780,-559,395,420,263),(3134,366,271,147,60),
        (3054,1297,415,154,115),(1357,-1171,360,395,81),(3255,-292,236,227,106),
        (3700,51,178,222,41),(3965,-1094,248,385,186),(4270,456,271,237,111),
        (4130,1165,270,376,194),(4630,181,211,229,140),(5540,-593,455,188,104),
        (5540,395,237,156,65),(5780,997,161,395,83),(6845,-884,264,223,76)]:
        for i in range(count):
            u,v=rng.triangular(-dx,dx),rng.triangular(-dy,dy)
            if (x+u-3600)**2+(y+v)**2 < 443**2:
                continue
            size=4+jitter(0,1)**3*(62 if abs(y)<460 else 85)
            spoil(p,x+u,y+v,.44 if abs(y+v)<164 and 255<x+u<5655 else -.52,size,size*jitter(.45,.95),size*jitter(.14,.32),
                  jitter(0,180),jitter(-.1,.11),rng.choice(['Dressed','Greenstone','Fellstone','Shale']))
    for x,y,w,d,a in [(643,-278,138,92,35),(1102,144,183,64,-46),(1190,-127,88,70,18),
                      (1796,-244,161,82,25),(2344,-80,112,49,20),(2503,159,85,76,82),
                      (2839,-200,153,94,12),(3276,-130,89,62,-55),(4493,165,155,90,67),
                      (4674,-33,61,45,37),(5077,252,162,79,-27),(5547,-225,134,81,21)]:
        spoil(p,x,y,0,w,d,15,a,.066,'Paving')


def fittings(p):
    for x,y,z,yaw in STANDARDS[:-2]:
        s=1 if y>0 else -1
        u=x-s*112*sin(radians(yaw))
        timber(p,(u,y+s*109,z),(x,s*745,z),11,surface='Iron')
        timber(p,(u,y+s*115,z),(x,s*706,z-103),7,surface='Iron')
    for x,y,z,yaw in STANDARDS[-2:]:
        for d in (-87,87):
            timber(p,(x-d*sin(radians(yaw)),y+d,z),(7198,y+d,1111),7,surface='Iron')
