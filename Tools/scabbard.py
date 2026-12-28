"""Author the fitted scabbard in Blender and import its two parts in Unreal.

Use author() in a visible Blender window. It saves a separate scene file.
Use import_assets() in the same legacy FBX pass as the first-person knight.
"""
from math import atan2, cos, radians, sin, tau
from pathlib import Path
import re
import runpy


ROOT = Path(__file__).resolve().parents[1]
KNIGHT = ROOT / 'ArtSource/Knight'
COLOURS = {'Hide': (.083, .029, .013), 'Seam': (.25, .108, .039),
           'Brass': (.52, .27, .058), 'Oxide': (.046, .063, .077),
           'Charcoal': (.042, .035, .025), 'Steel': (.24, .27, .3)}


class Fittings:
    """Centimetre sections around the blade, with leather and metal UVs at 32 cm."""
    def __init__(self):
        self.verts, self.faces, self.surfaces, self.uv = [], [], [], []

    def loft(self, rows, surface, close=False, ends=False):
        from mathutils import Vector
        rows = [[Vector(p) for p in row] for row in rows]
        first, count = len(self.verts), len(rows[0])
        self.verts.extend(v for row in rows for v in row)
        depth = 0.
        for i in range(len(rows) if close else len(rows)-1):
            j = (i+1) % len(rows)
            a, b = first + i*count, first + j*count
            step = (rows[i][0] - rows[j][0]).length
            width = 0.
            for k in range(count):
                n = (k+1) % count
                ds = (rows[i][k] - rows[i][n]).length
                self.faces.append((a+k, a+n, b+n, b+k))
                self.surfaces.append(surface)
                self.uv.append([(width,depth), (width+ds,depth), (width+ds,depth+step), (width,depth+step)])
                width += ds
            depth += step
        if ends:
            for row, base in ((rows[0],first), (rows[-1],first+count*(len(rows)-1))):
                self.faces.append(tuple(range(base,base+count)))
                self.surfaces.append(surface)
                self.uv.append([(p.x,p.y) for p in row])

    def profile(self, surface, sections):
        def rounded(value):
            return (-1 if value < 0 else 1)*abs(value)**.69
        self.loft([[(a*rounded(cos(i*tau/40)), b*rounded(sin(i*tau/40)), z)
                    for i in range(40)] for z,a,b in sections], surface, close=True)

    def wire(self, surface, points, radius, axis=(1,0,0), closed=False):
        from mathutils import Vector
        pts = list(map(Vector,points))
        sections = []
        for i, p in enumerate(pts):
            a = pts[i-1] if closed or i else p
            b = pts[(i+1) % len(pts)] if closed or i+1 < len(pts) else p
            tangent = (b-a).normalized()
            cross = tangent.cross(Vector(axis)).normalized()
            normal = cross.cross(tangent)
            r = radius[i] if isinstance(radius, list) else radius
            sections.append([p+r*(cos(j*tau/8)*normal+sin(j*tau/8)*cross) for j in range(8)])
        self.loft(sections, surface, close=closed, ends=not closed)

    def boss(self, x, y, z, size):
        self.loft([[(x + dx*size,y+size*r*cos(i*tau/12),z+size*r*sin(i*tau/12))
                    for i in range(12)] for dx,r in ((-.75,1.),(0,1.),(.43,.78),(.62,.40),(.66,.12))],
                  'Brass', ends=True)

    def make(self, name, collection):
        import bpy
        import bmesh
        mesh = bpy.data.meshes.new(name)
        mesh.from_pydata(self.verts, [], self.faces)
        mesh.update()
        uv = mesh.uv_layers.new(name='Leather scale')
        labels = list(dict.fromkeys(self.surfaces))
        for label in labels:
            mat = bpy.data.materials.get(label) or bpy.data.materials.new(label)
            if not mat.users:
                mat.diffuse_color = (*COLOURS[label],1.)
                mat.metallic = .07 if label in ('Hide', 'Seam') else .85
                mat.roughness = .32 if mat.metallic > .1 else .67
            mesh.materials.append(mat)
        for f, label, coords in zip(mesh.polygons, self.surfaces, self.uv):
            f.material_index = labels.index(label)
            f.use_smooth = len(coords) == 4
            for index, (u,v) in zip(f.loop_indices, coords):
                uv.data[index].uv = u/32, v/32
        bm = bmesh.new()
        bm.from_mesh(mesh)
        bmesh.ops.recalc_face_normals(bm, faces=list(bm.faces))
        bm.to_mesh(mesh)
        bm.free()
        obj = bpy.data.objects.new(name, mesh)
        collection.objects.link(obj)
        return obj


