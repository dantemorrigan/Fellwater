"""Export the active Saloon.blend shot as rigid mesh tracks for FFellSedan.

Run from Blender's Text Editor after saving the working file. One Blender
unit is one centimetre. Each empty with a 'drive' property owns its direct
mesh and text children. Other empties can serve as parents for animation.
The origin of each exported group is its rotation pivot. Edit the empties'
actions in the Dope Sheet and keep their scale at one.
"""
from array import array
from pathlib import Path
from struct import Struct, pack

import bpy
from mathutils import Vector


TRACK = Struct('<7f')
VERTEX = Struct('<8f4B')
MIRRORS = {'MirrorL', 'MirrorR', 'MirrorCabin'}


def corner(position, normal, material, uv, rgb, alpha=255):
    # Y changes sign as we move from Blender to the UE car frame.
    x, y, z = position
    nx, ny, nz = normal
    params = uv if uv is not None else (material.roughness, material.metallic)
    return VERTEX.pack(x, -y, z, nx, -ny, nz, *params, *rgb, alpha)


def triangles(group, graph):
    table = {}
    indices = array('I')
    for child in group.children:
        if child.type not in ('MESH', 'FONT', 'CURVE'):
            continue
        obj = child.evaluated_get(graph)
        mesh = obj.to_mesh()
        try:
            mat = group.matrix_world.inverted() @ obj.matrix_world
            basis = mat.to_3x3().inverted().transposed()
            mesh.calc_loop_triangles()
            normals = mesh.corner_normals
            # Upholstery carries an extra strip UV instead of its common finish.
            strip = mesh.uv_layers.get('Seat emboss') if group.name == 'Leather' else None
            uv = mesh.uv_layers.active if group.name in MIRRORS else strip
            paint = mesh.color_attributes.get('Patina')
            if paint:
                colors = [tuple(round(c*255) for c in v.color_srgb[:3]) for v in paint.data]
            for tri in mesh.loop_triangles:
                material = mesh.materials[tri.material_index]
                for k in tri.loops:
                    index = mesh.loops[k].vertex_index
                    co = mat @ mesh.vertices[index].co
                    normal = (basis @ normals[k].vector).normalized()
                    tex = uv.data[k].uv if uv else None
                    rgb = colors[index] if paint else material['rgb']
                    item = corner(co, normal, material, tex, rgb, 254 if strip else 255)
                    indices.append(table.setdefault(item, len(table)))
        finally:
            obj.to_mesh_clear()
    return table, indices


def sample(scene, groups):
    tracks = {g.name: bytearray() for g in groups}
    for frame in range(scene.frame_end + 1):
        scene.frame_set(frame)
        for g in groups:
            pos, q, scale = g.matrix_world.decompose()
            if (scale - Vector((1, 1, 1))).length > .001:
                raise ValueError(f'Apply scale to {g.name} before export')
            tracks[g.name].extend(TRACK.pack(pos.x, -pos.y, pos.z, -q.x, q.y, -q.z, q.w))
    return tracks


def export(path):
    scene = bpy.context.scene
    if scene.render.fps != 30 or scene.frame_start != 0:
        raise ValueError('The shot must open at frame 0 and play at 30 fps')
    groups = sorted([o for o in scene.objects if o.get('drive')], key=lambda o: o.name)
    previous = scene.frame_current
    try:
        tracks = sample(scene, groups)
        scene.frame_set(0)
        graph = bpy.context.evaluated_depsgraph_get()
        payload = bytearray(pack('<4sii', b'CAR1', len(groups), scene.frame_end + 1))
        count = 0
        for g in groups:
            vertices, indices = triangles(g, graph)
            if len(g.name) > 31 or (g.name != 'Eye' and not vertices):
                raise ValueError(f'Bad export group {g.name}')
            payload.extend(pack('<32sii', g.name.encode('ascii'), len(vertices), len(indices)))
            payload.extend(b''.join(vertices))
            payload.extend(indices.tobytes())
            payload.extend(tracks[g.name])
            count += len(indices) // 3
        path.parent.mkdir(exist_ok=True, parents=True)
        path.write_bytes(payload)
        print(f'{path.name}: {len(groups)} parts, {count} triangles, {len(payload)} bytes')
    finally:
        scene.frame_set(previous)


if __name__ == '__main__':
    project = Path(bpy.data.filepath).parents[2]
    export(project / 'Content' / 'Drive' / 'Sedan.bin')
