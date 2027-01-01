"""Blender 5.3 stone cutting and export for the Hearth Vale chapel.
Use -- --new only in a fresh scene. Re-export the saved collections without it.
Coordinates in centimetres in the local frame of the threshold.
"""
from math import acos, cos, pi, sin, sqrt, tau
from pathlib import Path
import sys
import bpy
from mathutils import Vector

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
from chapel_blender import (PALETTE, Section, block, divisions, face_x, face_y,
                            gable, jitter, pitch, ridge, wall)
from hearth_blender import timber, panel
from vespers_furniture import turned, foliate_boss
import vespers_furniture
import vespers_paving

OUT = Path(__file__).resolve().parents[1]/'ArtSource/Hearth'
PALETTE.update(Iron=(.06,.055,.048), Brass=(.52,.32,.116), Flame=(1,.62,.15),
               Honey=(.94,.4,.106), Leadlight=(.19,.32,.44), Azure=(.19,.42,.63))
PARTS = ('Portal','Nave','Belfry','Timbers','Slates','Lights','Paving','Furnishings')


def roll(part, frame, depth, points, radius, surface='Dressed'):
    """Run a moulding along the reveal, with perpendicular mitres."""
    rows = []
    for i,(u,v) in enumerate(points):
        a,b = points[max(0,i-1)]
        c,d = points[min(i+1,len(points)-1)]
        normal = Vector((d-b,a-c)).normalized() * radius
        rows.append([frame(depth+radius*cos(t),u+normal.x*sin(t),v+normal.y*sin(t))
                     for t in (k*pi/5 for k in range(10))])
    part.solid(rows,surface,.89)


def arch(part, frame, center, w, sill, spring, rise, span, top, depth, band):
    """Two-centred lancet: close each spandrel against its actual curved bed."""
    radius = (rise**2+w**2)/(2*w)
    offset = radius-w
    outer = radius+band
    crown = sqrt(outer**2-offset**2)
    count = max(5,round(rise/21))
    for sign in (-1,1):
        def side(a,b):
            return sorted((center+sign*a,center+sign*b))
        wall(part,frame,*side(w+band,span),sill,spring,depth,48,23)
        for lo,hi in divisions(sill,spring,29):
            block(part,lambda d,u,z:frame(d-4,u,z),*side(w,w+band),lo,hi,
                  depth+8,'Dressed',.48)
        for lo,hi in divisions(0,crown,23):
            def edge(z):
                return sqrt(max(0,outer*outer-z*z))-offset
            # Shift the vertical cut at the joint so the last bed meets the keystone.
            for a,b in divisions(edge(lo),span,41):
                def skew(d,u,z):
                    du = (edge(hi)-edge(lo)) * (z-lo)/(hi-lo) * (span-u)/(span-edge(lo))
                    return frame(d,center+sign*(u+du),spring+z)
                block(part,skew,a,b,lo,hi,depth,'Fellstone',.58)
            panel(part,frame,[(center+sign*u,spring+z) for u,z in
                  ((edge(lo),lo),(span,lo),(span,hi),(edge(hi),hi))],6,depth-6,'Lime')
        for j in range(count):
            # Wedges cut against the median plane at the apex.
            def wedge(d,u,r):
                angle = (j+u/22)/count*acos(offset/r)
                return frame(d-6,center+sign*(r*cos(angle)-offset),spring+r*sin(angle))
            block(part,wedge,0,22,radius,outer,depth+10,'Dressed',.42)
        for at,depth0,thick in [(2,-6,3.4),(band-2,-5,3.8),(2,depth+3,3.3)]:
            r = radius+at
            line = [(center+sign*(w+at),sill)] + [
                (center+sign*(r*cos(t)-offset),spring+r*sin(t))
                for t in (i*acos(offset/r)/24 for i in range(25))]
            roll(part,frame,depth0,line,thick)
    if top > spring+crown:
        wall(part,frame,center-span,center+span,spring+crown,top,depth,42,20)


def buttress(part, frame, center, step, foot):
    # The projecting half-piers shed water at three changes of section.
    for z0,z1,reach,width in ((foot,42,step+11,48),(42,188,step,41),
                              (188,326,step*.73,35),(326,431,step*.47,31)):
        def stone(d,u,z):
            return frame(d-reach,center+u,z)
        for a,b in divisions(z0,z1-12,26):
            block(part,stone,-width,width,a,b,reach+14,
                  'Greenstone' if a<19 and jitter(0,1)<.36 else 'Fellstone',.63)
        def drip(d,u,z):
            return stone(d-5,u,z+.27*d)
        block(part,drip,-width-5,width+5,z1-15,z1,reach+9,'Dressed',.4)


