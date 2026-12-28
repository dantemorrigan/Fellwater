"""Hearth | The hollow crown. Run in a new Blender 5.3 scene with -- --new.
Run on the edited Blackspire.blend without --new to export only."""
import sys
from pathlib import Path
from math import hypot, pi, cos, sin, sqrt, tau

import bpy
import numpy as np
from mathutils import Vector

sys.path.insert(0, str(Path(__file__).resolve().parent))
from chapel_blender import Section, scene, jitter, divisions

OUT = Path(__file__).resolve().parents[1] / 'ArtSource/Hearth'


def stone(rings, finish='Fellstone', value=.67):
    part.solid([[(x*100,y*100,z*100) for x,y,z in row] for row in rings], finish, value)


def shaft(x,y,profile,finish='Fellstone',n=8):
    # Circumradius, with flats facing the cardinal axes.
    angles = [(i+.5)*tau/n for i in range(n)]
    stone([[(x+r*cos(a),y+r*sin(a),z) for a in angles] for z,r in profile],
          finish, .88 if finish=='Dressed' else .62)


def plane(x,y,a):
    return lambda r,w,z: (x+r*cos(a)-w*sin(a), y+r*sin(a)+w*cos(a), z)


def pier(p, profile, finish='Dressed'):
    stone([[p(u,w*s,z) for u,s in ((l,-1),(r,-1),(r,1),(l,1))]
           for z,l,r,w in profile], finish, .82)


def finish():
    # The chapel tool sets UV density for a 165 cm scan. The larger
    # masonry sample needs continuous world-aligned beds across voussoirs.
    mesh=part.finish(scene.collection).data
    normals=np.empty((len(mesh.polygons),3),np.float32)
    mesh.polygons.foreach_get('normal',normals.ravel())
    mat=np.empty(len(normals),np.int32)
    mesh.polygons.foreach_get('material_index',mat)
    coords=np.empty((len(mesh.vertices),3),np.float32)
    mesh.vertices.foreach_get('co',coords.ravel())
    indices=np.empty(len(mesh.loops),np.int32)
    mesh.loops.foreach_get('vertex_index',indices)
    uv=np.empty((len(indices),2),np.float32)
    layer=mesh.uv_layers.active.data
    layer.foreach_get('uv',uv.ravel())
    axis=np.repeat(abs(normals).argmax(axis=1),3)
    tiled=np.repeat(np.array([m.name not in ('Oak','Shale') for m in mesh.materials])[mat],3)
    for n,ab in enumerate(((1,2),(0,2),(0,1))):
        active=tiled & (axis==n)
        uv[active]=coords[indices[active]][:,ab]/560
    wall=tiled & (axis!=2)
    n=np.repeat(normals[:,:2],3,axis=0)[wall]
    u=n[:,0]*coords[indices[wall],1]-n[:,1]*coords[indices[wall],0]
    uv[wall,0]=u/(560*np.linalg.norm(n,axis=1))
    layer.foreach_set('uv',uv.ravel())


def cord(p,depth,points,r,mat='Dressed',sides=6):
    # Mouldings follow a path in the plane of the facade.
    rings=[]
    for i,(u,v) in enumerate(points):
        x,y=points[max(i-1,0)]
        a,b=points[min(i+1,len(points)-1)]
        length=hypot(a-x,b-y)
        nx,ny=(b-y)/length,(x-a)/length
        rings.append([p(depth+r*cos(t*tau/sides),u+r*nx*sin(t*tau/sides),
                         v+r*ny*sin(t*tau/sides)) for t in range(sides)])
    stone(rings,mat,.91)


def roundel(p,depth,u,v,r,size,mat='Dressed',count=20):
    cord(p,depth,[(u+r*cos(i*6.281/count),v+r*sin(i*6.281/count))
                  for i in range(count+1)],size,mat)