def sheath(collection):
    case = Fittings()
    # The full-length inner wall is open at the throat. The first 3 cm clear
    # the raised guard ornament on the original longsword.
    case.profile('Hide', [
        (0,2.22,4.34),(.36,2.27,4.38),(1.9,2.11,4.31),(4.6,1.51,4.05),
        (8,1.31,3.86),(14,1.20,3.66),(26,1.11,3.44),(52,1.04,3.07),
        (70,.99,2.83),(82,.94,2.46),(93,.85,1.96),(99,.72,1.28),
        (102,.62,.74),(103,.36,.47),(103.5,.08,.16),
        (103,.04,.10),(102,.21,.38),(99,.40,.79),(93,.52,1.42),
        (82,.61,2.02),(70,.68,2.35),(52,.71,2.62),(26,.77,2.99),
        (14,.79,3.18),(8,.86,3.38),(4.3,.97,3.67),(2.2,1.51,3.84),
        (.6,1.90,3.97),(0,1.89,3.99)])
    case.profile('Oxide', [(-.24,2.46,4.53),(0,2.50,4.57),(.47,2.49,4.57),
                           (2.3,2.23,4.46),(3.3,1.99,4.33),(3.45,1.91,4.28),
                           (3.42,1.64,3.96),(.34,1.96,3.91),(-.24,1.92,3.98)])
    case.profile('Brass', [(-.29,2.43,4.55),(-.15,2.56,4.67),(.20,2.55,4.67),
                           (.37,2.43,4.51),(.25,1.90,4.),(-.15,1.91,3.96)])
    case.profile('Oxide', [(90,.93,2.27),(90.3,1.08,2.39),(96,1.,1.89),
                           (101,.84,1.11),(104,.66,.70),(105.8,.27,.36),
                           (106,.12,.18),(103.1,.51,.62),(99,.72,1.28),(90,.80,2.03)])
    case.profile('Brass', [(103,.71,.88),(103.4,.77,.89),(104.2,.70,.76),
                           (105.8,.53,.63),(106.9,.16,.21),(106.9,.03,.07),
                           (104,.33,.55),(103,.57,.68)])
    # Raised piping, suspension saddles, rolled brass borders and riveted eyes.
    for z,a,b in ((3.1,2.,4.36),(90.3,1.08,2.39),(92,1.06,2.27),(102,.79,.98)):
        case.profile('Brass', [(z-.20,a-.08,b-.08),(z-.16,a+.05,b+.06),
                               (z,a+.14,b+.13),(z+.16,a+.05,b+.06),(z+.21,a-.12,b-.12)])
    for z,a,b in ((13,1.33,3.83),(30,1.24,3.57)):
        case.profile('Oxide', [(z-2.2,a-.11,b-.1),(z-2.05,a+.1,b+.1),
                               (z+2.0,a+.07,b+.06),(z+2.1,a-.15,b-.14),
                               (z+1.9,a-.31,b-.30),(z-1.9,a-.31,b-.30)])
        for end in (-1.75,1.75):
            case.profile('Brass', [(z+end-.19,a,b),(z+end-.06,a+.19,b+.23),
                                   (z+end+.1,a+.16,b+.18),(z+end+.2,a,b)])
        for y in (-2.4,0.,2.4):
            case.boss(a+.05,y,z,.39 if not y else .27)
        case.wire('Brass', [(-a-.65+1.13*cos(i*tau/24),.0,z+1.34*sin(i*tau/24))
                            for i in range(24)], .22, axis=(0,1,0), closed=True)
    # A stamped double lancet and ridge, viewed from the wearer's side.
    for side in (-1,1):
        case.wire('Brass', [(1.43,0,15.),(1.21,side*1.92,17.1),(1.11,side*2.12,19.6),
                            (1.19,side*1.18,23.4),(1.2,0,28.)], [.1,.17,.15,.13,.06])
        case.wire('Seam', [(1.11,side*1.6,32.),(1.02,side*1.39,49.),
                           (.93,side*1.31,68.),(.87,side*1.10,78.),(.86,side*.4,90.)], .068)
        case.wire('Brass', [(1.01,0,92.),(.95,side*.97,93.4),(.88,side*.74,96.),
                            (.85,0,100.4)], [.10,.13,.12,.07])
    case.wire('Brass', [(1.26,0,16.),(1.32,0,18.),(1.27,0,19.8),
                        (1.22,0,21.),(1.19,0,26.4)], [.07,.18,.37,.18,.055])
    case.boss(1.31,0,20.,.41)
    for i in range(47):
        z = 33.7 + i*1.14
        thickness = 1.10 - .0035*(z-33.7)
        case.wire('Seam', [(-thickness,-.21,z),(-thickness-.035,0,z+.21),
                           (-thickness,.21,z+.42)], .052)
    return case.make('SM_Scabbard',collection)


