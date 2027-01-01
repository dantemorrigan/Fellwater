"""Fellwater | The seated dead, the cast-off helm and the last sentinel.

Dimensions below are metres, facing west. The bones are the CC0 Blender
Studio anatomy from ArtSource/Hearth/Roadside/SOURCES.md. As in the hall,
restore the original axes before posing the bones individually.
"""
from math import cos, sin, pi, tau
from functools import cache
from pathlib import Path

import bmesh
import bpy
import numpy as np

from blackspire_king import anatomy, rotation, spindle
from chapel_blender import PALETTE, Section


class Piece(Section):
    def solid(self, rows, surface, strength=1):
        super().solid(np.asarray(rows)*100, surface, strength)

    def finish(self, collection):
        obj = super().finish(collection)
        mesh = obj.data
        curved = {i for i,m in enumerate(mesh.materials) if m.name in ('Snow','Bone')}
        if curved:
            bm = bmesh.new()
            bm.from_mesh(mesh)
            for f in bm.faces:
                f.smooth = f.material_index in curved
            for edge in bm.edges:
                if edge.is_manifold and edge.calc_face_angle(0) > .86:
                    edge.smooth = False
            bm.to_mesh(mesh)
            bm.free()
            mesh.update()
        return obj


def unit(v):
    return v/np.linalg.norm(v)


def frame(origin, axis, across=(0, 1, 0)):
    up = unit(axis)
    out = unit(np.cross(across, up))
    side = np.cross(up, out)
    return lambda d, u, h: origin+out*d+side*u+up*h


@cache
def humerus():
    path = Path(__file__).resolve().parents[1]/'ArtSource/Hearth/Roadside/Roadside.blend'
    with bpy.data.libraries.load(str(path)) as (_,library):
        library.objects = ['ValeHumerus']
    obj = library.objects[0]
    mesh = obj.data
    p = np.array([tuple(v.co) for v in mesh.vertices])
    p = (p @ rotation(8,0,0) @ rotation(0,61,0))[:,[1,0,2]]
    p -= (p.max(0)+p.min(0))*.5
    # The original arm is abducted. Align the centres of the two joints.
    p = p @ rotation(-29,6,0).T
    faces = [(tuple(f.vertices),.87) for f in mesh.polygons]
    bpy.data.objects.remove(obj)
    if not mesh.users:
        bpy.data.meshes.remove(mesh)
    return p,faces


@cache
def skull_islands():
    # Each tooth is a closed island. Rotate the entire lower dental arch
    # about the condyles instead of pulling down part of the face.
    p,faces = anatomy('Skull')
    neighbours = [set() for v in p]
    for face,_ in faces:
        for i in face:
            neighbours[i].update(face)
    remaining = set(range(len(p)))
    result = []
    while remaining:
        island = {remaining.pop()}
        stack = list(island)
        while stack:
            new = neighbours[stack.pop()]-island
            island.update(new)
            stack.extend(new)
        remaining.difference_update(island)
        result.append(list(island))
    return sorted(result,key=len,reverse=True)


def skull(figure,gape):
    source,faces = anatomy('Skull')
    p = source.copy()
    cranium,jaw,*teeth = skull_islands()
    lower = list(jaw)
    lost = set()
    enamel = set()
    # Missing teeth vary by jaw and side. The surviving incisors and
    # molars keep the different profiles of the original anatomy.
    for island in teeth:
        q = p[island]
        x,y,z = q.mean(0)
        bottom = q[:,2].min() < -7
        if bottom:
            lower.extend(island)
        if ((figure=='Visor' and ((bottom and y<-.74 and x<-8.1) or (not bottom and x<-8.8 and y>1))) or
            (figure=='Mourn' and ((bottom and y>1.8) or (not bottom and -8.6<x<-7.4 and y<0))) or
            (figure=='Sentinel' and ((not bottom and x<-8.85 and y<0) or (bottom and y>1)))):
            lost.update(island)
        else:
            enamel.update(island)
            p[island,2] += (-1 if not bottom else 1)*np.clip(abs(q[:,2]-z)*.12,0,.1)
    pivot = np.array((-.55,0,-2.85))
    p[lower] = (p[lower]-pivot) @ rotation(0,-gape,0).T + pivot

    # Open the orbital rims around the scan's existing concave sockets.
    # Carry wear back through the actual cavity, preserving the nasal septum.
    x,y,z = p[cranium].T
    off = abs(y)-3.12
    orbit = np.hypot(off/2.15,(z-.11)/1.91)
    nose = np.hypot(y/1.05,(z+2.51)/1.44)
    front = np.clip((-x-3.1)*.46,0,1)
    outer = front*np.exp(-.63*orbit**4)
    aperture = front*np.exp(-.58*nose**4)
    p[cranium,1] += .205*np.sign(y)*off*outer+.21*y*aperture
    p[cranium,2] += .194*(z-.11)*outer+.14*(z+2.51)*aperture
    p[cranium,0] += .44*outer*np.clip(x+7,0,1)+.48*aperture*np.clip(x+8.4,0,1)
    p[cranium,0] -= .28*front*np.exp(-((z-2.2)/.82)**2-(off/2.95)**2)
    weather = np.ones(len(p))
    weather[cranium] = 1-.94*np.maximum(
        np.clip((x+7.5)*.43,0,1)*outer,np.clip((x+9.15)*1.15,0,1)*aperture)
    # The ice split the exposed frontal bone; fold the edges inwards so
    # the break reads as a shell seen in profile, even from the side.
    side,cy,cz = {'Visor':(1,3.35,5.5),'Mourn':(-1,2.81,6.4),'Sentinel':(-1,3.6,5.2)}[figure]
    crack = np.hypot((side*y-cy-.27*(z-cz))/1.32,(z-cz)/1.5)
    breach = set(np.array(cranium)[(x < -4.4)&(crack<.82+.16*np.sin(y*6.3))])
    p[cranium,0] += .39*np.exp(-crack**2)*front+.055*np.sin(z*6+y*3.4)*np.cos(x*6.7)
    p[cranium,2] += .083*np.cos(x*3.2-y*1.3)*np.sin(y*3.7+z*1.8)
    keep,edges = [],set()
    for face,shade in faces:
        if face[0] in lost or breach.intersection(face):
            continue
        for a,b in zip(face,face[1:]+face[:1]):
            if (b,a) in edges:
                edges.remove((b,a))
            else:
                edges.add((a,b))
        if face[0] in enamel:
            shade = max(.81,shade)
        else:
            shade *= sum(weather[i] for i in face)/len(face)
        keep.append((face,shade))
    rim = sorted({i for edge in edges for i in edge})
    if rim:
        inside = {i:len(p)+j for j,i in enumerate(rim)}
        return_points = .88*p[rim]+np.array((.34,0,.27))
        p = np.vstack((p,return_points))
        for a,b in sorted(edges):
            keep.append(((b,a,inside[a],inside[b]),.41))
    return p,keep