def ashlar(p,x0,x1,z0,z1,d,course=.49):
    # Irregular chamfers preserve individual joints at eye height.
    for bottom,top in divisions(z0,z1,course):
        for left,right in divisions(x0,x1,course*2.1):
            h=top-bottom
            w=right-left
            face=d+jitter(.08,.16)
            rows=[]
            chips=[jitter(.03,.11)*min(h,w) for _ in range(4)]
            for depth,bevel in ((d-.14,.005),(face-.035,.008),(face,.032)):
                a,b,c,e=chips
                rows.append([p(depth,u,v) for u,v in (
                    (left+bevel,bottom+bevel+a),(left+bevel+a,bottom+bevel),
                    (right-bevel-b,bottom+bevel),(right-bevel,bottom+bevel+b),
                    (right-bevel,top-bevel-c),(right-bevel-c,top-bevel),
                    (left+bevel+e,top-bevel),(left+bevel,top-bevel-e))])
            stone(rows,'Fellstone',jitter(.54,.94))


def ironwork(p,d):
    # Split leaves, diamond bosses and scroll ends, plus paired drop rings.
    for side in (-1,1):
        for z in (.68,2.94,5.31,8.61,11.4):
            end=3.98 if z<10 else 3.61
            for sign in (-1,1):
                path=[(side*end,z),(side*2.67,z)]
                for i in range(32):
                    a=i*5.54/31
                    r=.58-.012*i
                    path.append((side*(1.48-r*sin(a)),z+sign*(.58-r*cos(a))))
                cord(p,d+.23,path,.057,'Lime',10)
            for j in range(8):
                x=side*(.29+.46*j)
                stone([[p(d+e,x+r*cos(k*tau/8),z+r*sin(k*tau/8)) for k in range(8)]
                       for e,r in ((.17,.091),(.26,.084),(.31,.042))],'Shale',.89)
            x,y,_=p(d+.24,side*3.94,z)
            shaft(x,y,[(z-.38,.08),(z-.31,.16),(z-.22,.116),
                       (z+.22,.116),(z+.31,.16),(z+.38,.08)],'Lime',16)
        x=side*.53
        for m in range(8):
            a=m*pi/4
            stone([[p(d+e,x+r*cos(a)-s*sin(a),1.83+r*sin(a)+s*cos(a))
                    for e,s in ((.1,-w),(.22,-w),(.22,w),(.1,w))]
                   for r,w in ((.04,.034),(.23,.088),(.36,.003))],'Shale')
        roundel(p,d+.32,x,1.64,.184,.042,'Lime',36)
        roundel(p,d+.25,x,1.83,.078,.051,'Shale',20)


def shrine(p,d,w,spring):
    for side in (-1,1):
        for j in range(5):
            u=side*(w+.08+j*.29)
            depth=d+.79-j*.125
            x,y,_=p(depth,u,0)
            shaft(x,y,[(-1,.24),(.18,.24),(.26,.20),(.72,.18),(.81,.214),
                       (.9,.139),(spring-.56,.136),(spring-.38,.193),
                       (spring-.13,.22),(spring,.20)],'Dressed',16)
            arc=[(u-side*(w+.28*j)*2*(1-cos(i*pi/144)),
                  spring+(w+.28*j)*2*sin(i*pi/144)) for i in range(49)]
            cord(p,depth,arc,.13,'Dressed',12)
        for i in range(24):
            # Radiating wedges stand proud of the last moulding.
            rows=[]
            for a in ((i+.022)*pi/72,(i+.976)*pi/72):
                rows.append([p(d+e,side*(r*cos(a)-5.31),spring+r*sin(a))
                             for e,r in ((.01,10.65),(.32,10.65),(.39,10.73),
                                         (.38,11.34),(.29,11.41),(.01,11.41))])
            stone(rows,'Dressed',jitter(.56,.92))
        for k in range(1,12):
            a=k*pi/36
            x,y,z=p(d+.18,side*(11.32*cos(a)-5.31),spring+11.32*sin(a))
            needle(x,y,z,.22,1.26)
    # Twelve carved petals and a circular boss, no figurative statuary.
    roundel(p,d+.29,0,18.95,1.22,.13,'Dressed',64)
    for k in range(12):
        a=k*pi/6
        path=[]
        for j in range(25):
            t=j*6.28/24
            r=.68+.41*cos(t)
            path.append((r*cos(a)-.15*sin(t)*sin(a),18.95+r*sin(a)+.15*sin(t)*cos(a)))
        cord(p,d+.32,path,.052)
    roundel(p,d+.33,0,18.95,.23,.077)


