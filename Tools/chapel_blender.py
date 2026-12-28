"""Moonfall masonry and roof detail tools for Blender 5.3.

Open Chapel.blend and use export() to keep hand edits. --stone recuts only
the wall, porch and chimney courses in the existing file. Run with -- --new
in a fresh Blender scene only to reconstruct the entire original layout.
All sections share an origin at the outer threshold in Unreal centimetres.
"""
from math import cos, sin, pi, hypot, sqrt
from pathlib import Path
import random
import sys

import bmesh
import bpy
from mathutils import Vector


SOURCE = Path(__file__).resolve().parents[1] / 'ArtSource/Moonfall/Chapel'
PARTS = ('Nave', 'Portal', 'Roof', 'Hearth', 'Flags', 'Oak')
PALETTE = {
    'Fellstone': (.33, .35, .39), 'Dressed': (.48, .47, .46),
    'Shale': (.17, .20, .24), 'Oak': (.14, .086, .042),
    'Lime': (.086, .08, .065), 'Soot': (.023, .018, .015),
    'Greenstone': (.14, .18, .115),
}
scene = bpy.context.scene
rng = random.Random(1142)
jitter = rng.uniform


class Section:
    def __init__(self, name):
        self.name = name
        self.verts, self.faces, self.layers = [], [], []

    def solid(self, rows, surface, strength=1.0):
        offset = len(self.verts)
        size = len(rows[0])
        if size < 3:
            return
        self.verts.extend((x, -y, z) for row in rows for x, y, z in row)
        self.faces.append(list(range(offset, offset+size)))
        for j in range(len(rows)-1):
            base = offset + j*size
            for i in range(size):
                a, b = base+i, base+(i+1)%size
                self.faces.append((a, b, b+size, a+size))
        end = offset + (len(rows)-1)*size
        self.faces.append(list(range(end, end+size)))
        mid = sum((Vector(p) for p in self.verts[offset:]), Vector()) / (size*len(rows))
        self.layers.extend([(surface, strength, jitter(0, .55), jitter(0, .55),mid)] *
                           (len(self.faces)-len(self.layers)))

    def box(self, x0, x1, y0, y1, z0, z1, surface='Lime'):
        self.solid([[(x0,y0,z),(x1,y0,z),(x1,y1,z),(x0,y1,z)] for z in (z0,z1)],
                   surface, jitter(.74, 1.0))

    def finish(self, collection):
        mesh = bpy.data.meshes.new(self.name)
        mesh.from_pydata(self.verts, [], self.faces)
        mesh.update()
        labels = list(dict.fromkeys(entry[0] for entry in self.layers))
        for name in labels:
            mat = bpy.data.materials.get(name) or bpy.data.materials.new(name)
            mat.diffuse_color = (*PALETTE[name], 1)
            mesh.materials.append(mat)
        uv = mesh.uv_layers.new(name='Scan patch')
        colors = mesh.color_attributes.new(name='Weather', type='BYTE_COLOR', domain='CORNER')
        for face, (surface, dark, u, v, center) in zip(mesh.polygons, self.layers):
            face.material_index = labels.index(surface)
            axis = max(range(3), key=lambda i: abs(face.normal[i]))
            a, b = ((1, 2), (0, 2), (0, 1))[axis]
            # Keep the cleaved beds and hammer scars distinct in the exported
            # normals. Smoothing across the arris makes the rocks look inflated.
            face.use_smooth = False
            for i in face.loop_indices:
                p = mesh.vertices[mesh.loops[i].vertex_index].co
                if surface == 'Oak':
                    coord = (p[a]/158, p[b]/320)
                else:
                    coord = (.225+u+(p[a]-center[a])/165, .225+v+(p[b]-center[b])/165)
                uv.data[i].uv = coord
                colors.data[i].color = (dark, dark, dark, 1)
        bm = bmesh.new()
        bm.from_mesh(mesh)
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
        bmesh.ops.triangulate(bm, faces=bm.faces[:])
        assert not any(not e.is_manifold for e in bm.edges), self.name
        bm.to_mesh(mesh)
        bm.free()
        obj = bpy.data.objects.new(self.name, mesh)
        collection.objects.link(obj)
        print(self.name, 'triangles', len(mesh.polygons))
        return obj


def divisions(start, end, target):
    n = max(1, round((end-start)/target))
    span = (end-start)/n
    a = start
    for i in range(1, n+1):
        b = end if i == n else start + (i+jitter(-.23, .23))*span
        yield a, b
        a = b