def relic(collection, label, name, center, turn, scale, gape=0):
    figure = label.partition(' | ')[0]
    if name=='Skull':
        p,faces = skull(figure,gape)
    else:
        p,faces = humerus() if name=='Humerus' else anatomy(name)
    if name=='Ribs':
        # Take a wedge from the left of the sternum and shear off two
        # ribs on the opposite flank. Leave splintered ends, not a plane.
        def intact(face):
            x,y,z = p[list(face)].mean(0)
            cut = .49*sin(y*3.2+z*2.1)+.23*sin(x*8.3)
            if figure=='Sentinel':
                return not ((x<-5 and y>3.71+cut and -8<z<.26*y) or
                            (x<-4 and -11.3<y<-4.2+cut and 5.1<z<10.4+cut))
            return not ((x<-4 and -12.4<y<-3.1+cut and -11<z<2.2+.21*y+cut) or
                        (x<-1 and 5.5+cut<y<13.3 and 1.7<z<6.8+.2*y+cut) or
                        (x<-6 and y>2.8+cut and z<-6.2))
        faces = [(face,tint) for face,tint in faces if intact(face)]
    world = ((p*scale) @ turn.T + center)*(100,-100,100)
    mesh = bpy.data.meshes.new(label)
    mirror = np.prod(scale)<0
    mesh.from_pydata(world.tolist(),[],[f[::-1] if mirror else f for f,_ in faces])
    mesh.update()
    mat = bpy.data.materials.get('Bone') or bpy.data.materials.new('Bone')
    mat.diffuse_color = (*PALETTE['Bone'],1)
    mesh.materials.append(mat)
    uv = mesh.uv_layers.new(name='Bone')
    color = mesh.color_attributes.new(name='Weather',type='BYTE_COLOR',domain='CORNER')
    for face,(_,shade) in zip(mesh.polygons,faces):
        face.use_smooth = True
        axis = max(range(3),key=lambda i: abs(face.normal[i]))
        a,b = ((1,2),(0,2),(0,1))[axis]
        for i in face.loop_indices:
            v = world[mesh.loops[i].vertex_index]
            uv.data[i].uv = (v[a]/660,v[b]/660)
            color.data[i].color = (shade,shade,shade,1)
    bm = bmesh.new()
    bm.from_mesh(mesh)
    unused = [v for v in bm.verts if not v.link_faces]
    if unused:
        bmesh.ops.delete(bm,geom=unused,context='VERTS')
    bmesh.ops.recalc_face_normals(bm,faces=bm.faces[:])
    bm.to_mesh(mesh)
    bm.free()
    mesh.update()
    obj = bpy.data.objects.new(label,mesh)
    collection.objects.link(obj)
    modifier = obj.modifiers.new('Organic contour','SUBSURF')
    modifier.levels = modifier.render_levels = 1


def limb(collection, name, root, tip, size, side):
    end = np.subtract(root,tip)
    axis = unit(end)
    x = unit(np.cross((0,1,0),axis))
    turn = np.column_stack((x,np.cross(axis,x),axis))
    length = 31 if name=='Humerus' else 42
    relic(collection,collection.name+' '+name,name,np.add(root,tip)*.5,turn,
          (size,side*size,np.linalg.norm(end)/length))


def joint(part, a, b, radius):
    axis = np.subtract(b,a)
    length = np.linalg.norm(axis)
    spindle(part,a,axis,[(t*length,r*radius) for t,r in
            ((-.09,.71),(.03,1.27),(.17,1.03),(.38,.76),(.61,.68),(.82,.86),
             (.96,1.25),(1.05,.93),(1.1,.56))],'Bone',10)


def rivet(part, center, normal, size, surface='Brass'):
    spindle(part,center,normal,[(-size*.36,size),(.12*size,size),(.53*size,.78*size),
            (.69*size,.39*size)],surface,10)


