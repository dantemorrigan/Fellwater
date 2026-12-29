"""Run Blender 5.3 on ArtSource/Hollow/Hollow.blend with --python Tools/hollow_palm.py.
Patch the right hand only in memory. Keep the original mesh for combat.
"""
import sys
from pathlib import Path
from math import pi, cos, sin, radians

import bpy
import bmesh
from mathutils import Matrix, Vector

ROOT = Path(__file__).resolve().parents[1]
FBX = ROOT / 'ArtSource/Hollow/Unreal/SK_HollowOffer.fbx'
SHOT = ROOT / 'Saved/Screenshots/PalmReview'
X = Vector((0, -1, -5)).normalized()
Y = Vector((1, 0, 0))
Z = Vector((0, 5, -1)).normalized()
WRIST = Vector((-48, -45, 35))
KNUCKLE = Vector((-48, -50, 10))
TIP = Vector((-48, -48, 3))


def local(co):
    p = co - WRIST
    return Vector((p.dot(X), p.dot(Y), p.dot(Z)))


def world(x, y, z):
    return WRIST + x * X + y * Y + z * Z


def trim(bm):
    # The thumb is already a separate branch at this section. Cut only
    # the distal mass continuous with the outer knuckle.
    region = set()
    for v in bm.verts:
        x, y, z = local(v.co)
        if 23 < x < 36 and abs(y) < 15 and abs(z) < 11:
            region.add(v)
    stack = [max(region, key=lambda v: local(v.co).x)]
    patch = set()
    while stack:
        v = stack.pop()
        if v in patch:
            continue
        patch.add(v)
        stack.extend(e.other_vert(v) for e in v.link_edges if e.other_vert(v) in region)
    assert 1300 < len(patch) < 1700, len(patch)
    faces = {f for v in patch for f in v.link_faces}
    edges = {e for f in faces for e in f.edges}
    verts = {v for f in faces for v in f.verts}
    cut = bmesh.ops.bisect_plane(bm, geom=list(verts|edges|faces), dist=.0001,
                                plane_co=world(23.55, 0, 0), plane_no=X, clear_outer=True)
    rim = [e for e in cut['geom_cut'] if isinstance(e, bmesh.types.BMEdge) and e.is_boundary]
    assert len(rim) > 12, len(rim)
    return rim


# Stations on the open middle finger: length, rise, half-width, pad depth,
# distal weight. Compress the two creases under the distal joint and seat
# the nail sheath behind the pointed, upward-hooked end.
SHAPE = [
    (21.7, -.52, 1.30, 1.23, 0), (23.5, -.47, 1.81, 2.03, 0),
    (24.9, -.36, 2.01, 2.69, 0), (25.8, -.31, 2.03, 2.65, 0),
    (26.9, -.44, 1.89, 2.35, 0), (28.1, -.49, 1.74, 2.05, 0),
    (29.5, -.38, 1.57, 1.79, 0), (30.3, -.23, 1.55, 1.65, .03),
    (30.9, -.08, 1.78, 1.74, .09), (31.5, .10, 1.86, 1.8, .18),
    (32.0, .27, 1.66, 1.6, .29), (32.7, .61, 1.49, 1.41, .44),
    (33.3, 1.06, 1.44, 1.34, .6), (33.9, 1.58, 1.34, 1.27, .74),
    (34.6, 2.27, 1.32, 1.17, .89), (35.0, 2.82, 1.39, 1.21, .97),
    (35.3, 3.28, 1.34, 1.11, 1), (35.55, 3.69, 1.22, 1.04, 1),
    (35.8, 4.10, 1.04, .91, 1), (36.2, 4.67, 1.06, .85, 1),
    (36.77, 5.73, .94, .79, 1), (37.21, 7.0, .78, .68, 1),
    (37.42, 8.23, .60, .55, 1), (37.39, 9.44, .43, .40, 1),
    (37.20, 10.72, .24, .26, 1), (36.89, 11.60, .12, .14, 1),
    (36.58, 12.33, .027, .034, 1)
]
# Base and tip spread, reach, vertical curl, thickness.
DIGITS = [(-6.02, -10.9, .84, .88, .90), (-2.16, -4.05, 1., .95, 1.),
          (1.91, 3.16, 1.06, 1., 1.), (5.84, 8.98, .98, .71, .94)]


