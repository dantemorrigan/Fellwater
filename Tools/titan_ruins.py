"""Crownfall, the two approaches to the broken viaduct, and snow banks.

These Blender collections have separate pivots. The fortress is measured from
the centre of the summit, the bridge from its western abutment and the snow
from the centre of a drift. Dimensions here are survey metres.
"""
from math import atan2, cos, hypot, pi, sin, tau
from random import Random

import bpy
import bmesh
from mathutils import Matrix

from chapel_blender import PALETTE, Section


class Masonry(Section):
    def sweep(self, rings, material='Ashlar', tone=.72):
        self.solid([[(100*x, 100*y, 100*z) for x, y, z in ring] for ring in rings],
                   material, tone)

    def pier(self, p, profile, material='Archivolt'):
        self.sweep([[p(d, v, z) for d, v in ((back, -w), (front, -w), (front, w), (back, w))]
                    for z, back, front, w in profile], material)

    def opening(self, p, z, w, h):
        # Splayed stone reveals and a pointed hood.
        crown = [(w*u, z+h-w*v) for u,v in
                 ((-1,1.5),(-.91,.99),(-.58,.46),(0,0),(.58,.46),(.91,.99),(1,1.5))]
        head = [(-w,z)] + crown + [(w,z)]
        self.sweep([[p(d,u,t) for u,t in head] for d in (-.17,.11)], 'Dark')
        self.sweep([[p(w*d+.08, u*k, z+(t-z)*k) for k,d in
                     ((.96,-.14),(.96,.13),(1.02,.19),(1.24,.19),(1.31,.13),(1.31,-.14))]
                    for u,t in head], 'Archivolt')
        self.pier(p, [(z-.28,-.12,.45,w*1.43),(z,-.12,.5,w*1.43)])

    def flake(self, point, w, d, h, rng, finish='Granite'):
        # Local origin at the bedding plane. Keep a broken shoulder between
        # the two cleaved faces, with a longer arris on the embedded side.
        outline = [(-.51,-.17),(-.37,-.48),(.09,-.52),(.41,-.43),
                   (.49,-.23),(.48,.27),(.21,.47),(-.29,.44),(-.47,.26)]
        rough = [(a+rng.uniform(-.064,.064),b+rng.uniform(-.054,.054))
                 for a,b in outline]
        self.sweep([[point(w*(u*k+drift),d*v*k,h*(t+.13*u-.07*v+rng.uniform(-.058,.058)))
                     for u,v in rough] for t,k,drift in
                    ((-.2,.83,.0),(.09,1.,0.),(.62,.93,.041),(.88,.62,.085))],
                   finish,rng.uniform(.54,.87))

    def install(self, collection, bevel=0.):
        obj = self.finish(collection)
        # The Ashlar sheet spans 5.6 m. Maintain continuous courses at the
        # corners, including the high vertical faces below the bridge deck.
        mesh = obj.data
        uv = mesh.uv_layers.active.data
        for face in mesh.polygons:
            nx, ny, nz = face.normal
            if abs(nz) < .68:
                r = 560*hypot(nx,ny)
                for i in face.loop_indices:
                    x,y,z = mesh.vertices[mesh.loops[i].vertex_index].co
                    uv[i].uv = ((x*ny-y*nx)/r, z/560)
            else:
                for i in face.loop_indices:
                    x,y,z = mesh.vertices[mesh.loops[i].vertex_index].co
                    uv[i].uv = (x/560, y/560)
        if bevel:
            for face in mesh.polygons:
                face.use_smooth = True
            # Keep these live in the Blender source. The bevel width is in
            # centimetres, with a finer radius for the walkable stonework.
            edges = obj.modifiers.new('Worn arrises', 'BEVEL')
            edges.width = bevel
            edges.segments = 2
            edges.limit_method = 'ANGLE'
            edges.angle_limit = .49
            edges.use_clamp_overlap = True
            edges.harden_normals = True
            normals = obj.modifiers.new('Dressed faces', 'WEIGHTED_NORMAL')
            normals.keep_sharp = True
            normals.weight = 65
        return obj