def lancet(p,d,z,w,h,gate=False):
    # Compound pointed archivolts, blind tracery and a recessed inner light.
    def arc(t):
        return sqrt(4-(abs(t)+1)**2)*w
    spring = z+h-sqrt(3)*w
    points = [(-w,z)] + [(i*w/12,spring+arc(i/12)) for i in range(-12,13)] + [(w,z)]
    stone([[p(depth,u,v) for u,v in points] for depth in (d-.1,d+.04)],'Soot')
    for f,t,depth,mat in [(.96,1.16,.16,'Lime'),(1.05,1.11,.27,'Dressed'),(.97,1.015,.19,'Fellstone')]:
        for i in range(len(points)-1):
            rows = []
            for u,v in points[i:i+2]:
                rows.append([p(d+e*w,u*s,z+(v-z)*s) for e,s in
                             ((0,f),(depth,f),(depth,t),(0,t))])
            stone(rows,mat)
    if gate:
        ironwork(p,d)
        shrine(p,d,w,spring)
        for j in range(-10,11):
            u = j*.09*w
            top = spring+arc((abs(j)+.5)*.09)
            stone([[p(d+e,u+v,z1) for e,v in ((0,-.17),(.12,-.17),(.12,.17),(0,.17))]
                   for z1 in (z,top)], 'Oak',.39)
        for level in (.57,2.83,5.2,8.5,11.29):
            pier(p,[(level,d+.11,d+.21,w),(level+.24,d+.11,d+.21,w)],'Lime')
        for j in (-6,6):
            u = j*w/7
            stone([[p(d+e,u+v,z1) for e,v in ((.21,-.08),(.32,-.08),(.32,.08),(.21,.08))]
                   for z1 in (z,spring+arc((abs(j)+.2)/7))], 'Lime')
    else:
        roundel(p,d+.162*w,0,spring+.826*w,.34*w,.058*w,'Dressed',18)
        for k in range(4):
            a=k*pi/2
            roundel(p,d+.158*w,.166*w*cos(a),spring+(.826+.166*sin(a))*w,
                    .116*w,.035*w,'Fellstone',9)
        for side in (-1,1):
            half=[(side*.78*w,z)]
            for i in range(13):
                a=i*pi/12
                half.append((side*w*(.445+.335*cos(a)),spring+w*(.38*sin(a)-.19)))
            half.append((side*.11*w,z))
            cord(p,d+.16*w,half,.044*w)
        for fraction in (.33,.66):
            y=z+(spring-z)*fraction
            pier(p,[(y,d,d+.105*w,.95*w),(y+.063*w,d,d+.129*w,.95*w)],'Fellstone')
        pier(p,[(z,d,d+w*.14,.07*w),(spring+.35*w,d,d+w*.13,.07*w)])
        for side in (-1,1):
            stone([[p(d+e*w,s*w,t) for s,e in ((u-.05,0),(u+.05,0),(u+.05,.12),(u-.05,.12))]
                   for u,t in ((0,spring),(.51*side,spring+.76*w),(.93*side,spring))])
    pier(p,[(z-.23*w,d-.1,d+.17*w,1.11*w),(z,d-.1,d+.32*w,1.22*w)])


def needle(x,y,z,r,h):
    shaft(x,y,[(z,r),(z+.23*h,r*.91),(z+.27*h,r*1.18),(z+.31*h,r*.77),
               (z+.58*h,r*.49),(z+.77*h,r*.21),(z+h,.025)],'Shale',6)


