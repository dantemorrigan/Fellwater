"""Hearth Watch, Blender 5.3. Run in a fresh scene to make the source file.
Run again from HearthWatch.blend to export the edited collections only.
All dimensions are in cm. The origin of each collection sits on the ground.
"""
import sys
from math import cos, sin, tan, pi
from pathlib import Path

import bpy
from mathutils import Vector

HERE = Path(__file__).resolve().parent
sys.dont_write_bytecode = True
sys.path.insert(0, str(HERE.parents[2] / 'Tools'))
from chapel_blender import Section, PALETTE, block, divisions, face_y, jitter, wall
from hearth_blender import timber, panel

PALETTE.update(Iron=(.048,.05,.059), Brass=(.65,.35,.078))


def turned(part, x, y, rings, material, sides=8):
    # Specify the apothem, so a flat on each face can take a beam or window.
    angles = [(i-.5)*2*pi/sides for i in range(sides)]
    part.solid([[(x+r*cos(a)/cos(pi/sides), y+r*sin(a)/cos(pi/sides), z)
                 for a in angles] for z,r in rings], material)


def lantern():
    post = Section('Mortised oak and iron shoe')
    turned(post,0,0,[(-68,20),(9,20),(17,16),(23,16)],'Fellstone')
    turned(post,0,0,[(21,16),(24,17),(29,16),(33,12)],'Dressed')
    turned(post,0,0,[(27,10),(97,9),(261,8),(321,8),(328,6)],'Oak')
    for z,r in [(32,11),(57,11),(243,9.5),(291,9.5),(315,10)]:
        turned(post,0,0,[(z,r),(z+1,r+.7),(z+5,r+.7),(z+6,r)],'Iron')
    turned(post,0,0,[(320,12),(324,12),(342,2),(346,1)],'Shale')
    timber(post,(-25,0,305),(103,0,305),11,14)
    timber(post,(2,0,242),(61,0,303),9,10)
    for side in (-1,1):
        timber(post,(0,side*8,304),(0,side*9.5,304),6,6,'Brass')
        timber(post,(45,side*5,288),(45,side*6,288),4,4,'Iron')
    for x in (-19,78,94):
        post.box(x-2,x+2,-6.5,6.5,297,313,'Iron')
    timber(post,(84,0,304),(84,0,284),2,2,'Iron')
    lamp = Section('Caged hexagonal horn lantern')
    # Six panels, top and bottom crowns, a lower pendant and a pitched hood.
    turned(lamp,84,0,[(206,1),(211,5),(214,4),(221,15),(224,15)],'Iron',6)
    turned(lamp,84,0,[(223,15.6),(226,15.6)],'Brass',6)
    turned(lamp,84,0,[(225,12),(261,15)],'Amber',6)
    turned(lamp,84,0,[(260,18),(265,18),(266,15)],'Brass',6)
    turned(lamp,84,0,[(265,22),(268,22),(270,17),(280,5),(285,4)],'Iron',6)
    turned(lamp,84,0,[(282,5),(286,5),(289,2)],'Brass',6)
    for i in range(6):
        def at(r,z,corner):
            a = (corner-.5)*pi/3
            return (84+r*cos(a),r*sin(a),z)
        timber(lamp,at(14.4,224,i),at(18.1,263,i),2.4,2.4,'Iron')
        timber(lamp,at(20.1,267,i),at(5,283,i),1.3,1.3,'Brass')
        for j in (i,i+1):
            timber(lamp,at(17.2,250,j),at(16,261,i+.5),1.5,1.5,'Iron')
    return post,lamp


def curtain():
    # The long foundation is buried on the downhill side of the slope.
    base = Section('Two faced rubble curtain')
    base.box(-199,199,-26,26,-115,126,'Lime')
    for sign in (-1,1):
        wall(base,face_y(16*sign,sign),-200,200,-62,124,21,52,26)
    cap = Section('Coping and crenels')
    for a,b in divisions(-200,200,48):
        block(cap,face_y(-41),a,b,121,138,82,'Dressed',.47)
    for x in (-100,100):
        for z in (136,158):
            block(cap,face_y(-32),x-54,x+54,z,z+24,64,'Fellstone',.41)
        block(cap,face_y(-39),x-59,x+59,180,194,78,'Greenstone',.42)
    return base,cap