def hanger(collection):
    strap = Fittings()
    outline = [(-.19,-1.24),(-.18,1.24),(-.12,1.35),(.12,1.35),
               (.18,1.24),(.18,-1.24),(.12,-1.35),(-.12,-1.35)]
    strap.loft([[(x,y,z) for x,y in outline] for z in range(0,33,2)], 'Hide', ends=True)
    for side in (-1,1):
        strap.wire('Seam', [(.17, side*1.09, z) for z in range(1,32,2)], .06)
    for z in (1., 3.1, 29., 31.):
        strap.boss(.20,0,z,.32)
    return strap.make('SM_Hanger',collection)


def animate(scene, case, leading, trailing):
    import bpy
    from mathutils import Vector, Quaternion
    helper = runpy.run_path(str(ROOT / 'Tools/knight_finish.py'))
    collection = scene.collection

    def mesh(name):
        bpy.ops.object.select_all(action='DESELECT')
        bpy.ops.import_scene.fbx(filepath=str(KNIGHT / (name + '.fbx')), use_anim=False, use_image_search=False)
        part = next(o for o in bpy.context.selected_objects if o.type == 'MESH')
        part.location, part.rotation_euler, part.scale = (0,0,0), (0,0,0), (1,1,1)
        return part

    def hand(name):
        glove = mesh('SM_Grip')
        glove.name = name+' glove'
        rig = bpy.data.objects.new(name, bpy.data.armatures.new(name))
        collection.objects.link(rig)
        rig.select_set(True)
        helper['bind'](glove,rig)
        rig.show_in_front = False
        rig.hide_render = True
        return rig

    sword = mesh('SM_Longsword')
    with bpy.data.libraries.load(str(KNIGHT/'SwordBelt.blend')) as (_, fitted):
        fitted.objects = ['SM_SwordBelt']
    waist, = fitted.objects
    collection.objects.link(waist)
    bars = (Vector((9.46,20.31,-3.24)), Vector((-9.46,21.26,-3.24)))
    right, left = hand('Draw'), hand('Steady')
    left.scale.y = -1.
    scene.render.fps, scene.render.fps_base = 100,1.
    tracks = (ROOT / 'Source/Fellwater/FellDraw.inl').read_text(encoding='utf8')
    belt, arc = [[list(map(float,row.split(','))) for row in re.findall(r'\{([\s\d,.-]+)\}',block)]
                 for block in re.findall(r'\[\] = \{(.*?)\};',tracks,re.S)]
    fingers = (ROOT / 'Source/Fellwater/FellFinish.inl').read_text(encoding='utf8')
    bends = [list(map(float,row.split(','))) for row in re.findall(r'\{([\s\d,.-]+)\}',fingers)
             if row.count(',') == 2]

    def sample(keys,t):
        i = next((i for i in range(1,len(keys)) if keys[i][0] >= t), len(keys)-1)
        a,b = keys[i-1],keys[i]
        span = b[0]-a[0]
        u = max(0.,min(1.,(t-a[0])/span))

        def slope(index,channel):
            if index in (0, len(keys)-1):
                return 0.
            p,q,r = keys[index-1:index+2]
            before = (q[channel]-p[channel])/(q[0]-p[0])
            after = (r[channel]-q[channel])/(r[0]-q[0])
            return 2*span*before*after/(before+after) if before*after > 0 else 0.

        return [a[k]*(1-3*u*u+2*u**3) + b[k]*(3*u*u-2*u**3) +
                slope(i-1,k)*u*(1-u)**2 + slope(i,k)*u*u*(u-1) for k in range(9)]

    def spin(degrees):
        return Quaternion((0,0,1),radians(degrees))

    def orient(elevation,yaw,roll):
        return spin(90-yaw) @ Quaternion((0,1,0),radians(90-elevation)) @ spin(-roll)

    def wrist(pitch,yaw,roll):
        return spin(90-yaw) @ Quaternion((0,1,0),radians(-pitch)) @ Quaternion((1,0,0),radians(roll))

    def frame(row):
        return Vector((row[2],row[1],row[3])), orient(*row[4:7])

    def mix(a,b,u):
        return a[0].lerp(b[0],u),a[1].slerp(b[1],u)

    def place(obj,p,q):
        obj.rotation_mode = 'QUATERNION'
        if obj.rotation_quaternion.dot(q) < 0:
            q = -q
        obj.location, obj.rotation_quaternion = p,q
        for prop in ('location','rotation_quaternion'):
            obj.keyframe_insert(data_path=prop,frame=f)

    def articulate(rig, amount):
        for i,digit in enumerate(helper['DIGITS']):
            for j,angle in enumerate(bends[i]):
                bone = rig.pose.bones[digit+str(j+1)]
                bone.rotation_mode = 'XYZ'
                bone.rotation_euler.z = -radians(angle*amount)
                bone.keyframe_insert(data_path='rotation_euler',index=2,frame=f)

    def ease(a,b):
        u = max(0.,min(1.,(t-a)/(b-a)))
        return u*u*(3-2*u)

    beats = sorted(set(range(0,149,4)) | {int(round(row[0]*100)) for row in belt+arc})
    for f in beats+[326-k for k in reversed(beats)]:
        t = min(f,326-f)/100
        pose = sample(belt,t)
        mouth,axis = frame(pose)
        place(case,mouth,axis)
        # Preview on level ground. Unreal adds pelvis drop and foot placement.
        hips = Vector((0,-23,110))
        turn = spin(90.-pose[8]*.22)
        place(waist,hips,turn)
        for i,part in enumerate((leading,trailing)):
            start = hips + turn @ bars[i]
            eye = Vector((-1.89,0,30.)) if i else Vector((-1.98,0,13.))
            pull = axis.inverted() @ (start-mouth) - eye
            angle = atan2(pull.z/1.34,pull.x/1.13)
            rim = eye + Vector((1.13*cos(angle),0,1.34*sin(angle)))
            line = mouth + axis @ rim - start
            place(part,start,line.to_track_quat('Z','Y'))
            part.scale.z = line.length/32.
            part.keyframe_insert(data_path='scale',index=2,frame=f)

        if t <= .93:
            p,q = mouth + axis @ Vector((0,0,-18.8-pose[7])),axis
        else:
            p,q = frame(sample(arc,t))
        place(sword,p + q @ Vector((0,0,14.1)),q)
        reach = mix((Vector((24.5,-15,87)),wrist(-76,-6,4)),
                    (Vector((6,17,107)),wrist(-30,-62,-12)),ease(0,.17))
        upper = p + q @ Vector((0,0,6.14)), q @ spin(103.-110.*(1-ease(.86,1.26)))
        place(right,*mix(reach,upper,ease(.13,.31)))
        steady = mouth + axis @ Vector((0,0,6.)), axis @ spin(-94)
        weak = mix((Vector((-35.5,-10,91)),wrist(-66,-38,1)),steady,ease(0,.25))
        weak = mix(weak,(Vector((-18,14,108)),wrist(-18,-7,-8)),ease(1.02,1.28))
        lower = p + q @ Vector((0,0,-6.24)), q @ spin(62)
        place(left,*mix(weak,lower,ease(1.22,1.43)))
        articulate(right,(.72+.25*ease(0,.19))*(1-ease(.21,.32)))
        articulate(left,.74+.22*ease(0,.12)-.56*ease(.14,.29)+.56*ease(.99,1.11)-.96*ease(1.26,1.44))
    for obj in (case,sword,right,left,leading,trailing,waist):
        obj.animation_data.action.name = 'Draw and sheathe - '+obj.name
    for f,name in [(0,'At rest'),(31,'Grasp'),(93,'Tip clear'),(143,'Two hands'),
                   (178,'Stow'),(233,'Find throat'),(296,'Seated'),(326,'Release')]:
        scene.timeline_markers.new(name,frame=f)
    scene.frame_start,scene.frame_end = 0,326
    scene.frame_set(64)
    bpy.ops.object.select_all(action='DESELECT')


