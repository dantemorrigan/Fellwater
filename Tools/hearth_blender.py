"""Blender 5.3. Run in an empty file with -- --new or reopen Cottage.blend
and run without arguments to export the edited collections. Dimensions in cm.
"""
from pathlib import Path
import sys
import bpy
from mathutils import Vector

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).parent))
from chapel_blender import Section, PALETTE, divisions, jitter, wall, pitch, ridge, face_x, face_y

SOURCE = Path(__file__).resolve().parents[1] / "ArtSource/Hearth"
PALETTE["Amber"] = (1, .49, .14)


def timber(part, start, end, width, depth=None, surface="Oak"):
    a, b = Vector(start), Vector(end)
    axis = (b-a).normalized()
    reference = Vector((0, 0, 1)) if abs(axis.z) < .95 else Vector((1, 0, 0))
    u = axis.cross(reference).normalized() * width / 2
    v = axis.cross(u.normalized()) * (depth or width) / 2
    cut = [(-1,-.8),(-.84,-1),(.82,-1),(1,-.79),(1,.84),(.8,1),(-.83,1),(-1,.78)]
    part.solid([[tuple(p + x*u + y*v) for x,y in cut] for p in (a,b)],surface,jitter(.58,.92))


def panel(part, frame, shape, near, far, material):
    part.solid([[frame(d,x,z) for x,z in shape] for d in (near,far)],material,jitter(.76,1))


def light(part, frame, x, z, lit=True):
    def mould(a,b,w):
        timber(part,frame(21,x+a[0],z+a[1]),frame(21,x+b[0],z+b[1]),w)
    shape = [(-41,0),(41,0),(41,83),(0,122),(-41,83)]
    panel(part,frame,[(x+a,z+b) for a,b in shape],10,19,"Amber" if lit else "Soot")
    for a,b in zip(shape,shape[1:]+shape[:1]):
        mould(a,b,10)
    mould((-54,-3),(54,-3),14)
    mould((-41,64),(41,64),5)
    mould((0,0),(0,122),6)
    for side in (-1,1):
        mould((20*side,0),(20*side,101),3)
        for a,b in divisions(47,85,13):
            panel(part,frame,[(x+t*side,z+h) for t,h in ((a,2),(b-.6,2),(b-.6,83),(a,83))],8,14,"Oak")
        for h in (13,71):
            mould((46*side,h),(84*side,h),5)


def home():
    base = Section("Stone and lime")
    base.box(-500,500,-350,350,-180,318)
    for s in (-1,1):
        wall(base,face_x(486,s) if s>0 else face_x(-486,s),-355,355,-180,51,27,53,28)
        wall(base,face_y(s*336,s),-501,501,-180,51,27,53,28)
    for z in (548,625,702):
        base.box(241,319,91,166,z-80,z,"Lime")
    for s in (-1,1):
        wall(base,face_x(280+s*26,s),88,168,543,705,18,27,15)
        wall(base,face_y(128+s*26,s),238,322,543,705,18,27,15)
    base.box(229,331,79,177,699,714,"Fellstone")
    base.box(248,312,96,160,713,715,"Soot")

    frame = Section("Bent frames and boarded gables")
    for s in (-1,1):
        g = face_x(s*500,s)
        panel(frame,g,[(-350,317),(350,317),(0,661)],-34,1,"Lime")
        for a,b in divisions(-350,350,21):
            def top(t):
                return 658-.98*abs(t)
            panel(frame,g,[(a,48),(b-.9,48),(b-.9,top(b)),(a,top(a))],-2,jitter(4,7),"Oak")
        for y in (-342,-249,0,249,342):
            timber(frame,g(9,y,42),g(9,y,664-abs(y)),18)
        for z in (56,308,442):
            r = 369 if z<400 else 206
            timber(frame,g(9,-r,z),g(9,r,z),19)
        for t in (-1,1):
            timber(frame,g(12,t*12,315),g(12,t*160,458),12)
            timber(frame,g(12,t*339,62),g(12,t*249,201),12)
            light(frame,g,t*132,130,s<0)
        side = face_y(s*350,s)
        for z in (55,304):
            timber(frame,side(10,-528,z),side(10,528,z),20)
        for x in (-495,-266,-97,97,266,495):
            timber(frame,side(10,x,38),side(10,x,309),19)
        for t in (-1,1):
            timber(frame,side(12,t*488,61),side(12,t*279,301),15)
            light(frame,side,t*181,119,s<0 or t>0)
        for a,b in divisions(-499,499,19):
            panel(frame,side,[(a,59),(b-.85,59),(b-.85,297),(a,297)],-3,jitter(3,7),"Oak")
    roof = Section("Hand split slate and verge boards")
    for s in (-1,1):
        pitch(roof,lambda x,r,h:(x,s*r,675-r+h),(-572,572),410,1,None)
        for x in (-557,-484,-360,-228,-110,0,110,228,360,484,557):
            timber(roof,(x,0,654),(x,s*408,246),14,20)
        timber(roof,(-565,s*399,254),(565,s*399,254),14)
    ridge(roof,lambda x,y,z:(x,y,z+675),-575,575)
    porch = Section("Porch and strap door")
    for s in (-1,1):
        timber(porch,(s*117,-512,-85),(s*117,-512,254),19)
        timber(porch,(s*117,-512,176),(s*117,-374,282),12)
        timber(porch,(s*117,-512,171),(s*54,-512,248),12)
        timber(porch,(s*66,-368,0),(s*66,-368,241),15)
    for x in (-135,-66,0,66,135):
        timber(porch,(x,-355,291),(x,-549,244),12)
    timber(porch,(-148,-512,244),(148,-512,244),17)
    timber(porch,(-86,-367,230),(86,-367,230),18)
    pitch(porch,lambda x,r,h:(x,-355-r,306-.24*r+h),(-151,151),204,.24,None)
    for a,b in divisions(-61,61,16):
        porch.box(a,b-1,-370,-355,0,227,"Oak")
    for z in (42,192):
        timber(porch,(-64,-372,z),(32,-372,z),5,8,"Soot")
    porch.box(38,48,-378,-370,101,115,"Soot")
    for i in range(3):
        porch.box(-97,97,-403-42*i,-353-42*i,-45,26-i*11,"Fellstone")
    return base,frame,roof,porch


