"""Bake the Driver.blend hand rigs and merge the fitted tracks into the sedan shot.

Run in Blender's Text Editor. Export Saloon.blend first if the cabin has changed.
The base car stays byte-identical outside the driver's fitted take.
"""
from array import array
from pathlib import Path
from struct import pack, unpack_from

import bpy
import numpy as np


HANDS = ('L_Skin', 'R_Skin', 'SkinFlashlight', 'SkinReach')
LAMP = ('TorchHeld', 'BeltLight')
DRIVE = 56  # Gameplay cuts at 1.82 seconds.
DRAW = 9
TAKE = 22
FREE = (245, 255)
FITTED = (*HANDS, *LAMP, 'L_Coat', 'R_Coat', 'L_Shoulder', 'R_Shoulder',
          'Eye', 'Key', 'Flashlight', 'Reach')
OLD_HANDS = {'L_Palm', 'L_Thumb', 'L_Fingers', 'R_Palm', 'R_Thumb', 'R_Fingers'}


def read_car(path):
    data = path.read_bytes()
    magic, count, frames = unpack_from('<4sii', data)
    if magic != b'CAR1' or frames != 235:
        raise ValueError('Expected the 235-frame CAR1 shot. Check Git LFS.')
    groups = {}
    pos = 12
    for _ in range(count):
        label, vertices, indices = unpack_from('<32sii', data, pos)
        name = label.rstrip(b'\0').decode('ascii')
        end = pos + 40 + 36*vertices + 4*indices + 28*frames
        if name not in OLD_HANDS:
            groups[name] = data[pos:end]
        pos = end
    if pos != len(data) or 'Steer' not in groups:
        raise ValueError('Incomplete sedan shot')
    return groups, frames


def uv_indices(mesh):
    mesh.calc_loop_triangles()
    uv = mesh.uv_layers.active
    table = {}
    indices = array('I')
    for tri in mesh.loop_triangles:
        for corner in tri.loops:
            u, v = uv.data[corner].uv
            item = (mesh.loops[corner].vertex_index, round(u, 6), round(1-v, 6))
            indices.append(table.setdefault(item, len(table)))
    return table, indices


def sample(mesh, mapping):
    xyz = np.empty((len(mesh.vertices), 3), dtype='<f4')
    normal = np.empty_like(xyz)
    mesh.vertices.foreach_get('co', xyz.ravel())
    mesh.vertices.foreach_get('normal', normal.ravel())
    out = np.column_stack((xyz, normal))[mapping]
    out[:, [1, 4]] *= -1
    if not np.isfinite(out).all():
        raise ValueError(mesh.name)
    return out


def bake(root, scene):
    folder = root / 'Content/Drive'
    car = folder / 'Sedan.bin'
    groups, frames = read_car(car)
    helpers = {'__name__': 'cabin'}
    source = root / 'Tools/drive_art_export.py'
    exec(compile(source.read_bytes(), str(source), 'exec'), helpers)
    scene.frame_set(0)
    graph = bpy.context.evaluated_depsgraph_get()
    tracks = {name: bytearray() for name in FITTED}
    clips = {name: bytearray() for name in HANDS}
    objects, mappings = {}, {}
    for name in FITTED:
        group = scene.objects[name]
        if name in HANDS + LAMP:
            obj = (scene.objects['Wrist • '+name] if name in HANDS
                   else next(child for child in group.children if child.type == 'MESH'))
            objects[name] = obj
            mesh = obj.evaluated_get(graph).data
            uv, indices = uv_indices(mesh)
            mappings[name] = np.array([i for i, u, v in uv])
            points = sample(mesh, mappings[name])
            vertices = [pack('<8f4B', *p, u, v, 255, 255, 255, 255)
                        for p, (_, u, v) in zip(points, uv)]
        else:
            vertices, indices = helpers['triangles'](group, graph)
        groups[name] = (pack('<32sii', name.encode('ascii'), len(vertices), len(indices))
                        + b''.join(vertices) + indices.tobytes())

    for frame in (*range(frames), *FREE):
        scene.frame_set(frame)
        graph = bpy.context.evaluated_depsgraph_get()
        if frame < frames:
            for name in FITTED:
                p, q, scale = scene.objects[name].matrix_world.decompose()
                tracks[name].extend(pack('<7f', p.x, -p.y, p.z, -q.x, q.y, -q.z, q.w))
        for name, limit in zip(HANDS, (DRIVE, DRIVE, DRAW, TAKE)):
            free = frame in FREE and name in HANDS[:2]
            if frame >= limit and not free:
                continue
            mesh = objects[name].evaluated_get(graph).data
            points = sample(mesh, mappings[name])
            if free:
                # The two loose poses live in the wrist frame, not the wheel pivot.
                wrist = scene.objects[name[0]+'_FBX joints'].data.bones[name[0]+'_wrist'].head_local
                points[:, :3] -= (wrist.x, -wrist.y, wrist.z)
            clips[name].extend(points.tobytes())

    for name, track in tracks.items():
        groups[name] += track
    sheet = pack('<4s7i', b'FNG2', DRIVE, DRAW, TAKE, *(len(mappings[n]) for n in HANDS))
    sheet += b''.join(clips.values())
    shot = pack('<4sii', b'CAR1', len(groups), frames)
    shot += b''.join(groups[n] for n in sorted(groups))
    (folder / 'Hands/Fingers.bin').write_bytes(sheet)
    car.write_bytes(shot)
    print(f'{len(groups)} groups, {len(sheet)} bytes of driver animation')


def export():
    path = Path(bpy.data.filepath)
    scene = bpy.context.scene
    if path.name != 'Driver.blend' or scene.render.fps != 30:
        raise ValueError('Open the fitted Driver.blend at 30 fps')
    previous = scene.frame_current
    hidden = [o for o in scene.objects if o.hide_get() and o.parent and o.parent.name in HANDS + LAMP]
    try:
        for obj in hidden:
            obj.hide_set(False)
        bake(path.parents[3], scene)
    finally:
        for obj in hidden:
            obj.hide_set(True)
        scene.frame_set(previous)


if __name__ == '__main__':
    export()