def verge_stones(part, frame, half, bottom, peak, width):
    for sign in (-1,1):
        def rake(d,u,z):
            return frame(d-11,sign*u,peak+(bottom-peak)*u/half+z)
        for a,b in divisions(0,half+13,37):
            block(part,rake,a,b,-27,7,width+22,'Dressed',.42)


def footing():
    part = Section('Flanking plinths and lichen at the foot of the door')
    for sign in (-1,1):
        wall(part,face_x(-3),*sorted((sign*105,sign*246)),-165,-7,65,43,21)
        for i,(edge,z) in enumerate(((-74,5),(-137,-27),(-195,-64))):
            width = 136+12*i
            frame = face_y(sign*(width+18),-sign)
            wall(part,frame,edge,edge+65,-131,z,35,40,24)
            block(part,lambda d,u,h:frame(d-4,u,h),edge-4,edge+68,z-5,z+8,44,
                  'Greenstone' if i==2 else 'Dressed',.54)
    return part


def west():
    part = Section('West front | deep porch and hood mould')
    front = face_x(0)
    arch(part,front,0,105,-8,214,151,242,462,60,39)
    for s in (-1,1):
        wall(part,front,*sorted((s*242,s*410)),-146,462,60,48,23)
        buttress(part,front,s*368,74,-139)
        # Three colonnettes echo the nested arch orders.
        for x,y,r in ((-4,110,7),(-12,128,9),(-18,151,8)):
            turned(part,x,s*y,[(-16,1.45*r),(12,1.45*r),(17,r),(23,1.2*r),
                   (26,r),(190,r),(192,1.2*r),(197,r),(204,1.48*r),
                   (211,1.6*r),(215,1.6*r)],'Dressed',12)
            rad = (151**2+105**2)/210 + y-105
            off = rad-y
            roll(part,front,x,[(s*(rad*cos(t)-off),214+rad*sin(t))
                 for t in (i*acos(off/rad)/30 for i in range(31))],r)
        for z in (12,203):
            block(part,face_x(-32),*sorted((s*96,s*171)),z,z+12,43,'Dressed',.36)
        # Stop stones carry the hood mould below the spring.
        foliate_boss(part,lambda d,u,v:(-31-d,s*156+u,199+v),13,'Dressed')
    gable(part,front,0,410,462,822,60)
    verge_stones(part,front,410,462,827,60)
    # A blind, deeply recessed quatrefoil on the axis of the altar.
    ring = [(cos(i*tau/48),sin(i*tau/48)) for i in range(49)]
    panel(part,front,[(x*52,535+z*52) for x,z in ring[:-1]],-10,4,'Lime')
    for r,w in ((54,7),(45,2)):
        roll(part,front,-11,[(r*x,535+r*z) for x,z in ring],w)
    for dx,dz in ((22,0),(-22,0),(0,22),(0,-22)):
        roll(part,front,-13,[(dx+18*x,535+dz+18*z) for x,z in ring],3)
    foliate_boss(part,lambda d,u,v:(-16-d,u,535+v),13,'Brass')
    return part


def nave():
    part = Section('Coursed rubble | four lancets and east light')
    for side in (-1,1):
        frame = face_y(side*410,-side)
        wall(part,frame,60,1210,-282,144,58,52,26)
        for a,b in ((60,213),(517,683),(987,1210)):
            wall(part,frame,a,b,144,462,58,49,23)
        for x in (365,835):
            arch(part,frame,x,65,144,314,96,152,462,58,21)
            block(part,lambda d,u,z:frame(d-13,u,z),x-95,x+95,131,145,84,'Dressed',.31)
        for x,reach in ((86,46),(602,52),(1178,26)):
            buttress(part,frame,x,reach,-255)
        for a,b in divisions(36,1225,65):
            block(part,lambda d,u,z:frame(d-6,u,z),a,b,432,449,32,'Dressed',.58)
    end = face_x(1270,-1)
    wall(part,end,-410,410,-292,180,60,48,23)
    for s in (-1,1):
        wall(part,end,*sorted((s*228,s*410)),180,462,60,49,25)
        for lo,hi in divisions(462,554,22):
            wall(part,end,*sorted((s*228,s*(410-(hi-462)*1.13))),lo,hi,60,41,22)
        buttress(part,end,s*360,43,-283)
    arch(part,end,0,128,180,362,157,228,554,60,25)
    block(part,face_x(1280,-1),-156,156,167,182,83,'Dressed',.42)

    # The head of the east window projects above the plate.
    gable(part,end,0,306,554,822,60)
    verge_stones(part,end,410,462,827,60)
    return part


