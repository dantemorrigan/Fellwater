"""Moonfall wall brand. Run without --new to export the editable Blender model."""
import sys
from pathlib import Path
from math import pi, tau, sin, cos
from random import Random
import bpy
from mathutils import Vector

sys.path.insert(0,str(Path(__file__).parent))
from chapel_blender import Section, PALETTE, SOURCE

scene = bpy.context.scene
rand = Random(627).uniform
PALETTE.update(Forge=(.076,.065,.058), Edge=(.29,.20,.108), Ember=(.94,.105,.01),
               Carbon=(.026,.019,.017), Ash=(.21,.17,.13), Tow=(.165,.084,.038))
def section(name):
    return Section(name)

def add(s):
    obj=s.finish(scene.collection)
    obj.select_set(True)
    return obj

def polar(a,r,z):
    return (r*cos(a)+.19*z,r*sin(a),z)

def hoop(s,z,r,h,metal):
    # Upset rims on a rolled iron band, with a recessed centre.
    profile=[(-.52,-.34),(-.52,.06),(-.47,.19),(-.33,.19),(-.28,.07),
             (.26,.07),(.32,.19),(.46,.19),(.5,.09),(.5,-.34)]
    for i in range(4):
        rows=[]
        for k in range(17):
            a=tau*(16*i+k)/64
            rows.append([polar(a,r+dr+.052*cos(5*a),z+h*t+.08*sin(3*a)) for t,dr in profile])
        s.solid(rows,metal,rand(.66,.92))

def rivet(s,a,r,z,scale=.6):
    rows=[]
    for d,w in [(-.22,1),(.06,1),(.26,.76),(.39,.31)]:
        base=Vector(polar(a,r+scale*d,z))
        rows.append([base+Vector((-sin(a)*cos(t),cos(a)*cos(t),sin(t)))*scale*w for t in [i*tau/10 for i in range(10)]])
    s.solid(rows,'Edge',.87)

def forge():
    arm=section('01 | Smith   •   wall shoe and return scroll')
    # Cut plate with a pointed crown and a neck above the lower fixing.
    plate=[(-66,.3),(-61,4),(-58,4.4),(-55,3.4),(-47,4.8),(-42,6),(-36,5),(-32,3),(-26,4),(-21,.22)]
    arm.solid([[(x,y,z) for x,y in [(-39,-w),(-35,-w),(-34.45,-w*.84),(-34.45,w*.84),(-35,w),(-39,w)]] for z,w in plate],'Forge')
    for z in [-59,-45,-29]:
        arm.solid([[(x,r*cos(i*tau/8),z+r*sin(i*tau/8)) for i in range(8)] for x,r in [(-35,1.5),(-34,1.5),(-33,1.15),(-32.65,.42)]],'Edge')
    path=[(-35,-52,2),(-32,-51.7,1.65),(-28,-49,1.29),(-24,-44,1.18),(-20,-40,1.18),
          (-16,-38.6,1.27),(-12,-38,1.62),(-9,-38,1.73)]
    arm.solid([[(x,y,z+k) for y,k in [(-1.5,-w),(-1.8,0),(-1.5,w),(1.5,w),(1.8,0),(1.5,-w)]] for x,z,w in path],'Forge')
    curl=[(-34,-35),(-30,-35),(-25,-36),(-21,-38),(-17,-42),(-16,-46),(-17,-48.5),
          (-20,-49.4),(-22,-48),(-22.4,-46.4),(-21.8,-45.3),(-20.3,-45),(-19.5,-45.6)]
    rows=[]
    for i,(x,z) in enumerate(curl):
        dx,dz=(Vector(curl[min(i+1,len(curl)-1)])-Vector(curl[max(i-1,0)])).normalized()
        w=.69-.026*i
        rows.append([(x-dz*d,y,z+dx*d) for y,d in [(-1,-w),(-1,w),(1,w),(1,-w)]])
    arm.solid(rows,'Forge')
    hoop(arm,-38,3.35,5.4,'Forge')
    add(arm)
    stave=section('02 | Split oak   •   fireblackened grip')
    knots=[rand(-.16,.16) for _ in range(21)]
    stave.solid([[polar(i*tau/21,r+knots[i]+.055*sin(z+i),z) for i in range(21)]
        for z,r in [(-78,1.7),(-77.6,2.03),(-75,2.27),(-62,2.3),(-45,2.67),(-33,2.96),(-27,3.13),(-21,3.8),(-11,4.4)]],'Oak')
    for z,r,h in [(-74,2.53,2.8),(-30,3.47,2.4),(-26,3.93,3.5)]:
        hoop(stave,z,r,h,'Forge')
    add(stave)
    cage=section('03 | Eight forged ribs   •   chased straps and peened nails')
    for j in range(8):
        a=tau*j/8
        rows=[]
        for z,r,w in [(-28,3.4,.54),(-24,4.1,.81),(-19,5.94,.79),(-13,7.15,.67),
                      (-8,7.95,.81),(-6.6,8.12,1.11),(-5.6,8.36,.64),(-3.4,8.62,.06)]:
            rows.append([polar(a+u*w/r,r+d,z+.13*sin(a)) for u,d in [(-1,-.24),(-1,.18),(-.77,.28),(0,.43),(.77,.28),(1,.18),(1,-.24)]])
        cage.solid(rows,'Forge',rand(.6,.94))
        for z,r in [(-25.8,4.08),(-17.5,6.88),(-8.5,8.53)]:
            rivet(cage,a,r,z,.53)
    hoop(cage,-8.5,8.41,2.35,'Forge')
    hoop(cage,-17.5,6.8,2.63,'Forge')
    hoop(cage,-22.5,5.13,1.4,'Edge')
    add(cage)