def pike(part, tip, butt, k):
    # Ash shaft, langets and a long leaf-shaped head buried in the ribs.
    axis = np.subtract(butt,tip)
    length = np.linalg.norm(axis)
    P = frame(tip,axis)
    spindle(part,tip,axis,[(12*k,1.09*k),(19*k,1.08*k),(length-2*k,.86*k),
            (length,.72*k)],'Wood',14)
    for h,r in ((16,1.27),(19,1.19),(length/k-3,1.07)):
        spindle(part,tip,axis,[((h+t)*k,k*w*r) for t,w in
                ((-1,.86),(-.86,1),(.76,1),(.94,.87))],'Brass',14)
    spindle(part,butt,axis,[(-3*k,.93*k),(k,.89*k),(5*k,.04*k)],'Steel',12)
    part.solid([[P(d*k,w*r*k,h*k) for d,w in ((-.8,0),(0,-1),(.8,0),(0,1))]
                for h,r in ((0,.06),(10,2.58),(13,2.77),(15,.91),(17,.79))],'Steel')


def sword(part, guard, normal, length, k=1):
    up = unit(normal)
    P = frame(guard,up)
    def hilt(profile,surface):
        spindle(part,guard,up,[(z*k,r*k) for z,r in profile],surface,20)
    # Ridged section with two long fullers. Flares at the ricasso and
    # narrows again below the quillons; the exposed cutting edges catch light.
    cross = [(0,-1),(-.74,-.76),(-.91,-.34),(-.68,-.22),(-1,0),
             (-.68,.22),(-.91,.34),(-.74,.76),(0,1),(.79,.75),(1,0),(.79,-.75)]
    profile = [(-length/k,.05,.08),(-length*.86/k,2.79,.68),
               (-12,4.68,1.03),(-9,5.29,1.22),(-6,5.68,1.25),(-4,4.6,1.15),(0,4.82,1.26)]
    part.solid([[P(k*d*t,k*w*r,k*h) for d,w in cross] for h,r,t in profile],'Steel')
    for side in (-1,1):
        sweep = [(0,0,2.15),(3.8,0,1.82),(6.9,.16,1.36),(10.7,.73,.89),
                 (14.4,.49,.81),(17.1,-.78,1.02),(18.2,-2.63,.81),(18.14,-4,.21)]
        part.solid([[P(d*r*k,side*u*k,(h+z*r)*k) for d,z in
                    ((-.87,-.58),(0,-1.19),(.87,-.58),(.87,.62),(0,1.25),(-.87,.62))]
                    for u,h,r in sweep],'Rust')
        for a,h in ((6.8,.17),(16.6,-.68)):
            spindle(part,P(0,a*k*side,h*k),(0,side,0),
                    [(-.49*k,1.52*k),(0,1.72*k),(.47*k,1.48*k)],'Brass')
        part.solid([[P(d*k,side*w*k,h*k) for d,w in
                     ((-1.43,r-.56),(0,r+.46),(1.43,r-.56),(0,r-1.27))]
                    for h,r in ((-8.2,5.09),(-4.3,4.8),(-2,5.07),(0,7.77))],'Rust')
    hilt([(-3,2.98),(-1,4.25),(1.5,3.76),(3.3,2.32),(4.6,1.82)],'Rust')
    rivet(part,P(-3.4*k,0,-.21*k),(-1,0,0),1.31*k)
    hilt([(3.5,1.93),(9,1.57),(18,1.37),(23.5,1.69)],'Dark')
    for i in range(14):
        h = 4.75+i*1.31
        r = 1.56+.025*abs(h-15)
        hilt([(h-.41,r-.08),(h,r+.15),(h+.46,r)],'Brass' if i in (0,7,13) else 'Rust')
    hilt([(22,1.8),(23,2.65),(24,2.68),(26,3.43),(28,3.12),(28.8,2.57)],'Rust')
    hilt([(26.4,3.24),(26.8,3.58),(27.69,3.36),(28.2,3.01)],'Brass')
    hilt([(28.7,2.5),(29.14,2.27),(29.55,.89)],'Snow')


def ice(part, at, width, length):
    x,y,z = at
    part.solid([[(x+width*r*cos(i*pi/4)+.04*h,y+width*r*sin(i*pi/4),z-h)
                for i in range(8)] for h,r in ((-.37*width,.81),(0,1),(.24*length,.59),
                (.63*length,.29),(.96*length,.08),(length,.034))],'Snow')


def old_frost(part,head,turn,size):
    # Seat irregular deposits on the actual lower orbital rims and the
    # interior corners. Preserve both open holes in the cranium.
    def P(x,y,z):
        return head+turn @ (np.array((x,y,z))*size)
    for sign in (-1,1):
        rim = [(-7.77,1.63,-1.51,.12),(-7.58,1.93,-1.73,.36),
               (-7.06,2.39,-1.73,.41),(-7.21,2.96,-1.83,.56),
               (-7.34,3.41,-1.71,.44),(-7.04,4.16,-1.4,.29),(-6.8,4.49,-1.28,.08)]
        part.solid([[P(x+dx*r,sign*y,z+h*r) for dx,h in
                    ((-1.23,-.89),(-1.57,.04),(-1.26,.39),(-.51,.64),
                     (.41,.76),(1.13,.36),(1.45,-.46),(1.1,-1.18))]
                    for x,y,z,r in rim],'Snow')
    for x,y,z,w,h in ((-7.64,-3.25,-1.94,.11,.79),(-7.91,-3.47,-1.98,.16,1.13),
                      (-7.86,-3.96,-1.91,.09,.65),(-7.52,2.8,-1.96,.17,1.83)):
        ice(part,P(x,y,z),w*size,h*size)


