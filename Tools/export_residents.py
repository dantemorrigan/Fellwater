"""Batch export a saved HearthFolk.blend in a disposable Blender session."""
import sys
from pathlib import Path
import bpy

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
from export_rowan import export_actions

source = Path(bpy.data.filepath).parent
scene = bpy.context.scene
origin = bpy.data.objects['Abel'].location.copy()
residents = ('Ellis',) if globals().get('ELLIS_ONLY') else ('Ellis', 'Bram', 'Abel')
if 'Abel' in residents:
    export_actions(bpy.data.objects['Abel'], source.parents[2]/'Content/Forest/HearthFolk.bin',
                   ('Vigil', 'Cradle', 'Portage'))


def reduce_for_export(obj, lod):
    ratio = {'BramFace': (.78, .18), 'EllisFace': (.29, .06), 'TravelerFace': (.4, .09),
             'Face': (1., .12), 'GlobeL': (1., .18), 'GlobeR': (1., .18)}
    fraction = (.29, .068)[lod] if obj.name.endswith('Tunic') else ratio.get(obj.name, (1., 1.))[lod]
    if fraction == 1.:
        return
    dec = obj.modifiers.get('Game silhouette') or obj.modifiers.new('Game silhouette', 'DECIMATE')
    obj.modifiers.move(obj.modifiers.find(dec.name), 0)
    dec.ratio = fraction
    dec.show_viewport = True
    bpy.context.view_layer.update()
    deps = bpy.context.evaluated_depsgraph_get()
    mesh = bpy.data.meshes.new_from_object(obj.evaluated_get(deps),
                                           preserve_all_data_layers=True, depsgraph=deps)
    dec.show_viewport = False
    obj.data = mesh


for name in residents:
    rig = bpy.data.objects[name]
    rig.name = 'Armature'
    rig.location = origin
    rig.data.pose_position = 'REST'
    bpy.ops.object.select_all(action='DESELECT')
    meshes = {obj: obj.data for obj in rig.children if obj.type == 'MESH'}
    for obj in [rig, *meshes]:
        obj.hide_set(False)
        obj.select_set(True)
    bpy.context.view_layer.objects.active = rig
    for level, suffix in enumerate(('', '_LOD1')):
        for obj, original in meshes.items():
            obj.data = original
            reduce_for_export(obj, level)
        bpy.context.view_layer.update()
        print(name, level, sum(len(o.data.polygons) for o in meshes), 'faces')
        bpy.ops.export_scene.fbx(filepath=str(source/f'SK_{name}{suffix}.fbx'), use_selection=True,
                                 object_types={'MESH', 'ARMATURE'}, axis_forward='-Z',
                                 axis_up='Y', bake_anim=False, add_leaf_bones=False,
                                 mesh_smooth_type='FACE', use_mesh_modifiers=False, path_mode='STRIP')
    rig.name = name
