"""Fellwater creature rig and Blender Action workshop.

Use centimetres (scene scale 0.01), X across the illustration and -Y forward.
After editing Actions in Blender call export_motion(rig, project_root).
Only the bind mesh and skeleton need to go through FBX.
"""
from math import atan2, cos, degrees, radians, sin, sqrt, tau
from pathlib import Path
import struct

import bpy
from mathutils import Euler, Quaternion, Vector


# Bind landmarks, including the cut plane shared by the two right knee caps.
JOINTS = {
    'Pelvis': (None, (-5, 0, 138)),
    'Waist': ('Pelvis', (-1, 0, 152)),
    'Chest': ('Waist', (0, 0, 165)),
    'Neck1': ('Chest', (-4, 0, 191)),
    'Neck2': ('Neck1', (-5, -3, 203)),
    'Neck3': ('Neck2', (13, -3, 212)),
    'Neck4': ('Neck3', (18, -4, 219)),
    'Head': ('Neck4', (10, -8, 231)),
    'EyeL': ('Head', (13, -19, 235)),
    'EyeR': ('Head', (3, -19, 235)),
    'Jaw': ('Head', (9, -10, 231)),
    'ArmL': ('Chest', (10, 0, 185)),
    'ElbowL': ('ArmL', (21, -2, 158)),
    'WristL': ('ElbowL', (35, -11, 131)),
    'HandL': ('WristL', (40, -16, 112)),
    'Blade': ('HandL', (40, -16, 102)),
    'ArmR': ('Chest', (-20, 0, 183)),
    'ElbowR': ('ArmR', (-31, -3, 158)),
    'WristR': ('ElbowR', (-41, -7, 127)),
    'HandR': ('WristR', (-42, -9, 97)),
    'ThighL': ('Pelvis', (7, 0, 138)),
    'ShinL': ('ThighL', (17, -8, 77)),
    'FootL': ('ShinL', (15, 7, 16)),
    'ThighR': ('Pelvis', (-16, 0, 138)),
    'Stump': ('ThighR', (-13, -13, 67)),
    'ShinR': ('ThighR', (-13, -13, 67)),
    'FootR': ('ShinR', (-11, -6, 10)),
    'TatterL': ('Pelvis', (7, 0, 136)),
    'TatterMid': ('Pelvis', (-4, -11, 135)),
    'TatterR': ('Pelvis', (-16, 0, 136)),
    'Claw1': ('HandR', (-45, -11, 87)),
    'Claw2': ('HandR', (-43.4, -11, 87)),
    'Claw3': ('HandR', (-41.6, -11, 87)),
    'Claw4': ('HandR', (-39.8, -11, 87)),
    'ThumbR': ('HandR', (-39, -10, 89)),
    'TearR': ('Head', (3, -20, 233.9)),
    'TearL': ('Head', (13, -20, 233.9)),
}
REST = {name: Vector(xyz) for name, (_, xyz) in JOINTS.items()}
TIP = Vector((-99, -3, -73))
FPS = 60
# Clip order is shared with EWightMove.
DURATION = dict(Idle=4., Walk=1.6, Run=.8, Alert=1.4, Block=1., Slash=1.3,
                Chop=1.7, Stab=1.05, Flinch=.55, Stagger=2.8, Death=2., Finish=4.5,
                StrafeLeft=1., StrafeRight=1., Feint=1.85, DoubleCut=2.1)
SIDE_STEPS = ('StrafeLeft', 'StrafeRight')
LOOPS = ('Idle', 'Walk', 'Run', 'Block', *SIDE_STEPS)


def make_rig():
    scene = bpy.context.scene
    scene.unit_settings.system = 'METRIC'
    scene.unit_settings.scale_length = .01
    scene.render.fps = FPS
    scene.render.fps_base = 1.
    data = bpy.data.armatures.new('Wight')
    rig = bpy.data.objects.new('Armature', data)
    bpy.context.collection.objects.link(rig)
    bpy.context.view_layer.objects.active = rig
    rig.select_set(True)
    data.display_type = 'STICK'
    # Non-axial ends keep the wrist and expression controls individually selectable.
    ends = {'EyeL': (13, -22, 235), 'EyeR': (3, -22, 235), 'Jaw': (9, -18, 226),
            'Head': (10, -8, 242), 'HandR': (-43, -10, 79), 'Blade': (10, -16, 80),
            'FootL': (15, -5, 9), 'FootR': (-11, -18, 3), 'Stump': (-18, -13, 67),
            'TatterL': (13, 0, 106), 'TatterMid': (-4, -15, 102), 'TatterR': (-21, 0, 105),
            'Claw1': (-49, -14, 79), 'Claw2': (-45, -14, 75), 'Claw3': (-41, -14, 73),
            'Claw4': (-37, -14, 74), 'ThumbR': (-37, -15, 82),
            'TearR': (3, -20, 231.9), 'TearL': (13, -20, 231.9)}
    bpy.ops.object.mode_set(mode='EDIT')
    try:
        for name, (parent, xyz) in JOINTS.items():
            bone = data.edit_bones.new(name)
            bone.head = xyz
            if name in ends:
                bone.tail = ends[name]
            else:
                bone.tail = next(p for prev, p in JOINTS.values() if prev == name)
            if parent:
                bone.parent = data.edit_bones[parent]
    finally:
        bpy.ops.object.mode_set(mode='OBJECT')
    return rig


# Shot sheets are in seconds. Each channel carries its own anticipation, impact
# and settle beats, so the head, weapon and weight shifts need not start together.
def curve(t, keys):
    if t <= keys[0][0]:
        return keys[0][1:]
    if t >= keys[-1][0]:
        return keys[-1][1:]
    k = next(i for i in range(1, len(keys)) if t <= keys[i][0])
    a, b = keys[k-1:k+1]
    span = b[0] - a[0]
    u = (t - a[0]) / span

    def slope(index, axis):
        if index == 0 or index == len(keys)-1:
            return 0
        left, mid, right = keys[index-1:index+2]
        m = (mid[axis] - left[axis]) / (mid[0] - left[0])
        n = (right[axis] - mid[axis]) / (right[0] - mid[0])
        return 2*m*n/(m+n) if m*n > 0 else 0

    return tuple(a[i] + (b[i] - a[i])*u*u*(3-2*u)
                 + span*u*(1-u)*((1-u)*slope(k-1, i) - u*slope(k, i))
                 for i in range(1, len(a)))


def xyz(side, forward, up):
    return Vector((side, -forward, up))


def turn(pitch=0, lean=0, yaw=0):
    return Euler(tuple(map(radians, (pitch, lean, yaw)))).to_quaternion()


def hinge(root, target, a, b, pole):
    ray = target - root
    axis = ray.normalized()
    length = min(max(ray.length, abs(a-b)+.1), a+b-.15)
    along = (a*a - b*b + length*length) / (2*length)
    normal = (pole - axis * axis.dot(pole)).normalized()
    elbow = root + axis * along + normal * sqrt(max(0, a*a-along*along))
    return elbow, root + axis * length