def hand(part,wrist,hand_axis,side):
    # One hand falls over the lifted knee. The other's terminal phalanges
    # are missing where the palm rests against the exposed pelvis.
    P = frame(wrist,hand_axis)
    for i in range(4):
        u = (i-1.5)*3.05
        start = P(-.44*abs(u),u*.64,.16)
        joint(part,wrist,start+unit(hand_axis)*3.18,1.47)
        length = [12.4,13.2,12.4,10.65][i]
        knuckle = P(-.21*abs(u),u,length)
        joint(part,P(-.34*abs(u),u*.66,2.02),knuckle,1.28)
        bend = P(-4.04-.61*i,u*1.19,length+5.85-.5*i)
        joint(part,knuckle,bend,1.21-.04*i)
        if side>0 and i>1:
            continue
        middle = P(-8.62-.32*i,u*1.19,length+6.7-.79*i)
        joint(part,bend,middle,1.02-.046*i)
        joint(part,middle,P(-11.66,u*1.17,length+5.82-.8*i),.86)
    thumb = P(-3.2,-7.7,5.7)
    joint(part,P(-1,-1.8,.3),thumb,1.66)
    joint(part,thumb,P(-7.4,-9.4,9.06),1.52)
    joint(part,P(-7.4,-9.4,9.06),P(-10.3,-8.73,10.46),1.26)


def torn_mantle(part):
    # The near shoulder still bears the remains of a gorget and a torn
    # pauldron. Only the rear plates remain on the other side.
    shoulder = np.array((5,-32,79))
    axis = unit((.31,.17,1))
    P = frame(shoulder,axis)
    for j in (0,1,2):
        r = 13.2-j*1.24
        z = 2.1-4.2*j
        left = [-.27,.17,.67,.5,.87][j]
        right = [3.74,3.41,2.94,2.66,2.73][j]
        def skirt(a,d,h):
            u = a+.042*sin(6.1*h+j*3.2)
            tear = max(0,1-min(abs(a-left),abs(a-right))*3.3)
            depth = (.34+.92*tear)*sin(14*a+j*2)
            return P(-(r+d)*cos(u),-(r+d)*sin(u),z+h+depth-3.75*sin(a))
        part.solid([[skirt(a,d,h) for d,h in
                    ((-1.6,3),(-.38,3.4),(.32,-1.2),(1.35,-3.83),(.84,-4.29),(-.38,-4.38))]
                    for a in np.linspace(left,right,37)],'Rust' if j%3 else 'Steel')
        part.solid([[skirt(a,d,h) for d,h in
                    ((.46,-3.24),(1.46,-3.11),(1.61,-3.92),(.77,-4.1))]
                    for a in np.linspace(left+.08,right-.11,34)],'Brass')
        for a in np.linspace(left+.19,right-.23,6):
            rivet(part,skirt(a,.47,-1.37),P(-cos(a),-sin(a),0)-shoulder,.49)
    spindle(part,shoulder,axis,[(0,13.5),(3.4,12.87),(6.3,11.72),(9,9.96),
            (11,7.48),(12.4,4.51),(13.03,1.09)],'Rust',36)
    normal = unit((-.76,-.56,.54))
    disc = shoulder+12*normal
    spindle(part,disc,normal,[(-3,7.92),(-1,9.1),(.52,8.74),(1.18,7.44),
            (1.12,6.32),(1.65,5.91)],'Brass',32)
    rivet(part,disc+1.32*normal,normal,5.58,'Rust')
    Q = frame(disc,normal)
    for i in range(11):
        a = i*tau/11
        rivet(part,Q(7.23*cos(a),7.23*sin(a),1.19),normal,.62,'Steel')
    # Neck bands spread across the scapulae, broken open on the sword side.
    for j in (1,):
        def band(a,d,h):
            r = 8.21+j*3.66+d
            return (8-r*cos(a),-5-r*1.46*sin(a),89-4.41*j+h-1.86*cos(a)+.69*sin(a*4))
        angles = np.linspace(.9,3.88,33)
        part.solid([[band(a,d,h) for d,h in
                    ((-2,2.23),(-.72,2.3),(2.16,-1.81),(2.3,-3.1),(1.54,-3.67),(-2,-1.4))]
                    for a in angles],'Rust')
        part.solid([[band(a,d,h) for d,h in
                    ((1.56,-1.64),(2.41,-1.64),(2.73,-2.69),(1.76,-2.73))]
                    for a in angles],'Brass')
    torn = [(0,2.81,12,83,5),(-2,-1.5,15,78,-3),(0,-5,14,65,1),
            (10,-4,11,52,1),(23,-3,9,39,5),(35,-2,7,26,3),(48,-4,6,6,5)]
    for i in range(9):
        def hanging(row,f):
            x,dx,w,z,h = row
            v = (i+f)/9
            fall = 22*max(0,v-.2) if z==6 else 0
            return (x+dx*v+2.3*sin(18*v),-17-w*v,z+h*v+fall)
        part.solid([[np.add(hanging(row,f),(d,0,0)) for f,d in
                    ((0,0),(1,0),(1,.64),(0,.64))] for row in torn],
                    'Brass' if i in (1,8) else 'Dark')