def facade(x,y,angle):
    a,b = cos(angle),sin(angle)
    return lambda d,u,z: (x+d*a-u*b, y+d*b+u*a, z)


def drum(collection, name, x, y, radius, height, losses, breaches=None):
    """A hollow drum. Losses are missing heights in clockwise order from east."""
    part = Masonry(name)
    n = len(losses)
    flat = radius*cos(pi/n)
    width = radius*sin(pi/n)
    for j,loss in enumerate(losses):
        direction = j*tau/n
        p = facade(x,y,direction)
        top = height-loss

        def bed(profile, material='Ashlar'):
            part.sweep([[p(d,v*d*width/flat,z) for d,v in
                         ((inside,-1),(outside,-1),(outside,1),(inside,1))]
                        for z,inside,outside in profile], material)

        core = flat*.72
        if breaches and j in breaches:
            # An impact has punched through both the front and back wall.
            # Leave the stone above it keyed into the adjacent solid bays.
            sill,lintel = breaches[j]
            bed([(-35,core,flat+2.8),(4,core,flat+2),(13,core,flat),
                 (sill-2,core,flat),(sill,core+.16,flat-.56)])
            bed([(lintel,core+.6,flat-.53),(lintel+2,core,flat),(top,core,flat)])
            part.pier(p,[(sill-.63,core,flat,width*.74),
                         (sill+1.75,core+.33,flat-.51,width*.29)],'Granite')
            continue
        if top<17:
            bed([(-35,core,flat+2.8),(top-3,core,flat+2),(top,core,flat+1.2)])
            part.pier(p,[(top-.8,core,flat+1.3,width*.91),
                         (top+1+j%4,core+.17,flat+.67,width*.58)],'Granite')
            continue
        bed([(-35,core,flat+2.8),(4,core,flat+2),(13,core,flat),(top,core,flat)])
        for h in (height*.29,height*.58,height*.78):
            if h+1.5 < top:
                bed([(h-1,flat-.2,flat+.07),(h-.38,flat-.2,flat+.54),
                     (h+.29,flat-.2,flat+.54),(h+.68,flat-.2,flat+.04)], 'Archivolt')
        # Shaft and stepped plinth on alternate bays of the lower storeys.
        if j%2==0:
            t = min(top-2,height*.62)
            part.pier(p,[(-21,flat-1,flat+4.7,1.85),(6,flat-1,flat+3.7,1.56),
                         (12,flat-1,flat+2.25,1.18),(t-3,flat-1,flat+1.34,.83),
                         (t,flat-1,flat+.1,.79)])
        front = facade(x+flat*cos(direction),y+flat*sin(direction),direction)
        for h in ((.37,.68) if j%2 else (.68,)):
            if height*h+6 < top-2:
                part.opening(front, height*h, min(.82,width*.32), min(7.1,height*.13))
        if loss:
            # Stair-stepped scars on the inner face of the split crown.
            part.pier(p, [(top-.15,core,flat-.01,width*.69),
                          (top+1.3+j%3,core,flat-.45,width*.47)],'Granite')
            continue
        # Flared machicolations, broken merlons and drifts on the coping.
        bed([(top-5.2,core,flat),(top-3.2,core,flat+1.36),
             (top-2.65,core,flat+1.36),(top-2.5,core,flat+1.91),
             (top+2.3,core,flat+1.91)],'Ashlar')
        part.pier(p,[(top-8,flat-.2,flat+.17,.51),(top-3.81,flat-.2,flat+2.15,.72),
                     (top-2.29,flat-.2,flat+2.15,.91)])
        bed([(top+2.15,core,flat+2.1),(top+2.61,core,flat+2.1)],'Snow')
        if j not in (2,9):
            w = min(1.97,width*.73)
            part.pier(p,[(top+2.49,flat-.36,flat+1.95,w),
                         (top+5.64,flat-.24,flat+1.94,w)],'Ashlar')
            part.pier(p,[(top+5.52,flat-.4,flat+2.07,w+.07),
                         (top+5.93,flat-.1,flat+1.84,w-.15)],'Snow')
    part.install(collection,6.5)


