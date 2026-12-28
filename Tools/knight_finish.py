"""Fit the existing gauntlet to the Wight execution. Use author() in Blender
after exporting the monster, and import_glove() in Unreal's FBX import pass.
The paired first-person action is hidden in the monster file by default.
"""
from math import radians
from pathlib import Path
import re
import runpy

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / "ArtSource/Knight"
DIGITS = ["Index", "Middle", "Ring", "Little", "Thumb"]


def islands(mesh):
    edges = [[] for _ in mesh.vertices]
    for edge in mesh.edges:
        a, b = edge.vertices
        edges[a].append(b)
        edges[b].append(a)
    seen = set()
    result = []
    for seed in range(len(edges)):
        if seed in seen:
            continue
        stack, group = [seed], []
        while stack:
            i = stack.pop()
            if i not in seen:
                group.append(i)
                seen.add(i)
                stack.extend(edges[i])
        result.append(sorted(group))
    if len(result) != 69 or len(result[18]) != 154:
        raise ValueError("Check finger plates against the updated SM_Grip topology")
    return result


def bind(glove, rig):
    import bpy
    parts = islands(glove.data)
    bpy.context.view_layer.objects.active = rig
    bpy.ops.object.mode_set(mode='EDIT')
    bones = rig.data.edit_bones

    def hinge(name, pivot, parent=None):
        bone = bones.new(name)
        bone.head = pivot
        bone.tail = (pivot[0], pivot[1] + 1.5, pivot[2])
        bone.parent = parent
        glove.vertex_groups.new(name=name)
        return bone

    palm = hinge('Palm', (-8.4, -3.8, -.85))
    for part in parts[:18] + parts[64:]:
        glove.vertex_groups['Palm'].add(part, 1., 'REPLACE')
    for i, name in enumerate(DIGITS):
        if i == 4:
            pivots = [(-6,-1,2.5), (-3,2.7,3.7), (.5,3.7,2.4)]
            cuts = (24, 78, 120)
        else:
            z = [3.55, 1.15, -1.2, -3.46][i]
            length = [1., 1.02, .96, .83][i]
            pivots = [(-.4,-3.8,z), (3.1*length,-.1,z), (.8*length,2.35,z)]
            cuts = (8, 58, 100)
        parent = palm
        start = 18 + 9*i
        weights = [glove.vertex_groups['Palm']]
        for j, pivot in enumerate(pivots):
            parent = hinge(name + str(j+1), pivot, parent)
            group = glove.vertex_groups[parent.name]
            weights.append(group)
            first = start + 1 + 3*j
            for part in parts[first:min(first+3, start+(10 if i == 4 else 9))]:
                group.add(part, 1., 'REPLACE')
        # The leather core bends under the rigid overlapping plates.
        for index, vertex in enumerate(parts[start]):
            j = sum(index >= cut for cut in cuts)
            if j < 3 and index > cuts[j] - 14:
                t = 1 - (cuts[j] - index)/14
                weights[j+1].add([vertex], t, 'REPLACE')
                weights[j].add([vertex], 1-t, 'REPLACE')
            else:
                weights[j].add([vertex], 1., 'REPLACE')
    bpy.ops.object.mode_set(mode='OBJECT')
    glove.parent = rig
    glove.modifiers.new('Articulation', 'ARMATURE').object = rig


