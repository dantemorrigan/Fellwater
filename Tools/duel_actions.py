"""Export the two grip actions from ArtSource/Knight/Duel.blend in Blender at 100 fps."""
import bpy
from pathlib import Path


def export_curves():
    lines = ["// Duel.blend, Tools/duel_actions.py. World axes relative to the player's feet."]
    for name, table in [('Last vigil', 'Vigil'), ('Iron verdict', 'Verdict')]:
        action = bpy.data.actions[name]
        curves = action.layers[0].strips[0].channelbag(action.slots[0]).fcurves
        lines.append('constexpr FDuelKey ' + table + '[] = {')
        end = int(action.frame_range[1])
        frames = set(range(0, end, 3))
        frames.update(round(key.co.x) for key in curves[0].keyframe_points)
        for frame in sorted(frames):
            def values(path, count):
                return [curves.find(path, index=i).evaluate(frame) for i in range(count)]
            x, y, z = values('location', 3)
            w, a, b, c = values('rotation_quaternion', 4)
            turn, = values('["torso"]', 1)
            row = (frame, x, -y, z, -a, b, -c, w, turn)
            lines.append('\t{' + ', '.join('{:g}'.format(round(v, 6)) for v in row) + '},')
        lines.append('};')
    return '\n'.join(lines)


if __name__ == '__main__':
    root = Path(bpy.data.filepath).parents[2]
    (root / 'Source/Fellwater/DuelActions.inl').write_text(export_curves() + '\n', encoding='utf-8')