def block(part, frame, a, b, low, high, depth, surface='Fellstone', rough=1.0):
    # A sloping bed, fractured ends and two independent split faces. The
    # nominal rectangle is only the space left by the neighbouring stones.
    width, height = b-a, high-low
    if width < 3 or height < 2:
        return
    c = min(width*.18, height*.25, depth*.21)*rough
    l, r = a-.54, b+.54
    d, t = low-.45, high+.45
    cuts = [c*jitter(.12,1.18) for _ in range(8)]
    u = jitter(.32,.68)
    flake = l+(r-l)*u
    v = jitter(.32,.68)
    chip = l+(r-l)*v
    outline = [(l+cuts[0],d),(flake-c*.36,d-.06*c),(flake,d+.22*c),
               (flake+c*.70,d),(r-cuts[1],d),(r,d+cuts[2]),
               (r,t-cuts[3]),(r-cuts[4],t),(chip+c*.5,t),
               (chip,t-.18*c),(chip-.50*c,t),(l+cuts[5],t),
               (l,t-cuts[6]),(l,d+cuts[7])]
    cx, cz = (a+b)*.5, (low+high)*.5
    pitch = jitter(-.24,.24)*rough*min(1,width/height)
    lean = jitter(-.13,.13)*rough*min(1,2*height/width)
    outline = [(x+(z-cz)*pitch,z+(x-cx)*lean) for x,z in outline]

    def rock_end(distance, sign):
        # A bedding crack can run into either side of the face. Its point
        # reaches considerably farther than the adjacent, thin flaked lips.
        damaged = rng.choice((2, 9))
        relief = jitter(.14,.58)*c
        offset = jitter(-.3,3.7)*rough
        dx, dz = jitter(-.08,.08)*rough, jitter(-.19,.19)*rough
        plane, shoulder = [], []
        for i,(x,z) in enumerate(outline):
            bevel = jitter(.13,.46)*c
            if i==damaged:
                bevel += relief
            if i in (0,4,5,6,7,11,12,13) and rng.random()<.29:
                bevel *= 1.8
            # Keep the narrow lip on either side of the flake in order.
            horizontal = .32*c if i in (1,2,3,8,9,10) else 2*bevel
            sx = x+(cx-x)*min(.28,horizontal/width)
            sz = z+(cz-z)*min(.38,2*bevel/height)
            tilt = dx*(sx-cx)+dz*(sz-cz)
            face = tilt-offset+jitter(-.06,.06)*c
            plane.append(frame(distance+sign*face,sx,sz))
            shoulder.append(frame(distance+sign*(max(0.,face)+bevel*jitter(.61,1.65)),
                                  x+jitter(-.11,.11)*c,z+jitter(-.11,.11)*c))
        return plane,shoulder

    front,near = rock_end(0,1)
    back,far = rock_end(depth,-1)
    part.solid([front,near,far,back],surface,jitter(.53,1))


def face_x(x, sign=1):
    return lambda depth, across, z: (x+sign*depth, across, z)


def face_y(y, sign=1):
    return lambda depth, across, z: (across, y+sign*depth, z)


def wall(part, frame, a, b, low, high, depth, span=37, rise=21, surface=None):
    inset = min(6,(b-a)*.24)
    part.solid([[frame(d, x, z) for x,z in [(a+inset,low),(b-inset,low),(b-inset,high),(a+inset,high)]]
                for d in (5,depth-5)], 'Lime')
    for l, h in divisions(low, high, rise*jitter(.92,1.25)):
        for left, right in divisions(a,b,span*jitter(.69,1.49)):
            moss = rng.random() < (.28 if l < 53 else .06)
            kind = surface or ('Greenstone' if moss else 'Fellstone')
            if h-l>19 and rng.random()<.25:
                middle = l+(h-l)*jitter(.36,.64)
                block(part,frame,left,right,l,middle,depth,kind)
                block(part,frame,left,right,middle,h,depth,'Fellstone')
            else:
                block(part,frame,left,right,l,h,depth,kind)


def quoin(part, x, y, sx, sy, bottom, top):
    for i,(low,high) in enumerate(divisions(bottom,top,24)):
        if i%2:
            edge = face_x(x-sx*6, sx)
            a,b = sorted((y-sy*5,y+sy*jitter(27,51)))
        else:
            edge = face_y(y-sy*6, sy)
            a,b = sorted((x-sx*5,x+sx*jitter(30,48)))
        block(part,edge,a,b,low,high,38,'Fellstone')


