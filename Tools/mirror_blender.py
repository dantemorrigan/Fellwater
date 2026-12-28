"""Editable optical edge on the black mirror. FellCubeMotion::SideCm sets its size in play."""
import bpy
from pathlib import Path
source = Path(__file__).resolve().parents[1]/'ArtSource/Moonfall/Chapel'
assert not bpy.data.filepath and not (source/'Mirror.blend').exists()
bpy.ops.object.select_all(action='SELECT')
bpy.ops.object.delete()
scene = bpy.context.scene
scene.unit_settings.scale_length = .01
bpy.ops.mesh.primitive_cube_add(size=100)
cube = bpy.context.object
cube.name='Obsidian | ground and polished'
edge=cube.modifiers.new('Ground edge 1.65 mm at play scale','BEVEL')
edge.width=1.10
edge.segments=6
edge.harden_normals=True
mat=bpy.data.materials.new('Obsidian')
mat.diffuse_color=(.009,.009,.014,1)
mat.metallic=.96
mat.roughness=.05
cube.data.materials.append(mat)
for area in bpy.context.screen.areas:
    if area.type=='VIEW_3D':
        view=area.spaces.active
        view.overlay.show_overlays=False
        view.shading.color_type='MATERIAL'
        view.region_3d.view_distance=236
bpy.ops.export_scene.fbx(filepath=str(source/'SM_Obsidian.fbx'),use_selection=True,
    axis_forward='-Y',axis_up='Z',mesh_smooth_type='FACE',object_types={'MESH'},bake_anim=False)
bpy.ops.wm.save_as_mainfile(filepath=str(source/'Mirror.blend'),compress=True)