def hinge(pivot, angle):
    q = Matrix.Rotation(radians(-angle), 4, Y)
    return Matrix.Translation(pivot) @ q @ Matrix.Translation(-pivot)


def repair(obj):
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    groups = bm.verts.layers.deform.active
    uv = bm.loops.layers.uv.active
    ids = [obj.vertex_groups[g].index for g in ('HandR','KnuckleR','TipsR')]
    knuckle = hinge(KNUCKLE, 8)
    distal = knuckle @ hinge(TIP, 80)
    def vertex(co, k, t):
        # Invert the blended skin matrix: control stations above are in the
        # actual offered pose; FBX vertices must be in the resting fist.
        weights = (1-k-t, k, t)
        matrix = Matrix.Identity(4)*weights[0] + knuckle*k + distal*t
        v = bm.verts.new(matrix.inverted() @ co)
        for index, weight in zip(ids, weights):
            if weight > .0001:
                v[groups][index] = weight
        return v

    def surface(verts, tex):
        f = bm.faces.new(verts)
        f.smooth = True
        for l, (u,v) in zip(f.loops,tex):
            l[uv].uv = (u, 1-v)
        return f

    rim = trim(bm)
    middle = vertex(world(26.3, 0, -.4), .61, 0)
    lip = {}
    for e in rim:
        for v in e.verts:
            if v not in lip:
                _, y, z = local(v.co)
                lip[v] = vertex(world(25.15,.96*y,.79*z-.18), .51, 0)
    for e in rim:
        loop = e.link_loops[0]
        a, b = loop.link_loop_next.vert, loop.vert
        for corners in ((a,b,lip[b],lip[a]),(lip[a],lip[b],middle)):
            surface(corners,[(.947+local(v.co).y*.0012,.655+local(v.co).z*.005) for v in corners])

    for digit, (base, end, length, curl, width) in enumerate(DIGITS):
        centers = []
        for x,z,*_ in SHAPE:
            along = max(0, (x-26)/11.4)
            spread = min(1, max(0,(x-24)/12))
            spread = spread*spread*(3-2*spread)
            centers.append(world(x+(length-1)*along*7,base+(end-base)*spread,z*curl))
        rings = []
        count = 16
        for row, (_,_,rw,rh,t) in enumerate(SHAPE):
            tangent = (centers[min(row+1,len(centers)-1)]-centers[max(0,row-1)]).normalized()
            normal = Y.cross(tangent).normalized()
            lateral = tangent.cross(normal).normalized()
            k = (1-t)*min(1, .16+row*.18)
            ring = []
            for j in range(count):
                a = j*pi*2/count
                # Flatten the ventral pad and retain a narrow dorsal ridge on the horn.
                heel = sin(a)
                if row > 17:
                    heel *= 1.18 if heel < 0 else .9
                elif heel > 0:
                    heel *= 1.-.12*heel*heel
                p = centers[row]+width*(lateral*rw*cos(a)+normal*rh*heel)
                ring.append(vertex(p,k,t))
            rings.append(ring)
        for i in range(len(rings)-1):
            # Reuse contiguous patches on the exported skin atlas.
            def tex(row,col):
                if i >= 18:
                    return (.745+.0108*col/count, .128+.134*(row-18)/8)
                return (.937+.021*col/count, .626+.066*row/18)
            for j in range(count):
                corners = [(i,j),(i,j+1),(i+1,j+1),(i+1,j)]
                surface([rings[r][c%count] for r,c in corners],[tex(r,c) for r,c in corners])
        for ring in (rings[0],rings[-1]):
            surface(ring,[(.749+.001*cos(i*pi/8),.20+.001*sin(i*pi/8)) for i in range(count)])
    bmesh.ops.recalc_face_normals(bm, faces=list(bm.faces))
    bm.to_mesh(obj.data)
    bm.free()
    obj.data.update()