def gable(part, frame, x, width, base, peak, depth, top=None):
    def side(z):
        return width*(peak-z)/(peak-base)
    stop = top or peak-3
    part.solid([[frame(d,x+sign*side(z),z) for sign,z in
                 [(-1,base),(1,base),(1,stop),(-1,stop)]] for d in (5,depth-5)], 'Lime')
    for low, high in divisions(base,stop,19):
        half = side((low+high)*.5)
        for a,b in divisions(x-half, x+half, 35):
            block(part, frame, a,b,low,high,depth)


def arch(part, frame, center, spring, radius, band, depth, count):
    # Cut the stones radially, with the broad bed facing out. Allow a narrow
    # joint as the radius changes instead of repeating the same regular wedge.
    angles = [0]+[(i+jitter(-.14,.14))*pi/count for i in range(1,count)]+[pi]
    for i in range(count):
        key = i == count//2
        extent = radius+band+(7 if key else jitter(-1.5,3.8))
        left,right = angles[i],angles[i+1]
        mid = radius+band*.5
        setback = 5.6 if key else jitter(.6,3.6)
        def wedge(d, arc, r):
            angle = left+arc/mid
            return frame(d-setback, center+r*cos(angle), spring+r*sin(angle))
        block(part,wedge,.70,(right-left)*mid-.70,radius+jitter(-.8,.9),extent,
              depth+setback,'Dressed',jitter(.51,.79))


def gallery(part, frame, width, spring, radius, band, depth, top):
    outer = radius+band
    for sign in (-1,1):
        def side(a,b):
            return sorted((sign*a,sign*b))
        a,b = side(radius,width)
        wall(part,frame,a,b,-119,spring,depth)
        jamb = lambda d,x,z: frame(d-3,x,z)
        for step, cap in ((-6,12),(spring-12,spring+1)):
            block(part,jamb,*side(radius-3,outer+4),step,cap,depth+6,'Dressed',.5)
        for low, high in divisions(spring, top, 17):
            start = sqrt(max(0,outer**2-(low-spring)**2))
            wall(part,frame,*side(start,width),low,high,depth,35,18)
            if start > 1:
                # Spandrel closes the wedge behind each course.
                end = sqrt(max(0,outer**2-(high-spring)**2))
                part.solid([[frame(d,x*sign,z) for x,z in
                             [(start-2,low),(start+1,low),(start+1,high),(end-2,high)]]
                            for d in (2,depth-2)], 'Lime')
    arch(part,frame,0,spring,radius,band,depth,15)


def hall():
    nave, porch = Section('West hall and lancets'), Section('Processional arch')
    # Paired lancets on the far gable. The western gable meets the chimney breast.
    wall(nave,face_y(-340),225,815,-119,260,41)
    gable(nave,face_y(-340),520,295,260,536,41)
    wall(nave,face_y(185,-1),225,815,-119,106,41)
    for a,b in ((225,455),(505,535),(585,815)):
        wall(nave,face_y(185,-1),a,b,106,228,41)
    for x in (480,560):
        arch(nave,face_y(187,-1),x,202,25,14,45,9)
        block(nave,face_y(190,-1),x-39,x+39,95,108,51,'Dressed',.45)
        for z in (136,170,202):
            nave.box(x-25,x+25,164,166,z-1,z+1,'Soot')
        nave.box(x-1,x+1,164,166,106,226,'Soot')
    wall(nave,face_y(185,-1),225,815,228,260,41)
    gable(nave,face_y(185,-1),520,295,260,536,41)
    wall(nave,face_x(815,-1),-299,144,-119,260,41)
    wall(nave,face_x(225),-299,-144,-119,260,41)
    gallery(nave,face_x(225),144,157,75,23,41,264)
    gallery(porch,face_x(0),163,173,64,31,48,261)
    gable(porch,face_x(0),0,163,261,451,48)
    for x, sx in ((225,1),(815,-1)):
        for y,sy in ((-340,1),(185,-1)):
            quoin(nave,x,y,sx,sy,-90,259)
    for side in (-1,1):
        quoin(porch,0,side*163,1,-side,-65,253)
        wall(porch,face_y(163*side,-side),48,225,-119,262,42)
        # Hand-set kneelers and stepped springing courses.
        for i,z in enumerate((32,54,111,190,251)):
            block(porch,face_x(-5),*sorted((side*111,side*167)),z,z+15,53,'Fellstone')
        for a,b in divisions(0,225,54):
            block(porch,face_y(171*side,-side),a,b,247,264,49,'Dressed',.55)
        # Raking stones follow each edge of the gable.
        for a,b in divisions(0,164,24):
            def coping(s):
                return 455-1.17*abs(s)
            edge = lambda d,s,z:(-8+d,side*s,coping(s)+z)
            block(porch,edge,a,b,-17,4,33,'Dressed',.67)
    # A small recessed cross in the stone over the door.
    porch.box(-4,-2,-4,4,296,369,'Soot')
    porch.box(-4,-2,-21,21,342,349,'Soot')
    for z in (291,371):
        block(porch,face_x(-8),-29,29,z,z+7,20,'Dressed',.52)
    return nave, porch


