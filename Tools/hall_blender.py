"""Blackspire 5.3. Run on the saved hall to export local meshes.
Use -- --new only with a fresh scene and an unused destination.
"""
from pathlib import Path
from math import radians
import sys
import bpy
from mathutils import Matrix, Vector

sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).resolve().parent))
from chapel_blender import PALETTE, Section
import hall_masonry as mason
import blackspire_fittings as court
import hall_crypt as crypt
import blackspire_king as relic
from hall_plan import layout

ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'ArtSource/Blackspire'
SHOTS=ROOT/'Saved/Screenshots/GreatHall'
DRAWINGS={
    'HighPier':mason.clustered,'Respond':lambda p:mason.clustered(p,wall=True),
    'SplitPier':lambda p:mason.clustered(p,broken=True),
    'Transverse':mason.transverse,'WestDoor':mason.endwall,
    'EastWindow':lambda p:mason.endwall(p,east=True),
    'Arcade':mason.gallery,'Fracture':lambda p:mason.gallery(p,breach=True),
    'BlindBay':mason.sidewall,'Vault':mason.vault,'BrokenWeb':lambda p:mason.vault(p,breach=True),
    'Aisle':lambda p:mason.vault(p,aisle=True),'SevenSteps':mason.dais,'Flags':mason.flags,
    'Ascent':mason.ascent,'NorthFall':lambda p:mason.wreckage(p,-1),'SouthFall':lambda p:mason.wreckage(p,1),
    'BreachFall':mason.breach_fall,'Spalls':mason.spalls,'Irons':mason.fittings,
    'Throne':court.throne,'Procession':court.runner,'Cresset':court.torch,
    'Corona':court.chandelier,'Standard':court.banner,
    'Crossing':crypt.crossing,'NorthLid':lambda p:crypt.lid(p,-1),'SouthLid':lambda p:crypt.lid(p,1),
    'Rail':crypt.rail,'Winding':crypt.winding,'Cavern':crypt.cavern,
    'OssuaryPassage':crypt.passage,'DeadGate':crypt.portal,
    'LastKing':relic.king,'Skulls':relic.ossuary,'Winch':relic.lever_base,'Lever':relic.lever
}
PALETTE.update(Web=(.28,.27,.246), Paving=(.21,.24,.26), Cave=(.154,.137,.116),Pane=(.55,.73,.84),
               Seam=(1.,1.,1.),Velvet=(.218,.017,.029),Sable=(.015,.009,.008),Gold=(.64,.4,.11),
               Wax=(.12,.06,.024),Ember=(.72,.15,.016),Bone=(.52,.43,.31),Rust=(.15,.077,.033),
               Strata=(.162,.136,.112),Blood=(.063,.011,.006))


def export(names=None):
    # Files carry untransformed local geometry. Only the placed masters
    # are selected, so linked copies in the hall never inflate the FBXs.
    for name in names or DRAWINGS:
        obj=bpy.data.objects[name]
        bpy.ops.object.select_all(action='DESELECT')
        obj.select_set(True)
        bpy.context.view_layer.objects.active=obj
        pose=obj.matrix_world.copy()
        try:
            obj.matrix_world=Matrix.Identity(4)
            bpy.context.view_layer.update()
            bpy.ops.export_scene.fbx(filepath=str(OUT/(name+'.fbx')),use_selection=True,
                axis_forward='-Y',axis_up='Z',object_types={'MESH'},mesh_smooth_type='FACE',
                bake_anim=False,colors_type='LINEAR',path_mode='STRIP')
        finally:
            obj.matrix_world=pose
    bpy.ops.object.select_all(action='DESELECT')


def study(scene):
    scene.render.engine='BLENDER_WORKBENCH'
    scene.render.resolution_percentage=100
    scene.render.resolution_x,scene.render.resolution_y=1360,850
    def style(shading):
        shading.light='STUDIO'
        shading.color_type='MATERIAL'
        shading.show_cavity=True
        shading.cavity_type='BOTH'
        shading.curvature_ridge_factor=1.25
        shading.curvature_valley_factor=1.7
        shading.show_specular_highlight=False
        shading.show_shadows=False
    style(scene.display.shading)
    for label,eye,aim,lens in [
        ('King',(5890,184,270),(6430,0,325),26),
        ('Below',(1330,-282,-666),(385,35,-604),20),
        ('Crossing',(4472,196,356),(3600,0,40),22),
        ('Arcade',(1838,486,180),(3566,-275,941),16),
        ('Nave',(386,-249,174),(4950,112,1050),18)]:
        data=bpy.data.cameras.new(label)
        data.clip_start,data.clip_end,data.lens=3,16000,lens
        cam=bpy.data.objects.new(label,data)
        scene.collection.objects.link(cam)
        cam.location=(eye[0],-eye[1],eye[2])
        cam.rotation_euler=(Vector((aim[0],-aim[1],aim[2]))-cam.location).to_track_quat('-Z','Y').to_euler()
        scene.camera=cam
        scene.render.filepath=str(SHOTS/('Study'+label+'.png'))
        bpy.ops.render.render(write_still=True)
    scene.render.filepath='//'
    for area in bpy.context.screen.areas:
        if area.type=='VIEW_3D':
            view=area.spaces.active
            view.clip_start,view.clip_end=2,16000
            view.overlay.show_overlays=False
            style(view.shading)
            view.region_3d.view_perspective='CAMERA'
            view.region_3d.view_camera_zoom=8
            view.camera=cam


def author():
    scene=bpy.context.scene
    if bpy.data.filepath or (OUT/'GreatHall.blend').exists():
        raise RuntimeError('Use the existing GreatHall.blend for edits')
    OUT.mkdir(parents=True,exist_ok=True)
    SHOTS.mkdir(parents=True,exist_ok=True)
    bpy.ops.object.select_all(action='SELECT')
    bpy.ops.object.delete()
    scene.name='Blackspire | The sunken crown'
    scene.unit_settings.system='METRIC'
    scene.unit_settings.scale_length=.01
    places=list(layout())
    assert set(DRAWINGS)=={row[0] for row in places}
    for name,carve in DRAWINGS.items():
        print('Bench:',name,flush=True)
        group=bpy.data.collections.new(name)
        scene.collection.children.link(group)
        part=Section(name)
        carve(part)
        master=part.finish(group)
        if name=='Cavern':
            crypt.dress_strata(master.data)
        for i,(_,x,y,z,yaw) in enumerate(r for r in places if r[0]==name):
            obj=master
            if i:
                obj=master.copy()
                group.objects.link(obj)
            obj.location=(x,-y,z)
            obj.rotation_euler=(0,0,-radians(yaw))
    bpy.context.view_layer.update()
    study(scene)
    bpy.ops.wm.save_as_mainfile(filepath=str(OUT/'GreatHall.blend'),compress=True)


if __name__=='__main__':
    if '--new' in sys.argv:
        author()
    if Path(bpy.data.filepath).resolve()!=(OUT/'GreatHall.blend').resolve():
        raise RuntimeError('Open GreatHall.blend first.')
    export()
    print('GreatHall export complete',flush=True)