def curtain(part, a, b, heights):
    # Walk clockwise in plan. The outside of each bay is to the left.
    x,y = a
    dx,dy = b[0]-x,b[1]-y
    w = hypot(dx,dy)/len(heights)
    angle = atan2(dy,dx)-pi/2
    for i,top in enumerate(heights):
        f = (i+.5)/len(heights)
        p = facade(x+dx*f,y+dy*f,angle)
        if top<24:
            # The core of the wall failed along its bedding, leaving no cap
            # or parapet. The broken face drops away towards the gorge.
            part.sweep([[p(d,w*u,z) for d,z in
                         ((-8,-34),(1.46,-34),(.71,h-3),(-2,h-1.1),(-8,h))]
                        for u,h in ((-.5,top+2),(-.19,top-1.8),(.13,top),(.5,top-1.3))],
                       'Granite')
            part.pier(p,[(top-4,-7.9,1.4,1.76),(top+1.6,-6.2,-.69,1.46)],'Ashlar')
            continue
        part.pier(p,[(-34,-8,1.46,w*.5),(12,-8,0,w*.5),(top,-8,0,w*.5)],'Ashlar')
        part.pier(p,[(-39,-1,5.3,2.2),(7,-1,3.42,1.8),(top*.58,-1,1.5,1.24),
                     (top*.58+2,-1,.1,1.12)])
        part.pier(p,[(top-2.1,-8,.1,w*.5),(top-1.2,-8,1.03,w*.5),
                     (top,-8,1.03,w*.5)],'Archivolt')
        part.pier(p,[(top-.1,-8,1.14,w*.5),(top+.42,-8,.85,w*.5)],'Snow')
        if top>32:
            part.opening(p,top-11,.86,6.4)
        for sign in (-1,1):
            d = w*.25*sign
            block = facade(*p(0,d,0)[:2],angle)
            part.pier(block,[(top, -1.42,.9,w*.143),(top+3,-1.42,.9,w*.143)],'Ashlar')


def west_gate(part):
    # Look through the split doorway into the second ward. The north vault
    # survives on its springer. The other side lies on the slope beneath it.
    def leaf(outline,back=-85,front=-100,mat='Ashlar'):
        part.sweep([[(x,y,z) for y,z in outline] for x in (back,front)],mat)

    leaf([(-19,-35),(-5,-35),(-5,12),(-4.3,14.5),(-2,17.7),(1.4,20.5),
          (3.8,22.3),(2.7,24.5),(4.1,25.7),(.6,26.2),(-.9,29.8),
          (-4.8,28.2),(-6.2,34),(-11,34),(-12.6,36),(-19,36)])
    leaf([(5,-35),(18,-35),(18,5.4),(15.3,5.7),(14.1,8),(11,7.1),
          (9.5,10.6),(7.6,10.6),(6.8,13.8),(5.3,13.4),(4.9,11.2)])
    # Surviving archivolt and the torn lattice, rooted in the remaining arch.
    for radius,face in ((1.08,-101.5),(1.37,-100.76)):
        part.sweep([[(x,u*r,z*r) for x,r in
                     ((-99,radius),(face,radius),(face,radius+.15),(-99,radius+.15))]
                    for u,z in ((-5,-3),(-5,11),(-4.3,13.5),(-2.2,16.3),(0,18.1))],
                   'Archivolt')
    for y,z in [(-4.4,2),(-3.5,4),(-2.6,6.1),(-1.7,5),(-.8,8.1),(.1,11.8)]:
        leaf([(y-.12,z),(y+.12,z+.32),(y+.12,22),(y-.12,22)],-97.4,-98,'Wood')
    leaf([(-6,12),(.5,11.8),(.5,12.3),(-6,12.5)],-97.9,-98.3,'Wood')
    for j,base in ((-15,24),(-10.8,24),(-6.6,21)):
        part.opening(facade(-100,j,pi),base,.88,5.1)
    for y,z in ((-20,32.5),(-15.2,33.6),(-10.5,31.9),(-5.7,27),(8.1,6)):
        leaf([(y,z),(y+4.91,z-.46),(y+4.71,z+1),(y-.4,z+1.6)],-96,-101.6,'Archivolt')