def fallen_ribs(part):
    # Match the broken arcs at the breast and bury their ends in the drift.
    for x,y,z,a,r,roll in ((-23,-31,1.1,18,17,34),(-29,-17,2.6,28,16,-23),
                          (-41,28,1.2,57,18,-33),(-20,47,-.6,-43,15,26),
                          (-33,39,1.17,-62,12,36),(-52,41,3.1,-42,12,42)):
        R = rotation(roll,0,a)
        rows = []
        for t in np.linspace(-1.19,1.72,21):
            b = 1.48-.41*t
            rows.append((x,y,z)+np.array([R @ (r*sin(t)+b*cos(u)*sin(t),
                        r*cos(t)+b*cos(u)*cos(t),b*.68*sin(u)-1.1*t-5.6*t*t)
                        for u in np.linspace(0,tau,10,endpoint=False)]))
        part.solid(rows,'Bone')


def bow(collection):
    # Settle the upper body hard against the broken shoulder. Pin the
    # pelvis, feet and lower arms to their support on the shelf.
    pivot = np.array((0,0,35))
    R = rotation(19,7,-6)
    for obj in collection.objects:
        mesh = obj.data
        xyz = np.empty((len(mesh.vertices),3),dtype='f')
        mesh.vertices.foreach_get('co',xyz.ravel())
        p = xyz*(.01,-.01,.01)
        t = np.clip((p[:,2]-32)/31,0,1)[:,None]
        q = p+((p-pivot) @ R.T+pivot-p)*t*t*(3-2*t)
        xyz[:] = q*(100,-100,100)
        mesh.vertices.foreach_set('co',xyz.ravel())
        mesh.update()


def mourn(collection):
    head = np.array((2,-7.6,104.3))
    nod = rotation(-7,-17,-10)
    relic(collection,'Mourn | The cry','Skull',head,nod,1.53,15)
    relic(collection,'Mourn | Thorax','Ribs',(-2,-1,62),rotation(8,15,-4),
          (1.62,1.78,1.51))
    body = Piece('Mourn | Spinal column and girdles')
    old_frost(body,head,nod,1.53)
    # The sternum rides well forward of the flexed spinal column.
    spine = [(-8,0,5,8),(-8,0,12,7),(-6,1,19,6.6),(-3,2,26,6.28),
             (1,3,32,5.6),(6,3,38,5.2),(9.8,2,43,5.25),(11,1,48,5.2),
             (12,0,53,5.2),(13,-1,58,5.22),(13.1,-2,63,5.21),(13,-3,68,5.26),
             (13,-4,73,5),(13.1,-5,78,4.79),(12,-6,83,4.4),(10,-6,87,4.2),
             (8.9,-6,91,3.92),(7,-6,95,3.87),(6,-6,99,3.61),(5,-6,103,3.47)]
    for i,(x,y,z,r) in enumerate(spine):
        p = np.array((x,y,z))
        axis = unit(np.subtract(spine[min(i+1,len(spine)-1)][:3],spine[max(0,i-1)][:3]))
        vertebra(body,p,axis,r)
    for s in (-1,1):
        body.solid([[(x,s*y,z) for x,y in row] for z,row in (
                (0,[(-22,2),(-26,6),(-21,14),(-16,12),(-10,8),(-12,3)]),
                (10,[(-29,4),(-30,11),(-19,19),(-10,16),(-5,8),(-9,3)]),
                (16,[(-19,5),(-21,13),(-16,18),(-8,17),(-3,9),(-7,4)]),
                (23,[(-10,9),(-15,17),(-12,22),(-6,19),(0,10),(-4,6)]),
                (27,[(-6,14),(-9,18),(-6,21),(-4,18),(-1,11),(-3,10)]))],'Bone')
        knee = (-66,-31,31) if s<0 else (-76,23,10)
        limb(collection,'Femur',(-18,14*s,9),knee,1.43,s)
        ankle = (-84,-34,-19) if s<0 else (-117,36,-20)
        joint(body,knee,ankle,4.65)
        joint(body,np.add(knee,(1,5*s,0)),np.add(ankle,(3,4.7*s,0)),2.28)
        joint(body,np.add(knee,(-4,0,4)),np.add(knee,(-5,0,-2)),3.29)
        shoulder = (4,-33,79) if s<0 else (10,23,86)
        elbow = (-13,-42,36) if s<0 else (-7,34,44)
        wrist = (-48,-34,39) if s<0 else (-34,11,30)
        # Clavicle and scapula meet at the humeral head.
        clavicle = (-3,-18,81) if s<0 else (0,9,83)
        joint(body,(-6,-3.9,78),clavicle,2.38)
        joint(body,clavicle,shoulder,2.35)
        body.solid([[(x+d,y*s-4,z) for x,y,z in
                     ((8,26,82),(8,20,78),(15,14,80),(17,11,67),(16,21,58),(12,25,71))]
                    for d in (-1.3,1.1)],'Bone')
        limb(collection,'Humerus',shoulder,elbow,1.56,s)
        forearm(body,elbow,wrist,s,1.47)
        hand(body,wrist,(-.93,.1,-.25) if s<0 else (-.69,-.72,-.21),s)
    body.finish(collection)

    spoils = Piece('Mourn | Broken vambrace and rime')
    origin = np.array((-48,-35.7,38))
    axis = unit((35,-9,-2))
    P = frame(origin,axis)
    for lo,hi,r in ((1,3.5,7.97),(3,12.7,7.54),(12,15.44,8.47)):
        spoils.solid([[P((r+t)*cos(a),(r+t)*sin(a),z) for t,z in
                        ((-1,lo),(0,lo),(.14,lo+.61),(.2,hi-.27),(-.13,hi),(-1,hi))]
                    for a in np.linspace(-1.9,3.56,36)],'Rust' if lo==3 else 'Brass')
    for i in range(8):
        a = -.98+.61*i
        rivet(spoils,P(7.73*cos(a),7.73*sin(a),5.3),
              P(cos(a),sin(a),0)-origin,.65)
    torn_mantle(spoils)
    spoils.finish(collection)
    bow(collection)
    remains = Piece('Mourn | Splinters in the pass')
    fallen_ribs(remains)
    remains.finish(collection)
    weapons = Piece('Mourn | Sword through the heart')
    sword(weapons,(-29,21,120),(-.39,.38,1),109,1.13)
    pike(weapons,(15,11,44),(-42,-63,112),.86)
    pike(weapons,(2,-16,59),(-16,70,79),.83)
    pike(weapons,(-13,11,-7),(-32,61,56),.72)
    weapons.finish(collection)