def segment_distance(a, b, c, d):
    """Distance between the closest points on two finite centrelines."""
    u, v, offset = b-a, d-c, a-c
    aa, ab, bb = u.dot(u), u.dot(v), v.dot(v)
    ac, bc = u.dot(offset), v.dot(offset)
    s = max(0., min(1., (ab*bc-bb*ac)/max(1e-6, aa*bb-ab*ab)))
    t = max(0., min(1., (ab*s+bc)/bb))
    s = max(0., min(1., (ab*t-ac)/aa))
    return (offset+s*u-t*v).length


def clearance(pos, rotation):
    # Use both sides of the split knee so the detached calf never creates an
    # imaginary collision capsule running across the meadow to the old joint.
    grip, edge = pos['Blade'], rotation @ TIP
    guard, tip = grip + .12*edge, grip + edge
    legs = [('ThighL','ShinL',9.), ('ShinL','FootL',8.5),
            ('ThighR','Stump',9.), ('ShinR','FootR',8.5)]
    return min((segment_distance(guard,tip,pos[a],pos[b])-radius-3., a) for a,b,radius in legs)


def clearance_arc(sword, weight):
    x, forward, height, yaw, pitch, edge = sword
    return (x+12*weight, forward+18*weight, height+8*weight,
            yaw*(1-.49*weight), pitch+4*weight, edge)


class Frame:
    def __init__(self):
        self.pos, self.rot = {}, {}

    def socket(self, name):
        parent = JOINTS[name][0]
        return self.pos[parent] + self.rot[parent] @ (REST[name]-REST[parent])

    def pose(self, name, rotation, at=None):
        self.pos[name] = self.socket(name) if at is None else at
        self.rot[name] = rotation

    def point(self, bone, end, target):
        self.pose(bone, (REST[end]-REST[bone]).rotation_difference(target-self.socket(bone)))

    def body(self, hips, shoulders, neck, face):
        self.pose('Pelvis', turn(*hips[3:]), xyz(*hips[:3]))
        chest = turn(*shoulders)
        self.pose('Waist', self.rot['Pelvis'].slerp(chest, .64))
        self.pose('Chest', chest)
        # Preserve the S in the silhouette. The upper curve lags the lower
        # bend, then locks onto the eye-line independently of the shoulders.
        base, tip = turn(*neck), turn(*face[:3])
        for i, q in enumerate((chest.slerp(base, .68), base,
                               base.slerp(tip, .3), base.slerp(tip, .72))):
            self.pose(f'Neck{i+1}', q)
        self.face(face)

    def face(self, values):
        head = turn(*values[:3])
        self.pose('Head', head)
        self.pose('Jaw', head @ turn(values[3]))
        self.pose('EyeL', head @ turn(-values[4]))
        self.pose('EyeR', head @ turn(-values[4] * .96))

    def leg(self, side, foot, pole):
        thigh, shin, shoe = 'Thigh'+side, 'Shin'+side, 'Foot'+side
        a, b = (REST[shin]-REST[thigh]).length, (REST[shoe]-REST[shin]).length
        knee, ankle = hinge(self.socket(thigh), xyz(*foot[:3]), a, b, pole)
        self.point(thigh, shin, knee)
        self.point(shin, shoe, ankle)
        self.pose(shoe, turn(*foot[3:]))
        if side == 'R':
            self.pose('Stump', self.rot[thigh])

    def hands(self, sword, empty):
        # Blade orientation is keyed by azimuth and elevation in the shot.
        # Solve backwards from the grip so the fingers stay closed on it.
        yaw, lift, edge = sword[3:]
        blade = turn(0, lift+36.4, yaw+90)
        blade = Quaternion(blade @ (-TIP.normalized()), radians(edge)) @ blade
        goal = xyz(*sword[:3]) + blade @ (REST['HandL']-REST['Blade'])
        for side, target, pole in [('L', goal, xyz(.9,-.86,-.64)),
                                   ('R', xyz(*empty[:3]), xyz(-.94,-.56,-.45))]:
            upper, elbow, wrist, hand = [prefix+side for prefix in ('Arm','Elbow','Wrist','Hand')]
            a = (REST[elbow]-REST[upper]).length
            b = (REST[hand]-REST[elbow]).length
            joint, end = hinge(self.socket(upper), target, a, b, pole)
            self.point(upper, elbow, joint)
            self.point(elbow, hand, end)
            self.pose(wrist, self.rot[elbow])
        self.pose('HandR', turn(*empty[3:]))
        self.pose('HandL', blade)
        self.pose('Blade', blade)

    def droplets(self, name, t):
        head = self.rot['Head']
        gravity = head.inverted() @ Vector((0,0,-1))
        for side, delay, sign in [('R', 0., -1), ('L', .095, 1)]:
            joint = 'Tear'+side
            time = t-delay if name == 'Finish' else 0.
            front, down, swing = curve(time, [
                (0,-3,0,0), (1.53,-3,0,0), (1.73,.36,.13,2), (1.96,.39,.43,-3),
                (2.19,.4,.64,4), (2.43,.42,.85,0), (2.56,.48,.96,-6),
                (2.64,.53,1.05,9), (2.74,.49,1.18,-4), (2.92,.47,1.4,1),
                (3.35,.44,1.65,0), (3.75,.4,1.8,4), (4.24,.3,2.,-6), (4.5,.2,2.,0)])
            # Keep the root against the mask. The lower end hangs along the
            # projection of gravity onto the face as the head tilts.
            tilt = degrees(atan2(-gravity.x, max(.38, -gravity.z)))
            offset = xyz(.12*sign*down, front, -down)
            self.pose(joint, head @ turn(-4, tilt+swing*sign), self.socket(joint) + head @ offset)

    def details(self, name, t):
        self.droplets(name, t)
        phase = tau*t/DURATION[name]
        loop = name in LOOPS
        weight = 1. if loop else sin(.5*phase)**2
        motion = 2 if name == 'Run' else 1 if name == 'Walk' or name in SIDE_STEPS else .36
        if name in ('Death', 'Finish'):
            weight *= max(0, min(1, (DURATION[name]-t-.14)*2))

        # The side strips ride the thighs. The centre panel catches on the
        # leading leg, then swings back on a different beat from the belt.
        skirt = []
        for side, sign in [('L', 1), ('R', -1)]:
            knee = 'Stump' if side == 'R' else 'ShinL'
            axis = self.pos[knee]-self.pos['Thigh'+side]
            slope = degrees(atan2(axis.y, -axis.z))
            cloth = min(17., max(-98., slope))
            skirt.append(cloth)
            ripple = sin(2*phase-.63) + sign*.53*sin(phase-.88)
            yaw = self.rot['Pelvis'].to_euler().z
            self.pose('Tatter'+side, turn(cloth+weight*motion*4*ripple,
                                         sign*(-3+weight*3*sin(phase-.27)), degrees(yaw)*.76))
        self.pose('TatterMid', turn(min(skirt)-4+weight*motion*4*sin(2*phase-1.1),
                                    weight*motion*3*sin(phase-.9), degrees(yaw)*.4))

        # Roll the forearms about the axis of the last segment. This changes
        # the sleeve silhouette while preserving the sword grip exactly.
        for side, sign in [('L', 1), ('R', -1)]:
            wrist, hand = 'Wrist'+side, 'Hand'+side
            axis = (self.pos[hand]-self.pos[wrist]).normalized()
            roll = weight * (9*sin(phase-.7*sign)+3*sin(3*phase-1.1))
            self.rot[wrist] = Quaternion(axis, radians(roll)) @ self.rot[wrist]

        for i, joint in enumerate(('Claw1','Claw2','Claw3','Claw4','ThumbR')):
            lag = .034*(4-i)
            if name == 'Finish':
                curl = curve(t-lag, [(0,8),(.43,9),(.73,42),(1.21,-11),(1.59,6),
                                     (1.89,46),(2.11,9),(2.46,34),(2.58,57),(2.85,11),
                                     (3.14,24),(3.53,6),(4.23,14),(4.35,7)])[0]
            elif name in ('Alert','Flinch','Stagger','Death'):
                curl = curve((t-lag)/DURATION[name], [(0,8),(.26,41),(.43,-9),
                                                        (.64,26),(.83,12),(1,8)])[0]
            else:
                curl = 8+weight*(6+motion*5)*sin(phase-i*.52)
            q = turn(-curl*(.71+i*.091), (i-1.5)*curl*.2) if i < 4 else turn(-.47*curl,.79*curl)
            self.pose(joint, self.rot['HandR'] @ q)


