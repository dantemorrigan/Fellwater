"""Run in Blender on ArtSource/Knight/KayKit.blend. See README for source and licence.

Transfer the weapon socket, shoulder line and blocking hand to the Fellwater
grip. The source has floating fists and a shield. Never transfer its hand
spacing or root translation to the two-handed first-person rig.
"""
from math import asin, atan2, degrees, hypot
from pathlib import Path

import bpy

scene = bpy.context.scene
rig = bpy.data.objects["KayKit"]
anim = rig.animation_data


def bone(name):
    return (rig.matrix_world @ rig.pose.bones[name].matrix).translation


def sample(frame):
    scene.frame_set(frame)
    collar = bone("upperarm.r") - bone("upperarm.l")
    turn = degrees(atan2(-collar.y, -collar.x))
    socket = rig.matrix_world @ rig.pose.bones["handslot.r"].matrix
    point = socket.col[1].xyz.normalized()
    return socket.translation + point * rig["grip_offset"], point, turn


def mix(a, b, t):
    return [x + (y - x) * t for x, y in zip(a, b)]


def ramp(x, lo, hi):
    t = min(1, max(0, (x - lo) / (hi - lo)))
    return t * t * (3 - 2 * t)


def clock(frame, beats):
    # Align anticipation, impact and return separately with contact detection.
    for (a, start), (b, end) in zip(beats, beats[1:]):
        if frame <= b:
            return start + (frame - a) * (end - start) / (b - a)
    raise ValueError(frame)


def ready(p, axis, turn):
    # Keep the point to the right of the target in the 78 degree lens.
    return [9 - 54*p.y, 2-59*p.x, 82*p.z-76, degrees(asin(axis.z))-3,
            55+degrees(atan2(-axis.x, -axis.y)), 65, turn*.45]


def attack(kind, f, p, a, turn, reverse):
    if kind == "Slice":
        # Take the sword out past the shoulder. The hips start the return,
        # then the grip moves forward, then the point catches up.
        side = -1 if reverse else 1
        load = ramp(f,0,8)*(1-ramp(f,9,13))
        coil = ramp(f,0,7)*(1-ramp(f,8,12))
        finish = ramp(f,13,21)
        x = 20-63*p.y - (28 if reverse else 35)*load - 11*finish
        y = 45*p.x+8*a.x+(3 if reverse else 11)*load-7*finish
        angle = degrees(asin(a.z))+1+5*load
        yaw = degrees(atan2(a.x,-a.y))*.69 + 47*load - 23*finish
        edge = 12+25*a.z
        if reverse:
            # Lift over the left shoulder, keeping the right hand above
            # the pommel. Mirroring a flat sweep crosses the forearms.
            roof = ramp(f,1,8)*(1-ramp(f,10,14))
            angle += 85*roof
            yaw = yaw*(1-roof) - 28*roof
            # Keep the crossguard high until the fists clear one another.
            # Lead the diagonal with the opposite edge, then let the blade
            # open as the point clears the target and rolls into the drop.
            edge = 20+edge*.6+43*roof if f < 8 else (
                76+23*ramp(f,8,10)+95*ramp(f,12,17)-83*ramp(f,18,24))
        else:
            # On the way up, pass below the supporting forearm's line
            # before lifting the point behind the shoulder.
            angle -= 46*ramp(f,0,3)*(1-ramp(f,4,7.5))
        pose = [x, side*y, 72*p.z-65+(18 if reverse else 9)*load-5*finish,
                angle, side*yaw, edge, side*(turn*.49+8+13*coil)]
    elif kind in ("Chop", "Drop", "Counter"):
        # Seat the hilt beside the ear, with the blade passing behind the
        # right shoulder. Bring both hands down across the opposite thigh.
        load = ramp(f,1,16)*(1-ramp(f,18,25))
        finish = ramp(f,25,34)
        # The light finisher checks at the temple. Only a heavy swing
        # carries the point far behind the back and loads the rear hip.
        heavy = kind == "Chop"
        pose = [26-35*p.y-(30 if heavy else 16)*load-17*finish, 42*p.x+19*load-8*finish,
                75*p.z-73+(8 if heavy else 2)*load-6*finish,
                degrees(atan2(a.z, -a.y))+(4 if heavy else -29)*load,
                degrees(atan2(a.x, hypot(a.y,a.z)))*.42-30*load, 76,
                turn*.72+8*ramp(f,0,11)-10*ramp(f,17,23)+(6 if heavy else -9)*load]
        if kind == "Counter":
            # Rise on the sword side from the parry. A turn through the
            # middle of the shield pose would cross the wrists on entry.
            pose[0] += 6*load
            pose[1] -= 12*load
            pose[2] -= 10*load
            pose[3] -= 25*load
            pose[6] -= 11*load
            if f <= 15:
                lift = ramp(f,0,15)
                pose[1] = 13+3*lift
                pose[3] = 48+38*lift
                pose[4] = -44+26*lift
    else:
        # Draw both elbows to the ribs before the extension. Recover on
        # the same line rather than steering the point with a bent wrist.
        load = ramp(f,0,8)*(1-ramp(f,10,14))
        withdraw = ramp(f,24,37)
        pull = 7*load
        pose = [25-30*p.y-6*load-11*withdraw-pull, -38*p.x+3*load,
                88*p.z-81-4*load, 10+degrees(asin(a.z)),
                -7+degrees(atan2(-a.x,-a.y))*(1-.66*withdraw), 49, turn*.5+13+44*load+pull]
    return pose


