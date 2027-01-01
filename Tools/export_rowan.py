"""Export the fitted Rowan.blend to the NPC lane. Run in Blender 5.3."""
from pathlib import Path
from struct import pack

import bpy
from mathutils import Matrix

CLIPS = ('Idle', 'walk', 'run', 'Flinch', 'Fall', 'Speak', 'Wary', 'Relieved')


def export_actions(rig, path, clips=CLIPS):
    # Store the animated offset in the bind axes, independent of FBX bone roll.
    scene = bpy.context.scene
    assert scene.render.fps == 24 and scene.render.fps_base == 1
    ad = rig.animation_data
    axes = {b.name: b.matrix_local.to_quaternion() for b in rig.data.bones}
    data = bytearray(pack('<4si', b'ROW1', len(axes)))
    for name in axes:
        assert len(name.encode('ascii')) < 32
        data.extend(pack('<32s', name.encode('ascii')))
    for clip in clips:
        ad.action = None
        for bone in rig.pose.bones:
            bone.matrix_basis = Matrix.Identity(4)
        action = bpy.data.actions[clip]
        ad.action = action
        ad.action_slot = action.slots[0]
        start, end = map(round, action.frame_range)
        data.extend(pack('<i', end-start+1))
        for f in range(start, end+1):
            scene.frame_set(f)
            for name, axis in axes.items():
                offset = rig.pose.bones[name].matrix_basis
                q = axis @ offset.to_quaternion() @ axis.inverted()
                v = axis @ offset.translation
                data.extend(pack('<7f', q.y, q.x, -q.z, q.w, -v.y, -v.x, v.z))
    path.write_bytes(data)
    print('Rowan:', len(axes), 'tracks,', len(clips), 'actions,', len(data), 'bytes')


def export():
    src = Path(bpy.data.filepath).parent
    rig = bpy.data.objects['Armature']
    scene = bpy.context.scene
    action, frame = rig.animation_data.action, scene.frame_current
    hidden = rig.hide_get()
    tunic = bpy.data.objects['Tunic']
    source = tunic.data
    reduce = tunic.modifiers['Game silhouette']
    enabled = reduce.show_viewport
    garment = None
    try:
        bpy.ops.object.select_all(action='DESELECT')
        rig.hide_set(False)
        rig.select_set(True)
        bpy.context.view_layer.objects.active = rig
        rig.data.pose_position = 'REST'
        for obj in rig.children:
            if obj.type == 'MESH':
                obj.select_set(True)
        # FBX's global Apply Modifiers option loses the facial shape keys.
        # Evaluate only the clothing on the bind pose and keep its bone weights.
        reduce.show_viewport = True
        bpy.context.view_layer.update()
        deps = bpy.context.evaluated_depsgraph_get()
        garment = bpy.data.meshes.new_from_object(tunic.evaluated_get(deps),
                                                  preserve_all_data_layers=True, depsgraph=deps)
        tunic.data = garment
        reduce.show_viewport = False
        bpy.context.view_layer.update()
        bpy.ops.export_scene.fbx(filepath=str(src/'SK_Rowan.fbx'), use_selection=True,
                                 object_types={'MESH', 'ARMATURE'}, axis_forward='-Z',
                                 axis_up='Y', bake_anim=False, add_leaf_bones=False,
                                 mesh_smooth_type='FACE', use_mesh_modifiers=False, path_mode='STRIP')
        rig.data.pose_position = 'POSE'
        export_actions(rig, src.parents[1]/'Content/Forest/Rowan.bin')
    finally:
        tunic.data = source
        reduce.show_viewport = enabled
        if garment:
            bpy.data.meshes.remove(garment)
        rig.data.pose_position = 'POSE'
        rig.animation_data.action = None
        for b in rig.pose.bones:
            b.matrix_basis = Matrix.Identity(4)
        rig.animation_data.action = action
        if action:
            rig.animation_data.action_slot = action.slots[0]
        scene.frame_set(frame)
        bpy.ops.object.select_all(action='DESELECT')
        rig.hide_set(hidden)


if __name__ == '__main__':
    export()