def bellcote():
    part = Section('Empty bellcote | broken yoke and stone cross')
    front = face_x(-14)
    wall(part,front,-125,125,695,817,92,45,23)
    for z,w in ((699,130),(786,140),(808,131)):
        for a,b in divisions(-w,w,61):
            block(part,face_x(-27),a,b,z,z+19,118,'Dressed',.38)
    arch(part,front,0,62,826,962,88,122,1082,86,23)
    gable(part,front,0,122,1082,1176,86)
    verge_stones(part,front,122,1082,1181,86)
    for s in (-1,1):
        for z in (835,955,1061):
            block(part,face_x(-21),*sorted((s*58,s*129)),z-8,z+7,102,'Dressed',.54)
    timber(part,(30,-70,963),(29,70,970),13,19)
    for y in (-18,18):
        timber(part,(24,y,970),(24,y,942),5,5,'Iron')
    turned(part,30,0,[(1148,30),(1177,30),(1189,24),(1195,16)],'Dressed')
    # Subtly splayed arms with thick, weather-softened terminals.
    for angle,length in ((0,58),(pi,58),(pi/2,51),(-pi/2,78)):
        part.solid([[(30+d,r*cos(angle)-s*w*sin(angle),1252+r*sin(angle)+s*w*cos(angle))
                     for d,s in ((-11,-.84),(-9,-1),(9,-1),(11,-.84),(11,.84),(9,1),(-9,1),(-11,.84))]
                    for r,w in ((-1,11),(length-14,9),(length-6,12),(length,11))],
                   'Fellstone',.68)
    foliate_boss(part,lambda d,u,v:(18-d,u,1252+v),10,'Dressed')
    return part


def roof():
    part = Section('Slipped slate | missing south bay')
    for sign in (-1,1):
        def frame(x,y,z):
            return x,sign*y,804-.86*y+z
        if sign < 0:
            pitch(part,frame,(35,1240),445,.86,None)
        else:
            # Broken edges turn inward at the lower ends of the exposed rafters.
            pitch(part,frame,(35,656),445,.86,None)
            pitch(part,frame,(795,1240),445,.86,None)
            pitch(part,frame,(656,795),445,.86,lambda p: 164-p[1]+.29*(p[0]-656))
            pitch(part,frame,(656,795),445,.86,lambda p: p[1]-289+.16*(p[0]-656))
    ridge(part,lambda x,y,z:(x,y,804+z),45,1234)
    return part


def joinery():
    part = Section('Open hammerbeam trusses and broken door')
    for s in (-1,1):
        timber(part,(43,370*s,451),(1230,370*s,451),27,24)
        for y in (126,258):
            timber(part,(40,s*y,767-.86*y),(1230,s*y,767-.86*y),17,21)
        for x in range(78,1210,57):
            timber(part,(x,0,777),(x,424*s,414),10,14)
    for x in (110,595,1135):
        timber(part,(x,0,574),(x,0,768),19,23)
        timber(part,(x,-207,575),(x,207,575),20,24)
        for s in (-1,1):
            timber(part,(x,351*s,454),(x,0,755),26,28)
            timber(part,(x,345*s,329),(x,345*s,452),20,26)
            timber(part,(x,348*s,431),(x,235*s,431),25,23)
            timber(part,(x,239*s,408),(x,239*s,546),22,22)
            for a,b in zip([(345,340),(329,378),(301,411),(266,430),
                            (241,443),(220,487),(188,530),(141,559)],
                           [(329,378),(301,411),(266,430),(241,443),
                            (220,487),(188,530),(141,559),(78,575)]):
                timber(part,(x,a[0]*s,a[1]),(x,b[0]*s,b[1]),15,20)
            turned(part,x,239*s,[(382,2),(392,13),(399,9),(404,17),(416,17)],'Oak')
            for y,z in ((315,431),(239,431),(239,522),(168,574)):
                timber(part,(x-15,y*s,z),(x+15,y*s,z),5,5,'Iron')
    # Only the north leaf still hangs. Bent straps and a split outer stave.
    def leaf(d,u,z):
        return -32-.81*u+d*.586,115+.586*u+.81*d,z
    for i,h in enumerate((217,231,239,234,206,184,187,133)):
        a = 12*i
        panel(part,leaf,[(a,4),(a+11.4,5),(a+11.4,h-11),
              (a+8,h),(a+5,h-13),(a,h-5)],-4,3,'Oak')
    for z in (24,103,174):
        timber(part,leaf(-6,0,z),leaf(-6,77,z),7,9,'Oak')
        for s in (-1,1):
            roll(part,leaf,-11,[(0,z),(42,z),(55,z+4*s),(62,z+11*s),
                 (60,z+17*s),(54,z+18*s),(50,z+15*s)],2.1,'Iron')
        timber(part,leaf(0,0,z-12),leaf(0,0,z+12),9,9,'Iron')
    for x,y,z,u,v,h in [(632,204,2,576,325,12),(607,217,6,666,310,16),
                        (939,-306,22,1084,-286,18),(735,255,5,634,330,9)]:
        timber(part,(x,y,z),(u,v,h),11,4)
    return part