def preview(scene, rig, glove, blade, collection):
    import bpy
    from mathutils import Vector, Quaternion
    source = (ROOT / 'Source/Fellwater/FellFinish.inl').read_text(encoding='utf8')
    rows = [list(map(float, line.split(','))) for line in
            re.findall(r'^\s*\{([\d\s,.-]+)\},', source, re.MULTILINE)]
    poses = [row for row in rows if len(row) == 8]
    extensions = [row for row in rows if len(row) == 3]
    right = collection.objects.get('Sword hand')
    if not right:
        right = bpy.data.objects.new('Sword hand', glove.data)
        collection.objects.link(right)
    fps = scene.render.fps / scene.render.fps_base

    def rotate(axis, angle):
        return Quaternion(axis, radians(angle))

    def key(obj, p, q, frame):
        obj.rotation_mode = 'QUATERNION'
        if obj.rotation_quaternion.dot(q) < 0:
            q.negate()
        obj.location = p
        obj.rotation_quaternion = q
        for path in ('location', 'rotation_quaternion'):
            obj.keyframe_insert(data_path=path, frame=frame)

    up = (0,0,1)
    rig.scale = (1,-1,1)
    for t,x,y,z,elevation,yaw,edge,twist in poses:
        frame = t*fps/100
        p = Vector((y,x-105,z))
        q = rotate(up,90-yaw) @ rotate((0,1,0),90-elevation) @ rotate(up,-edge)
        key(blade, p + q @ Vector((0,0,14.1)), q.copy(), frame)
        key(right, p + q @ Vector((0,0,6.14)), q @ rotate(up,103), frame)
        if t <= 71 or t >= 419:
            key(rig, p + q @ Vector((0,0,-6.24)), q @ rotate(up,62), frame)
    # Study at 105 cm. In play we sample the cheek from the current pose.
    for t,x,y,z,yaw,pitch in [(95,29,-25,98,-21,4), (115,31,-27,100,-18,7),
                              (144,47,-21,123,-10,12), (158,50,-11,131,-3,8),
                              (169,54,-10,132,1,4), (187,59,-9,139,4,4),
                              (236,56,-7,137,2,4), (263,66,-12,143,-1,5),
                              (307,56,-8,136,2,5), (338,54,-9,131,1,6),
                              (354,65,-10,137,1,3), (364,68,-13,136,-4,2),
                              (382,42,-28,118,-20,-7),
                              (399,23,-6,107,0,-9)]:
        key(rig, Vector((y,x-105,z)), rotate(up,90-yaw) @ rotate((0,1,0),-pitch), t*fps/100)
    for i, digit in enumerate(DIGITS):
        for j, angle in enumerate(extensions[i]):
            bone = rig.pose.bones[digit + str(j+1)]
            bone.rotation_mode = 'XYZ'
            delay = [8, 4, 2, 0, 12][i] + 2*j
            hold = [.58, .52, .49, .46, .45][i] + .04*j
            for t,amount in [(72,0), (128,1), (156+delay,1), (176+delay,hold),
                             (199,hold+.03), (253,hold), (265,hold-.06), (335,hold),
                             (352+delay*.5,1), (385,.84), (418,0)]:
                bone.rotation_euler.z = -radians(angle * amount)
                bone.keyframe_insert(data_path='rotation_euler', index=2, frame=t*fps/100)
    for obj in (blade, right, rig):
        obj.animation_data.action.name = 'Execution - ' + obj.name


def author():
    import bpy
    scene = bpy.context.scene
    selected = list(bpy.context.selected_objects)
    active = bpy.context.view_layer.objects.active
    collection = bpy.data.collections.new('Execution - first person')
    scene.collection.children.link(collection)

    def part(name):
        bpy.ops.object.select_all(action='DESELECT')
        # Blender's FBX importer also sets the frame rate for static meshes.
        timing = scene.render.fps, scene.render.fps_base
        try:
            bpy.ops.import_scene.fbx(filepath=str(SOURCE / (name + '.fbx')),
                                     use_image_search=False, use_anim=False)
        finally:
            scene.render.fps, scene.render.fps_base = timing
        obj = next(o for o in bpy.context.selected_objects if o.type == 'MESH')
        for current in list(obj.users_collection):
            current.objects.unlink(obj)
        collection.objects.link(obj)
        obj.location, obj.rotation_euler, obj.scale = (0,0,0), (0,0,0), (1,1,1)
        return obj

    glove = part('SM_Grip')
    glove.name = 'SK_Reach'
    rig = bpy.data.objects.new('Fingers', bpy.data.armatures.new('Fingers'))
    collection.objects.link(rig)
    rig.select_set(True)
    bind(glove, rig)
    bpy.ops.object.select_all(action='DESELECT')
    for obj in (rig, glove):
        obj.select_set(True)
    bpy.ops.export_scene.fbx(filepath=str(SOURCE / 'SK_Reach.fbx'), use_selection=True,
                             axis_forward='-Y', axis_up='Z', bake_anim=False,
                             add_leaf_bones=False, mesh_smooth_type='FACE')
    preview(scene, rig, glove, part('SM_Longsword'), collection)
    bpy.ops.object.select_all(action='DESELECT')
    collection.hide_render = collection.hide_viewport = True
    for obj in selected:
        obj.select_set(True)
    bpy.context.view_layer.objects.active = active
    print('Execution authored, glove exported')


def import_glove():
    import unreal as u
    knight = runpy.run_path(str(ROOT / 'Tools/knight.py'))
    existing = knight['existing']
    if existing('SK_Reach'):
        return
    options = knight['fbx_options'](True)
    options.skeleton = None
    mesh = knight['import_file'](SOURCE / 'SK_Reach.fbx', u.SkeletalMesh, options)
    slots = [slot.copy() for slot in mesh.get_editor_property('materials')]
    for slot in slots:
        label = str(slot.material_slot_name).split('.')[0].split('_')[0]
        material = existing('M_' + label)
        if material is None:
            raise ValueError('Missing knight material for ' + label)
        usage = u.MaterialUsage.MATUSAGE_SKELETAL_MESH
        if not u.MaterialEditingLibrary.has_material_usage(material, usage):
            u.MaterialEditingLibrary.set_base_material_usage(material, usage, True)
            knight['save'](material)
        slot.set_editor_property('material_interface', material)
    mesh.set_editor_property('materials', slots)
    knight['save'](mesh.get_editor_property('skeleton'))
    knight['save'](mesh)
    u.log('Execution glove ready')