def avalanche(collection):
    # Surveyed feet of fallen masses along the west bluff. The tilt carries
    # the line of the broken cornice down to the last merlon in the snow.
    stones = Masonry('Fallen machicolations and shattered coping')
    rng = Random(33012)
    def fall(x,y,z,w,d,h,angle,tilt,trim):
        p = facade(x,y,angle)
        def slant(u,v,t):
            return p(u*cos(tilt)-t*sin(tilt),v,z+u*sin(tilt)+t*cos(tilt))
        stones.flake(lambda u,v,t:slant(u,v,t-h*.45),d,w,h,rng,'Ashlar' if trim else 'Granite')
        # The upturned backs of the caps have split into several beds. Drop
        # whole corner courses, keeping a few chiselled faces in the rubble.
        for layer in range(3):
            count = 3 if layer==0 else 4
            for j in range(count):
                if layer==2 and rng.random()<.34:
                    continue
                v0 = w*((j+.43)/count-.5)
                u0 = d*rng.uniform(-.35,-.26)
                z0 = h*(-.32+.224*layer+rng.uniform(-.05,.04))
                def face(u,v,t):
                    return slant(u0+u,v0+v,z0+t+.19*v+.13*u)
                stones.flake(face,d*.43,w*1.18/count,h*.31,rng,
                             'Archivolt' if trim and layer==2 else 'Granite')
        for j in range(8):
            u0,v0 = rng.uniform(-.33,.31)*d,rng.uniform(-.35,.34)*w
            height = h*rng.uniform(.17,.39)
            def crest(u,v,t):
                return slant(u+u0,v+v0,h*.21+t+.16*v-.12*u)
            stones.flake(crest,d*rng.uniform(.25,.53),w*rng.uniform(.21,.46),height,rng,
                         'Ashlar' if trim and j%2 else 'Granite')
    for item in [
            (-98,15,1,13,10,13,-.28,.95,1),(-101,23,0,12,11,8,.47,.62,1),
            (-95,33,2,13,10,14,.69,.84,1),(-88,41,2,10,11,9,-.67,-.28,0),
            (-100,9,0,6,9,8,.08,.68,0),(-104,15,-3,8,7,11,-.31,.59,0),
            (-107,20,-15,9,9,15,.35,1.17,1),(-110,17,-23,8,9,10,.38,1.21,0),
            (-108,11,-15,6,9,7,.48,.81,0),(-106,23,-15,9,11,8,-.23,.43,0),
            (-101,29,-8,7,8,12,-.31,-.81,0),(-107,31,-25,9,14,7,.19,.74,1),
            (-102,38,-18,10,11,15,-.7,-.42,1),(-95,43,-4,10,13,12,-.4,.73,0),
            (-99,48,-14,9,11,7,.52,.89,0),(-91,49,-2,8,7,11,.12,.52,1),
            (-79,49,0,11,19,13,.47,-1.1,1),(-83,55,-1,9,8,11,.19,-.44,0),
            (-102,-14,-2,6,7,9,.5,.84,0),(-99,-26,1,7,7,12,.27,.54,1),
            (-97,-31,-1,9,8,9,-.54,.87,0),(-103,-30,-12,10,7,14,.32,.49,0),
            (-87,-42,3,18,18,16,-.42,.63,1),(-94,-48,-5,10,15,12,-.31,.52,0),
            (-84,-52,1,9,7,11,.49,-.73,0),(-76,-57,0,8,12,8,.1,.3,1)]:
        fall(*item)
    stones.install(collection,11.)