def chimney():
    part = Section('Smoke bay and flue')
    # Flared base, two staggered shoulders, narrower top with an open crown.
    for left,right,y,low,high in (
            (597,817,-514,-119,114),(610,813,-508,114,191),
            (627,807,-503,191,235),(647,797,-497,235,291),
            (661,781,-491,291,353),(666,777,-490,353,574)):
        wall(part,face_y(y),left,right,low,high,47,36,19)
        for x,sign in ((left,1),(right,-1)):
            wall(part,face_x(x,sign),y+45,-339 if high<300 else -383,low,high,32,32,20)
            quoin(part,x,y,sign,1,low,high)
        if high >= 300:
            wall(part,face_y(-383,-1),left+30,right-30,low,high,32,34,20)
    for z0,z1,x0,x1,y0,y1 in (
            (303,316,651,791,-504,-374),(472,484,660,784,-498,-376),
            (559,570,660,784,-497,-375),(572,589,655,789,-501,-372),
            (589,602,661,782,-495,-379)):
        for y,sgn in ((y0,1),(y1,-1)):
            for a,b in divisions(x0,x1,47):
                block(part,face_y(y,sgn),a,b,z0,z1,31,'Dressed',.7)
        for x,sgn in ((x0,1),(x1,-1)):
            block(part,face_x(x,sgn),y0+30,y1-30,z0,z1,32,'Fellstone')
    part.box(680,760,-465,-402,515,517,'Soot')
    # The old fire has gone out. A soot-darkened recess and projecting hearthstone.
    part.box(598,759,-296,-291,3,117,'Soot')
    for a,b in ((571,607),(738,770)):
        wall(part,face_y(-245,-1),a,b,0,117,54,40,20)
    block(part,face_y(-234,-1),561,777,109,134,67,'Dressed',.67)
    wall(part,face_y(-249,-1),570,772,134,261,50)
    part.box(551,774,-296,-216,-4,6,'Fellstone')
    return part


def clip(points, distance):
    """Trim slate or decking to the valley between the two roof pitches."""
    out = []
    for p,q in zip(points, points[1:]+points[:1]):
        a, b = distance(p), distance(q)
        if a >= 0:
            out.append(p)
        if (a < 0) != (b < 0):
            out.append(tuple(s+(t-s)*a/(a-b) for s,t in zip(p,q)))
    return out


def pitch(part, frame, width, run, steepness, trim):
    left,right = width
    def plank(positions, base, thick, surface, tone):
        corners = [frame(x, y, z) for x,y,z in positions]
        if trim:
            corners = clip(corners, trim)
        if len(corners) < 3:
            return
        part.solid([[(x,y,z+height) for x,y,z in corners] for height in (base,base+thick)],
                   surface, tone)

    # Oak sarking behind the tiling. The slate overhangs the oak at the eave.
    for a,b in divisions(0,run-5,19):
        plank([(left,a,0),(right,a,0),(right,b,0),(left,b,0)],-14,10,'Oak',jitter(.6,.83))
    spacing = 14/hypot(1,steepness)
    for n,(a,b) in enumerate(divisions(0,run,spacing)):
        # Each course has its own stagger and camber. Keep natural split tails.
        for s,t in divisions(left,right,22 if n%2 else 25):
            u = s+.19
            v = t-.19
            lip = b+jitter(-.72,.72)
            chip = jitter(.5,3.1)
            raised = jitter(.24,1.8)
            profile = [(u,max(0,a-5),-4),(v,max(0,a-5),-4),
                       (v,lip-1.2,raised),(v-chip,lip-.33,raised),
                       (u+.51*(v-u),lip+.25,.48+raised),
                       (u+1.6,lip+jitter(-.66,.55),raised),(u,lip-chip,raised)]
            plank(profile,-3,3.5,'Shale' if rng.random()>.025 else 'Greenstone',jitter(.61,1))