# Pelvis (side, advance, height, pitch, cant, heading), ribcage, neck,
# face (pitch, cant, heading, jaw opening, upward gaze), sword and open hand.
HIPS = (-4, 0, 130, 1, -2, -3)
CHEST = (4, -4, -5)
NECK = (3, 1, -3)
FACE = (9, -6, -4, 2, 0)
SWORD = (49, 48, 108, -64, -25, 0)
CLAW = (-45, 15, 88, -5, -6, 0)
LEFT = (16, -10, 10, 0, 0, 6)
RIGHT = (-18, 12, 10, 0, 0, -6)
READY = (HIPS, CHEST, NECK, FACE, SWORD, CLAW, LEFT, RIGHT)


def idle(t):
    # Asymmetric breath with a delayed hitch through the neck.
    breath = sin(t*tau/4)
    sway = sin(t*tau/4-.72)
    hitch = curve(t, [(0,0),(.93,0),(1.04,1),(1.16,.38),(1.24,.53),(1.84,0),
                      (3.18,0),(3.28,.48),(3.39,0),(4,0)])[0]
    return ((-4+1.9*sway, 0, 130+1.4*breath, 1, -2+sway, -3),
            (4-2*breath, -4+sway, -5+1.8*sway),
            (3+3*sway, 1-3*breath+7*hitch, -3+5*sway),
            (9-3*breath+4*hitch, -6-5*sway-13*hitch, -4-4*sway+7*hitch, 3+2*breath+4*hitch, 0),
            (49-2*sway, 48+sway, 108+1.7*breath, -64+2*breath, -25+sway, -2*sway),
            (-45+sway, 15-3*sway, 88+breath, -5+5*sway, -6+5*hitch, 0),
            LEFT, RIGHT)


def gait(t, running):
    # The planted sole travels at actor speed until toe-off. Sprint includes
    # a flight interval where neither ankle is constrained to the floor.
    period, stride, plant = (.8, 292, .34) if running else (1.6, 152, .56)
    phase = t/period
    swing = cos(tau*phase)
    sway = sin(tau*phase)
    rise = -cos(2*tau*(phase-.1))
    shock = sin(tau*phase*4-.55)
    def foot(side):
        p = (phase + (.5 if side == 1 else 0)) % 1
        span = plant*stride
        u = max(0, (p-plant)/(1-plant))
        lift = sin(u*tau*.5)**2
        tip = sin(tau*u)
        forward = (.5-p/plant)*span if p < plant else span*(u-.5 - tip*(1/plant)/tau)
        return (side*(14+3*lift)-3, forward, 10+lift*(46 if running else 18),
                lift*(58 if running else 32)+tip*13, side*lift*8, side*6)

    if running:
        return ((-4-4*sway, 0, 113+6*rise, 6, -5*sway, -13*swing),
                (23+3*rise, -5+6*sway, 16*swing), (17+6*sway, -6*rise, 6*swing),
                (10-3*rise+1.3*shock,-5-6*sway,-3*swing,10+4*rise,0),
                (49+6*swing, 54+13*swing, 129+9*rise, -37+6*swing, -19+8*sway, 13*swing),
                (-40-8*swing, 24-41*swing, 104+13*swing*swing, 28*swing, -8, 16*sway),
                foot(1), foot(-1))
    return ((-4-5*sway, 0, 122+3.8*rise, 3, -3*sway, -8*swing),
            (8-rise, -4+4*sway, 8*swing), (5+4*rise, 4*sway+1.6*shock, -6*swing),
            (11+3*sway,-8-8*rise+3*shock,-4*swing,4+3*rise,0),
            (49+3*sway, 51+8*swing, 111+3*rise, -52+6*swing, -23+5*sway, 7*swing),
            (-43-3*sway, 14-22*swing, 90+3*rise+5*swing*swing, 14*swing, -4-8*rise, -5),
            foot(1), foot(-1))