def stronghold(collection):
    # Three successive baileys rise from the broken bridge to the split donjon.
    walls = Masonry('West gate and falling curtain')
    west_gate(walls)
    curtain(walls,(-88,18),(-46,68),[12,7,2,-2,5,17,31])
    curtain(walls,(-55,-70),(-88,-18),[38,24,8,3,14,34])
    curtain(walls,(-46,68),(52,64),[30,31,35,35,23,19,26,38,38])
    curtain(walls,(63,-57),(-55,-70),[39,41,38,28,17,12,21,39,39,39])
    curtain(walls,(-28,38),(-28,-36),[75,69,42,17,7,12,26,65,73])
    curtain(walls,(-28,38),(38,45),[71,71,61,53,36,66,68])
    curtain(walls,(43,-35),(-28,-36),[74,72,66,67,39,56,72,74])
    curtain(walls,(38,45),(43,-35),[69,58,40,72,72,79,79,79])
    walls.install(collection,5.4)
    avalanche(collection)
    drum(collection,'Gatehouse south',-88,19,10,45,(31,26,19,24,30,38,42,40,41,38,32,29))
    drum(collection,'Gatehouse north',-88,-19,11,49,(0,0,0,0,0,0,4,22,38,31,19,0))
    drum(collection,'Lower court',-48,66,13,58,(6,0,0,0,9,28,41,29,31,27,16,9))
    drum(collection,'Breached ward',-51,-65,14,65,(0,0,0,0,9,22,29,36,23,14,5,0,0,0))
    drum(collection,'Riven bell tower',-28,-36,16,114,
         (0,0,0,0,7,0,0,19,43,54,45,48,37,23,11,0),
         {7:(47,75),8:(41,61),0:(40,67),15:(47,72)})
    drum(collection,'West bastion',-28,38,17,104,
         (29,11,0,0,5,0,0,13,36,66,79,62,51,35,19,27),
         {5:(57,78),6:(42,81),7:(48,68),14:(42,73),15:(49,69)})
    drum(collection,'South keep',38,45,15,94,
         (0,0,0,0,0,8,21,28,32,14,0,5,0,0,0,0))
    drum(collection,'North keep',43,-35,17,102,
         (0,0,0,0,4,0,0,0,0,0,0,5,0,0,0,0))
    drum(collection,'The hollow crown',4,0,32,129,
         (57,61,44,31,19,14,31,42,51,49,32,27,69,87,60,44,21,5,0,0,8,16,31,45))