def author(export_meshes=True):
    import bpy
    window = bpy.context.window
    previous = window.scene
    scene = bpy.data.scenes.new('Longsword - draw and sheathe')
    scene.unit_settings.system = 'METRIC'
    scene.unit_settings.scale_length = .01
    window.scene = scene
    try:
        case, leading = sheath(scene.collection), hanger(scene.collection)
        if export_meshes:
            for obj,label in ((case,'SM_Scabbard'),(leading,'SM_Hanger')):
                bpy.ops.object.select_all(action='DESELECT')
                obj.select_set(True)
                bpy.context.view_layer.objects.active = obj
                bpy.ops.export_scene.fbx(filepath=str(KNIGHT / (label+'.fbx')),
                                         use_selection=True, axis_forward='-Y', axis_up='Z',
                                         bake_anim=False, mesh_smooth_type='FACE')
        trailing = bpy.data.objects.new('Rear hanger',leading.data)
        scene.collection.objects.link(trailing)
        animate(scene,case,leading,trailing)
        bpy.data.libraries.write(str(KNIGHT/'Scabbard.blend'), {scene}, compress=True)
        print('Saved scabbard, suspension and paired draw actions.')
    finally:
        window.scene = previous


def import_assets():
    import unreal as u
    knight = runpy.run_path(str(ROOT / 'Tools/knight.py'))
    for label in ('SM_Scabbard','SM_Hanger','SM_SwordBelt'):
        if knight['existing'](label):
            continue
        mesh = knight['import_file'](KNIGHT / (label+'.fbx'), u.StaticMesh, knight['fbx_options'](False))
        for index, slot in enumerate(mesh.get_editor_property('static_materials')):
            name = str(slot.material_slot_name).split('.')[0].split('_')[0]
            material = knight['existing']('M_'+name)
            if not material:
                raise ValueError('Missing knight material '+name)
            if label == 'SM_Hanger':
                usage = u.MaterialUsage.MATUSAGE_SPLINE_MESH
                if not u.MaterialEditingLibrary.has_material_usage(material,usage):
                    u.MaterialEditingLibrary.set_base_material_usage(material,usage,True)
                    knight['save'](material)
            mesh.set_material(index,material)
        knight['save'](mesh)
        u.log('Imported '+mesh.get_path_name())
