"""Prepare Poly Haven village supplies in Blender 5.3. See SOURCES.md.
Run from a fresh scene for the first import. Run from Supplies.blend to re-export edits.
"""
from pathlib import Path
import bpy
from mathutils import Matrix, Vector

HERE = Path(__file__).resolve().parent
SOURCE = HERE / 'Supplies.blend'
BARRELS = 'wooden_barrels_01'
CRATE = 'wooden_crate_01'

# Local ground-centred pivots and dimensions in centimetres from the original models.
PARTS = {
    'Cask': (BARRELS+'_barrel01', ('_barrel01',), 91.68, -128),
    'StavedCask': (BARRELS+'_barrel02', ('_barrel02',), 91.99, -41),
    'SplitCask': (BARRELS+'_pieces', ('_piece01',), 35.40, 45),
    'RopeChest': (CRATE, ('','_latch','_lid'), 34.96, 143),
}


def finish(prefix):
    mat = bpy.data.materials.new('Hearth_'+prefix)
    mat.use_nodes = True
    nodes,link = mat.node_tree.nodes,mat.node_tree.links.new
    shader = next(node for node in nodes if node.type == 'BSDF_PRINCIPLED')

    def node(kind,x,y):
        expr = nodes.new('ShaderNode'+kind)
        expr.location = x,y
        return expr

    def sample(channel,y):
        expr = node('TexImage',-1110,y)
        expr.image = bpy.data.images.load(str(HERE / (prefix+'_'+channel+'_1k.jpg')))
        if channel != 'diff':
            expr.image.colorspace_settings.name = 'Non-Color'
        expr.image.filepath = '//' + Path(expr.image.filepath).name
        return expr.outputs['Color']

    albedo = sample('diff',460)
    link(albedo,shader.inputs['Base Color'])
    arm = node('SeparateColor',-530,150)
    link(sample('arm',130),arm.inputs[0])
    link(arm.outputs[1],shader.inputs['Roughness'])
    link(arm.outputs[2],shader.inputs['Metallic'])
    # DirectX normals go straight into Unreal. Invert Y for Blender's viewport.
    flip = node('VectorMath',-715,-190)
    flip.operation = 'MULTIPLY_ADD'
    flip.inputs[1].default_value = (1,-1,1)
    flip.inputs[2].default_value = (0,1,0)
    link(sample('nor_dx',-235),flip.inputs[0])
    normal = node('NormalMap',-460,-190)
    link(flip.outputs[0],normal.inputs['Color'])
    link(normal.outputs[0],shader.inputs['Normal'])
    nodes.active = albedo.node
    return mat


def prepare():
    scene = bpy.context.scene
    if SOURCE.exists() or any(o.name not in ('Camera','Cube','Light') for o in scene.objects):
        raise RuntimeError('Use a fresh scene, or reopen Supplies.blend to export edits')
    bpy.ops.object.select_all(action='SELECT')
    bpy.ops.object.delete()
    scene.unit_settings.system = 'METRIC'
    scene.unit_settings.scale_length = .01
    for source in (BARRELS,CRATE):
        bpy.ops.import_scene.fbx(filepath=str(HERE/(source+'_1k.fbx')),use_image_search=False,use_anim=False)
    bpy.context.view_layer.update()
    originals = list(scene.objects)
    transforms = {o:o.matrix_world.copy() for o in originals}
    keep = set()
    for name,(prefix,suffixes,height,x) in PARTS.items():
        objects = [scene.objects[(CRATE if prefix == CRATE else BARRELS)+s] for s in suffixes]
        corners = [transforms[o] @ Vector(p) for o in objects for p in o.bound_box]
        low = Vector(tuple(min(p[i] for p in corners) for i in range(3)))
        high = Vector(tuple(max(p[i] for p in corners) for i in range(3)))
        base = Vector(((low.x+high.x)*.5,(low.y+high.y)*.5,low.z))
        scale = height/(high.z-low.z)
        coll = bpy.data.collections.new(name)
        scene.collection.children.link(coll)
        coll.instance_offset = (x,0,0)
        material = finish(prefix)
        offset = Matrix.Translation(coll.instance_offset) @ Matrix.Scale(scale,4) @ Matrix.Translation(-base)
        for obj in objects:
            keep.add(obj)
            obj.parent = None
            obj.matrix_world = offset @ transforms[obj]
            for parent in list(obj.users_collection):
                parent.objects.unlink(obj)
            coll.objects.link(obj)
            obj.data.materials.clear()
            obj.data.materials.append(material)
            for poly in obj.data.polygons:
                poly.material_index = 0
        print(name,'size in cm:',(high-low)*scale)
    for obj in originals:
        if obj not in keep:
            bpy.data.objects.remove(obj,do_unlink=True)
    bpy.ops.object.select_all(action='DESELECT')
    for area in bpy.context.screen.areas:
        if area.type == 'VIEW_3D':
            view = area.spaces.active
            view.shading.type = 'SOLID'
            view.shading.color_type = 'TEXTURE'
            view.shading.show_cavity = True
            view.overlay.show_overlays = False
            view.region_3d.view_location = (0,0,38)
            view.region_3d.view_distance = 381
            view.region_3d.view_rotation = Vector((.18,1,-.39)).to_track_quat('-Z','Y')
    bpy.context.view_layer.update()
    bpy.ops.wm.save_as_mainfile(filepath=str(SOURCE),compress=True,relative_remap=False)


def export():
    for name in PARTS:
        coll = bpy.data.collections[name]
        objects = [o for o in coll.all_objects if o.type == 'MESH']
        bpy.ops.object.select_all(action='DESELECT')
        for obj in objects:
            obj.location -= coll.instance_offset
            obj.select_set(True)
        try:
            bpy.context.view_layer.objects.active = objects[0]
            bpy.context.view_layer.update()
            bpy.ops.export_scene.fbx(filepath=str(HERE/(name+'.fbx')),use_selection=True,
                                     axis_forward='-Y',axis_up='Z',mesh_smooth_type='FACE',
                                     bake_anim=False,object_types={'MESH'},path_mode='STRIP')
        finally:
            for obj in objects:
                obj.location += coll.instance_offset
                obj.select_set(False)
    bpy.context.view_layer.update()


if __name__ == '__main__':
    if not bpy.data.filepath:
        prepare()
    if Path(bpy.data.filepath).resolve() != SOURCE:
        raise RuntimeError('Open Supplies.blend to export the retained models')
    export()