def visor(collection):
    head = np.array((0,0,9.88))
    tilt = rotation(19,11,10)
    scale = .94
    relic(collection,'Visor | The buried dead','Skull',head,tilt,scale,13)
    helm = Piece('Visor | The split spangenhelm')
    old_frost(helm,head,tilt,scale)
    def P(x,y,z):
        return head + tilt @ (np.array((x,y,z))*scale)
    def rim(a,r,z):
        return P(.18-11.42*r*cos(a),8.93*r*sin(a),z)

    def crust(center,radii,phase):
        # A windward wedge of packed rime, with its underside sunk into
        # the plate or eye socket. The drift has a thin scalloped lip.
        rx,ry,rz = radii
        def lip(a,t,h):
            r = t*(1+.13*sin(5*a+phase)+.078*sin(13*a-phase))
            return center+np.array((rx*r*cos(a),ry*r*sin(a),
                rz*(h+r*.14*sin(4*a+phase)+.1*r*cos(7*a))))
        helm.solid([[lip(a,t,h) for a in np.linspace(0,tau,27,endpoint=False)]
                   for t,h in ((.36,-.91),(.78,-.54),(1,.02),(.87,.32),
                               (.56,.71),(.22,.88),(.07,.92))],'Snow')

    # Most of the dome and the nose guard have fallen away. One quarter
    # remains caught behind the left temple, rough-edged on both breaks.
    profile = [(-1.4,.99),(.41,1.01),(2.6,1.023),(5.31,.97),(7.52,.878),
               (8.27,.82),(9.7,.71),(10.86,.51),(11.43,.32),(11.58,.18)]
    def edge(z,r,t,d):
        a = -1.05-3.09*t
        a -= max(0,1-t*3.52)*(.28+.034*z+.26*cos(3.5*z))
        a += max(0,t*3.3-2.3)*(.36*sin(1.8*z)+.25)
        dent = .022*sin(11*a+z*.44)+.017*cos(a*5-z)
        lip = .19*sin(19*t)+.31*sin(44*t+.7*z)
        return rim(a,r+dent+d,z+lip)
    for t0,t1 in ((0,.27),(.274,.57),(.556,.84),(.856,1)):
        outline = [(z,r,-.046) for z,r in reversed(profile)]+[(z,r,0) for z,r in profile]
        helm.solid([[edge(z,r,t,d) for z,r,d in outline] for t in np.linspace(t0,t1,21)],'Rust')
    for t in (.13,.279,.56,.821,.94):
        helm.solid([[edge(z,r,t+u,d) for u,d in
                    ((-.015,-.039),(-.016,.033),(-.009,.064),(0,.076),(.012,.051),(.011,-.042))]
                    for z,r in profile[:-2]],'Brass')
        for z,r in (profile[1],profile[3],profile[5]):
            pos = edge(z,r,t,.068)
            rivet(helm,pos,pos-head,.24)
    # A bent hinge and three torn sections of the old brow band.
    for lo,hi in ((.59,1.34),(1.46,2.97),(3.17,4.6)):
        def plate(a,t,z):
            torn = max(0,1-abs(a-lo)*8)+max(0,1-abs(a-hi)*8)
            return rim(-a+.13*sin(4*z)*torn,1.041+t+.029*sin(7*a),
                       z+.79*cos(a)+.37*sin(4*a)-.6*torn)
        helm.solid([[plate(a,t,z) for t,z in
                    ((-.077,1.9),(.026,1.9),(.049,2.11),(.038,4.48),(-.06,4.51))]
                    for a in np.linspace(lo,hi,36)],'Rust')
        for z in (2.24,4.28):
            helm.solid([[plate(a,d,z+t) for d,t in
                       ((.014,-.21),(.074,-.19),(.07,.16),(.022,.17))]
                       for a in np.linspace(lo+.03,hi-.03,29)],'Brass')
        for a in np.linspace(lo+.11,hi-.11,6):
            at = plate(a,.053,3.1)
            rivet(helm,at,at-head,.23)
    cheek = [(3,-5.91,3.5,7.81),(1,-5.42,4.47,8.11),(-.6,-4.81,5.1,8.64),
             (-1.59,-4.57,5.2,8.51),(-2.06,-2.86,5.16,8.34),(-2.37,-5.17,5.02,8.41),
             (-4.41,-6.48,4.28,8.91),(-6.72,-7.31,2.92,9.26),(-8.94,-8.91,.41,9.13),
             (-10.73,-11.27,-3.16,8.59),(-11.41,-10.86,-7.74,8.04)]
    helm.solid([[P(x+(y-x)*t,-w-v,z) for t,v in
                ((0,-.61),(0,.09),(.08,.43),(.55,.87),(1,.25),(1,-.42),(.57,.13))]
                for z,x,y,w in cheek],'Rust')
    for piece in (cheek[:4],cheek[5:]):
        helm.solid([[P(x+dx,-w-dy,z) for dx,dy in
                    ((-.22,-.52),(-.28,.04),(.15,.49),(.69,.56),(.93,-.37))]
                    for z,x,_,w in piece],'Brass')
    rivet(helm,P(-2.1,-8.98,.13),tilt @ (0,-1,0),.87)
    for z,x,_,w in cheek[3:10:2]:
        rivet(helm,P(x+.86,-w-.52,z),tilt @ (0,-1,0),.28)
    for p,d in [((-5.26,-8.89,-.93),(.64,.92,.43)),((-5.42,-8.29,-3.32),(.77,.68,.39)),
                ((2.12,1.53,10.21),(3.15,2.73,.86)),((3.65,2.64,9.59),(2.03,2.46,.78))]:
        crust(P(*p),d,p[1])
    # The original nasal bar now lies at the foot of the cheek guard.
    nasal = [(-7,-4.37,.34,.53),(-5,-4.97,1.94,1.27),(-4.16,-4.92,2.37,.68),
             (-3.9,-4.91,2.54,1.03),(-1,-4.72,3.21,1.22),
             (1.78,-4.09,2.62,1.51),(4.9,-3.55,.89,2.11),(6.6,-3.21,-.21,1.69)]
    helm.solid([[(x-7.4,y+w*t,z+h) for t,h in
                ((-.89,-.51),(-1,0),(-.78,.18),(0,.52),(.71,.17),(1,0),(.87,-.57))]
                for x,y,z,w in nasal],'Rust')
    helm.solid([[(x-7.4,y+w*t,z+h) for t,h in
                ((-.21,.26),(0,.72),(.21,.26),(0,.2))]
                for x,y,z,w in nasal[2:]],'Brass')
    helm.finish(collection)