def bridge(collection):
    def slope(x):
        return min(33,max(0,x*33/204))

    def deck(x,y,z):
        return x,y,z+slope(x)

    for name,piers in [('The pilgrim stair',(0,30,60)), ('The far stair',(144,174,204))]:
        part = Masonry(name)
        for x in piers:
            # Each pier flares into a prow on both sides of the gorge.
            part.sweep([[(x+dx*r,y,slope(x)+h) for dx,y in
                         ((-1,-w),(-.63,-w-1.4),(0,-w-2.7),(.63,-w-1.4),(1,-w),
                          (1,w),(.63,w+1.4),(0,w+2.7),(-.63,w+1.4),(-1,w))]
                        for h,r,w in ((-410,11,14),(-122,6.5,10),(-39,4.3,7.1),(-26,3.1,6.4),
                                      (-22,2.6,5.3),(-5,2.2,5.14),(-4,2.2,4.58))])
            part.sweep([[deck(t,y,z) for y,z in ((-4.61,-19),(4.61,-19),
                         (4.61,-1.18),(-4.61,-1.18))] for t in (x-2.45,x+2.45)])
            for s in (-1,1):
                p = facade(x,s*5.2,s*pi/2)
                part.pier(p,[(slope(x)-39,-2,4.31,1.74),(slope(x)-20,-2,3.32,1.61),
                             (slope(x)-19,-2,3.89,1.83),(slope(x)-18.4,-2,3.89,1.83),
                             (slope(x)-14.1,-2,1.94,1.41),(slope(x)-3,-2,.35,1.2)])
        for a in piers[:-1]:
            def soffit(t,r):
                return a+15-r*cos(t), -18+r*sin(t)
            for i in range(25):
                angles = [i*pi/25,(i+1)*pi/25]
                spring = [soffit(t,12.6) for t in angles]
                part.sweep([[deck(x,y,h) for x,h in [*spring,(spring[1][0],-1.18),
                             (spring[0][0],-1.18)]] for y in (-4.63,4.63)])
                # Alternate projecting voussoirs. The keystone drops below the arc.
                depth = 4.92+.08*(i%2)
                inner = 12.19 if i==12 else 12.53
                shape = [soffit(angles[k],r) for k,r in
                         ((0,inner),(1,inner),(1,14.5),(0,14.5))]
                part.sweep([[deck(x,y,h) for x,h in shape]
                            for y in (-depth,depth)], 'Archivolt',.68+.12*(i%3))
        part.install(collection,4.5)

    def mantle(part,left,right):
        # Merge into the last 191.9 m shelf before the first voussoir. Roll
        # the edge back under the surface so no vertical snow face is visible.
        bedding = [(-4.92,-.36),(-4.96,-.14),(-4.91,-.011),(-4.69,.086),
                   (-4.28,.141),(-4.06,.146),(-3.67,.114),(-3.23,.053),(-2.64,.023),
                   (-1.9,.012),(-1.,.007),(-.16,.008),(.72,.019),(1.42,.022),
                   (2.1,.031),(2.81,.066),(3.32,.119),(3.67,.16),(4.09,.172),
                   (4.62,.106),(4.83,.041),(4.93,-.053),(4.89,-.34)]
        sections = []
        stations = [-3.3,-2.63,-1.95,-1.3,-.7,-.28] if left==0 else []
        for x in stations+list(range(left,right+1)):
            row = []
            for y,z in bedding:
                near = max(0,min(1,(x+2.8)/2.8))
                crown = near*near*(3-2*near)
                end = min(1,max(0,-x*.69))
                off = end*(.32*cos(2.1*y)+.21*sin(3.87*y))
                drift = .009*sin(1.24*x+2.15*y)+.006*cos(1.92*x-.34*y)
                lee = max(0,(abs(y)-2.45)/2.45)
                height = z*(.22+.78*crown)+drift+lee*.049*sin(.87*x+.36*y)
                if x<0:
                    height += .092*x
                row.append(deck(x+off,y+lee*.065*sin(2.11*x+y),height))
            sections.append(row)
        part.sweep(sections,'Snow')

    def cap(part,side,x,direction,h):
        # Blown snow carries across each joint and wears thinner over the
        # breaks in the wall. The drips form on the inner overhang.
        strips = []
        for t in (-.025,.051,.24,.67,1.18,1.74,1.95,2.018):
            station = x+direction*t
            drift = .032*sin(station*1.41+side)+.024*sin(station*3.23)
            lip = .034*cos(station*3.71)
            fade = .66 if t<0 or t>2 else 1.
            strips.append([deck(station,side*(y+lip),h+z*fade+k*drift)
                for y,z,k in ((3.994,-.079,0),(3.914,-.032,.12),(3.898,.045,.6),
                              (3.952,.122,.87),(4.082,.168,1),(4.28,.191,1),
                              (4.52,.19,1),(4.74,.16,.87),(4.89,.106,.65),
                              (4.947,.01,.42),(4.895,-.092,0))])
        part.sweep(strips,'Snow')

    def east_breach():
        # The last eastern pier has lost its spandrel. A few bonded courses
        # survive above the spring, then split into larger displaced wedges.
        rubble = Masonry('Riven spring of the eastern arch')
        rng = Random(713)
        for level in range(7):
            for j in range(6):
                if level>3 and j in (1,2) and rng.random()<.75:
                    continue
                x0 = 141.68+rng.uniform(-.66,.23)-.16*level
                y0 = -4.2+j*1.67+.28*(level%2)
                z0 = slope(143)-10.48+level*1.32+rng.uniform(-.33,.28)
                def course(u,v,t):
                    return x0+u,y0+v,z0+t+.41*u-.17*v
                rubble.flake(course,4.1,2.08,1.79,rng,
                             'Granite' if j%3==0 else 'Ashlar')
        for x,y,z,w,d,h,angle in [
                (141.1,-3.9,-1.63,4.8,3.4,2.8,.36),
                (141.4,-2.6,-1.22,3.7,2.6,2.52,-.41),
                (142.4,-.9,-1.18,3.57,1.87,1.35,.43),
                (142.3,1.5,-.98,3.74,1.66,1.83,-.37),
                (142.7,3.4,-.67,5.12,2.84,3.14,-.63),
                (145.9,3.68,-.46,4.7,3.12,2.48,.21),
                (146.39,-3.9,-.21,2.43,2.3,1.91,-.41)]:
            p = facade(x,y,angle)
            def wedge(u,v,t):
                return p(u,v,slope(143)+z+t+.28*u+.18*v)
            rubble.flake(wedge,w,d,h,rng,'Granite')
            for i in range(5):
                dx,dy = rng.uniform(-.34,.32)*w,rng.uniform(-.26,.26)*d
                rubble.flake(lambda u,v,t:wedge(u+dx,v+dy,t+.56*h),
                             w*.39,d*.53,h*rng.uniform(.27,.73),rng,'Archivolt' if i<2 else 'Granite')
        rubble.install(collection,6.7)

    east_breach()

    # The missing centre has taken both keystones. Leave a common, unbroken
    # collision surface up to the last whole course on either side.
    for label,left,right,direction in [('West',0,61,1),('East',143,204,-1)]:
        part = Masonry(label+' causeway')
        start = left if direction==1 else right
        last = right if direction==1 else left
        ring = [(-4.99,-1.22),(-5.18,-.73),(-5.18,-.53),(-4.94,-.46),
                (-4.94,-.14),(4.94,-.14),(4.94,-.46),(5.18,-.53),
                (5.18,-.73),(4.99,-1.22)]
        part.sweep([[deck(x,y,z) for y,z in ring] for x in (left,right)],'Archivolt')
        mantle(part,left,right)
        for side in (-1,1):
            for i in range(30):
                if (side<0 and i in (13,22,23,27,28,29)) or (side>0 and i in (9,10,24,27)):
                    continue
                x = start+2*direction*i
                h = .74 if i in (11,21,26,29) else 1.17
                part.sweep([[deck(t,side*y,z) for y,z in
                             ((4,-.36),(4,h-.25),(3.93,h-.23),(3.93,h),(4.92,h),
                              (4.92,h-.22),(4.85,h-.29),(4.85,-.36))]
                            for t in (x,x+direction*1.995)],'Ashlar',.62+.12*(i%4))
                if h>1:
                    cap(part,side,x,direction,h)
                if i%5==1 and i<26:
                    p = facade(x,side*4.43,side*pi/2)
                    part.pier(p,[(slope(x)+z,-d,d,d) for z,d in
                                 ((-2,.61),(-.42,.7),(1.4,.54),(1.56,.68),
                                  (1.73,.68),(2.22,.14))])
        # Staggered tongues of broken stone project into the open span.
        for j,(reach,drop) in enumerate(((2,.7),(5,1.22),(4.8,.8),(3,.56),(2,.5),
                                         (3.4,.7),(6.2,1.5),(5,1.67),(2.7,1.65))):
            y = j-4.55
            d = direction*reach*(1 if direction==1 else .74)
            part.sweep([[(last-.73*d,b,slope(last-.73*d)+z) for b,z in
                         ((y,-2),(y+1.1,-2),(y+1.1,-.59),(y,-.69))],
                        [(last+d*k,b,slope(last)+z-drop) for b,z,k in
                         ((y,-1.44,.76),(y+1.08,-1.62,.49),(y+1.04,-.11,.81),(y,0,1))]],
                       'Granite')
        part.install(collection,2.4)