def rows(name, end, kind, beats, reverse=False):
    anim.action = bpy.data.actions[name]
    anim.action_slot = anim.action.slots[0]
    for f in range(end+1):
        p, a, turn = sample(f)
        if kind == "Idle":
            pose = ready(p,a,turn)
        elif kind == "Guard":
            # Left shield hand determines the rise and set of the cross guard.
            hand = bone("handslot.l") - bone("hips")
            pose = [21-22*hand.y, 56*hand.x, 46*hand.z-51,
                    37+17*hand.z, -23+31*hand.y, 62, turn*.16]
        elif kind == "Step":
            hand = p - bone("hips")
            pose = [33-17*hand.y, -31*hand.x, 56*hand.z-36,
                    14+degrees(asin(a.z))*.62, degrees(atan2(-a.x,-a.y)), 70, turn*.45]
            pose = mix(base,pose,ramp(f,0,3)*(1-ramp(f,8,12)))
        else:
            pose = attack(kind,f,p,a,turn,reverse)
            entry = [35,13,-22,48,-44,62,-4] if kind == "Counter" else base
            pose = mix(mix(entry,pose,ramp(f,0,5)),base,ramp(f,end-9,end))
        yield [clock(f,beats), *pose]


def export():
    tables = []
    def track(label, name, kind, beats, reverse=False):
        data = list(rows(name,beats[-1][0],kind,beats,reverse))
        assert all(b[0] > a[0] for a,b in zip(data, data[1:]))
        tables.append("constexpr FKeyPose Kit" + label + "[] = {")
        for row in data:
            tables.append("\t{" + ", ".join(f"{v:.3f}" for v in row) + "},")
        tables.append("};\n")

    track("Idle","2H_Melee_Idle","Idle",[(0,0),(32,130)])
    track("Guard","Blocking","Guard",[(0,0),(32,112)])
    for direction in ("Backward","Forward","Left","Right"):
        track(direction,"Dodge_"+direction,"Step",[(0,0),(12,32)])
    track("Slice","2H_Melee_Attack_Slice","Slice",[(0,0),(8,35),(10,47),(13,68),(20,90),(33,135)])
    track("Return","2H_Melee_Attack_Slice","Slice",[(0,0),(8,31),(10,42),(13,63),(20,85),(33,128)],True)
    track("Chop","2H_Melee_Attack_Chop","Chop",[(0,0),(17,71),(19,82),(22,94),(25,108),(30,134),(49,206)])
    track("Drop","2H_Melee_Attack_Chop","Drop",[(0,0),(17,46),(22,58),(25,72),(30,93),(49,150)])
    track("Thrust","2H_Melee_Attack_Stab","Thrust",[(0,0),(10,52),(16,77),(27,98),(48,168)])
    track("Counter","2H_Melee_Attack_Chop","Counter",[(0,0),(17,20),(22,31),(25,41),(30,54),(49,108)])
    root = Path(bpy.data.filepath).parents[2]
    target = root / "Source/Fellwater/KitCuts.inl"
    target.write_text("// Kay Lousberg, KayKit Adventurers 1.0 (CC0). Exported by Tools/kaykit_duel.py.\n"
                      + "\n".join(tables), encoding="utf-8")


previous = anim.action, anim.use_nla, scene.frame_current
try:
    anim.use_nla = False
    anim.action = bpy.data.actions["2H_Melee_Idle"]
    anim.action_slot = anim.action.slots[0]
    base = ready(*sample(0))
    export()
finally:
    anim.action, anim.use_nla, frame = previous
    scene.frame_set(frame)
