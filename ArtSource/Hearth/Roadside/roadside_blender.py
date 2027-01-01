"""Edit the collections in Roadside.blend and run again to export the selection sets."""
from math import cos, sin, pi, radians
from pathlib import Path
import sys

import bpy
from mathutils import Vector, Matrix
from mathutils.bvhtree import BVHTree

HERE = Path(__file__).resolve().parent
sys.dont_write_bytecode = True
sys.path.insert(0, str(HERE.parents[2] / 'Tools'))
from chapel_blender import Section, PALETTE, jitter
from hearth_blender import timber

PALETTE.update(Forge=(.10, .08, .06), Edge=(.29, .15, .06), Ash=(.61, .51, .35))
NAMES = ('CiderDray', 'BrokenAxle', 'Felloe', 'SpiltCask', 'WaysideChest',
         'ValeSkull', 'ValeFemur', 'ValeHumerus', 'ValeRibs')


def turned(part, point, axis, stations, material, sides=16):
    a, b = Vector(point), Vector(axis).normalized()
    u = b.orthogonal().normalized()
    v = b.cross(u)
    ring = [u*cos(2*pi*i/sides)+v*sin(2*pi*i/sides) for i in range(sides)]
    part.solid([[a+b*d+x*r for x in ring] for d,r in stations],material,.92)


def wheel(part, x, y, z, broken=False):
    hub = Vector((x,y,z))
    def spoke(angle, radius, along=0):
        return hub+Vector((radius*cos(angle),along,radius*sin(angle)))
    def band(a,b,inside,outside,depth,material):
        rim = [(inside,-depth+.5),(inside+.6,-depth),(outside-.4,-depth),(outside,-depth+.5),
               (outside,depth-.5),(outside-.4,depth),(inside+.6,depth),(inside,depth-.5)]
        part.solid([[spoke(a+(b-a)*i/10,r,h) for r,h in rim] for i in range(11)],
                   material,jitter(.69,.99))
    for i in range(6):
        a = i*pi/3
        if broken and i==4:
            timber(part,spoke(a+.19,7),spoke(a+.20,26),4.4,3.7)
            timber(part,spoke(a+.67,7),spoke(a+.71,34),4.2,3.7)
            continue
        band(a+.003,a+pi/3-.003,40.7,46.5,4.3,'Oak')
        band(a,a+pi/3-.001,46.35,48,4.55,'Forge')
        for t in (.255,.785):
            end = spoke(a+t,42)
            timber(part,spoke(a+t,7),end,4.7,3.9)
            turned(part,spoke(a+t,44.2),(0,1,0),[(-5,1),(-4,1.35),(4,1.35),(5,1)],'Forge',8)
    turned(part,hub,(0,1,0),[(-14,8),(-12,10),(-6,10),(0,11),(6,10),(12,10),(14,8)],'Oak')
    for side in (-1,1):
        axis = (0,side,0)
        turned(part,hub,axis,[(7,10.1),(8,10.7),(12,10.7),(13,9.7)],'Forge')
        turned(part,hub,axis,[(13,5.1),(15,5.1),(16,4.3)],'Edge',8)


def stave_cask(part, x, y, z):
    for i in range(20):
        a, b = i*pi/10+.006, (i+1)*pi/10-.006
        part.solid([[(x+r*cos(t),y+r*sin(t),z+h) for t,r in ((a,w-2.5),(b,w-2.5),(b,w),(a,w))]
                    for h,w in [(0,22),(4,22.6),(15,24.8),(32,26.3),(49,24.8),(60,22.6),(64,22)]],
                   'Oak',jitter(.6,1))
    for h,w,g in ((4,22.8,1),(17,25.3,.48),(47,25.3,-.48),(60,22.8,-1)):
        turned(part,(x,y,z+h),(0,0,1),[(-1.9,w-.43*g),(-1.6,w+.56-.4*g),
               (1.6,w+.56+.4*g),(1.9,w+.43*g)],'Forge',20)
    for h in (1.3,62.7):
        turned(part,(x,y,z+h),(0,0,1),[(-.7,20.6),(.7,20.6)],'Oak',20)
    for v in (-12,-4,4,12):
        half = (20**2-v*v)**.5
        timber(part,(x-half,y+v,z+63.39),(x+half,y+v,z+63.39),.31,.13,'Soot')
    turned(part,(x+7,y-9,z+63),(0,0,1),[(0,2.4),(1.6,2.1)],'Edge')


