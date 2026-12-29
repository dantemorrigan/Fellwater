"""Export the fitted Traveler.blend to the Blackwater first-person rig.

Run from the Text Editor with the Blender file open. Keep the character
facing -Y, with +X on his left. Frame rates follow the scene's time base.
"""
from array import array
from math import floor
from pathlib import Path
from struct import Struct, pack

import bpy
from mathutils import Matrix, Vector


AXES = Matrix(((0, -1, 0), (-1, 0, 0), (0, 0, 1)))
VERTEX = Struct('<11f12B')
BONES = (
    'Hips', 'Spine02', 'Spine01', 'Spine',
    'LeftUpLeg', 'LeftLeg', 'LeftFoot', 'LeftToeBase',
    'RightUpLeg', 'RightLeg', 'RightFoot', 'RightToeBase',
    'LeftShoulder', 'LeftArm', 'LeftForeArm', 'LeftHand',
    'RightShoulder', 'RightArm', 'RightForeArm', 'RightHand',
)


def skin_weights(vertex, lookup):
    pairs = sorted(((w.weight, lookup[w.group]) for w in vertex.groups
                    if w.weight > .002 and w.group in lookup), reverse=True)[:4]
    if not pairs:
        pairs = [(1., 3)]
    pairs += [(0., 0)] * (4 - len(pairs))
    total = sum(w for w, _ in pairs)
    weights = [round(255 * w / total) for w, _ in pairs]
    weights[0] += 255 - sum(weights)
    return tuple(i for _, i in pairs) + tuple(weights)


def sections(body):
    lookup = {g.index: BONES.index(g.name) for g in body.vertex_groups if g.name in BONES}
    data = body.data
    data.calc_loop_triangles()
    data.calc_tangents()
    uv = data.uv_layers.active
    transform = body.matrix_world
    rotation = AXES @ transform.to_quaternion().to_matrix()
    positions = [AXES @ (transform @ v.co) * 100 for v in data.vertices]
    normals = [rotation @ v.normal for v in data.vertices]
    weights = [skin_weights(v, lookup) for v in data.vertices]
    groups = [({}, array('I')) for _ in range(3)]
    for tri in data.loop_triangles:
        center = sum((positions[i] for i in tri.vertices), Vector()) / 3
        # The collar and shoulder caps rise to 157 cm. The jaw starts
        # above 159 cm. Only remove the head from the first-person copy.
        if center.z > 157.7:
            continue
        # Split at the elbows. The game can switch to a cuff-only index
        # buffer without changing weights or UVs at the seam.
        arm = abs(center.y) > 36 and center.z > 72
        vertices, indices = groups[(1 if center.y < 0 else 2) if arm else 0]
        for loop_index in tri.loops:
            loop = data.loops[loop_index]
            vi = loop.vertex_index
            p = positions[vi]
            tangent = rotation @ loop.tangent
            u, v = uv.data[loop_index].uv
            # Preserve boot leather, tint the faded denim back towards black.
            dye = (134, 142, 154) if 16 < p.z < 99 and abs(p.y) < 24 else (255, 255, 255)
            key = (vi, round(u, 6), round(v, 6), loop.bitangent_sign)
            if key not in vertices:
                encoded = VERTEX.pack(*p, *normals[vi], *tangent, u, 1-v, *dye,
                                      int(loop.bitangent_sign < 0), *weights[vi])
                vertices[key] = (len(vertices), encoded)
            indices.append(vertices[key][0])
    data.free_tangents()
    return groups


def pose_track(rig, scene, action):
    rig.animation_data.action = action
    if len(action.slots):
        rig.animation_data.action_slot = action.slots[0]
    a, b = action.frame_range
    count = round(b-a)
    assert 2 <= count <= 256, (action.name, count)
    stream = bytearray(pack('<i', count))
    rest = rig.matrix_world.copy()
    for frame in range(count):
        t = a + frame * (b - a) / count
        scene.frame_set(floor(t), subframe=t-floor(t))
        world = rig.matrix_world
        for name in BONES:
            posed = world @ rig.pose.bones[name].matrix
            bind = rest @ rig.data.bones[name].matrix_local
            rotation = AXES @ (posed @ bind.inverted()).to_quaternion().to_matrix() @ AXES.transposed()
            q = rotation.to_quaternion().normalized()
            p = AXES @ posed.translation * 100
            stream.extend(pack('<7f', *p, q.x, q.y, q.z, q.w))
    return stream


def export(path):
    body = bpy.data.objects['Traveler']
    rig = body.find_armature()
    scene = bpy.context.scene
    current = rig.animation_data.action
    frame = scene.frame_current
    stream = bytearray(pack('<4si', b'FW01', len(BONES)))
    try:
        for name in BONES:
            point = rig.matrix_world @ rig.data.bones[name].head_local
            stream.extend(pack('<3f', *(AXES @ point * 100)))
        for clip in ('Idle', 'Walk', 'Run'):
            stream.extend(pose_track(rig, scene, bpy.data.actions[clip]))
        for vertices, indices in sections(body):
            print(len(vertices), 'vertices,', len(indices)//3, 'triangles')
            stream.extend(pack('<ii', len(vertices), len(indices)))
            stream.extend(b''.join(packed for _, packed in vertices.values()))
            stream.extend(indices.tobytes())
        path.write_bytes(stream)
        print(path.name, len(stream), 'bytes')
    finally:
        rig.animation_data.action = current
        if current and len(current.slots):
            rig.animation_data.action_slot = current.slots[0]
        scene.frame_set(frame)


if __name__ == '__main__':
    root = Path(bpy.data.filepath).parents[2]
    export(root / 'Content' / 'Forest' / 'Traveler.bin')
