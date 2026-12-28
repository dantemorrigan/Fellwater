"""Run with Blender 5.3 -b ArtSource/Hollow/Hollow.blend -P Tools/hollow_export.py.
Operate only on Blender's in-memory copy. Do not save over the shared review scenes.
"""
import json
import math
from pathlib import Path
import sys

import bpy
from mathutils import Matrix

root = Path(__file__).resolve().parents[1]
output = root / 'ArtSource/Hollow/Unreal'
scene = bpy.data.scenes['00  All motions']
bpy.context.window.scene = scene
rig = scene.objects['Hollow']
parts = [scene.objects['Hide'], scene.objects['Visage']]
actions = sorted(bpy.data.actions, key=lambda a: a.name)
assert len(actions) == 16 and len(rig.data.bones) == 28
assert scene.unit_settings.scale_length > .00999 and scene.render.fps == 60
output.mkdir(exist_ok=True)


def select(objects):
    bpy.ops.object.select_all(action='DESELECT')
    for obj in objects:
        obj.hide_set(False)
        obj.select_set(True)
    bpy.context.view_layer.objects.active = objects[0]


def export(name, animated):
    result = bpy.ops.export_scene.fbx(
        filepath=str(output / (name + '.fbx')), use_selection=True,
        object_types={'ARMATURE'} if animated else {'ARMATURE', 'MESH'},
        axis_forward='-Y', axis_up='Z', use_space_transform=False,
        apply_unit_scale=True, add_leaf_bones=False, use_armature_deform_only=False,
        use_mesh_modifiers=True, mesh_smooth_type='FACE', path_mode='STRIP',
        bake_anim=animated, bake_anim_use_all_bones=True, bake_anim_use_nla_strips=False,
        bake_anim_use_all_actions=False, bake_anim_step=1., bake_anim_simplify_factor=0.)
    if 'FINISHED' not in result:
        raise RuntimeError(name)


def export_clips():
    # Matching rest transforms on each export keep the local rotations unchanged.
    turn = Matrix.Rotation(math.pi / 2, 4, 'Z')
    rig.data.transform(turn)
    for obj in parts:
        obj.data.transform(turn)
    rig.name = 'Armature'
    rig.data.pose_position = 'REST'
    select([rig, *parts])
    export('SK_Hollow', False)
    rig.data.pose_position = 'POSE'
    select([rig])
    clips = {}
    for action in actions:
        title = ''.join(word.capitalize() for word in action.name.split()[1:])
        name = 'A_Hollow_' + title
        anim = rig.animation_data_create()
        anim.action = action
        anim.action_slot = action.slots[0]
        first, last = map(int, action.frame_range)
        scene.frame_start, scene.frame_end = first, last
        scene.frame_set(first)
        export(name, True)
        marks = {m.name: m.frame - first for m in action.pose_markers}
        # Preserve a pose from the actual Blender curves for the import check.
        frame = next((v for v in marks.values() if v > 0), (last - first) // 2)
        scene.frame_set(first + frame)
        sample = {}
        for bone in ['Head', 'KnuckleL', 'KnuckleR', 'ToeL', 'ToeR']:
            pt = rig.pose.bones[bone].head
            sample[bone] = [round(value, 3) for value in (pt.x, -pt.y, pt.z)]
        clips[name] = dict(frames=last - first, markers=marks, frame=frame, pose=sample)
        print('HOLLOW clip', name, last - first, flush=True)
    (output / 'Clips.json').write_text(json.dumps(clips, indent=2) + '\n', encoding='utf-8')


def bake(obj, label, size):
    select([obj])
    mats = list(obj.data.materials)
    for channel in ('BaseColor', 'Roughness', 'Normal'):
        path = output / f'T_Hollow_{label}_{channel}.png'
        image = bpy.data.images.new(path.stem, width=size, height=size, alpha=False)
        if channel != 'BaseColor':
            image.colorspace_settings.name = 'Non-Color'
        for mat in mats:
            tree = mat.node_tree
            target = tree.nodes.new('ShaderNodeTexImage')
            target.image = image
            tree.nodes.active = target
            if channel != 'BaseColor':
                continue
            # Emission isolates the painted albedo from lighting and subsurface shading.
            shader = next(n for n in tree.nodes if n.type == 'BSDF_PRINCIPLED')
            color = shader.inputs['Base Color']
            target_out = next(n for n in tree.nodes if n.type == 'OUTPUT_MATERIAL')
            emission = tree.nodes.new('ShaderNodeEmission')
            if color.is_linked:
                tree.links.new(color.links[0].from_socket, emission.inputs['Color'])
            else:
                emission.inputs['Color'].default_value = color.default_value
            tree.links.new(emission.outputs[0], target_out.inputs['Surface'])
            tree.nodes.active = target
        mode = {'BaseColor': 'EMIT', 'Roughness': 'ROUGHNESS', 'Normal': 'NORMAL'}[channel]
        result = bpy.ops.object.bake(type=mode, margin=size // 256, use_clear=True,
                                     normal_space='TANGENT', normal_g='NEG_Y')
        if 'FINISHED' not in result:
            raise RuntimeError(path)
        image.filepath_raw = str(path)
        image.file_format = 'PNG'
        image.save()
        for mat in mats:
            tree = mat.node_tree
            tree.nodes.remove(tree.nodes.active)
            if channel == 'BaseColor':
                shader = next(n for n in tree.nodes if n.type == 'BSDF_PRINCIPLED')
                target_out = next(n for n in tree.nodes if n.type == 'OUTPUT_MATERIAL')
                tree.links.new(shader.outputs[0], target_out.inputs['Surface'])
                tree.nodes.remove(next(n for n in tree.nodes if n.type == 'EMISSION'))
        bpy.data.images.remove(image)
        print('HOLLOW bake', path.name, path.stat().st_size, flush=True)


rig.animation_data_clear()
rig.data.pose_position = 'REST'
# One subdivision on the mask is sufficient at gameplay distances.
subdiv = next(m for m in parts[1].modifiers if m.type == 'SUBSURF')
subdiv.levels = subdiv.render_levels = 1
if '--clips-only' not in sys.argv:
    scene.render.engine = 'CYCLES'
    scene.cycles.samples = 1
    scene.cycles.use_denoising = False
    scene.render.threads_mode = 'FIXED'
    scene.render.threads = 5
    bake(parts[0], 'Skin', 2048)
    bake(parts[1], 'Face', 1024)
export_clips()
print('HOLLOW EXPORT COMPLETE')