def side_step(t, left):
    # A fencing step and gather, not a crossover. The sword-side boot stays
    # behind the claw-side boot. Right lands on 0, left on 30 for both leads.
    frame = t * FPS
    lead = 1 if left else -1  # Blender X points to the creature's left.

    def boot(side):
        f = (frame + (30 if side > 0 else 0)) % 60
        lateral, advance = (21, -10) if side > 0 else (-29, 12)
        if f <= 32:
            return (lateral + lead*(19.2-1.2*f), advance, 10, 0, 0, side*9)
        if side == lead:
            # Push from the inside edge, open the toes and catch the weight.
            x, y, z, pitch, roll, yaw = curve(f, [
                (32,-19.2,0,10,0,0,9), (35,-21,0,12,7,6,10),
                (42,-11,3,20,12,10,15), (49,9,4,23,4,5,18),
                (56,21,1,15,-6,-4,13), (60,19.2,0,10,0,0,9)])
        else:
            # The trailing heel skims the turf on the closing step.
            x, y, z, pitch, roll, yaw = curve(f, [
                (32,-19.2,0,10,0,0,9), (35,-21,-1,11,6,-4,8),
                (44,-8,-4,17,14,-7,3), (52,16,-3,16,7,-4,5),
                (57,21,0,12,-2,1,8), (60,19.2,0,10,0,0,9)])
        return (lateral + lead*x, advance+y, z, pitch, side*roll, side*yaw)

    if left:
        hips = curve(frame, [(0,-7,2,122,4,-2,-8), (9,-11,3,120,5,-5,-4),
                             (23,-6,6,118,6,0,5), (30,-2,5,113,7,4,8),
                             (39,5,3,111,5,7,4), (51,0,1,120,3,3,-6), (60,-7,2,122,4,-2,-8)])
        ribs = curve(frame, [(0,11,4,-14), (14,13,6,-19), (30,16,2,-12),
                             (41,14,-3,-5), (53,10,1,-10), (60,11,4,-14)])
        sword = curve(frame, [(0,44,56,119,-59,-12,7), (16,39,61,127,-63,-4,15),
                              (32,49,57,121,-51,-9,8), (43,55,54,113,-47,-16,0),
                              (60,44,56,119,-59,-12,7)])
        claw = curve(frame, [(0,-49,26,99,3,-7,-8), (19,-59,15,111,11,4,-21),
                             (37,-46,14,93,5,-3,-7), (60,-49,26,99,3,-7,-8)])
    else:
        hips = curve(frame, [(0,-7,4,114,6,-4,-13), (8,-14,2,111,6,-8,-15),
                             (22,-10,1,121,4,-4,-9), (30,-3,3,123,3,1,-4),
                             (40,2,4,120,5,4,2), (54,-4,5,117,6,0,-7), (60,-7,4,114,6,-4,-13)])
        ribs = curve(frame, [(0,15,-6,8), (12,12,-8,11), (30,10,-5,3),
                             (45,12,-9,-6), (60,15,-6,8)])
        sword = curve(frame, [(0,50,52,117,-54,-16,-9), (13,42,57,112,-62,-20,-13),
                              (32,48,51,122,-58,-14,2), (45,55,46,128,-49,-8,9),
                              (60,50,52,117,-54,-16,-9)])
        claw = curve(frame, [(0,-60,34,110,-16,-14,-11), (14,-62,31,99,-5,-14,-15),
                             (32,-44,18,93,7,0,3), (48,-46,25,104,-6,-9,-4),
                             (60,-60,34,110,-16,-14,-11)])
    neck = curve(frame, [(0,6,lead*3,0), (12,9,lead*6,lead*5), (31,5,-lead*3,0),
                         (43,10,-lead*6,-lead*4), (60,6,lead*3,0)])
    face = curve(frame, [(0,9,-6,lead*3,4,0), (19,11,-11,lead*5,7,0),
                         (36,8,-5,-lead*2,3,0), (60,9,-6,lead*3,4,0)])
    return hips, ribs, neck, face, sword, claw, boot(1), boot(-1)


