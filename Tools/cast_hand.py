"""Run in Blender with ArtSource/Knight/Cast.blend open, then build FellwaterEditor."""

from math import degrees

import bpy
from mathutils import Vector


def palm_channels(bones):
    """Use rotations only. Scaling the parent also scales the metal fingertip."""
    digits = ('Index', 'Middle', 'Ring', 'Little')
    if any((b.scale - Vector((1, 1, 1))).length > 1e-4 or b.location.length > 1e-4
           for b in bones if b.bone.use_deform):
        raise ValueError('Use the metacarpals and thumb rotation to fit a grip')
    return (-degrees(bones['Thumb1'].rotation_euler.x),
            [-degrees(bones[n + 'Meta'].rotation_euler.z) for n in digits])


def export_glove(path):
    """Export in the same unmirrored centimetre space as the hilt."""
    context = bpy.context
    source = bpy.data.objects['SK_Reach']
    armature = bpy.data.objects['Fingers']
    scene = bpy.data.scenes.new('Gauntlet export')
    scene.unit_settings.scale_length = .01
    old = context.window.scene
    rig = bpy.data.objects.new('HandRig', armature.data.copy())
    mesh = bpy.data.objects.new('SK_Gauntlet', source.data)
    try:
        scene.collection.objects.link(rig)
        scene.collection.objects.link(mesh)
        mesh.parent = rig
        mesh.modifiers.new('Fingers', 'ARMATURE').object = rig
        context.window.scene = scene
        for obj in (rig, mesh):
            obj.select_set(True)
        context.view_layer.objects.active = rig
        result = bpy.ops.export_scene.fbx(
            filepath=str(path), use_selection=True, add_leaf_bones=False,
            use_armature_deform_only=True, use_mesh_modifiers=False,
            axis_forward='-Y', axis_up='Z', bake_anim=False, mesh_smooth_type='FACE')
        if 'FINISHED' not in result:
            raise RuntimeError('FBX export failed')
    finally:
        context.window.scene = old
        bpy.data.objects.remove(mesh, do_unlink=True)
        data = rig.data
        bpy.data.objects.remove(rig, do_unlink=True)
        bpy.data.armatures.remove(data)
        bpy.data.scenes.remove(scene)


def sample_cast():
    scene = bpy.data.objects['Fingers'].users_scene[0]
    rig = scene.objects['Fingers']
    socket = scene.objects['Fire socket']
    bones = rig.pose.bones
    if scene.render.fps != 100 or scene.timeline_markers['Launch'].frame != 167:
        raise ValueError('The game releases the spell 0.27 seconds after frame 140.')

    def cm(v):
        return v.y * 100, v.x * 100, v.z * 100

    def row(values):
        return '{' + ', '.join(f'{round(v, 2) + 0:g}' for v in values) + '}'

    def digits():
        values = []
        for name in ('Index', 'Middle', 'Ring', 'Little', 'Thumb'):
            joints = [bones[name + str(n)].rotation_euler for n in (1, 2, 3)]
            values.append('FVector4' + row([-degrees(h.z) for h in joints] + [degrees(joints[0].y)]))
        return '{' + ', '.join(values) + '}'

    def wrist():
        r = rig.rotation_euler
        return [row(cm(rig.location)), row((-degrees(r.y), 90 - degrees(r.z), degrees(r.x)))]

    # Sample the slower preparation at 25 Hz and the flick at 50 Hz.
    result = ['// Cast.blend via Tools/cast_hand.py. Eye space, cm and degrees.',
              'const FCastingKey CastingKeys[] = {']
    frames = list(range(0, 140, 4)) + list(range(140, 209, 2)) + [167]
    previous = scene.frame_current
    try:
        for frame in sorted(frames):
            scene.frame_set(frame)
            roll, arch = palm_channels(bones)
            parts = [str(frame), *wrist(), row(cm(socket.location)), f'{roll:.3f}', 'FVector4' + row(arch), digits()]
            result.append('\t{' + ', '.join(parts) + '},')
        scene.frame_set(scene.timeline_markers['Torch return'].frame)
        roll, arch = palm_channels(bones)
        palm = [result[0], 'const FPourKey ReturnPalm = {3.61, ' + ', '.join(wrist()) + ', .96};',
                f'constexpr double ReturnRoll = {roll:.3f};',
                'const FVector4 ReturnArch' + row(arch) + ';',
                'const FVector4 ReturnDigits[5] = ' + digits() + ';', '']
    finally:
        scene.frame_set(previous)
    return '\n'.join(result + ['};', '']), '\n'.join(palm)