def pier():
    stone = Section('End pier with sloping cap')
    turned(stone,0,0,[(-112,44),(10,44),(33,40),(206,40)],'Lime',4)
    for z in range(-52,202,27):
        r = 51 if z<31 else 46
        turned(stone,0,0,[(z,r-2),(z+3,r),(z+23,r),(z+27,r-2)],'Fellstone',4)
    turned(stone,0,0,[(212,45),(219,53),(229,53),(231,47)],'Dressed',4)
    turned(stone,0,0,[(228,46),(246,25),(252,6)],'Shale',4)
    return stone,


def tower():
    stone = Section('Battered ashlar and looplights')
    gallery = Section('Projecting watch gallery')
    spire = Section('Bellcast slate and brass weather vane')
    slope = tan(pi/8)
    turned(stone,0,0,[(-148,213),(55,213),(150,184),(675,184)],'Lime')
    turned(stone,0,0,[(-145,226),(21,226),(34,221)],'Greenstone')
    turned(stone,0,0,[(26,222),(54,221),(149,201),(158,201)],'Fellstone')
    turned(stone,0,0,[(140,204),(152,210),(165,210),(170,198)],'Dressed')
    turned(stone,0,0,[(634,195),(651,213),(666,213),(682,226)],'Dressed')
    turned(gallery,0,0,[(680,256),(696,256),(702,243)],'Oak')
    turned(gallery,0,0,[(699,223),(944,223)],'Soot')
    for i in range(8):
        a = i*pi/4
        def face(d,x,z):
            return (d*cos(a)-x*sin(a),d*sin(a)+x*cos(a),z)
        # Break the coursing at the sight slits and alternate their heights.
        bottom = 273 if i%2 else 450
        frame = lambda d,x,z: face(181+d,x,z)
        for lo,hi in ((164,bottom),(bottom+107,644)):
            wall(stone,frame,-82,82,lo,hi,22,53,31)
        for sign in (-1,1):
            lo,hi = sorted((sign*13,sign*82))
            wall(stone,frame,lo,hi,bottom,bottom+107,22,49,28)
            block(stone,frame,-22,22,bottom-7 if sign<0 else bottom+103,
                  bottom+4 if sign<0 else bottom+114,30,'Dressed',.33)
        panel(stone,face,[(-14,bottom),(14,bottom),(14,bottom+108),(-14,bottom+108)],
              185,188,'Amber' if i in (1,4,6) else 'Soot')
        for z in (bottom+27,bottom+79):
            timber(stone,face(192,-16,z),face(192,16,z),3,3,'Iron')
        # The diagonal braces land on two independent lengths of wall plate.
        for sign in (-1,1):
            timber(gallery,face(190,sign*58,557),face(246,sign*74,684),16,18)
        timber(gallery,face(227,-94,698),face(227,-94,957),21)
        for z in (717,812,941):
            timber(gallery,face(231,-97,z),face(231,97,z),15)
        for left,right in divisions(-89,89,19):
            panel(gallery,face,[(left,720),(right-1,720),(right-1,802),(left,802)],222,228,'Oak')
        for sign in (-1,1):
            timber(gallery,face(236,0,719),face(236,sign*84,802),10)
            timber(gallery,face(232,sign*88,865),face(232,sign*35,937),12)
        for x in (-33,33):
            panel(gallery,face,[(x-27,819),(x+27,819),(x+27,898),(x,927),(x-27,898)],
                  222,225,'Amber' if i in (0,2,4,5,7) else 'Soot')
            timber(gallery,face(228,x,818),face(228,x,927),4)
            timber(gallery,face(228,x-28,887),face(228,x+28,887),5)
        timber(gallery,face(230,0,815),face(230,0,937),10)
        timber(gallery,face(251,-105,945),face(251,105,945),13)
        timber(gallery,face(223,-90,917),face(278,-114,967),14)
        timber(spire,face(284,284*slope,954),face(192,192*slope,1030),10,10,'Shale')
        timber(spire,face(192,192*slope,1028),face(9,9*slope,1372),9,9,'Shale')

    # Curved eaves kick out below the steeper upper courses.
    for z0,r0,z1,r1,n in ((948,287,1028,191,6),(1028,191,1377,8,20)):
        for j in range(n):
            z = z0+(z1-z0)*j/n
            r = r0+(r1-r0)*j/n
            h,w = (z1-z0)/n,(r1-r0)/n
            turned(spire,0,0,[(z-2,r+2),(z+3,r+2),(z+h+2,r+w-1)],'Shale')
    turned(spire,0,0,[(1362,20),(1374,20),(1386,10),(1393,15),(1405,15),
                      (1416,5),(1472,4),(1481,8),(1488,5),(1506,1)],'Brass')
    # Two forked streamers on a wrought spindle.
    for z,length in ((1454,124),(1430,79)):
        panel(spire,face_y(-2),[(0,z-7),(length,z-15),(length-16,z-2),
              (length+4,z+10),(0,z+8)],0,4,'Brass')
    return stone,gallery,spire