# Individual tracks start and finish on the same guard unless overridden.
# Lateral placement is screen space from the approaching player's viewpoint.
def beats(name, t):
    end = DURATION[name]
    def keys(rest, *rows):
        first = [] if rows[0][0] == 0 else [(0,*rest)]
        last = [] if rows[-1][0] == end else [(end,*rest)]
        return curve(t, first+list(rows)+last)

    if name == 'Alert':
        return (
            keys(HIPS, (.28,-7,0,125,0,-1,-4),(.56,-5,-2,133,-3,1,-9),(.8,-2,6,119,6,5,-7)),
            keys(CHEST, (.28,12,-5,8),(.53,-9,1,12),(.83,25,-7,-18), (1.1,15,-4,-14)),
            keys(NECK, (.16,8,-5,16),(.45,-24,8,14),(.71,38,4,-19),(.95,31,-7,-14),(1.17,12,0,-8)),
            keys(FACE, (.14,15,4,13,4,0),(.22,7,-19,-5,3,0),(.36,11,-15,-6,6,0),
                 (.57,-22,-4,-1,19,11),(.78,19,5,-4,18,2),(.92,10,2,-7,14,0),
                 (1.01,12,3,-4,18,0),(1.17,8,-9,-4,9,0)),
            keys(SWORD, (.38,54,44,107,-58,-21,10),(.6,70,28,129,-49,11,31),
                 (.9,52,53,113,-43,-23,15),(1.08,49,55,107,-51,-20,7)),
            keys(CLAW, (.42,-47,18,103,-15,-7,13),(.66,-66,23,156,-39,-26,24),
                 (.91,-46,77,139,-49,15,5),(1.2,-47,49,100,-8,9,-6)),
            LEFT, RIGHT)

    if name == 'Block':
        pulse = sin(t*tau)
        return ((-6, -4, 121+pulse, 3, 3, -12), (12+pulse, -8, -21),
                (3+2*pulse, -8, -10), (6, -9, -5, 7+2*pulse, 0),
                (30, 60+pulse, 110+2*pulse, -83, 51+pulse, -15),
                (-25, 52, 130+pulse, -50, -23, 5), LEFT, RIGHT)

    if name == 'Slash':
        return (
            keys(HIPS, (.35,5,-8,123,-3,6,20),(.5,1,0,123,1,5,15),
                 (.67,-10,10,118,7,-5,-23),(.86,-8,7,121,3,-6,-20)),
            keys(CHEST, (.34,-2,9,36),(.48,5,7,24),(.6,18,-2,-16),
                 (.75,24,-12,-47),(.91,17,-9,-33)),
            keys(NECK, (.4,-5,11,29),(.62,9,-9,-4),(.77,24,-16,-27),(1.,11,2,-8)),
            keys(FACE, (.26,12,-12,-7,6,0),(.52,10,6,-6,15,1),(.76,8,8,-15,12,0),
                 (.98,15,-13,-9,6,0)),
            keys(SWORD, (.22,65,-4,121,-42,1,30),(.43,84,-9,150,80,26,53),
                 (.53,70,36,139,62,8,40),(.62,13,78,126,-8,-8,11),
                 (.7,-46,62,121,-73,-12,-30),(.82,-54,36,117,-120,-17,-46),
                 (.96,-29,60,111,-99,-16,-33),(1.18,28,66,112,-58,-20,-9)),
            keys(CLAW, (.35,-20,57,123,-29,-20,11),(.56,-44,49,125,-20,-12,9),
                 (.76,-64,-21,135,18,12,-28),(.96,-61,-2,110,10,7,-13)),
            LEFT, RIGHT)

    if name == 'Chop':
        return (
            keys(HIPS, (.31,-7,-5,122,3,-3,8),(.66,0,-4,133,-4,4,11),
                 (.91,0,12,114,8,3,-11),(1.18,1,11,113,8,3,-17)),
            keys(CHEST, (.29,13,-4,14),(.66,-14,11,21),(.8,7,2,2),
                 (.98,34,-6,-18),(1.16,33,-8,-24)),
            keys(NECK, (.33,12,-13,-5),(.59,-9,-12,15),(.79,2,-19,-5),
                 (1.02,37,-19,-26),(1.28,17,-11,-6)),
            keys(FACE, (.4,23,-17,9,9,0),(.66,-12,-18,12,16,3),(.82,14,-19,4,19,0),
                 (1.05,24,-14,-18,9,0),(1.42,6,-3,0,3,0)),
            keys(SWORD, (.26,48,41,142,-68,26,29),(.52,48,25,213,-9,91,32),
                 (.7,39,24,242,-3,132,34),(.79,24,63,204,-6,72,26),
                 (.88,8,83,153,-7,-13,18),(.96,3,72,113,-6,-53,12),
                 (1.11,-3,64,104,-10,-51,14),(1.28,6,58,102,-28,-37,19),
                 (1.53,37,44,105,-64,-31,7)),
            keys(CLAW, (.24,-46,26,113,-19,-4,3),(.58,-57,63,181,-73,21,14),
                 (.78,-56,32,181,-59,18,12),(1.,-44,-11,96,7,-6,2),
                 (1.22,-51,20,84,-3,-7,0)),
            LEFT, RIGHT)

    if name == 'Feint':
        # Show the high edge, check it above the shoulder, then sink through
        # the loaded right knee. Keep the eyes up as the edge drops below guard.
        return (
            keys(HIPS, (.23,-7,-4,122,3,-5,7),(.47,-2,-5,132,-5,3,13),
                 (.65,3,-6,126,1,6,21),(.91,1,1,109,7,8,17),
                 (1.12,-11,13,101,11,-8,-29),(1.32,-13,9,107,8,-9,-24),(1.58,-7,-2,125,2,-4,-9)),
            keys(CHEST, (.21,10,-6,9),(.46,-12,7,19),(.58,-5,12,24),(.82,13,17,39),
                 (.98,24,9,17),(1.12,32,-10,-34),(1.24,27,-18,-53),(1.51,15,-7,-24)),
            keys(NECK, (.24,6,-9,5),(.49,-7,12,8),(.74,14,17,22),(.98,15,6,10),
                 (1.17,28,-17,-26),(1.41,13,-14,-22),(1.63,5,2,-4)),
            keys(FACE, (.32,12,-12,-4,4,0),(.48,-8,-5,4,14,8),(.66,8,9,3,3,1),
                 (.93,2,-12,-4,2,0),(1.13,-3,-16,-12,16,0),(1.33,6,-3,-18,8,0),(1.5,16,3,-2,3,0)),
            keys(SWORD, (.22,47,46,158,-51,33,27),(.43,37,33,221,-12,102,39),
                 (.52,32,54,206,-6,71,36),(.61,49,48,193,14,67,37),
                 (.8,84,1,129,77,24,64),(.93,80,8,86,83,-10,66),
                 (1.,63,42,75,56,-16,50),(1.08,10,83,70,-7,-12,18),
                 (1.16,-51,68,77,-78,-7,-21),(1.28,-57,41,91,-108,3,-53),
                 (1.45,-18,62,116,-88,7,-41),(1.63,33,59,120,-54,-12,-14)),
            keys(CLAW, (.3,-55,44,154,-32,-12,7),(.53,-52,59,174,-63,12,8),
                 (.82,-29,69,128,-23,-28,18),(1.01,-54,39,124,-12,-6,4),
                 (1.19,-64,-19,132,27,18,-29),(1.42,-56,4,102,12,3,-15)), LEFT, RIGHT)

    if name == 'DoubleCut':
        # Descending forehand and a rising return. Keep the hilt out past
        # the far hip through the bind, rolling the wrist before the back cut.
        return (
            keys(HIPS, (.23,2,-6,124,0,5,16),(.4,1,-4,125,2,5,14),
                 (.65,-11,12,111,8,-6,-29),(.93,-14,4,115,6,-9,-34),
                 (1.09,-10,1,110,6,-7,-27),(1.34,4,11,121,4,7,20),
                 (1.52,5,5,126,0,9,26),(1.86,-4,-1,121,4,-1,1)),
            keys(CHEST, (.27,-7,10,39),(.4,3,13,28),(.57,19,-1,-12),
                 (.74,28,-18,-51),(.96,18,-15,-56),(1.13,23,-9,-41),
                 (1.28,10,5,8),(1.43,-7,14,48),(1.65,4,11,31),(1.88,10,-1,-2)),
            keys(NECK, (.34,0,14,24),(.53,9,10,7),(.78,28,-15,-32),
                 (1.,11,-9,-20),(1.16,17,-16,-27),(1.45,-4,19,32),(1.79,13,4,13)),
            keys(FACE, (.3,11,-12,-7,9,0),(.58,15,8,-9,16,0),(.83,7,-9,-13,7,0),
                 (1.,4,-17,2,3,0),(1.27,-4,7,7,18,6),(1.56,14,-14,13,9,0),(1.85,8,-8,-7,2,0)),
            keys(SWORD, (.18,62,18,159,-24,34,25),(.34,77,-5,184,67,51,45),
                 (.47,69,36,176,53,27,32),(.58,11,81,137,-8,-5,14),
                 (.69,-45,72,97,-65,-32,-19),(.79,-59,42,93,-108,-40,-39),
                 (.94,-48,44,102,-113,-21,-79),(1.09,-58,33,92,-101,-27,-129),
                 (1.19,-43,62,99,-58,-17,-147),(1.27,0,83,124,-2,3,-157),
                 (1.36,57,58,167,58,26,-151),(1.49,81,3,192,96,47,-123),
                 (1.64,70,24,161,71,34,-89),(1.86,51,53,126,-37,-14,-24)),
            keys(CLAW, (.33,-17,64,144,-38,-15,24),(.57,-52,33,126,-12,-4,13),
                 (.74,-64,-26,135,36,17,-34),(1.,-54,-12,130,19,6,-27),
                 (1.22,-45,42,141,-31,-18,2),(1.52,-21,66,113,-19,-12,21),
                 (1.8,-47,32,97,-5,-7,3)), LEFT, RIGHT)

    if name == 'Stab':
        return (
            keys(HIPS, (.24,1,-8,123,0,4,18),(.46,-5,17,115,6,1,-23),
                 (.58,-7,17,115,5,0,-24),(.79,-9,-4,123,3,-5,2)),
            keys(CHEST, (.25,-2,5,26),(.47,18,2,-40),(.58,17,1,-37),(.82,6,-3,6)),
            keys(NECK, (.28,-5,8,17),(.51,17,-7,-20),(.72,12,11,3)),
            keys(FACE, (.18,14,-9,-6,2,0),(.47,6,6,-3,14,0),(.64,13,8,-8,10,0),(.89,11,-12,6,4,0)),
            keys(SWORD, (.15,55,9,136,-35,-7,11),(.26,36,-35,154,-24,1,20),
                 (.33,28,-31,159,-14,1,13),(.37,21,-6,160,-12,1,11),
                 (.4,15,26,161,-10,0,9),(.47,7,84,157,-6,-1,5),
                 (.56,6,88,154,-5,-1,5),(.72,25,42,143,-19,-8,5),
                 (.86,39,33,122,-36,-16,11)),
            keys(CLAW, (.27,-31,53,124,-21,-21,6),(.51,-53,-34,139,41,19,-8),
                 (.72,-57,-4,106,11,4,-3)),
            LEFT, RIGHT)

    if name == 'Flinch':
        return (
            keys(HIPS, (.12,-10,-7,123,-5,-8,-11),(.23,-11,-5,122,-3,-7,-5)),
            keys(CHEST, (.08,-17,-17,-28),(.2,-11,-13,-19),(.36,14,-6,4)),
            keys(NECK, (.12,-26,6,-30),(.23,-19,-21,-18),(.37,22,-9,7)),
            keys(FACE, (.06,13,4,-7,8,0),(.17,-21,-25,-36,16,14),(.33,23,-14,-6,6,0)),
            keys(SWORD, (.11,52,43,119,-54,-30,6),(.22,52,52,129,-69,-22,21),
                 (.39,48,53,108,-56,-22,5)),
            keys(CLAW, (.14,-55,11,112,-18,6,12),(.3,-51,28,104,-14,-5,2)),
            LEFT, RIGHT)

    if name == 'Stagger':
        return (
            keys(HIPS, (.18,4,-13,117,-3,7,21),(.66,-9,4,112,8,-8,-11),
                 (1.7,-8,3,117,4,-6,-5),(2.2,-6,4,114,7,-6,2)),
            keys(CHEST, (.18,-23,10,28),(.61,32,-16,-4),(1.,27,-13,-12),
                 (1.71,21,-9,-8),(2.28,22,-12,-6)),
            keys(NECK, (.23,-31,20,34),(.65,49,-23,-5),(.99,37,-12,9),
                 (1.55,29,-18,-9),(1.74,22,-21,-5),(2.16,34,-14,1)),
            keys(FACE, (.24,-29,13,37,17,15),(.47,-3,23,26,6,0),(.76,53,-19,-11,9,8),
                 (1.1,38,-13,-12,12,1),(1.58,32,-16,9,4,0),(1.68,19,-28,6,9,0),
                 (1.92,22,-21,1,7,0),(2.21,33,-18,-4,4,0)),
            keys(SWORD, (.32,64,31,136,-46,-31,31),(.73,49,52,90,-42,-31,7),
                 (1.27,48,53,91,-48,-31,2),(2.27,50,52,91,-46,-31,1)),
            keys(CLAW, (.22,-41,21,145,-37,17,0),(.7,-45,56,73,-18,6,9),
                 (1.4,-40,48,76,-8,-17,8),(2.19,-44,53,77,-10,-13,-5)),
            LEFT, RIGHT)
    return READY



