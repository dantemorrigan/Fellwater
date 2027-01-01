"""Blackspire throne and lower crypt. The CC0 bones retain their cavity shading.
See ArtSource/Hearth/Roadside/SOURCES.md for the original Blender Studio credit.
"""
from functools import cache
from math import cos, sin, pi, radians, tau
from pathlib import Path
import numpy as np

from hearth_blender import panel
from vespers_furniture import plinth, foliate_boss


def rotation(x,y,z):
    a,b,c = map(radians,(x,y,z))
    return (np.array([[cos(c),-sin(c),0],[sin(c),cos(c),0],[0,0,1]]) @
            np.array([[cos(b),0,sin(b)],[0,1,0],[-sin(b),0,cos(b)]]) @
            np.array([[1,0,0],[0,cos(a),-sin(a)],[0,sin(a),cos(a)]]))


@cache
def anatomy(name):
    import bpy
    path = Path(__file__).resolve().parents[1]/'ArtSource/Hearth/Roadside/Roadside.blend'
    with bpy.data.libraries.load(str(path)) as (_,library):
        library.objects = ['Vale'+name]
    obj = library.objects[0]
    mesh = obj.data
    coords = np.array([tuple(v.co) for v in mesh.vertices])
    tint = [v.color[0] for v in mesh.color_attributes['Weather'].data]
    faces = [tuple(f.vertices) for f in mesh.polygons]
    bpy.data.objects.remove(obj)
    if not mesh.users:
        bpy.data.meshes.remove(mesh)
    return restore(name,coords,faces,tint)


def restore(name,coords,faces,tint):
    # Undo the lie of each bone on the hillside. The ribs in the source
    # are a single side open along the sternum. Share the median vertices.
    x,y = dict(Skull=(-41,13), Ribs=(-80,17), Femur=(3,90))[name]
    p = coords @ rotation(x,0,0) @ rotation(0,y,0)
    p -= (p.max(0)+p.min(0))/2
    p = p[:,[1,0,2]]
    if name=='Ribs':
        p[:,1] -= p[:,1].min()
        side = np.flatnonzero(p[:,1]>.001)
        remap = np.arange(len(p))
        remap[side] = len(p)+np.arange(len(side))
        p = np.vstack([p,p[side]*(1,-1,1)])
        faces += [tuple(int(remap[i]) for i in reversed(f)) for f in faces]
        tint += [tint[i] for i in side]
    return p,[(f,max(.45,sum(tint[i] for i in f)/len(f))) for f in faces]


def relic(part,name,center,turn,scale=1,floor=False):
    p,faces = anatomy(name)
    world = (p*scale) @ turn.T + center
    if floor:
        world[:,2] -= world[:,2].min()-center[2]
    # Section stores Blender vertices, with its Y axis facing left.
    offset = len(part.verts)
    part.verts.extend(map(tuple,world*(1,-1,1)))
    for face,shade in faces:
        part.faces.append(tuple(offset+i for i in face))
        part.layers.append(('Bone',shade,.2,.2,center))


def ossuary(part):
    for x,y,z,roll,tilt,yaw,k in (
        (-23,-25,0,71,-14,23,1.04),(-27,-5,0,-12,32,35,.98),
        (-21,15,0,-60,4,-15,1.08),(-2,-19,0,52,17,120,1.02),
        (-4,5,0,0,68,35,1.03),(6,27,0,-44,7,-71,.95),
        (20,-9,0,22,40,54,.96),(32,-35,0,10,1,137,1.08),
        (-43,32,0,-47,-8,14,.92),(-14,-10,12,11,16,-37,1.04),
        (-12,9,13,36,28,18,.97),(6,-5,12,5,53,90,1.03)):
        relic(part,'Skull',(x,y,z),rotation(roll,tilt,yaw),k,True)


def spindle(part,origin,axis,profile,material,sides=12):
    w = np.array(axis)/np.linalg.norm(axis)
    u = np.cross(w,(0,1,0) if abs(w[1])<.85 else (1,0,0))
    u /= np.linalg.norm(u)
    v = np.cross(w,u)
    rays = [u*cos(i*tau/sides)+v*sin(i*tau/sides) for i in range(sides)]
    part.solid([[origin+h*w+r*ray for ray in rays] for h,r in profile],material,.86)


def bone(part,a,b,r):
    d = np.subtract(b,a)
    n = np.linalg.norm(d)
    spindle(part,a,d,[(-.33*r,r),(.38*r,1.38*r),(.23*n,.74*r),(.64*n,.62*r),
                      (.89*n,.83*r),(n,1.24*r),(n+.27*r,.81*r)],'Bone',8)