def bank(collection):
    sections = []
    for z,r,along,across in [(-.52,.93,0,0),(-.13,1,0,0),(.11,.97,-.14,.08),
                             (.34,.84,-.29,.18),(.55,.71,-.38,.23),
                             (.75,.58,-.39,.29),(.89,.43,-.5,.31),
                             (.99,.29,-.68,.32),(1.04,.14,-.83,.33)]:
        ring = []
        for i in range(36):
            a = i*tau/36
            d = r*(1+.057*sin(5*a)+.034*cos(3*a))
            ring.append((along+3.5*cos(a)*d,across+1.22*sin(a)*d,
                         z+.055*d*sin(3*a)+.068*d*cos(6*a)))
        sections.append(ring)
    # Retain quad bands for Catmull-Clark. The generic masonry helper would
    # triangulate each ring and leave a diagonal crease across the crown.
    n = len(sections[0])
    coords = [(x*100,-y*100,z*100) for ring in sections for x,y,z in ring]
    faces = [tuple(range(n))]
    for k in range(len(sections)-1):
        for i in range(n):
            a,b = n*k+i,n*k+(i+1)%n
            faces.append((a,a+n,b+n,b))
    faces.append(tuple(reversed(range(len(coords)-n,len(coords)))))
    mesh = bpy.data.meshes.new('Drift behind a windbreak')
    mesh.from_pydata(coords,[],faces)
    mesh.update()
    obj = bpy.data.objects.new(mesh.name,mesh)
    collection.objects.link(obj)
    snow = bpy.data.materials.get('Snow') or bpy.data.materials.new('Snow')
    snow.diffuse_color = (*PALETTE['Snow'],1)
    mesh.materials.append(snow)
    uv = mesh.uv_layers.new(name='Snow cover')
    for i,loop in enumerate(mesh.loops):
        x,y,z = coords[loop.vertex_index]
        uv.data[i].uv = (x/186,y/186)
    for poly in mesh.polygons:
        poly.use_smooth = True
    smooth = obj.modifiers.new('Wind packed snow', 'SUBSURF')
    smooth.subdivision_type = 'CATMULL_CLARK'
    smooth.levels = smooth.render_levels = 2
    smooth.quality = 4

    def volume(data):
        shell = bmesh.new()
        shell.from_mesh(data)
        v = abs(shell.calc_volume())
        shell.free()
        return v

    # Correct the cage itself, retaining a unit object transform for the
    # shared pivot and the original snow line at local Z = 0.
    graph = bpy.context.evaluated_depsgraph_get()
    evaluated = obj.evaluated_get(graph)
    before,after = volume(mesh),volume(evaluated.data)
    factor = (before/after)**(1/3)
    mesh.transform(Matrix.Scale(factor,4))
    mesh.update()
    print(f'CorniceBank: initial {before*1e-6:.4f} m3, cage scale {factor:.7f}')


def build():
    PALETTE.update(Ashlar=(.21,.23,.24), Archivolt=(.31,.32,.33), Granite=(.27,.29,.32),
                   Dark=(.012,.015,.02), Wood=(.095,.06,.035), Snow=(.72,.81,.91))
    for name,fit in [('Crownfall',stronghold), ('SeveredSpan',bridge),
                     ('CorniceBank',bank)]:
        collection = bpy.data.collections.new(name)
        bpy.context.scene.collection.children.link(collection)
        fit(collection)