def forearm(body,elbow,wrist,side,k):
    axis = unit(np.subtract(wrist,elbow))
    dist = np.linalg.norm(np.subtract(wrist,elbow))
    P = frame(np.asarray(elbow),axis,(0,1,0))
    # The radius widens towards the wrist; the ulna carries the elbow hook.
    for sign,profile in (
        (-1,[(-.06,2.09),(.016,2.65),(.116,1.83),(.43,1.13),(.72,.93),
             (.9,1.01),(.97,1.34),(1.04,.89)]),
        (1,[(-.015,1.1),(.029,1.71),(.064,1.37),(.147,1.14),(.44,.96),
            (.76,1.34),(.93,1.76),(1,2.06),(1.048,1.21)])):
        def row(t,r):
            spread = 1.41+1.19*sin(pi*t)
            offset = sign*side*spread
            return [P(k*(r*cos(a)+.48*sign-1.31*sin(t*pi)),
                      k*(offset+.89*r*sin(a)*(.94+.076*sin(a*3+t))),t*dist)
                    for a in np.linspace(0,tau,16,endpoint=False)]
        body.solid([row(t,r) for t,r in profile],'Bone')


def vertebra(body,p,up,r):
    P = frame(np.array(p),up)
    body.solid([[P(t*r*(.84*cos(a)+.12*cos(2*a)),r*t*sin(a),r*(h+.04*sin(3*a)))
                for a in np.linspace(0,tau,22,endpoint=False)]
                for h,t in ((-.69,.68),(-.54,.96),(-.39,1.04),(-.19,.89),
                            (.16,.86),(.37,1.04),(.49,1),(.61,.77))],'Bone')
    for s in (-1,1):
        joint(body,P(.12*r,.51*s*r,.11*r),P(.76*r,1.43*s*r,.41*r),r*.31)
        joint(body,P(.14*r,.48*s*r,-.19*r),P(1.23*r,.23*s*r,.12*r),r*.36)
    body.solid([[P(x*r,w*r*cos(a),r*(h+v*sin(a)))
                for a in np.linspace(0,tau,12,endpoint=False)] for x,w,h,v in
                ((.85,.46,.09,.41),(1.29,.51,.16,.47),(1.64,.28,-.11,.36),
                 (2.1,.21,-.44,.25),(2.27,.24,-.55,.19),(2.42,.12,-.58,.08))],'Bone')