PARTS = [('Watchtower',tower,0),('Curtain',curtain,569),
         ('WallPier',pier,776),('Waylamp',lantern,933)]
SOURCE = HERE / 'HearthWatch.blend'


def author():
    if bpy.data.filepath or SOURCE.exists():
        raise RuntimeError('Open HearthWatch.blend to export edits, or use a new scene for the initial build')
    scene = bpy.context.scene
    if any(obj.name not in ('Cube','Camera','Light') for obj in scene.objects):
        raise RuntimeError('Use an empty Blender scene')
    bpy.ops.object.select_all(action='SELECT')
    bpy.ops.object.delete()
    scene.unit_settings.system = 'METRIC'
    scene.unit_settings.scale_length = .01
    for name,build,offset in PARTS:
        coll = bpy.data.collections.new(name)
        scene.collection.children.link(coll)
        coll.instance_offset = (offset,0,0)
        for section in build():
            section.finish(coll).location = coll.instance_offset
    for area in bpy.context.screen.areas:
        if area.type != 'VIEW_3D':
            continue
        view = area.spaces.active
        view.clip_start,view.clip_end = 2,30000
        view.overlay.show_overlays = False
        view.shading.color_type = 'MATERIAL'
        view.shading.show_cavity = True
        view.shading.cavity_type = 'BOTH'
        view.region_3d.view_location = (294,0,635)
        view.region_3d.view_distance = 2080
        view.region_3d.view_rotation = Vector((-.39,1,-.21)).to_track_quat('-Z','Y')
    bpy.ops.wm.save_as_mainfile(filepath=str(SOURCE),compress=True)


def export():
    for name,_,_ in PARTS:
        coll = bpy.data.collections[name]
        objects = [o for o in coll.all_objects if o.type == 'MESH']
        bpy.ops.object.select_all(action='DESELECT')
        for obj in objects:
            obj.location -= coll.instance_offset
            obj.select_set(True)
        try:
            bpy.context.view_layer.objects.active = objects[0]
            bpy.context.view_layer.update()
            bpy.ops.export_scene.fbx(filepath=str(HERE/(name+'.fbx')),use_selection=True,
                                     bake_anim=False,axis_forward='-Y',axis_up='Z',mesh_smooth_type='FACE',
                                     object_types={'MESH'},colors_type='LINEAR',path_mode='STRIP')
        finally:
            for obj in objects:
                obj.location += coll.instance_offset
                obj.select_set(False)
    bpy.context.view_layer.update()


if __name__ == '__main__':
    if not bpy.data.filepath:
        author()
    if Path(bpy.data.filepath).resolve() != SOURCE:
        raise RuntimeError('Open HearthWatch.blend before exporting')
    export()