def ridge(part, frame, a,b):
    # Shaped overlapping half-round ridge tiles, with chipped caps at both ends.
    for start,end in divisions(a,b,33):
        part.solid([[frame(x,r*cos(n*pi/8),r*sin(n*pi/8)-3)
                     for r,indices in ((10,range(9)),(6,range(8,-1,-1))) for n in indices]
                    for x in (start-.2,end+.2)], 'Shale', jitter(.66,1))


def roof():
    part = Section('Twin pitches and valleys')
    pitch(part,lambda y,r,h:(520+r,y,540-.92*r+h),(-363,208),329,.92,None)
    for side in (-1,1):
        limits = (-363,0) if side<0 else (0,208)
        pitch(part,lambda y,r,h:(520-r,y,540-.92*r+h),limits,329,.92,
              lambda p:p[2]-456+1.2*side*p[1]+2)
        pitch(part,lambda x,r,h:(x,side*r,456-1.2*r+h),(-3,445),181,1.2,
              lambda p:p[2]-540+.92*(520-p[0])+2)
        def valley(y,w,z):
            return (520+(456-1.2*y-540)/.92+w, side*y, 460-1.2*y+z)
        for low,high in divisions(0,181,30):
            part.solid([[valley(y,w,z) for w,z in ((-8,-8),(1,.5),(7,7),(7,5),(0,-2),(-8,-10))]
                        for y in (low,high+.3)], 'Shale', .52)
    ridge(part, lambda y,x,z:(520+x,y,540+z), -365,210)
    ridge(part, lambda x,y,z:(x,y,456+z), -5,434)
    return part


def oak():
    part = Section('Collar beams, braces and settling bench')
    def tie(a,b, width, height):
        start,end = Vector(a),Vector(b)
        edge = (end-start).normalized()
        side = edge.cross(Vector((0,0,1))).normalized()
        up = edge.cross(side)
        w,h = width*.5, height*.5
        profile = [(-w+1,-h),(w-1,-h),(w,-h+1),(w,h-1),
                   (w-1,h),(-w+1,h),(-w,h-1),(-w,-h+1)]
        part.solid([[p + side*x + up*y for x,y in profile] for p in (start,end)],
                   'Oak',jitter(.52,1))

    for side in (-1,1):
        x = 520+side*276
        part.box(x-13,x+13,-340,185,244,265,'Oak')
        for y in (-350,-270,-195,-120,-45,30,105,177,199):
            # A jack rafter over the front valley ends at the intersection.
            reach = min(320,(86+1.2*abs(y))/.92) if side==-1 else 320
            tie((520,y,522),(520+side*reach,y,522-.92*reach),13,18)
        for x in (28,84,156,222,281,342,403):
            reach = min(177,(456-540+.92*(520-x))/1.2)
            tie((x,0,439),(x,side*reach,439-1.2*reach),12,16)
        y = side*146
        part.box(5,253,y-17,y+17,235,248,'Oak')
    for y in (-262,-83,103):
        tie((248,y,265),(794,y,265),19,23)
        tie((401,y,414),(639,y,414),13,16)
        for side in (-1,1):
            tie((520+side*185,y,267),(520+side*89,y,433),13,15)
    for x in (68,192):
        tie((x,-151,243),(x,151,243),17,17)
        for side in (-1,1):
            tie((x,side*83,249),(x,side*28,391),12,12)
    # Two separate footed settles against the west wall. Leave a direct
    # approach through both arches to the eastern lancets and fireplace.
    for x,y,span in ((310,-263,186),(361,86,209)):
        for offset in (19, span-19):
            part.box(x+offset-4,x+offset+4,y-16,y+16,.3,42,'Oak')
            part.box(x+offset-7,x+offset+7,y-21,y+21,.1,5,'Oak')
        tie((x+7,y,20),(x+span-7,y,20),7,10)
        for dy in (-10,10):
            tie((x,y+dy,45),(x+span,y+dy,45),19.7,6)
    return part


def flags():
    part = Section('Broken flag pavement')
    for x0,x1,y0,y1 in ((220,796,-316,165),(-11,220,-144,144)):
        part.box(x0,x1,y0,y1,-87,-1.8)
        frame = lambda d,x,y:(x,y,-d)
        for low,high in divisions(y0,y1,50):
            for a,b in divisions(x0,x1,67):
                block(part,frame,a,b,low,high,10,'Fellstone',.28)
    # Full-width projecting threshold, with a shallow nosing.
    block(part,face_x(-30),-89,89,-19,.4,51,'Dressed',.32)
    return part


