"""Run in Blender with ArtSource/Knight/Fellwater.blend open, then build FellwaterEditor.

Samples the sword actions into Source/Fellwater/FellCuts.inl. Edit the curves
in Blender and run this again. The table is never edited by hand.
"""

from math import asin, atan2, degrees, radians
from pathlib import Path

import bpy
from mathutils import Quaternion, Vector

EYE = 163
RESTING_HEIGHT = {'Upper socket': 6.14, 'Lower socket': -4.46}
# Action, table, frames between rows and first frame. A linked cut starts two
# frames early, while the previous one is still handing over.
TABLES = (
    ('Forehand', 'Forehand', 2, 0),
    ('Backhand', 'Backhand', 2, -2),
    ('Descending', 'Descending', 2, -2),
    ('HighCut', 'HighCut', 2, 0),
    ('Rising', 'Rising', 2, -2),
    ('Riposte', 'Riposte', 2, 0),
    ('Diagonal guard', 'RaiseGuard', 4, 0),
    ('Walk', 'WalkingGrip', 4, 0),
    ('Settle', 'SettleGrip', 4, 0),
    ('Regrip', 'ShiftGrip', 4, 0),
)
HEADER = '''// Generated from ArtSource/Knight/Fellwater.blend by Tools/sword_cuts.py. Edit the actions there.
// Frame at 100 fps, grip centre from the eyes (cm), elevation, yaw, edge and torso (degrees).
// Hands: upper/lower yaw, upper/lower pitch, right and left elbow guides in the walker's frame (cm),
// then how far each palm creeps along the wrap (cm) and how firmly it closes (0 to 1).
'''


class Track:
    """The curves of one object in one action."""

    def __init__(self, action, name):
        slot = next((s for s in action.slots if s.identifier == 'OB' + name), None)
        bag = slot and action.layers[0].strips[0].channelbag(slot)
        if not bag:
            raise ValueError(f'{action.name} has no keys for {name}')
        self.label = f'{action.name}, {name}'
        self.curves = bag.fcurves

    def value(self, frame, path, index=0):
        curve = self.curves.find(path, index=index)
        if not curve:
            raise ValueError(f'{self.label}: {path}[{index}] is not keyed')
        return curve.evaluate(frame)

    def location(self, frame):
        """Unreal's Y points right."""
        x, y, z = (self.value(frame, 'location', i) for i in range(3))
        return [x, -y, z]

    def rotation(self, frame):
        w, x, y, z = (self.value(frame, 'rotation_quaternion', i) for i in range(4))
        return Quaternion((w, -x, y, -z)).normalized()


def turned(yaw, pitch):
    return Quaternion((0, 0, 1), yaw) @ Quaternion((0, 1, 0), pitch)


def blade(row):
    elevation, yaw, edge = map(radians, row[4:7])
    return turned(yaw, radians(90) - elevation) @ Quaternion((0, 0, 1), edge)


def near(angle, last):
    return angle + 360 * round((last - angle) / 360)


def blade_angles(rotation, last):
    """Elevation, yaw and edge. Two sets describe every pose, so stay with the closer one."""
    point = rotation @ Vector((0, 0, 1))
    elevation = asin(max(-1, min(1, point.z)))
    yaw = atan2(point.y, point.x)
    roll = turned(yaw, radians(90) - elevation).inverted() @ rotation
    angles = [degrees(elevation), degrees(yaw), degrees(2 * atan2(roll.z, roll.w))]
    if last is None:
        return angles[:2] + [near(angles[2], 0)]
    flipped = [180 - angles[0], angles[1] + 180, angles[2] + 180]
    choices = [[near(a, b) for a, b in zip(option, last)] for option in (angles, flipped)]
    return min(choices, key=lambda option: sum(abs(a - b) for a, b in zip(option, last)))


def palm_angles(rotation, last, label):
    knuckles = rotation @ Vector((1, 0, 0))
    yaw, pitch = atan2(knuckles.y, knuckles.x), asin(max(-1, min(1, knuckles.z)))
    twist = turned(yaw, -pitch).inverted() @ rotation
    if abs(near(degrees(2 * atan2(twist.x, twist.w)), 0)) > 1:
        raise ValueError(f'{label}: a palm turns around the hilt and tilts along it, but never rolls on its fingers')
    return near(degrees(yaw), last), degrees(pitch)


def sample(action, step, first):
    grip, upper, lower, right, left = (
        Track(action, name) for name in ('Grip centre', 'Upper socket', 'Lower socket', 'Right elbow', 'Left elbow'))
    end = int(action.frame_range[1])
    frames = [*range(first, end - step // 2, step), end]
    # Unwrap every action on the same side of the close guard. The support
    # palm crosses 180 degrees on the return from the opposite shoulder.
    rows, angles, yaws = [], None, [-99, 121]
    for frame in frames:
        x, y, z = grip.location(frame)
        angles = blade_angles(grip.rotation(frame), angles)
        palms = [palm_angles(track.rotation(frame), yaw, f'{track.label} at {frame}')
                 for track, yaw in zip((upper, lower), yaws)]
        yaws = [yaw for yaw, _ in palms]
        creep = [track.value(frame, 'location', 2) - height
                 for track, height in zip((upper, lower), RESTING_HEIGHT.values())]
        hold = [track.value(frame, '["hold"]') for track in (upper, lower)]
        rows.append([frame, x, y, z - EYE, *angles, grip.value(frame, '["torso"]'),
                     *yaws, *(pitch for _, pitch in palms), *right.location(frame), *left.location(frame), *creep, *hold])
    return rows


def write_row(row):
    v = [f'{round(value, 2) + 0:g}' for value in row]
    return (f'\t{{{", ".join(v[:8])}, {{{", ".join(v[8:12])}, {{{", ".join(v[12:15])}}}, '
            f'{{{", ".join(v[15:18])}}}, {", ".join(v[18:])}}}}},')


def export():
    tables = {table: sample(bpy.data.actions[action], step, first) for action, table, step, first in TABLES}
    # Linked strokes take over directly. The support hand must be seated before
    # the hand-off and stay on the same part of the leather through it.
    for source, frame, target in [('Forehand', 70, 'Backhand'), ('Backhand', 65, 'Descending'),
                                  ('HighCut', 118, 'Rising')]:
        before = tables[source]
        after = tables[target]
        seam = [r for r in before if abs(r[0] - frame) <= 2] + [r for r in after if 0 <= r[0] <= 2]
        for i, hand in [(18, 'upper'), (19, 'lower')]:
            offsets = [r[i] for r in seam]
            if max(offsets) - min(offsets) > .02:
                raise ValueError(f'{source} to {target}: {hand} hand slides at frame {frame}')
    rest = tables['Forehand'][0]
    for name, rows in tables.items():
        last = rows[-1]
        moved = max(abs(a - b) for a, b in zip(last[1:4] + last[7:], rest[1:4] + rest[7:]))
        rolled = degrees(blade(last).rotation_difference(blade(rest)).angle) % 360
        if name != 'WalkingGrip' and (moved > .05 or min(rolled, 360 - rolled) > .1):
            raise ValueError(f'{name} must end in the resting hold')
    text = '\n'.join(f'const FKeyPose {name}[] = {{\n' + '\n'.join(map(write_row, rows)) + '\n};\n' for name, rows in tables.items())
    path = Path(bpy.data.filepath).parents[2] / 'Source/Fellwater/FellCuts.inl'
    path.write_text(HEADER + text, encoding='utf-8')
    print('SWORD CUTS', {name: len(rows) for name, rows in tables.items()})


if __name__ == '__main__':
    export()