def chest(part, x, y, z):
    for i in range(4):
        height = z+5.5+i*11
        for sign in (-1,1):
            timber(part,(x-35,y+sign*22,height),(x+35,y+sign*22,height),3.8,10.9)
            timber(part,(x+sign*33,y-20,height),(x+sign*33,y+20,height),3.7,10.9)
    for i in range(6):
        v = y-20+8*i
        timber(part,(x-35,v,z+45),(x+35,v,z+45),7.9,2.7)
    for t in (-25,25):
        timber(part,(x+t,y-25,z+46.7),(x+t,y+25,z+46.7),5,1.7,'Forge')
        for s in (-1,1):
            timber(part,(x+t,y+s*24.4,z-.4),(x+t,y+s*24.4,z+47),1.9,5,'Forge')
            for h in (5,36,43):
                turned(part,(x+t,y+s*25,z+h),(0,s,0),[(0,1.15),(.9,1.15),(1.55,.6)],'Edge',8)
    timber(part,(x,y-25,z+33),(x,y-25,z+46),3,8,'Forge')
    turned(part,(x,y-25,z+36),(0,-1,0),[(0,2.2),(3,2.2)],'Edge',8)


def dray(collection, nose_down):
    bed = Section('Axle trees, bed and shafts')
    sides = Section('Fractured boards and stakes')
    wheels = Section('Felloes, pins and iron tyres')
    load = Section('Merchant load')
    for sign in (-1,1):
        y = sign*45
        timber(bed,(-116,y,56),(121,y,56),12,12)
        # Only the near trace has survived the accident.
        reach = 165 if (sign<0)==nose_down else 232
        timber(bed,(73,y,55),(reach,.84*y,48 if nose_down else 31),8,9)
        for x in (-106,-36,42,105):
            h = 129 if sign>0 or x<0 else 89
            timber(sides,(x,sign*60,55),(x,sign*68,h),6,7)
            for height in (70,87,105,121):
                if height<h:
                    turned(sides,(x,sign*(60+(height-55)*.108),height),(0,sign,0),
                           [(0,1.6),(3.4,1.6),(4.3,.95)],'Forge',8)
        for k in range(4):
            z = 73+14*k
            v = sign*(58+1.4*k)
            if sign>0 or k==0:
                timber(sides,(-112,v,z),(112,v,z+jitter(-1,1)),4,13.8)
                continue
            # Each crack has a different split along the grain.
            t = (0,52,17,-3)[k]
            crack = [(-112,-6),(t+12,-6),(t-9,-3),(t+9,-1),(t-13,1),(t,5),(t-4,6),(-112,6)]
            sides.solid([[(x,v+d,z+h) for x,h in crack] for d in (-2,2)],'Oak',.95)
    for x in (-78,78):
        y0, y1 = (-80,80) if nose_down and x<0 else (-56,56 if nose_down else 81)
        timber(bed,(x,y0,48),(x,y1,48),10)
        for side in (-1,1):
            if (nose_down and x<0) or (not nose_down and side>0):
                wheel(wheels,x,80*side,48)
    for i in range(9):
        y = -52+13*i
        timber(bed,(-114+jitter(-3,3),y,64),(114,y,64),12.9,4)
    for k in range(3):
        timber(sides,(-109,-58,73+k*14),(-109,58,73+k*14),4,13.7)
    timber(sides,(107,-58,74),(107,58,74),4,14)
    timber(sides,(-101,61,69),(46,65,121),5,7)
    if nose_down:
        chest(load,60,13,66)
        chest(load,-18,-14,66)
        stave_cask(load,-79,22,66)
    else:
        chest(load,-59,-28,66)
        stave_cask(load,11,-29,66)
        stave_cask(load,67,-29,66)
        stave_cask(load,34,18,66)
    # Roll the bed about the surviving tyre contact. In Blender +Y is UE -Y.
    pivot = Vector((-78,0,0) if nose_down else (0,-80,0))
    turn = Matrix.Rotation(radians(13.5 if nose_down else -16),3,'Y' if nose_down else 'X')
    for part in (bed,sides,wheels,load):
        obj = part.finish(collection)
        obj.data.transform(Matrix.Translation(pivot) @ turn.to_4x4() @ Matrix.Translation(-pivot))