def export(parts=PARTS):
    SOURCE.mkdir(parents=True, exist_ok=True)
    for section in parts:
        bpy.ops.object.select_all(action='DESELECT')
        objs = [o for o in bpy.data.collections[section].all_objects if o.type == 'MESH']
        for obj in objs:
            obj.select_set(True)
        bpy.context.view_layer.objects.active = objs[0]
        name = 'SM_Chapel' + section + '.fbx'
        bpy.ops.export_scene.fbx(filepath=str(SOURCE/name), use_selection=True, bake_anim=False,
                                 axis_forward='-Y', axis_up='Z', mesh_smooth_type='FACE',
                                 object_types={'MESH'}, colors_type='LINEAR', path_mode='STRIP')
    bpy.ops.object.select_all(action='DESELECT')


def recut():
    if Path(bpy.data.filepath).resolve() != (SOURCE/'Chapel.blend').resolve():
        raise RuntimeError('Open the saved Moonfall chapel before recutting the masonry.')
    parts = ('Nave','Portal','Hearth')
    for name, section in zip(parts, (*hall(),chimney())):
        collection = bpy.data.collections[name]
        original = next(o for o in collection.objects if o.name == section.name)
        replacement = section.finish(collection)
        old = original.data
        original.data = replacement.data
        bpy.data.objects.remove(replacement,do_unlink=True)
        if not old.users:
            bpy.data.meshes.remove(old)
        original.data.name = section.name
    export(parts)
    bpy.context.preferences.filepaths.save_version = 0
    bpy.ops.wm.save_as_mainfile(filepath=str(SOURCE/'Chapel.blend'), compress=True)
    scene.render.filepath = str(SOURCE/'ChapelPreview.png')
    bpy.ops.render.render(write_still=True)


def present():
    data = bpy.data.cameras.new('Threshold')
    data.clip_start, data.clip_end, data.lens = 6, 15000, 79
    camera = bpy.data.objects.new('From the path',data)
    scene.collection.objects.link(camera)
    scene.camera = camera
    camera.location = (-1829,996,-24)
    camera.rotation_euler = (Vector((434,94,286))-camera.location).to_track_quat('-Z','Y').to_euler()
    scene.render.engine = 'BLENDER_WORKBENCH'
    scene.render.resolution_percentage = 100
    scene.render.resolution_x = 1200
    scene.render.resolution_y = 872

    def presentation(shading):
        shading.light = 'STUDIO'
        shading.color_type = 'MATERIAL'
        shading.show_cavity = True
        shading.cavity_type = 'BOTH'
        shading.curvature_ridge_factor = 1.4
        shading.curvature_valley_factor = 1.5
        shading.show_shadows = True
        shading.show_specular_highlight = False
    presentation(scene.display.shading)
    for area in bpy.context.screen.areas:
        if area.type == 'VIEW_3D':
            view = area.spaces.active
            view.clip_end, view.clip_start = 15000, 3
            view.overlay.show_overlays = False
            view.region_3d.view_location = (410,124,271)
            view.region_3d.view_distance = 1540
            view.region_3d.view_rotation = camera.rotation_euler.to_quaternion()
            view.region_3d.view_perspective = 'CAMERA'
            view.region_3d.view_camera_zoom = 15
            presentation(view.shading)


def author():
    if bpy.data.filepath:
        raise RuntimeError('Open a fresh scene to protect the edited source.')
    bpy.ops.object.select_all(action='SELECT')
    bpy.ops.object.delete()
    scene.unit_settings.system = 'METRIC'
    scene.unit_settings.scale_length = .01
    scene.name = 'Moonfall | West chapel'
    for name, section in zip(PARTS, (*hall(),roof(),chimney(),flags(),oak())):
        collection = bpy.data.collections.new(name)
        scene.collection.children.link(collection)
        section.finish(collection)
    export()
    present()
    bpy.context.preferences.filepaths.save_version = 0
    scene.render.filepath = str(SOURCE/'ChapelPreview.png')
    bpy.ops.wm.save_as_mainfile(filepath=str(SOURCE/'Chapel.blend'), compress=True)
    bpy.ops.render.render(write_still=True)


if __name__ == '__main__':
    if '--new' in sys.argv:
        author()
    elif '--stone' in sys.argv:
        recut()
    else:
        export()