def death(t):
    # Plant the heels and let the knees fold before the shoulders hit the ground.
    def fall(start, *rows):
        return curve(t, [(0,*start), *rows])
    return (
        fall(HIPS, (.25,-9,-11,119,-8,-5,-10),(.51,-7,-19,104,-18,-9,4),
             (.77,0,-45,68,-32,1,10),(1.05,3,-70,13,-73,3,6),
             (1.16,3,-73,17,-80,1,4),(1.31,3,-75,13,-81,1,3)),
        fall(CHEST, (.26,-28,-16,-22),(.56,-9,-7,5),(.87,-43,2,12),
             (1.16,-92,4,4),(1.29,-79,7,5),(1.54,-91,3,3)),
        fall(NECK, (.31,-43,-21,-19),(.63,19,-14,-5),(.91,-15,-11,4),
             (1.29,-92,0,3),(1.46,-76,-5,5),(1.65,-89,-5,2)),
        fall(FACE, (.21,-24,-12,-25,16,12),(.46,-39,-26,-23,18,22),
             (.8,22,-18,10,12,36),(1.32,-97,-9,12,17,66),
             (1.44,-71,-26,33,11,67),(1.66,-86,-44,56,16,74),(1.89,-87,-48,55,15,75)),
        fall(SWORD, (.3,65,28,137,-40,-32,23),(.63,61,40,87,-34,-20,24),
             (.96,66,-18,39,4,-14,10),(1.21,72,-62,7,46,0,16),
             (1.36,74,-66,12,54,-2,19),(1.57,74,-69,6,58,0,20)),
        fall(CLAW, (.37,-65,12,154,-37,8,0),(.81,-81,-10,96,-36,18,7),
             (1.13,-76,-55,7,-5,88,-5),(1.28,-78,-56,18,5,70,5),(1.47,-83,-61,8,3,88,11)),
        fall(LEFT, (.67,*LEFT),(1.06,21,-3,10,-16,5,6),(1.44,29,43,10,-65,15,7),
             (1.8,33,46,10,-73,19,12)),
        fall(RIGHT, (.76,*RIGHT),(1.22,-25,21,10,-28,-11,-6),
             (1.55,-34,45,10,-61,-33,-5),(1.93,-38,48,9,-77,-45,-7)))


CUT = 28/FPS