def lights():
    part = Section('Leaded glass | twin lights and tracery')
    def window(frame,center,w,sill,spring,rise,east=False,warm=False):
        def p(d,u,z):
            return frame(28+d,center+u,z)
        def bar(a,b,size=2.8,kind='Iron'):
            timber(part,p(0,*a),p(0,*b),size,size,kind)
        radius = (rise**2+w**2)/(2*w)
        def head(u):
            return spring+sqrt(max(0,radius**2-(abs(u)+radius-w)**2))
        # Individual panes leave irregular holes where the lead has come away.
        cells = 8 if east else 4
        height = 37 if east else 41
        for i in range(cells):
            a,b = ((j*2/cells-1)*w for j in (i,i+1))
            if i:
                bar((a,sill),(a,head(a)),2.2)
            for j,lo in enumerate(range(sill,spring+rise,height)):
                top = min(head(a),head(b),lo+height)
                if top < lo+4:
                    continue
                bar((a,lo),(b,lo),2.6 if j%2 else 4)
                if east:
                    shade = 'Azure' if (i in (0,7,3,4) or j%3==0) else 'Leadlight'
                    if (i,j) in ((0,1),(1,3),(2,4),(7,2),(5,7),(4,6)):
                        continue
                elif warm and j < (3 if i in (1,2) else 2):
                    shade = 'Honey'
                elif (i+j*3+int(center))%6 in (0,1,4):
                    shade = 'Leadlight'
                else:
                    continue
                tip = min(head(a),lo+height)
                right = min(head(b),lo+height)
                panel(part,p,[(a,lo),(b,lo),(b,right),(a,tip)],-.5,.5,shade)
        # Paired sub-arches with an oculus between the cusps.
        m = 2 if east else 1
        bar((0,sill),(0,spring+6),8*m,'Dressed')
        for side in (-1,1):
            for s in (-1,1):
                line = [(w*(.5*side+s*.5*cos(i*pi/32)),spring-23*m+(.48*rise)*sin(i*pi/32))
                        for i in range(17)]
                roll(part,p,0,line,3.8*m,'Dressed')
            bar((w*side,spring-26*m),(w*side,spring+7),7*m,'Dressed')
        r = .17*rise
        z = spring+.47*rise
        roll(part,p,0,[(r*cos(i*pi/20),z+r*sin(i*pi/20)) for i in range(41)],3.7*m)
        if east:
            foliate_boss(part,lambda d,u,v:p(8+d,u,z+v),r-4,'Brass')
            for i in (-1,1):
                for j in (0,1,2,3):
                    a,h = 64*i,201+38*j
                    for s in (-1,1):
                        bar((a,h-19),(a+s*27,h),2,'Brass')
                        bar((a+s*27,h),(a,h+19),2,'Brass')
    for side in (-1,1):
        for x in (365,835):
            window(face_y(410*side,-side),x,65,144,314,96,warm=(x==365 and side<0))
    window(face_x(1270,-1),0,128,180,362,157,east=True)
    return part