def diadem(part,center,turn):
    def point(a,r,z):
        return center+turn @ (1.4+12.7*r*cos(a),9.8*r*sin(a),z)
    for j in range(12):
        a = j*pi/6
        for material,profile in (
                ('Brass',[(.93,3.8),(1,3.8),(1,8.7),(.93,8.7)]),
                ('Gold',[(.96,4),(1.04,4),(1.04,4.9),(.96,4.9)]),
                ('Gold',[(.96,8),(1.04,8),(1.04,9),(.96,9)])):
            part.solid([[point(a+t*pi/24,r,z) for r,z in profile] for t in range(-2,3)],material)
        h = 26 if j==6 else 21 if j%2==0 else 14
        part.solid([[point(a+t*w,r,z) for t,r in ((-1,.96),(0,1.06),(1,.96),(0,.92))]
                    for z,w in ((6,.24),(11,.09),(h-2,.14),(h,.012))],'Gold')
        part.solid([[point(a+t,r,z) for t,z in ((-.08,6.4),(0,5),(.08,6.4),(0,7.8))]
                    for r in (1.02,1.11)],'Velvet')


def collar(part):
    # A seal and a pair of gilt chains caught between the breast and cloak.
    seal = (-9,-4,140)
    spindle(part,seal,(-1,0,0),[(-1,4.6),(0,5.4),(1,5.4),(1.5,4.7)],'Brass',20)
    foliate_boss(part,lambda d,u,v:(-10.5-d,-4+u,140+v),4,'Gold')
    for s in (-1,1):
        def arc(t):
            return np.array((-9+16*t*t,-4+s*(3+15*t),142+18*t**1.45))
        for i in range(10):
            a,b = arc(i/10),arc((i+1)/10)
            w = (b-a)/2
            u = np.cross(w,(1,0,0) if i%2 else (0,1,0))
            u /= np.linalg.norm(u)
            v = np.cross(w,u)
            v /= np.linalg.norm(v)
            part.solid([[(a+b)*.5+(1.34+h)*w*cos(t)+(1+h)*u*sin(t)+r*v
                         for h,r in ((-.23,-.24),(.23,-.24),(.23,.24),(-.23,.24))]
                        for t in (j*pi/4 for j in range(9))],'Brass')
        spindle(part,arc(1),(1,0,0),[(-1.8,1.8),(-.5,3),(2,3)],'Gold')