def bones(collections):
    # Mesh names retain the Blender Studio library's original spelling.
    parts = [('skull',-41,13),('leg_femur',3,90),('arm_humerus',8,61),('ripcage',-80,17)]
    with bpy.data.libraries.load(str(HERE/'Human.blend')) as (_, source):
        source.meshes = ['GEO-skeletion.'+name for name,_,_ in parts]
    ash = bpy.data.materials.get('Ash') or bpy.data.materials.new('Ash')
    ash.diffuse_color = (*PALETTE['Ash'],1)
    for mesh, (_,rx,ry), key in zip(source.meshes,parts,NAMES[-4:]):
        obj = bpy.data.objects.new(key,mesh)
        collections[key].objects.link(obj)
        mesh.materials.clear()
        mesh.materials.append(ash)
        mesh.transform(Matrix.Rotation(radians(rx),4,'X') @ Matrix.Rotation(radians(ry),4,'Y')
                       @ Matrix.Scale(100,4))
        points = [v.co.copy() for v in mesh.vertices]
        bottom = min(v.z for v in points)
        center = Vector((*(.5*(max(v[k] for v in points)+min(v[k] for v in points)) for k in (0,1)),bottom))
        mesh.transform(Matrix.Translation(-center))
        mesh.update()
        # Cool staining in the recesses and soil along the buried side.
        tree = BVHTree.FromPolygons([v.co for v in mesh.vertices],[p.vertices[:] for p in mesh.polygons])
        tint = mesh.color_attributes.new(name='Weather',type='BYTE_COLOR',domain='POINT')
        for v in mesh.vertices:
            n = v.normal
            side = n.orthogonal().normalized()
            shade = sum(tree.ray_cast(v.co+n*.021,n*.57+side*cos(t)+n.cross(side)*sin(t),4)[0] is None
                        for t in (0,1.27,2.51,3.77,5.03))
            gain = (.37+.126*shade)*(.54+.46*min(1.,v.co.z*.34))
            tint.data[v.index].color = (gain,.94*gain,.79*gain,1)
        uv = mesh.uv_layers.active or mesh.uv_layers.new(name='Bone grain')
        for p in mesh.polygons:
            p.use_smooth = True
            p.material_index = 0
            a,b = ((1,2),(0,2),(0,1))[max(range(3),key=lambda i: abs(p.normal[i]))]
            for i in p.loop_indices:
                point = mesh.vertices[mesh.loops[i].vertex_index].co
                uv.data[i].uv = (.4+point[a]/230,.35+point[b]/230)
        if key != 'ValeSkull':
            obj.modifiers.new('Smooth bone contours','SUBSURF').levels = 1


def build():
    if bpy.data.filepath or bpy.context.scene.objects and set(bpy.context.scene.objects.keys())-{'Camera','Light','Cube'}:
        raise RuntimeError('Use a fresh scene or reopen Roadside.blend to export edits')
    bpy.ops.object.select_all(action='SELECT')
    bpy.ops.object.delete()
    scene = bpy.context.scene
    scene.unit_settings.system = 'METRIC'
    scene.unit_settings.scale_length = .01
    collections = {}
    for name in NAMES:
        collections[name] = bpy.data.collections.new(name)
        scene.collection.children.link(collections[name])
    dray(collections['CiderDray'],False)
    dray(collections['BrokenAxle'],True)
    part = Section('Detached wheel')
    wheel(part,0,0,0,True)
    obj = part.finish(collections['Felloe'])
    obj.data.transform(Matrix.Translation((0,0,16)) @ Matrix.Rotation(pi/2,4,'X'))
    part = Section('Staved barrel')
    stave_cask(part,0,0,0)
    obj = part.finish(collections['SpiltCask'])
    obj.data.transform(Matrix.Translation((-32,0,26)) @ Matrix.Rotation(pi/2,4,'Y'))
    part = Section('Strapped coffer')
    chest(part,0,0,0)
    part.finish(collections['WaysideChest'])
    bones(collections)
    for area in bpy.context.screen.areas:
        if area.type != 'VIEW_3D':
            continue
        view = area.spaces.active
        view.clip_start, view.clip_end = 1, 8000
        view.overlay.show_overlays = False
        view.shading.color_type = 'MATERIAL'
        view.shading.show_cavity = True
        view.shading.cavity_type = 'BOTH'
        view.region_3d.view_location = (30,0,50)
        view.region_3d.view_distance = 610
        view.region_3d.view_rotation = Vector((-.53,1,-.49)).to_track_quat('-Z','Y')


def export():
    for name in NAMES:
        collection = bpy.data.collections[name]
        collection.hide_viewport = False
        bpy.context.view_layer.update()
        bpy.ops.object.select_all(action='DESELECT')
        for obj in collection.objects:
            obj.select_set(True)
            bpy.context.view_layer.objects.active = obj
        bpy.ops.export_scene.fbx(filepath=str(HERE/(name+'.fbx')),use_selection=True,
                                 bake_anim=False,axis_forward='-Y',axis_up='Z',mesh_smooth_type='FACE',
                                 object_types={'MESH'},colors_type='LINEAR',path_mode='STRIP')
        collection.hide_viewport = True
    bpy.data.collections['CiderDray'].hide_viewport = False
    bpy.context.view_layer.update()
    bpy.ops.object.select_all(action='DESELECT')


if __name__ == '__main__':
    new = not bpy.data.filepath
    if new:
        build()
    elif Path(bpy.data.filepath).resolve() != HERE/'Roadside.blend':
        raise RuntimeError('Open Roadside.blend to re-export')
    export()
    if new:
        bpy.ops.wm.save_as_mainfile(filepath=str(HERE/'Roadside.blend'),compress=True)
