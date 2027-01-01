"""Use -- --new once in a fresh Blender file. Run normally in Titans.blend to export edits."""
import math
from pathlib import Path
import sys

import bpy
import numpy as np
from mathutils import Matrix, Vector

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
from titan_survey import CACHE, LANDMARKS, SOURCE, STUDY

SCENE = bpy.context.scene
BOOK = SOURCE/'Titans.blend'


def placement(name):
    x,y,z,yaw,k = LANDMARKS.get(name,(0,0,0,0,1))
    return Matrix.Translation((x*100,-y*100,z*100)) @ Matrix.Rotation(math.radians(-yaw),4,'Z') @ Matrix.Scale(k,4)


def export(names=None):
    for name in names or [*LANDMARKS,'Glacier']:
        objects = list(bpy.data.collections[name].all_objects)
        bpy.ops.object.select_all(action='DESELECT')
        bpy.context.view_layer.objects.active = objects[0]
        world = {item:item.matrix_world.copy() for item in objects}
        if name == 'Glacier':
            # Preserve the heights after sculpting. The lookup is only used
            # to plant the initial level and can be discarded after import.
            mesh = objects[0].data
            points = np.empty((len(mesh.vertices),3),dtype='f')
            mesh.vertices.foreach_get('co',points.ravel())
            points *= (.01,-.01,.01)
            nx,ny = mesh['grid_size']
            CACHE.parent.mkdir(exist_ok=True,parents=True)
            with CACHE.open('wb') as f:
                for part in (np.array([nx,ny],dtype='f'),points[::ny,0],points[:ny,1],points[:,2]):
                    part.tofile(f)
        try:
            for item,pose in world.items():
                item.select_set(True)
                item.matrix_world = placement(name).inverted() @ pose
            bpy.context.view_layer.update()
            bpy.ops.export_scene.fbx(filepath=str(SOURCE/(name+'.fbx')),use_selection=True,
                axis_forward='-Y',axis_up='Z',object_types={'MESH'},mesh_smooth_type='FACE',
                bake_anim=False,colors_type='LINEAR',path_mode='STRIP')
        finally:
            for item,pose in world.items():
                item.matrix_world = pose
            bpy.context.view_layer.update()
    bpy.ops.object.select_all(action='DESELECT')


def sculpture_views(names=None):
    SCENE.render.engine = 'BLENDER_WORKBENCH'
    SCENE.render.resolution_percentage = 100
    SCENE.render.resolution_x,SCENE.render.resolution_y = 1280,720
    SCENE.display.render_aa = '8'
    def shade(s):
        s.light = 'STUDIO'
        s.color_type = 'MATERIAL'
        s.show_cavity = True
        s.cavity_type = 'BOTH'
        s.curvature_ridge_factor,s.curvature_valley_factor = 1.15,1.82
        s.show_specular_highlight = False
    shade(SCENE.display.shading)
    for label,eye,target,lens in [
        ('Helm',(88,14,101),(114,49,99),35),
        ('Sentinel',(293,22,62),(340,147,84),42),
        ('Vault',(396,25,35),(416,8,39),30),
        ('Lodge',(420,27,36),(435,12,36),36),
        ('Span',(756,38,254),(1042,-78,241),34),
        ('Tarn',(462,121,39),(519,174,45),48),
        ('Mourn',(33,-16,119),(182,-145,148),25)]:
        if names and label not in names: continue
        data = bpy.data.cameras.get(label) or bpy.data.cameras.new(label)
        data.lens,data.clip_start,data.clip_end = lens,12,600000
        cam = bpy.data.objects.get(label+' study')
        if cam is None:
            cam = bpy.data.objects.new(label+' study',data)
            SCENE.collection.objects.link(cam)
        cam.location = Vector(eye)*Vector((100,-100,100))
        cam.rotation_euler = (Vector(target)*Vector((100,-100,100))-cam.location).to_track_quat('-Z','Y').to_euler()
        SCENE.camera = cam
        for area in bpy.context.screen.areas:
            if area.type == 'VIEW_3D':
                view = area.spaces.active
                view.clip_start,view.clip_end = 6,650000
                view.overlay.show_overlays = False
                shade(view.shading)
                view.camera = cam
                view.region_3d.view_perspective = 'CAMERA'
                view.region_3d.view_camera_zoom = 5
        SCENE.render.filepath = str(STUDY/('Sculpt'+label+'.png'))
        bpy.ops.render.render(write_still=True)
    SCENE.render.filepath = '//'


def author():
    import titan_effigies, titan_wyrm, titan_ruins, titan_relief, titan_hamlet
    if bpy.data.filepath or BOOK.exists():
        raise RuntimeError('Work on the saved Titans.blend')
    SOURCE.mkdir(exist_ok=True,parents=True)
    STUDY.mkdir(exist_ok=True,parents=True)
    bpy.ops.object.select_all(action='SELECT')
    bpy.ops.object.delete()
    SCENE.name = 'Cliff of the Fallen Titans'
    SCENE.unit_settings.system = 'METRIC'
    SCENE.unit_settings.scale_length = .01
    for bench in (titan_effigies,titan_wyrm,titan_ruins,titan_hamlet,titan_relief):
        print('Titans |',bench.__name__,flush=True)
        bench.build()
    bpy.context.view_layer.update()
    for name in LANDMARKS:
        for item in bpy.data.collections[name].all_objects:
            item.matrix_world = placement(name) @ item.matrix_world
    bpy.context.view_layer.update()
    export()
    sculpture_views()
    bpy.ops.wm.save_as_mainfile(filepath=str(BOOK),compress=True)


if __name__ == '__main__':
    if '--new' in sys.argv:
        author()
    else:
        if Path(bpy.data.filepath) != BOOK:
            raise RuntimeError('Open Titans.blend')
        export()