def king(part):
    head = np.array((4,-9,181))
    nod = rotation(13,-22,-12)
    relic(part,'Skull',head,nod,1.23)
    diadem(part,head,nod)
    relic(part,'Ribs',(6,-4,144),rotation(6,15,-8),1.22)
    collar(part)
    bone(part,(6,-4,160),(11,-7,165),1.2)
    # Spine arches back against the remains of the mantle.
    for x,y,z,r in ((0,0,104,6),(5,0,110,5),(8,-1,115,4),(9,-1,119,4),
                    (11,-2,123,4),(13,-3,127,4),(14,-3,131,4),(15,-4,135,4),
                    (16,-4,139,4),(17,-5,143,4),(18,-5,147,4),(18,-6,151,4),
                    (18,-6,155,4),(17,-6,159,4),(16,-7,163,3),(15,-7,166,3),
                    (13,-7,169,3),(11,-8,172,3),(9,-8,175,3)):
        spindle(part,(x,y,z),(0,0,1),[(-3,.72*r),(-1,r),(1,.8*r),(2.6,r)],'Bone',8)
    for s in (-1,1):
        part.solid([[(x,s*y,z) for x,y in ring] for z,ring in (
            (94,[(-13,1),(-12,7),(-7,12),(2,9),(3,3)]),
            (104,[(-19,1),(-15,8),(-9,16),(5,13),(5,7)]),
            (115,[(-5,11),(-6,16),(-2,20),(9,16),(8,9)]))],'Bone')
        relic(part,'Femur',(-37,s*17,101),rotation(0,86,-s*14),(1.15,s*1.15,1.29))
        knee = (-65,s*24,98)
        ankle = (-82,s*31,42)
        bone(part,knee,ankle,3.65)
        bone(part,(-65,s*28,97),(-82,s*35,42),1.65)
        bone(part,(-70,s*24,101),(-69,s*24,96),2.9)
        bone(part,ankle,(-91,s*34,29),3.7)
        for j in range(5):
            toe = (-99+j,s*(29+2.5*j),21)
            bone(part,(-90,s*34,30),toe,1.1)
            bone(part,toe,(-104+j,s*(29+2.7*j),16+j*.55),1)
        shoulder = (7,-5+s*24,159-s*3)
        elbow = (-6,s*32,123) if s>0 else (-10,-40,124)
        wrist = (-35,s*19,109) if s>0 else (-37,-22,109)
        bone(part,(2,-5,157),shoulder,2.35)
        bone(part,shoulder,elbow,3.3)
        bone(part,elbow,wrist,1.7)
        bone(part,np.add(elbow,(-1,s*4,-1)),np.add(wrist,(0,s*4,-1)),1.6)
        if s<0:
            spindle(part,np.add(wrist,(0,-2,0)),np.subtract(elbow,wrist),
                    [(0,4),(1,4.9),(2,4.2),(6,4.2),(7,4.9),(8,4)],'Brass')
        for j in range(5):
            knuckle = (-44+j*.35,s*(15+j*2.5),107)
            bone(part,wrist,knuckle,.85)
            if j==0 or (s>0 and j==4):
                continue
            joint = (-49,s*(14+j*2.8),106)
            bone(part,knuckle,joint,.7)
            bone(part,joint,(-52,s*(13+j*3),104),.66)
        # The surviving shoulder folds spread along the seat, then tear
        # into uneven strips where they hang over the first stone tread.
        rows = []
        for x,z,offset,w in ((6,161,14,8),(16,163,16,11),(25,148,21,14),
                             (24,121,18,18),(12,98,22,21),(-11,95,24,23),
                             (-41,95,32,17),(-58,87,33,15),(-62,69,33,14),
                             (-65,31,34,16),(-78,29,35,19)):
            rows.append([(x+2*sin(i*1.2),s*(offset+w*(i/10-1)),z+2.5*cos(i*1.32))
                         for i in range(21)])
        rows.append([(-82-11*(.5+.5*sin(i*9+s)),y,24+1.3*cos(i)) for i,(_,y,z) in enumerate(rows[-1])])
        for i in range(20):
            part.solid([[(row[k][0]+d,row[k][1],row[k][2]+d)
                         for k,d in ((i,0),(i+1,0),(i+1,.65),(i,.65))]
                        for row in rows],'Brass' if i in (1,18) else 'Velvet',.56)


def lever_base(part):
    plinth(part,0,0,[(-2,41,34),(9,41,34),(14,36,29),(19,36,29),
                     (23,31,25),(65,26,22),(71,30,25),(76,30,25)],'Greenstone')
    plinth(part,0,0,[(72,31,26),(77,31,26),(81,28,23)],'Rust')
    for s in (-1,1):
        def side(d,x,z):
            return x,s*d,z
        panel(part,side,[(-26,79),(26,79),(19,88),(14,109),(8,115),
                         (-8,115),(-14,109),(-19,88)],9,19,'Iron')
        spindle(part,(0,0,100),(0,s,0),[(16,12),(21,12),(22,9),(24,9),(25,6)],'Brass')
        foliate_boss(part,lambda d,u,v: side(25+d,u,100+v),5,'Rust')
        for x in (-16,16):
            spindle(part,(x,0,85),(0,s,0),[(18,3),(21,3),(22,2)],'Rust',6)
    for x in (-26,26):
        spindle(part,(x,0,76),(0,0,1),[(0,4),(12,4),(14,3)],'Brass',8)
    spindle(part,(0,0,100),(0,1,0),[(-20,5),(20,5)],'Iron')


def lever(part):
    axis = rotation(0,37.5,0)[:,2]
    spindle(part,(0,0,0),(0,1,0),[(-9,10),(-7,12),(7,12),(9,10)],'Rust',20)
    spindle(part,(0,0,0),axis,[(6,6),(17,5),(21,3),(50,3),(57,5),(61,4)],'Iron')
    for h in (17,46,52):
        spindle(part,(0,0,0),axis,[(h,5),(h+1,5.5),(h+3,5.5),(h+4,5)],'Brass')
    for s in (-1,1):
        spindle(part,60*axis,(0,s,0),[(-.1,4.5),(3,4.5),(5,1.75),(18,1.75),(19,2.3)],'Oak',20)
        spindle(part,60*axis,(0,s,0),[(18,2.3),(19,3.2),(21,3.2),(22,2)],'Brass',20)