def fuel():
    s=section('04 | Resin-soaked tow   •   frayed overlapping wraps')
    for i in range(10):
        z=-23+i*2.13
        r=min(7.12,4.23+i*.41)
        rows=[]
        for k in range(58):
            a=k*tau/52+i*1.761
            lift=z+2.15*k/52+.47*sin(a*2+i)+rand(-.12,.12)
            radius=r+.19*sin(a*5-i)+rand(-.14,.14)
            rows.append([polar(a,radius+d,lift+h+rand(-.14,.14)) for h,d in
                         [(-1.63,-1.42),(-1.65,-.05),(-1.46,.12),(-.4,.21),(1.35,.07),(1.46,-.16),(1.3,-1.42)]])
        s.solid(rows,'Tow' if i<6 else 'Carbon',rand(.52,1))
    # The loose fibres are wound into the head underneath the basket.
    for i in range(44):
        a=rand(0,tau)
        z=rand(-21,-4)
        rows=[]
        for k in range(17):
            b=a+.051*k
            h=z+.086*k+.32*sin(k*.52+i)
            r=min(7.32,4.55+(h+23)*.18)
            rows.append([polar(b,r+d,h+v) for d,v in [(-.14,-.12),(.12,-.06),(.19,.09),(-.09,.17)]])
        s.solid(rows,'Tow' if i%3 else 'Ash',rand(.42,.79))
    add(s)
    c=section('05 | Pitch   •   fractured charcoal and hot seams')
    for ring,n,dist,r in [(0,1,0,2.6),(1,8,3.14,1.6),(2,15,5.65,1.47)]:
        for i in range(n):
            a=tau*i/n+.13*ring
            x,y=dist*cos(a),dist*sin(a)
            tip=rand(-.85,3.5)-.57*ring
            rows=[]
            for z,w in [(-11,.94),(-5,1.11),(tip-1.3,1.04),(tip-.41,.88),(tip,.64)]:
                row=[]
                for k in range(7):
                    u=tau*k/7+a
                    rad=w*r*rand(.78,1.17)
                    row.append((x+.19*z+rad*cos(u),y+rad*sin(u),z+rand(-.34,.34)))
                rows.append(row)
            c.solid(rows,'Carbon' if i%4 else 'Ash',rand(.42,1))
            for j in range(3):
                u=a+rand(-.88,.88)
                seam=[]
                for k in range(6):
                    z=tip-4.6+k*.85
                    angle=u+.08*k+rand(-.14,.14)
                    px=x+.19*z+r*cos(angle)
                    py=y+r*sin(angle)
                    d=.025+.122*sin(pi*k/5)
                    seam.append([(px+d*cos(t),py+d*sin(t),z) for t in [0,1.57,3.14,4.71]])
                c.solid(seam,'Ember',rand(.43,1))
    add(c)

def export():
    bpy.ops.object.select_all(action='DESELECT')
    for obj in scene.objects:
        if obj.type=='MESH': obj.select_set(True)
    bpy.ops.export_scene.fbx(filepath=str(SOURCE/'SM_ChapelBrand.fbx'),use_selection=True,
        axis_forward='-Y',axis_up='Z',mesh_smooth_type='FACE',object_types={'MESH'},colors_type='LINEAR',bake_anim=False)
    bpy.ops.object.select_all(action='DESELECT')

if '--new' in sys.argv:
    assert not bpy.data.filepath and not (SOURCE/'Brand.blend').exists()
    bpy.ops.object.select_all(action='SELECT')
    bpy.ops.object.delete()
    scene.unit_settings.scale_length=.01
    forge()
    fuel()
    export()
    from chapel_blender import present
    present()
    scene.camera.location=(91,-66,3)
    scene.camera.data.lens=49
    scene.camera.rotation_euler=(Vector((-10,0,-34))-scene.camera.location).to_track_quat('-Z','Y').to_euler()
    scene.render.resolution_x=650
    scene.render.resolution_y=780
    for area in bpy.context.screen.areas:
        if area.type=='VIEW_3D':
            v=area.spaces.active.region_3d
            v.view_location=(-10,0,-32)
            v.view_distance=108
            v.view_rotation=scene.camera.rotation_euler.to_quaternion()
            v.view_perspective='CAMERA'
    scene.render.filepath=str(SOURCE/'BrandPreview.png')
    bpy.ops.wm.save_as_mainfile(filepath=str(SOURCE/'Brand.blend'),compress=True)
    bpy.ops.render.render(write_still=True)
else:
    export()
