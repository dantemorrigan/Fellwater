"""Articulate the existing Watcher sculpture and bake its 24 s gesture."""
from math import radians, sin, sqrt, tau

import bpy
from mathutils import Quaternion, Vector

from stillreach_figure import (DIGITS, FAR_ARM, FAR_LEG, FILAMENTS,
                              NEAR_ARM, NEAR_LEG, TRUNK, sections)
from stillreach_survey import SCALE, WATCHER, ramp


FPS = 24
FRAMES = range(1, 24*FPS + 2)
FINGERS = ('Thumb', 'Index', 'Middle', 'Outer')


def landmark(u, v, depth):
    """The sculpt's image-space landmarks in Blender centimetres."""
    x, y, z = WATCHER
    k = SCALE/6.61
    return 100*Vector((x + k*depth, -y - k*(u-278), z + k*(730-v)))


# Positive Blender Y is the viewer's left. Each entry gives the shoulder
# socket, elbow, wrist crease and knuckles, before the first keyed pose.
ARMS = {
    'R': (1, landmark(213,199,-9), landmark(176,340,-3),
          landmark(161,501,-16), landmark(155,578,-18)),
    'L': (-1, landmark(341,213,8), landmark(348,353,14),
          landmark(359,522,3), landmark(365,590,-1)),
}
WAIST = landmark(279,313,2)
NECK = landmark(291,155,-2)


def skeleton(obj):
    rig = bpy.data.objects.new('Armature', bpy.data.armatures.new('Watcher'))
    obj.users_collection[0].objects.link(rig)
    bpy.ops.object.select_all(action='DESELECT')
    rig.select_set(True)
    bpy.context.view_layer.objects.active = rig
    bpy.ops.object.mode_set(mode='EDIT')
    bones = rig.data.edit_bones

    def bone(name, head, tail, parent=None):
        b = bones.new(name)
        b.head, b.tail = head, tail
        if parent:
            b.parent = bones[parent]
        return name

    root = bone('root', (0,0,0), (0,0,1000))
    spine = bone('Chest', WAIST, NECK, root)
    bone('Head', NECK, landmark(303,75,-6), spine)
    for n, (suffix, (_, shoulder, elbow, wrist, knuckles)) in enumerate(ARMS.items()):
        upper = bone('UpperArm_'+suffix, shoulder, elbow, spine)
        fore = bone('Forearm_'+suffix, elbow, wrist, upper)
        palm = bone('Palm_'+suffix, wrist, knuckles, fore)
        for i, finger in enumerate(FINGERS):
            path = DIGITS[n*4+i]
            joints = [landmark(*path[j][:3]) for j in (1,3,-2,-1)]
            parent = palm
            for j in range(3):
                parent = bone(f'{finger}{j+1}_{suffix}', joints[j], joints[j+1], parent)
    bpy.ops.object.mode_set(mode='OBJECT')
    rig.data.display_type = 'STICK'
    rig.show_in_front = False
    return rig


def skin(obj, rig):
    # The shoulders overlap the torso, and consecutive fingers touch at
    # rest. Bind by sculpt rings rather than nearest-bone distances.
    groups = {b.name:obj.vertex_groups.new(name=b.name) for b in rig.data.bones}
    cursor = 0

    def ring(count, names, cuts, v):
        nonlocal cursor
        indices = list(range(cursor,cursor+count))
        cursor += count
        for j, (center, width) in enumerate(cuts):
            if v >= center+width:
                continue
            w = ramp(center-width,center+width,v)
            if w < 1:
                groups[names[j]].add(indices,1-w,'REPLACE')
            if w > 0:
                groups[names[j+1]].add(indices,w,'REPLACE')
            return
        groups[names[-1]].add(indices,1.,'REPLACE')

    for v,*_ in sections(TRUNK,4):
        ring(72,('Head','Chest','root'),((151,14),(310,43)),v)
    for suffix, profile, shoulder, elbow, wrist in (
            ('R',NEAR_ARM,199,340,501),('L',FAR_ARM,213,353,522)):
        names = ('Chest','UpperArm_'+suffix,'Forearm_'+suffix,'Palm_'+suffix)
        for v,*_ in sections(profile,4):
            ring(36,names,((shoulder,23),(elbow,21),(wrist,16)),v)
    for profile in (NEAR_LEG,FAR_LEG):
        ring(40*(4*(len(profile)-1)+1),('root',),(),0)
    for n, path in enumerate(DIGITS):
        suffix = 'R' if n<4 else 'L'
        names = ['Palm_'+suffix] + [f'{FINGERS[n%4]}{j}_{suffix}' for j in range(1,4)]
        for i in range(5*(len(path)-1)+1):
            ring(14,names,((1,.72),(3,.45),(len(path)-2,.45)),i/5)
    for path in FILAMENTS:
        ring(8*(5*(len(path)-1)+1),('Chest',),(),0)
    if cursor != len(obj.data.vertices):
        raise ValueError('Watcher ring count has changed. Check the sculpt before binding.')
    obj.parent = rig
    obj.modifiers.new('Watcher skin','ARMATURE').object = rig


def turn(axis, degrees):
    return Quaternion(axis, radians(degrees))


X, Y, Z = (1,0,0), (0,1,0), (0,0,1)