def fence():
    rails = Section("Lapped split rails")
    for x,h in ((-144,117),(0,104),(144,111)):
        timber(rails,(x,-1,-85),(x+jitter(-4,4),1,h),12,14)
    for h in (37,83):
        timber(rails,(-150,-8,h+2),(6,-8,h-3),7,11)
        timber(rails,(-6,8,h-3),(150,8,h+4),7,11)
    return rails,


def export():
    for name in ("Fence","Cottage"):
        bpy.ops.object.select_all(action="DESELECT")
        for obj in bpy.data.collections[name].all_objects:
            obj.select_set(True)
            bpy.context.view_layer.objects.active = obj
        bpy.ops.export_scene.fbx(filepath=str(SOURCE/(name+".fbx")), use_selection=True,
                                 bake_anim=False, axis_forward="-Y", axis_up="Z", mesh_smooth_type="FACE",
                                 object_types={"MESH"}, colors_type="LINEAR", path_mode="STRIP")
    bpy.ops.object.select_all(action="DESELECT")


def author():
    if bpy.data.filepath:
        raise RuntimeError("Start with an empty file")
    SOURCE.mkdir(parents=True,exist_ok=True)
    bpy.ops.object.select_all(action="SELECT")
    bpy.ops.object.delete()
    scene = bpy.context.scene
    scene.unit_settings.system = "METRIC"
    scene.unit_settings.scale_length = .01
    for name,build in (("Fence",fence),("Cottage",home)):
        collection = bpy.data.collections.new(name)
        scene.collection.children.link(collection)
        for section in build():
            section.finish(collection)
    for area in bpy.context.screen.areas:
        if area.type == "VIEW_3D":
            view = area.spaces.active
            view.clip_end, view.clip_start = 20000, 2
            view.overlay.show_overlays = False
            view.shading.color_type = "MATERIAL"
            view.shading.show_cavity = True
            view.shading.cavity_type = "BOTH"
            view.region_3d.view_location = (0,0,285)
            view.region_3d.view_distance = 2000
            view.region_3d.view_rotation = Vector((1,-1,-.44)).to_track_quat("-Z","Y")
    bpy.context.preferences.filepaths.save_version = 0
    bpy.ops.wm.save_as_mainfile(filepath=str(SOURCE/"Cottage.blend"),compress=True)


if __name__ == "__main__":
    if "--new" in sys.argv:
        author()
    export()