def finish(t):
    def arc(start, *rows):
        return curve(t, [(0,*start), *rows])
    # Land on the left knee, recoil and hang under the weight of the helm.
    # The knight reaches this pose. No target or pin on the neck chain.
    return (
        arc((-8,3,115,7,-6,-7), (.39,-4,0,125,3,-1,2),(CUT,-4,0,126,2,0,0),
            (.64,-9,2,117,-2,-9,5),(1.01,-7,4,56,8,-5,8),
            (1.15,-7,3,63,1,-4,3),(1.42,-6,4,55,4,-3,1),
            (2.,-4,3,57,5,-1,-3),(2.49,-6,3,55,4,-4,3),(2.63,-9,1,59,-1,-8,4),
            (2.98,-5,3,53,4,-4,1),(3.54,-6,3,52,3,-4,2),
            (3.91,-7,-11,33,-21,-12,6),(4.14,-6,-24,13,-58,-7,9),
            (4.26,-5,-26,16,-64,-6,7),(4.4,-5,-27,13,-68,-6,6)),
        arc((26,-13,-6), (.4,9,-6,6),(.64,-12,-15,-11),(1.07,36,-11,-13),
            (1.42,31,-4,-6),(1.81,34,-8,-12),(2.13,30,-3,-4),
            (2.36,34,-8,-3),(2.53,32,-6,-5),(2.65,27,-6,-7),
            (2.83,31,-7,-6),(3.08,33,-5,-4),(3.38,35,-6,-6),(3.54,30,-7,-6),
            (3.81,3,-18,-15),(4.17,-89,-5,3),(4.29,-79,-7,4),(4.46,-89,-3,6)),
        arc((38,-17,0), (.44,12,-6,9),(.71,-15,-18,-21),(1.09,42,-16,-9),
            (1.25,29,-10,-6),(1.51,35,-7,-2),(1.64,33,-6,-1),
            (1.88,30,-7,2),(2.13,34,-8,-1),(2.37,32,-6,1),
            (2.61,29,-5,1),(2.77,35,-5,0),(3.12,32,-6,0),(3.38,36,-6,0),(3.54,25,-5,2),
            (3.94,7,-11,-15),(4.25,-92,-8,4),(4.34,-83,-7,3),(4.5,-91,-4,6)),
        arc((37,-14,-7,9,4), (.43,26,-14,4,5,0),(.58,-9,11,-12,17,2),(.76,-28,17,-13,19,14),
            (1.09,36,-19,-14,14,5),(1.32,19,-8,-6,15,0),(1.48,23,-6,-5,18,0),
            (1.58,19,-6,-4,16,0),(1.68,12,1,3,12,5),(1.84,-7,2,1,19,22),
            (1.94,-4,2,-2,11,38),(2.05,-7,-2,-4,18,56),(2.26,-3,0,0,15,91),
            (2.4,-6,2,1,19,112),(2.52,-3,0,1,17,127),(2.6,-10,3,-5,8,139),
            (2.75,-5,-1,0,17,156),(2.85,-3,0,0,15,162),(2.96,-2,1,0,14,160),
            (3.19,-4,0,1,15,163),(3.38,3,-2,1,16,162),(3.54,-16,-4,7,14,162),(3.71,17,-18,-9,14,162),
            (3.99,4,-28,-16,15,162),(4.28,-95,-32,22,17,162),
            (4.39,-75,-36,34,14,162),(4.5,-87,-43,41,17,162)),
        arc((49,52,90,-46,-31,2), (.47,52,46,109,-54,-24,9),(.79,62,40,110,-39,-23,18),
            (1.07,58,42,31,-8,-10,28),(1.26,57,44,43,1,-13,32),
            (1.5,62,34,16,12,-5,17),(2.1,61,24,15,22,-4,25),
            (2.61,65,16,21,31,-7,21),(2.94,68,15,9,41,-2,17),
            (3.65,69,10,8,45,-1,19),(4.2,66,-25,7,65,0,22),(4.5,67,-27,6,67,0,21)),
        arc((-44,51,74,-15,4,3), (.43,-46,16,89,0,-7,1),(.69,-62,31,129,-34,-9,13),
            (1.05,-47,59,32,3,-14,-4),(1.48,-37,71,92,-56,-24,15),
            (1.86,-29,82,113,-78,-14,25),(2.17,-31,79,104,-49,-31,12),
            (2.46,-28,86,120,-71,-21,9),(2.69,-45,75,109,-45,-14,12),
            (3.1,-48,47,41,-31,7,4),(3.45,-54,40,14,-35,27,11),
            (3.9,-75,9,18,-6,76,8),(4.24,-84,-18,6,-7,82,2),(4.5,-85,-25,6,-6,89,3)),
        arc(LEFT, (.6,*LEFT),(.82,19,-14,18,34,0,6),
            (1.02,22,-16,18,66,4,7),(1.42,21,-16,18,69,3,6),
            (3.61,21,-16,18,69,3,6),(3.91,40,11,24,23,24,46),
            (4.2,55,46,10,-49,11,52),(4.5,55,58,9,-53,31,44)),
        RIGHT)


def separate(frame, t, cut):
    # Transform the detached shin about its moving cut plane. The stump stays
    # rigid on the thigh. The lower leg turns over and rebounds off the floor.
    knee = curve(t, [(CUT,*cut.pos['ShinR']),(.6,-35,-31,57),(.78,-52,-27,32),
                     (.92,-65,-21,10),(1.04,-72,-15,18),(1.19,-77,-12,8),
                     (1.26,-79,-11,11),(1.36,-81,-10,8)])
    angles = curve(t, [(CUT,0,0,0),(.62,13,36,-12),(.83,2,75,-12),
                       (.92,0,93,-22),(1.04,-6,103,-27),(1.19,0,91,-32),(1.36,-2,90,-33)])
    q = turn(*angles)
    frame.pose('ShinR', q.slerp(cut.rot['ShinR'], max(0, 1-(t-CUT)*4)), Vector(knee))
    frame.pose('FootR', q @ cut.rot['FootR'])
    stump = curve(t, [(CUT,*cut.pos['ShinR']),(.69,-23,-43,49),
                      (1.01,-28,-55,10),(1.14,-29,-56,15),(1.43,-30,-56,10),
                      (3.57,-30,-56,10),(3.97,-41,-56,17),(4.29,-51,-40,9)])
    frame.point('ThighR','Stump',Vector(stump))
    frame.pose('Stump',frame.rot['ThighR'])


def shot(name, t, cut=None, correction=0.):
    if name == 'Idle':
        marks = idle(t)
    elif name in ('Walk','Run'):
        marks = gait(t, name == 'Run')
    elif name in SIDE_STEPS:
        marks = side_step(t, name == 'StrafeLeft')
    elif name == 'Death':
        marks = death(t)
    elif name == 'Finish':
        marks = finish(t)
    else:
        marks = beats(name, t)
    hips, chest, neck, face, sword, claw, left, right = marks
    frame = Frame()
    frame.body(hips, chest, neck, face)
    down = name == 'Death' or name == 'Finish' and t > 3.6
    rise = min(1., max(0., (t-(.59 if name == 'Death' else 3.6))*2)) if down else 0.
    frame.leg('L', left, xyz(.15+rise*.3,1-rise,rise))
    frame.leg('R', right, xyz(-.18-rise*.3,1-rise,rise))
    frame.hands(clearance_arc(sword, correction), claw)
    if name == 'Finish':
        if t > CUT:
            separate(frame, t, cut)
    frame.details(name,t)
    return frame


def performance(name, keys, cut):
    # Test the entire blade, including the recovery arc. If local clearance
    # falls below a four-centimetre buffer, anticipate with the elbow and
    # carry the radial correction past the closing beat instead of snapping.
    poses = [shot(name, key/FPS, cut) for key in keys]
    weights = [0.] * len(keys)
    for i, pose in enumerate(poses):
        gap = clearance(pose.pos, pose.rot['Blade'])[0]
        if gap >= 4.:
            continue
        best = 0.
        for k in range(1, 11):
            candidate = shot(name, keys[i]/FPS, cut, k*.1)
            room = clearance(candidate.pos, candidate.rot['Blade'])[0]
            if room > gap:
                best, gap = k*.1, room
            if gap >= 4.:
                break
        for j, key in enumerate(keys):
            distance = abs(key-keys[i])
            if name in LOOPS:
                distance = min(distance, keys[-1]-distance)
            shoulder = .5+.5*cos(min(1., distance/11)*tau*.5)
            weights[j] = max(weights[j], best*shoulder)
    for i, amount in enumerate(weights):
        if amount > 0.:
            poses[i] = shot(name, keys[i]/FPS, cut, amount)
    return poses