def export():
    for name in PARTS:
        bpy.ops.object.select_all(action='DESELECT')
        for obj in bpy.data.collections[name].all_objects:
            if obj.type == 'MESH':
                obj.select_set(True)
                bpy.context.view_layer.objects.active = obj
        bpy.ops.export_scene.fbx(filepath=str(OUT/('Vespers'+name+'.fbx')), use_selection=True,
                                 bake_anim=False, axis_forward='-Y', axis_up='Z', mesh_smooth_type='FACE',
                                 object_types={'MESH'}, colors_type='LINEAR', path_mode='STRIP')
    bpy.ops.object.select_all(action='DESELECT')


def study(scene):
    def camera(name,eye,aim,lens):
        data = bpy.data.cameras.new(name)
        data.clip_start, data.clip_end, data.lens = 3, 15000, lens
        obj = bpy.data.objects.new(name,data)
        obj.location = eye
        obj.rotation_euler = (Vector(aim)-obj.location).to_track_quat('-Z','Y').to_euler()
        scene.collection.objects.link(obj)
        return obj

    outside = camera('West | lane',(-1650,1510,85),(345,80,487),36)
    inside = camera('East | knight',(114,0,163),(1070,0,257),21)
    scene.camera = outside
    scene.render.engine = 'BLENDER_WORKBENCH'
    scene.render.resolution_percentage = 100
    scene.render.resolution_x,scene.render.resolution_y = 1220,930
    def limestone(style):
        style.light = 'STUDIO'
        style.color_type = 'MATERIAL'
        style.show_cavity = True
        style.cavity_type = 'BOTH'
        style.curvature_ridge_factor = 1.
        style.curvature_valley_factor = 1.54
        style.show_shadows = True
        style.show_specular_highlight = False
    limestone(scene.display.shading)
    for area in bpy.context.screen.areas:
        if area.type == 'VIEW_3D':
            view = area.spaces.active
            view.clip_end, view.clip_start = 15000, 2
            view.overlay.show_overlays = False
            view.region_3d.view_location = (526,0,409)
            view.region_3d.view_distance = 1830
            view.region_3d.view_rotation = outside.rotation_euler.to_quaternion()
            view.region_3d.view_perspective = 'CAMERA'
            view.region_3d.view_camera_zoom = 8
            limestone(view.shading)
    for cam, name in ((inside,'Nave'), (outside,'West')):
        scene.camera = cam
        scene.render.filepath = str(OUT.parents[1]/'Saved/Screenshots'/('VespersStudy'+name+'.png'))
        bpy.ops.render.render(write_still=True)
    scene.render.filepath = '//'


def fit_furnishings(collection):
    import bmesh
    obj = vespers_furniture.build().finish(collection)
    mesh = obj.data
    bm = bmesh.new()
    bm.from_mesh(mesh)
    for face in bm.faces:
        face.smooth = True
    for edge in bm.edges:
        edge.smooth = edge.calc_face_angle(0.) < .78
    bm.to_mesh(mesh)
    bm.free()
    # Round the cut ends of the oak and the dressed stone arrises, but
    # preserve the lathed profiles and small wax beads.
    bevel = obj.modifiers.new('Worn edges', 'BEVEL')
    bevel.segments = 3
    bevel.angle_limit = .81
    bevel.use_clamp_overlap = False
    bevel.width = .045
    bevel.harden_normals = True
    return obj


def author():
    if bpy.data.filepath or (OUT/'Vespers.blend').exists():
        raise RuntimeError('Keep the edited file. Use export() to update its FBX files.')
    bpy.ops.object.select_all(action='SELECT')
    bpy.ops.object.delete()
    scene = bpy.context.scene
    scene.name = 'Hearth Vale | Vespers'
    scene.unit_settings.system = 'METRIC'
    scene.unit_settings.scale_length = .01
    for name,build in zip(PARTS,(west,nave,bellcote,joinery,roof,lights,
                                 vespers_paving.build,vespers_furniture.build)):
        collection = bpy.data.collections.new(name)
        scene.collection.children.link(collection)
        if name == 'Furnishings':
            fit_furnishings(collection)
        else:
            build().finish(collection)
        if name == 'Portal':
            footing().finish(collection)
    study(scene)
    bpy.ops.wm.save_as_mainfile(filepath=str(OUT/'Vespers.blend'),compress=True)


if __name__ == '__main__':
    if '--new' in sys.argv:
        author()
    if Path(bpy.data.filepath).resolve() != (OUT/'Vespers.blend').resolve():
        raise RuntimeError('Open ArtSource/Hearth/Vespers.blend first.')
    export()