def sample_pickup():
    """Keep the grip in wrist space so interpolation cannot slide it around the cube."""
    rig = bpy.data.objects['Cube hand']
    scene = rig.users_scene[0]
    pivot = scene.objects['Grip pivot']
    bones = rig.pose.bones
    previous = scene.frame_current
    rows = ['// Cast.blend via Tools/cast_hand.py. Seconds, cm and degrees.',
            'const FCubeKey CubeKeys[] = {']

    def row(values):
        return '{' + ', '.join(f'{round(v, 3) + 0:g}' for v in values) + '}'

    def samples(obj, step):
        action = obj.animation_data.action
        curves = action.layers[0].strips[0].channelbags[0].fcurves
        return {int(k.co.x) for curve in curves for k in curve.keyframe_points} | set(range(0, end, step))

    end = scene.timeline_markers['Inspect'].frame
    contact = scene.timeline_markers['Contact'].frame
    release = scene.timeline_markers['Release'].frame
    if rig.parent != pivot or scene.render.fps != 100:
        raise ValueError('Cube hand must be attached to Grip pivot at 100 fps.')
    try:
        for frame in sorted(samples(pivot, 4) | samples(rig, 8)):
            scene.frame_set(frame)
            x, y, z = pivot.location * 100
            offset = rig.rotation_quaternion.inverted() @ (rig.location * 100)
            r = (pivot.rotation_euler.to_quaternion() @ rig.rotation_quaternion).to_euler('XYZ')
            angles = (-degrees(r.y), 90 - degrees(r.z), degrees(r.x))
            wrist = (offset.x, -offset.y, offset.z)
            rows.append(f'\t{{{frame / 100:g}, {row((y, x, z))}, {row(angles)}, {row(wrist)}}},')

        rows.extend(['};', '', 'const FCubeGrip GripKeys[] = {'])
        for frame in sorted(samples(rig, 6)):
            if contact < frame < release:
                continue
            scene.frame_set(frame)
            fingers = []
            for name in ('Index', 'Middle', 'Ring', 'Little', 'Thumb'):
                joints = [bones[name + str(n)].rotation_euler for n in (1, 2, 3)]
                fingers.append('FVector4' + row([-degrees(j.z) for j in joints] + [degrees(joints[0].y)]))
            roll, arch = palm_channels(bones)
            rows.append(f'\t{{{frame / 100:g}, {{{", ".join(fingers)}}}, {roll:.3f}, FVector4{row(arch)}}},')
    finally:
        scene.frame_set(previous)
    return '\n'.join(rows + ['};', ''])


def sample_grips():
    """The hilt lies 0, 15 and 30 degrees across the palm; a loose hand opens from the middle pose."""
    def digits(name):
        action = bpy.data.actions[name]
        curves = action.layers[0].strips[0].channelbag(action.slots[0]).fcurves
        angle = {(c.data_path.split('"')[1], c.array_index): degrees(c.keyframe_points[0].co.y) for c in curves}
        if abs(angle['Thumb1', 0]) > .01:
            raise ValueError(f'{name}: the grip keeps the thumb roll at zero')
        return [[-angle[digit + str(n), 2] for n in (1, 2, 3)] + [angle[digit + '1', 1]]
                for digit in ('Index', 'Middle', 'Ring', 'Little', 'Thumb')]

    def row(values):
        return 'FVector4{' + ', '.join(f'{round(v, 1) + 0:g}' for v in values) + '}'

    grips = [digits(name) for name in ('21  Longsword straight', '22  Longsword diagonal', '23  Longsword long')]
    loose = [[a - b for a, b in zip(*pair)] for pair in zip(digits('24  Longsword loosened'), grips[1])]
    rows = ['// Cast.blend pose library via Tools/cast_hand.py. Degrees from the closed fist.',
            'const FVector4 GripDigits[3][5] = {']
    rows.extend('\t{' + ', '.join(map(row, grip)) + '},' for grip in grips)
    return '\n'.join(rows + ['};', 'const FVector4 LooseDigits[5] = {' + ', '.join(map(row, loose)) + '};', ''])


def export_tracks():
    # Only the visible scene is guaranteed to have an evaluated dependency graph.
    window = bpy.context.window
    previous = window.scene
    try:
        window.scene = bpy.data.objects['Fingers'].users_scene[0]
        cast, palm = sample_cast()
        window.scene = bpy.data.objects['Cube hand'].users_scene[0]
        pickup = sample_pickup()
    finally:
        window.scene = previous
    if len(set(row.split(',', 1)[1] for row in cast.splitlines() if row.startswith('\t'))) < 20:
        raise ValueError('Casting action is not being evaluated')
    from pathlib import Path
    source = Path(bpy.data.filepath).parents[2] / 'Source/Fellwater'
    (source / 'FellCastHand.inl').write_text(cast, encoding='utf-8')
    (source / 'FellTorchPalm.inl').write_text(palm, encoding='utf-8')
    (source / 'FellCubeHand.inl').write_text(pickup, encoding='utf-8')
    (source / 'FellGripHand.inl').write_text(sample_grips(), encoding='utf-8')


if __name__ == '__main__':
    from pathlib import Path
    export_tracks()
    export_glove(Path(bpy.data.filepath).with_name('SK_Gauntlet.fbx'))