def preview(scene,rig,body):
    rig.data.pose_position='POSE'
    for b in rig.pose.bones:
        b.matrix_basis = Matrix.Identity(4)
    for name,axis,deg in [('KnuckleR',Y,8),('TipsR',Y,80),('ThumbR',X,-13)]:
        b = rig.pose.bones[name]
        v = b.bone.matrix_local.to_3x3().inverted() @ axis
        b.matrix_basis = Matrix.Rotation(radians(-deg),4,v)
    bpy.context.view_layer.update()
    graph = bpy.context.evaluated_depsgraph_get()
    extracted = bpy.data.meshes.new_from_object(body.evaluated_get(graph))
    bm = bmesh.new()
    bm.from_mesh(extracted)
    def inside(v):
        x,y,z = local(v.co)
        return -14 < x < 46 and abs(y)<17 and abs(z)<19
    bmesh.ops.delete(bm,geom=[v for v in bm.verts if not inside(v)],context='VERTS')
    bm.to_mesh(extracted)
    bm.free()
    target = bpy.data.scenes.new('Hollow claw inspection')
    obj=bpy.data.objects.new('Offering',extracted)
    target.collection.objects.link(obj)
    cam=bpy.data.objects.new('Palm view',bpy.data.cameras.new('Palm view'))
    target.collection.objects.link(cam)
    target.camera=cam
    cam.data.lens=50
    target.render.engine='BLENDER_WORKBENCH'
    target.render.resolution_x,target.render.resolution_y=1100,740
    target.render.resolution_percentage=100
    target.display.shading.light='STUDIO'
    target.display.shading.color_type='SINGLE'
    target.display.shading.single_color=(.45,.39,.32)
    target.display.shading.show_cavity=True
    target.display.shading.cavity_type='BOTH'
    target.display.shading.show_specular_highlight=True
    SHOT.mkdir(parents=True,exist_ok=True)
    for label,pt in [('Claws', (73,56,50)), ('ClawsTop',(44,10,84))]:
        cam.location=world(*pt)
        back=(cam.location-world(22,0,3)).normalized()
        right=Z.cross(back).normalized()
        cam.rotation_euler=Matrix((right,back.cross(right),back)).transposed().to_euler()
        target.render.filepath=str(SHOT/(label+'.png'))
        bpy.ops.render.render(scene=target.name,write_still=True)
    print('Preview saved', flush=True)


def build():
    scene=bpy.data.scenes['00  All motions']
    bpy.context.window.scene=scene
    rig=scene.objects['Hollow']
    body=scene.objects['Hide']
    face=scene.objects['Visage']
    rig.animation_data_clear()
    rig.data.pose_position='REST'
    assert len(rig.data.bones)==28
    repair(body)
    preview(scene,rig,body)
    rig.data.pose_position='REST'
    turn=Matrix.Rotation(pi/2,4,'Z')
    rig.data.transform(turn)
    for part in (body,face):
        part.data.transform(turn)
    rig.name='Armature'
    subsurf=next(m for m in face.modifiers if m.type=='SUBSURF')
    subsurf.levels=subsurf.render_levels=1
    bpy.ops.object.select_all(action='DESELECT')
    for obj in (rig,body,face):
        obj.hide_set(False)
        obj.select_set(True)
    bpy.context.view_layer.objects.active=rig
    result=bpy.ops.export_scene.fbx(filepath=str(FBX),use_selection=True,
        object_types={'ARMATURE','MESH'},axis_forward='-Y',axis_up='Z',
        use_space_transform=False,apply_unit_scale=True,add_leaf_bones=False,
        use_armature_deform_only=False,use_mesh_modifiers=True,mesh_smooth_type='FACE',
        path_mode='STRIP',bake_anim=False)
    assert 'FINISHED' in result
    print('SK_HollowOffer complete', FBX.stat().st_size,flush=True)
    if '--close-after-export' in sys.argv:
        def close():
            bpy.ops.wm.quit_blender()
        bpy.app.timers.register(close, first_interval=1.)


if __name__=='__main__':
    if bpy.data.is_dirty:
        raise RuntimeError('Open the unmodified Hollow.blend in a dedicated Blender window first')
    bpy.app.timers.register(build, first_interval=1.)
