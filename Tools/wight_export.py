"""Export the edited Wight from Blender with --python Tools/wight_export.py.

Use -- --author only for a new, bound scene without Actions.
Normal exports sample the existing Blender actions without replacing edits.
"""
from pathlib import Path
import runpy
import sys

import bpy

project = Path(__file__).resolve().parents[1]
source = project / 'ArtSource/Wight'
motion = runpy.run_path(str(project / 'Tools/wight_motion.py'))
rig = bpy.data.objects['Armature']
scene = bpy.context.scene
bootstrap = '--author' in sys.argv


def export_bind():
    bpy.ops.object.select_all(action='DESELECT')
    rig.hide_set(False)
    rig.data.pose_position = 'REST'
    rig.select_set(True)
    for part in rig.children:
        if part.type == 'MESH':
            part.select_set(True)
    bpy.context.view_layer.objects.active = rig
    bpy.ops.export_scene.fbx(filepath=str(source / 'SK_Wight.fbx'), use_selection=True,
                             object_types={'MESH', 'ARMATURE'}, axis_forward='-Z', axis_up='Y',
                             bake_anim=False, add_leaf_bones=False, mesh_smooth_type='FACE',
                             use_mesh_modifiers=True, path_mode='STRIP')
    rig.data.pose_position = 'POSE'
    bpy.ops.object.select_all(action='DESELECT')


export_bind()
if bootstrap:
    for n in ('Sinew', 'Patina'):
        im = bpy.data.images[n + 'X4.png']
        im.filepath = str(source / (n + '4K.png'))
        im.name = n + '4K.png'
        im.reload()
    motion['animate'](rig, project)
    runpy.run_path(str(project / 'Tools/knight_finish.py'))['author']()
    rig.hide_set(True)
    scene.frame_set(0)
    bpy.context.preferences.filepaths.save_version = 0
    bpy.ops.wm.save_as_mainfile(filepath=str(source / 'Wight.blend'), compress=True, relative_remap=True)
    bpy.ops.file.make_paths_relative()
    bpy.ops.wm.save_as_mainfile(filepath=str(source / 'Wight.blend'), compress=True)
else:
    motion['export_motion'](rig, project)
print('WIGHT EXPORT COMPLETE')