def tower(name,x,y,r,levels,peak):
    global part
    part = Section(name)
    top = levels[-1]
    shaft(x,y,[(-23,r*1.24),(2,r*1.13),(6,r),(top,r)])
    for level in levels:
        shaft(x,y,[(level-2,r*.97),(level-1,r*1.095),(level-.64,r*1.095),
                   (level-.49,r*1.045),(level,r*1.05),(level+.46,r*.99)],'Dressed')
    height = peak-top
    shaft(x,y,[(top,r*1.06),(top+height*.1,r*.89),(top+height*.48,r*.41),
               (top+height*.81,r*.13),(peak,.055)],'Shale')
    for t,s in ((.09,.96),(.47,.48),(.78,.19)):
        h = top+t*height
        shaft(x,y,[(h-.45,s*r),(h,s*r*1.03),(h+.8,s*r*.82)],'Dressed')
    for j in range(8):
        a = j*pi/4
        wall = plane(x,y,a)
        for lo,hi in zip(levels,levels[1:]):
            width = min(r*.208,(hi-lo)*.145)
            lancet(wall,r*cos(pi/8),lo+2,width,(hi-lo-3)*.77)
        b = a+pi/8
        p = plane(x,y,b)
        pier(p,[(-16,r*.85,r*1.36,r*.141),(8,r*.85,r*1.19,r*.103),
                (top-4,r*.85,r*1.116,r*.068),(top+1,r*.87,r*1.05,r*.067)])
        for h in levels:
            pier(p,[(h-1,r*.86,r*1.23,r*.112),(h,r*.86,r*1.23,r*.112),
                    (h+2,r*.86,r*1.08,r*.085)])
        for lo,hi in zip(levels,levels[1:]):
            # Taper the lateral shafts into the uppermost flying pier.
            for sign in (-1,1):
                xx,yy,_=p(r*1.088,sign*r*.086,0)
                shaft(xx,yy,[(lo,r*.051),(lo+.61,r*.057),(lo+.83,r*.038),
                             (hi-1.75,r*.029),(hi-1.62,r*.044),(hi-1.21,r*.057),
                             (hi-.56,r*.054)],'Dressed',8)
            pier(p,[(lo+.16,r*1.01,r*1.26,r*.102),(lo+.5,r*1.01,r*1.29,r*.114),
                    (lo+.76,r*1.01,r*1.26,r*.093),(lo+4,r*1.01,r*1.06,r*.052)])
            xx,yy,_=p(r*1.202,0,0)
            needle(xx,yy,lo+1,r*.066,min(11,(hi-lo)*.38))
        for i in range(1,9):
            t=.09+i*.046
            xx,yy,_=p(r*(1.026-1.237*t),0,0)
            needle(xx,yy,top+t*height,r*.047,height*.103)
        u,v,_ = p(r*1.034,0,0)
        needle(u,v,top-1,r*.121,height*(.57 if j%2 else .43))
        pier(p,[(top,r*.89,r*1.08,r*.04),(top+height*.1,r*.76,r*.924,r*.035),
                (top+height*.48,r*.36,r*.43,r*.02),(peak-.1,.016,.09,.017)])
    finish()