def sentinel(collection):
    # The breast is open to the storm. The right side has folded towards
    # the sword and the other arm props up the broken half of the shoulder.
    center = np.array((-6,-1,32))
    turn = rotation(-21,-23,12)
    def P(x,y,z):
        return center+turn @ (np.array((x,y,z))*1.27)
    head = P(2.1,.73,31.7)
    nod = rotation(-24,-32,26)
    relic(collection,'Sentinel | Broken crown','Skull',head,nod,1.29,22)
    relic(collection,'Sentinel | Open breast','Ribs',center,turn,(1.32,1.39,1.27))
    bones = Piece('Sentinel | Shoulders and vertebrae')
    old_frost(bones,head,nod,1.29)
    spine = [(1,-30,5),(1,-26,4.6),(1.5,-22,4.7),(2.5,-18.5,4.34),
             (3.8,-15,4.04),(5.4,-12,3.8),(6.3,-9,3.8),(6.9,-6,3.71),
             (7.5,-3,3.69),(7.8,0,3.61),(8.23,3,3.49),(8.61,6,3.52),
             (8.4,9,3.49),(8.1,11.8,3.32),(7.8,14.5,3.16),(7.23,17.13,3.14),
             (6.34,19.72,3.12),(5.74,22.24,2.92),(5.11,24.65,2.86),
             (4.85,27.05,2.81),(4.71,29.34,2.8)]
    for i,(x,z,r) in enumerate(spine):
        d,h,_ = spine[max(0,i-1)]
        a,b,_ = spine[min(len(spine)-1,i+1)]
        vertebra(bones,P(x,0,z),turn @ (a-d,0,b-h),r)
    for s in (-1,1):
        shoulder = P(2,18*s,12)
        elbow = np.array((-29,-37,21) if s<0 else (-9,35,2))
        wrist = np.array((-47,-14,2) if s<0 else (-34,12,14))
        collar = [P(-6,0,10),P(-7,6*s,12),P(-4,10*s,12.7),P(.31,15*s,13.6),shoulder]
        for a,b in zip(collar,collar[1:]):
            joint(bones,a,b,1.54)
        bones.solid([[P(x+d,s*y,z) for x,y,z in
                     ((2,17,12),(6,11,13),(9,5,13),(10,7,4),(9,9,-1),(7,14,5))]
                    for d in (-.84,.91)],'Bone')
        limb(collection,'Humerus',shoulder,elbow,1.33,s)
        forearm(bones,elbow,wrist,s,1.25)
        if s<0:
            hand(bones,wrist,(-.74,.57,-.38),s)
    bones.finish(collection)

    # A pair of bent lames survives on the higher shoulder. Empty space
    # between the arcs shows the humerus and the split in the scapula.
    armour = Piece('Sentinel | Broken shoulder and ice')
    arm = P(2,-18,12)
    A = frame(arm,arm-(-29,-37,21))
    for j,start,end in ((0,.26,3.44),(1,1.29,3.25)):
        def fold(a,r,h):
            d = 8.32-1.02*j+r+.33*sin(5*a)+.15*sin(11*a)
            return A(-d*cos(a),-d*sin(a),h-4.6*j-1.61*sin(a)+.57*cos(7*a))
        angles = np.linspace(start,end,34)
        armour.solid([[fold(a,r,h) for r,h in
                      ((-1.7,4.1),(-.81,4.23),(.12,1.24),(.38,-.37),(1.39,-2.41),
                       (1.18,-2.88),(.39,-2.83),(-.51,-.31))] for a in angles],'Rust')
        armour.solid([[fold(a,r,h) for r,h in
                      ((.68,-2.01),(1.54,-2.23),(1.52,-2.64),(1.01,-2.77))]
                      for a in angles],'Brass')
        for a in angles[2:-1:5]:
            q = fold(a,.38,-.46)
            rivet(armour,q,q-arm,.44)
        for a in angles[17:31:2]:
            ice(armour,fold(a,.81,-2.54),.28+.17*sin(a*6)**2,1.62+2.68*cos(a*4)**2)
    armour.finish(collection)

    guard = np.array((-41.6,6.6,6.7))
    up = unit((-.41,-.09,1))
    grip = frame(guard,up)
    weapons = Piece('Sentinel | Bare fingers on the buried sword')
    sword(weapons,guard,up,34,.69)
    for i in range(4):
        h = 4.36+i*2.11
        path = [(-34,12,13+.52*i),grip(1.9,2.73,h),grip(-1.45,2.12,h+.19),
                grip(-2.43,-.22,h+.36),grip(-.85,-1.95,h+.39)]
        for j in range(2 if i==3 else 4):
            joint(weapons,path[j],path[j+1],.99-.13*j)
    joint(weapons,(-34,12,14),grip(3.1,-2.27,11),1.21)
    joint(weapons,grip(3.1,-2.27,11),grip(.34,-2.6,9.1),.94)
    pike(weapons,(6,11,18),(-34,-61,77),.87)
    pike(weapons,(-11,-4,27),(26,56,72),.76)
    weapons.finish(collection)


def build():
    PALETTE.update(Bone=(.63,.54,.41),Brass=(.46,.25,.08),Rust=(.24,.096,.049),
                   Steel=(.149,.172,.19),Wood=(.091,.052,.027),Dark=(.017,.014,.011),
                   Snow=(.79,.87,.94))
    for name,sculpt in (('Mourn',mourn),('Sentinel',sentinel),('Visor',visor)):
        collection = bpy.data.collections.new(name)
        bpy.context.scene.collection.children.link(collection)
        sculpt(collection)
