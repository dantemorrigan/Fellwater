"""Extract one hinged leaf from Hearth/Blackspire.fbx with Blender's Python.

Run with Blender's bundled python.exe. This only reads the existing export.
Edit the Portcullis object in Hearth/Blackspire.blend to change the carvings.
"""
import sys
from pathlib import Path
from struct import pack
from types import ModuleType

import numpy as np

# Blender's offline FBX reader is independent of bpy. Load only its package
# path so the exporter can run without opening a second Blender session.
reader = ModuleType("io_scene_fbx")
reader.__path__ = [str(Path(sys.executable).parents[2] / "scripts/addons_core/io_scene_fbx")]
sys.modules[reader.__name__] = reader
from io_scene_fbx.parse_fbx import parse

root = Path(__file__).resolve().parents[2]


def child(group, name):
    return next(node for node in group.elems if node.id == name)


def values(group, field, columns):
    return np.asarray(child(group, field).props[0]).reshape((-1, columns))


def load():
    document, _ = parse(str(root / "ArtSource/Hearth/Blackspire.fbx"))
    mesh = next(node for node in child(document, b'Objects').elems
                if node.id == b'Geometry' and node.props[1].startswith(b'Portcullis'))
    triangles = values(mesh, b'PolygonVertexIndex', 3)
    assert np.all(triangles[:, 2] < 0)
    triangles[:, 2] ^= -1

    def layer(name, data, index, channels):
        group = child(mesh, name)
        return values(group, data, channels)[values(group, index, 3)]

    position = values(mesh, b'Vertices', 3)[triangles]
    normal = layer(b'LayerElementNormal', b'Normals', b'NormalsIndex', 3)
    uv = layer(b'LayerElementUV', b'UV', b'UVIndex', 2)
    uv[:, :, 1] = 1 - uv[:, :, 1]
    paint = layer(b'LayerElementColor', b'Colors', b'ColorIndex', 4)
    slots = values(child(mesh, b'LayerElementMaterial'), b'Materials', 1).ravel()
    return position, normal, uv, paint, slots


def leaf(position, slots):
    # Keep the oak, iron scrolls, studs, hinges and ring on the +Y leaf.
    # Select complete material runs so long edges are not sliced by a box.
    chosen = []
    for run in np.split(np.arange(len(slots)), np.flatnonzero(np.diff(slots)) + 1):
        mat = slots[run[0]]
        lower = position[run].min(axis=(0, 1))
        upper = position[run].max(axis=(0, 1))
        if mat == 5:
            boards = run[position[run, :, 1].min(axis=1) >= -17.01]
            y = position[boards, :, 1]
            # Narrow the gaps in the boards and split the centre stile.
            center = np.rint(y / 37.8) * 37.8
            position[boards, :, 1] = np.maximum(.55, center + (y - center) * 1.091)
            chosen.extend(boards)
        elif mat == 4 and len(run) == 42 and np.isclose(upper[1], 420.):
            straps = run[position[run, :, 1].max(axis=1) > 0]
            position[straps, :, 1] = np.clip(position[straps, :, 1], .68, 394.)
            chosen.extend(straps)
        elif mat in (2, 4) and lower[1] >= 16.9 and upper[1] < 411 and upper[2] < 1250 and upper[0] < -9:
            chosen.extend(run)
    # The castle is a single closed Nanite mesh. Seat the working leaves
    # ahead of its fixed backing, with clearance for 2 degrees of movement.
    position[chosen, :, 0] -= 31
    position[chosen, :, 1] -= 394
    return np.array(chosen)


def write():
    position, normal, uv, paint, slots = load()
    selected = leaf(position, slots)
    data = bytearray(b'FWG1')
    for slot in (5, 4, 2):
        faces = selected[slots[selected] == slot]
        if len(faces) < 100:
            raise ValueError("Check the Portcullis material slots and hinge positions")
        # Preserve the FBX normals, weathering paint and hand-authored scan UVs.
        corners = np.concatenate((position[faces], normal[faces], uv[faces], paint[faces]), axis=2)
        vertices, indices = np.unique(corners.reshape((-1, 12)), axis=0, return_inverse=True)
        data.extend(pack('<ii', len(vertices), indices.size))
        data.extend(vertices.astype('<f4').tobytes())
        data.extend(indices.astype('<i4').tobytes())
        print(f"Slot {slot}: {len(vertices)} vertices, {len(faces)} triangles")
    out = root / "Content/Epilogue/Portcullis.bin"
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_bytes(data)


if __name__ == "__main__":
    write()