def author():
    global part
    if bpy.data.filepath:
        raise RuntimeError('Use a fresh Blender scene.')
    bpy.ops.object.select_all(action='SELECT')
    bpy.ops.object.delete()
    scene.unit_settings.system='METRIC'
    scene.unit_settings.scale_length=.01
    tower('High choir',53,0,22,[4,50,93,130],204)
    tower('Apse',81,0,16,[3,31,56,86],134)
    tower('West lantern',28,0,14,[5,35,65,94],145)
    for side,letter in ((-1,'L'),(1,'R')):
        tower('Belfry '+letter,49,side*22,10,[7,41,76,111],154 if side==1 else 163)
        tower('Transept '+letter,67,side*28,13,[1,26,51,74],113)
        tower('Barbican '+letter,17,side*29,10,[3,21,44],82 if side==-1 else 74)
        tower('Watch '+letter,30,side*14,7,[1,31,59,84],119)
        part=Section('Curtain '+letter)
        for a,b,c,d,h in [(15,68,22,30,23),(19,78,0,22,33),(38,71,27,35,18)]:
            y0,y1=sorted((side*c,side*d))
            part.box(a*100,b*100,y0*100,y1*100,-2200,h*100,'Fellstone')
            part.box(a*100-70,b*100+70,y0*100-70,y1*100+70,h*100-95,h*100,'Dressed')
            for i in range(a,b,3):
                part.box(i*100,(i+1.5)*100,side*d*100-55,side*d*100+55,h*100,h*100+170,'Fellstone')
        for x in (33,41,49,57):
            p=plane(x,side*34,side*pi/2)
            pier(p,[(-21,-2,10,2),(7,-2,5,1.8),(19,-2,3,1.5),(22,-2,1,1)])
            needle(x,side*36,18,1.5,13)
        finish()
    part=Section('Portcullis')
    part.box(0,2150,-1130,1130,-2000,2840,'Fellstone')
    p=plane(0,0,pi)
    for side in (-1,1):
        ashlar(p,*sorted((side*4.21,side*11.34)),-2,19.8,0)
        ashlar(plane(0,side*11.29,side*pi/2),*sorted((-side*15,0)),-2,21,0,.73)
        for j in range(6):
            y=side*(8.71+.63*cos(j*tau/6))
            x=-.4+.63*sin(j*tau/6)
            shaft(x,y,[(-1,.35),(.49,.36),(.66,.25),(8.43,.19),
                       (8.72,.29),(9,.28)],'Dressed',14)
        for z in (1.03,8.94,16.7,24.1):
            shaft(0,side*8.71,[(z-.25,.88),(z-.1,1.17),(z,1.16),
                                (z+.14,1.03),(z+.29,1.11),(z+.48,.86)],'Dressed',12)
        shaft(0,side*8.71,[(-3,1.14),(1,.99),(9,.89),(23,.66),(28,.57)])
        needle(0,side*8.71,27,1.15,16)
    ashlar(p,-4.23,4.23,16.68,19.86,0)
    lancet(p,.01,0,4.2,16.5,True)
    for j in range(-2,3):
        lancet(plane(0,3.7*j,pi),.01,20,1.12,6.4)
    for side in (-1,1):
        for y in (6.9,10.55):
            shaft(0,side*y,[(-14,2.4),(1,1.78),(3,1.23),(18,1),(21,.77),(29,.63)],'Dressed')
            needle(0,side*y,26,1.12,14 if y>9 else 10)
        for i in range(3):
            lancet(plane(15,side*(13.5+3*i),pi),.01,6,1,12)
    part.box(-90,2150,-1170,1170,2760,2910,'Dressed')
    for j in range(-5,6):
        part.box(-77,85,200*j-58,200*j+58,2910,3080,'Fellstone')
    finish()


def export():
    OUT.mkdir(parents=True,exist_ok=True)
    bpy.ops.export_scene.fbx(filepath=str(OUT/'Blackspire.fbx'),bake_anim=False,
                             axis_forward='-Y',axis_up='Z',mesh_smooth_type='FACE',
                             object_types={'MESH'},colors_type='LINEAR',path_mode='STRIP')


def preview():
    cam=bpy.data.cameras.new('Citadel')
    cam.clip_start,cam.clip_end,cam.lens=3800,110000,63
    obj=bpy.data.objects.new('Hill approach',cam)
    scene.collection.objects.link(obj)
    scene.camera=obj
    obj.location=(-37600,13300,2300)
    obj.rotation_euler=(Vector((4600,0,8900))-obj.location).to_track_quat('-Z','Y').to_euler()
    scene.render.engine='BLENDER_WORKBENCH'
    scene.render.resolution_x,scene.render.resolution_y=1050,1512
    scene.render.resolution_percentage=100
    for area in bpy.context.screen.areas:
        if area.type=='VIEW_3D':
            view=area.spaces.active
            view.clip_start,view.clip_end=25,100000
            view.overlay.show_overlays=False
            view.region_3d.view_perspective='CAMERA'
            view.region_3d.view_camera_zoom=14
    for s in (scene.display.shading,view.shading):
        s.color_type='MATERIAL'
        s.show_cavity=True
        s.cavity_type='BOTH'
        s.show_shadows=True
    scene.render.filepath=str(OUT/'BlackspirePreview.png')
    bpy.context.preferences.filepaths.save_version=0
    bpy.ops.wm.save_as_mainfile(filepath=str(OUT/'Blackspire.blend'),compress=True)
    bpy.ops.render.render(write_still=True)


if __name__=='__main__':
    if '--new' in sys.argv:
        author()
        export()
        preview()
    elif Path(bpy.data.filepath).resolve()==(OUT/'Blackspire.blend').resolve():
        export()