def cradle(side, arm, chest, breath):
    """Two-link reach with a dropped, outboard elbow and an inward palm."""
    _, shoulder, elbow, wrist, _ = arm
    start = WAIST + chest @ (shoulder-WAIST)
    target = 100*Vector((2286+1.6*breath,side*(84+1.8*breath),907+2.1*breath))
    line = target-start
    length = line.length
    line.normalize()
    upper, lower = elbow-shoulder, wrist-elbow
    along = (upper.length_squared-lower.length_squared+length**2)/(2*length)
    out = sqrt(max(0.,upper.length_squared-along**2))
    pole = Vector((0,side*.55,-1))
    bend = (pole-line*pole.dot(line)).normalized()
    hinge = start + along*line + out*bend
    lift = upper.rotation_difference(hinge-start)
    reach = lower.rotation_difference(target-hinge)
    palm = turn(Z,side*(16+breath)) @ turn(Y,135+1.4*breath)
    return lift, reach, palm


# Splay in depth, then curl over the upper edge of the dark centre. The
# thumb stays low and opposing, so its tip stays clear of the index.
SPREAD = ((14,19,29), (24,42,53), (12,26,36), (-4,8,15))
CURL = ((-11,-8,5), (13,26,32), (8,14,24), (1,7,13))


def pose(t):
    cycle = tau*t/24
    bow = ramp(4.65,10.3,t) * (1-ramp(16,21.3,t))
    chest = turn(Z,1.3*sin(2*cycle)) @ turn(Y,.82*sin(3*cycle)-3.45*bow)
    head = turn(X,2.6*sin(2*cycle+.42)-5*bow) @ turn(Y,2*sin(3*cycle-.6)-16*bow)
    rotations = {'root':Quaternion(), 'Chest':chest, 'Head':chest @ head}
    for suffix, arm in ARMS.items():
        side = arm[0]
        beat = t - (.14 if side < 0 else 0.)
        phase = 3*cycle + side*.78
        hover = sin(phase)
        lift, reach, palm = cradle(side,arm,chest,hover)
        # Lead with the elbows. On release, turn the palms out before
        # lowering the forearms, leaving the fingers trailing behind.
        lift_w = ramp(5.0,9.55,beat) * (1-ramp(16.7,22.52,beat))
        reach_w = ramp(5.32,9.82,beat) * (1-ramp(17.2,22.95,beat))
        hand_w = ramp(5.77,9.84,beat) * (1-ramp(16.94,22.90,beat))
        scoop = ramp(5.1,7.74,beat) * (1-ramp(7.74,9.78,beat))
        release = ramp(16.,18.84,beat) * (1-ramp(18.84,22.97,beat))
        open_arm = turn(X,side*(11*scoop+18*release))
        open_hand = turn(Z,-side*(12*scoop+29*release))
        rest_upper = chest @ turn(X,side*1.34*hover) @ turn(Y,1.6*sin(2*cycle+.9))
        rest_fore = rest_upper @ turn(Y,2.3*sin(phase-.56))
        rest_palm = rest_fore @ turn(X,2.8*sin(phase-.92)) @ turn(Y,3.1*sin(4*cycle))
        rotations['UpperArm_'+suffix] = open_arm @ rest_upper.slerp(lift,lift_w)
        rotations['Forearm_'+suffix] = open_hand @ rest_fore.slerp(reach,reach_w)
        hand = open_hand @ rest_palm.slerp(palm,hand_w)
        rotations['Palm_'+suffix] = hand
        for i, finger in enumerate(FINGERS):
            close = ramp(6.35+.18*i,9.84,beat) * (1-ramp(16+.16*i,19.5,beat))
            for j in range(3):
                ripple = sin(4*cycle + i*.52 - j*.47 + side*.28)
                arc = SPREAD[i][j]*close + (j+1)*1.6*ripple - (i-1)*3*release
                flex = CURL[i][j]*close + (j+1)*1.2*hover - (j+1)*2.6*release
                rotations[f'{finger}{j+1}_{suffix}'] = turn(X,side*flex) @ turn(Y,arc) @ hand
    return rotations


def bake(rig):
    action = bpy.data.actions.new('Watcher | Convergence')
    slot = action.slots.new(rig.id_type,rig.name)
    strip = action.layers.new('Gesture').strips.new(type='KEYFRAME')
    curves = strip.channelbag(slot,ensure=True).fcurves
    poses = [pose((frame-1)/FPS) for frame in FRAMES]
    for bone in rig.data.bones:
        rig.pose.bones[bone.name].rotation_mode = 'QUATERNION'
        bind = bone.matrix_local.to_quaternion()
        keys = []
        for angles in poses:
            # Convert the absolute deformation to the local pose basis.
            delta = angles[bone.name]
            if bone.parent:
                delta = angles[bone.parent.name].inverted() @ delta
            q = (bind.inverted() @ delta @ bind).normalized()
            if keys and keys[-1].dot(q) < 0:
                q.negate()
            keys.append(q)
        path = f'pose.bones["{bone.name}"].rotation_quaternion'
        for index, values in enumerate(zip(*keys)):
            curve = curves.new(data_path=path,index=index,group_name=bone.name)
            pts = curve.keyframe_points
            pts.add(len(FRAMES))
            pts.foreach_set('co',[v for pair in zip(FRAMES,values) for v in pair])
            for key in pts:
                key.interpolation = 'LINEAR'
            curve.update()
    rig.animation_data_create()
    rig.animation_data.action = action
    rig.animation_data.action_slot = slot
    scene = bpy.context.scene
    scene.render.fps,scene.render.fps_base = FPS,1.
    scene.frame_start,scene.frame_end = FRAMES[0], FRAMES[-1]
    scene.frame_set(1)


def rig_watcher(obj):
    """Bind without remeshing or changing UVMap and the Drift color layer."""
    if obj.parent or obj.vertex_groups or bpy.data.objects.get('Armature'):
        raise ValueError('Start from the unbound Watcher sculpture')
    if bpy.context.mode != 'OBJECT':
        bpy.ops.object.mode_set(mode='OBJECT')
    rig = skeleton(obj)
    skin(obj,rig)
    bake(rig)
    return rig