def basis(frame, bone, axis):
    """Blender matrix_basis relative to a moving parent, with no bone scaling."""
    parent = JOINTS[bone][0]
    delta = frame.rot[bone]
    travel = frame.pos[bone] - REST[bone]
    if parent:
        inverse = frame.rot[parent].inverted()
        delta = inverse @ delta
        travel = inverse @ (frame.pos[bone]-frame.pos[parent]) - (REST[bone]-REST[parent])
    return (axis.inverted() @ delta @ axis).normalized(), axis.inverted() @ travel


def action_curves(action):
    return action.layers[0].strips[0].channelbag(action.slots[0]).fcurves


def draw_curves(action, bone, prop, frames, values):
    path = f'pose.bones["{bone}"].{prop}'
    channels = action_curves(action)
    for axis, channel in enumerate(zip(*values)):
        fcurve = channels.new(data_path=path, index=axis, group_name=bone)
        points = fcurve.keyframe_points
        points.add(len(frames))
        points.foreach_set('co', [v for pair in zip(frames, channel) for v in pair])
        for point in points:
            point.interpolation = 'BEZIER'
            point.handle_left_type = point.handle_right_type = 'AUTO_CLAMPED'
        fcurve.update()


def add_actions(rig, names):
    """Key selected new clips without replacing the animator's other actions."""
    cut = shot('Finish', CUT) if 'Finish' in names else None
    for name in names:
        if 'Clip_'+name in rig:
            raise ValueError(f'{name} is already bound to this rig')
        duration = DURATION[name]
        # Subframe interpolation in Blender supplies the 60 Hz game samples.
        # Cut, contact and reaction keys are retained even between regular beats.
        end = round(duration*FPS)
        stride = 4 if name == 'Idle' else 2
        keys = sorted(set(range(0, end, stride)) | {end})
        poses = performance(name, keys, cut)
        action = bpy.data.actions.new('Wight | '+name)
        action.use_fake_user = True
        slot = action.slots.new(rig.id_type, rig.name)
        action.layers.new('Body').strips.new(type='KEYFRAME').channelbag(slot, ensure=True)
        rig['Clip_'+name] = action.name
        for bone in JOINTS:
            axis = rig.data.bones[bone].matrix_local.to_quaternion()
            rotations, positions = [], []
            for frame in poses:
                q, offset = basis(frame, bone, axis)
                if rotations and rotations[-1].dot(q) < 0:
                    q.negate()
                rotations.append(q)
                positions.append(offset)
            if bone != 'Stump' and bone != 'Blade':
                draw_curves(action, bone, 'rotation_quaternion', keys, rotations)
            if bone in ('Pelvis', 'TearL', 'TearR') or (bone == 'ShinR' and name == 'Finish'):
                draw_curves(action, bone, 'location', keys, positions)
            elif bone == 'ShinR':
                # Switching from Finish in the Action Editor must reattach the leg.
                draw_curves(action, bone, 'location', [0], [(0., 0., 0.)])
        for label, seconds in {'Finish': [('Sever',CUT),('Kneel',1.02),('Touch',1.58),
                                            ('Grip',1.87),('Pierce',2.55),('Withdraw',3.16),
                                            ('Shove',3.38),('Release',3.54)],
                               'Slash': [('Contact',.62)], 'Chop': [('Contact',.88)],
                               'Stab': [('Contact',.47)],
                               'Feint': [('Check',.48),('Low cut',1.08)],
                               'DoubleCut': [('Descending',.58),('Return',1.27)],
                               'StrafeLeft': [('Gather',0),('Open',.5)],
                               'StrafeRight': [('Open',0),('Gather',.5)]}.get(name, []):
            if hasattr(action, 'pose_markers'):
                action.pose_markers.new(label).frame = round(seconds*FPS)


def animate(rig, root):
    rig.animation_data_create()
    rig.animation_data.action = None
    add_actions(rig, DURATION)
    export_motion(rig, root)
    rig.animation_data.action = bpy.data.actions[rig['Clip_Idle']]
    rig.animation_data.action_slot = rig.animation_data.action.slots[0]
    scene = bpy.context.scene
    scene.frame_start, scene.frame_end = 0, round(FPS*DURATION['Idle'])
    scene.frame_set(0)
    return list(DURATION)


def export_motion(rig, root):
    """Sample the current Blender curves, independent of viewport visibility."""
    directory = Path(root)/'Content'/'WightMotion'
    directory.mkdir(parents=True, exist_ok=True)
    axes = {bone: rig.data.bones[bone].matrix_local.to_quaternion() for bone in JOINTS}
    data = bytearray(struct.pack('<ii', 1, len(JOINTS)))
    for bone in JOINTS:
        data.extend(struct.pack('<16s', bone.encode('ascii')))
    for name, duration in DURATION.items():
        curves = action_curves(bpy.data.actions[rig['Clip_'+name]])
        channels = {(fc.data_path, fc.array_index): fc for fc in curves}
        def read(bone, prop, default):
            path = f'pose.bones["{bone}"].{prop}'
            return [channels[path,i].evaluate(key) if (path,i) in channels else v
                    for i,v in enumerate(default)]

        count = 1+round(FPS*duration)
        data.extend(struct.pack('<i', count))
        minimum = (float('inf'), '', 0)
        for key in range(count):
            positions, rotations = {}, {}
            for bone, axis in axes.items():
                local = Quaternion(read(bone,'rotation_quaternion',(1,0,0,0))).normalized()
                travel = Vector(read(bone,'location',(0,0,0)))
                # Blender to UE: (-Y, -X, Z). Rotations are axial vectors.
                q = axis @ local @ axis.inverted()
                v = axis @ travel
                data.extend(struct.pack('<7f', q.y,q.x,-q.z,q.w,-v.y,-v.x,v.z))
                parent = JOINTS[bone][0]
                if parent:
                    positions[bone] = positions[parent] + rotations[parent] @ (REST[bone]-REST[parent]+v)
                    rotations[bone] = rotations[parent] @ q
                else:
                    positions[bone], rotations[bone] = REST[bone]+v, q
            minimum = min(minimum, (*clearance(positions, rotations['Blade']), key))
        print(f'{name}: min blade clearance {minimum[0]:.2f} cm at {minimum[1]}, frame {minimum[2]}')
    (directory/'Actions.bin').write_bytes(data)
    print('Wight', len(DURATION), 'actions,', len(axes), 'joints,', len(data), 'bytes')

