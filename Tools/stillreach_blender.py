"""Stillreach sculpts. Run in the saved .blend to export the current meshes."""
from math import ceil, cos, exp, pi, sin, tau, radians
from pathlib import Path
import sys
import traceback

import bpy
import numpy as np
from mathutils import Matrix, Vector, noise

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
from stillreach_figure import build_figure
from stillreach_survey import EYE, PITCH, WATCHER, SCALE, WATER, from_frame, height, ramp

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT/'ArtSource/Stillreach'
BOOK = SOURCE/'Stillreach.blend'
SCENE = bpy.context.scene

# Row, left edge, right edge in the supplied elevation. Breaks in the
# outer contours mark the projecting lips of individual beds of rock.
WEST = [
    (356,446,447),(362,442,445),(371,438,442),(384,432,440),(396,428,438),
    (404,426,437),(419,419,434),(425,415,433),(442,409,431),(457,402,431),
    (479,396,431),(486,390,432),(497,384,431),(502,382,431),(505,384,431),
    (518,378,432),(530,376,431),(542,369,431),(551,365,431),(558,364,435),
    (568,363,432),(580,362,433),(588,360,439),(590,354,439),(597,352,441),
    (604,349,444),(610,351,447),(619,357,449),(629,358,454),(637,357,456),
    (645,354,455),(651,350,453),(655,355,454),(663,351,454),(673,345,458),
    (677,337,458),(674,333,458),(682,329,458),(691,329,461),(696,325,456),
    (702,327,459),(709,316,458),(720,307,463),(726,312,466),(735,303,466),
    (746,298,470),(757,291,474),(765,288,481),(777,287,478),(786,279,474),
    (787,271,475),(797,264,478),(806,261,479),(814,256,483),(826,257,485),
    (834,243,488),(841,241,483),(855,224,481),(863,213,479),(871,193,482),
    (881,185,486),(893,162,484),(903,143,488),(922,122,485),(940,83,496),
    (962,13,497),(980,-50,493),(1021,-140,486),(1090,-330,478)]
EAST = [
    (371,572,574),(374,575,580),(382,579,584),(392,582,587),(402,584,590),
    (408,583,589),(421,580,593),(438,577,596),(447,577,596),(452,579,600),
    (459,577,602),(463,576,605),(469,576,600),(479,571,602),(484,573,607),
    (497,569,613),(511,565,617),(520,564,622),(537,565,623),(546,562,622),
    (555,560,626),(568,556,627),(575,559,640),(571,558,646),(582,556,651),
    (592,559,652),(603,557,649),(615,557,649),(630,555,652),(640,554,650),
    (649,559,655),(657,556,659),(665,553,666),(660,554,685),(672,549,688),
    (680,548,687),(692,553,696),(700,551,694),(707,554,699),(716,560,710),
    (727,558,716),(735,555,719),(750,551,728),(759,548,725),(770,548,739),
    (774,549,748),(781,546,754),(790,546,767),(800,549,771),(806,544,782),
    (818,545,787),(831,543,799),(841,545,802),(850,550,815),(859,550,836),
    (873,552,842),(884,550,869),(894,551,898),(906,549,907),(915,545,925),
    (930,548,944),(948,534,976),(971,529,1035),(1000,535,1110),(1090,547,1350)]


def world(x,y,z):
    return (100*x,-100*y,100*z)


def surface(name,points,faces,uv,color):
    data = bpy.data.meshes.new(name)
    data.from_pydata(points,[],faces)
    data.update()
    data.polygons.foreach_set('use_smooth',np.ones(len(faces),dtype=bool))
    indices = np.empty(len(data.loops),dtype=np.int32)
    data.loops.foreach_get('vertex_index',indices)
    layer = data.uv_layers.new(name='UVMap')
    layer.data.foreach_set('uv',np.asarray(uv,dtype='f')[indices].ravel())
    obj = bpy.data.objects.new(name,data)
    bpy.context.collection.objects.link(obj)
    coat(obj,color)
    return obj


def coat(obj,color):
    mat = bpy.data.materials.new(obj.name)
    mat.diffuse_color = (*color,1.)
    obj.data.materials.append(mat)


def spire(name,outline,depth,hand):
    rows = []
    for (y,l,r),(ny,nl,nr) in zip(outline,outline[1:]):
        count = max(1,ceil(abs(ny-y)/.79))
        for k in range(count):
            t = k/count
            rows.append((y+t*(ny-y),l+t*(nl-l),r+t*(nr-r)))
    rows.append(outline[-1])
    points,faces,uv = [],[],[]
    sides = 256
    for i,(y,left,right) in enumerate(reversed(rows)):
        radius = (right-left)*.5
        for j in range(sides):
            a = tau*j/sides
            # The strata dip towards the outer foot. Shift both the lip and
            # its weathering in depth, keeping the torn edges of the profile.
            ca,sa = cos(a),sin(a)
            band = y - hand*ca*32 + 12*sin(2*a+y*.014)
            # Long column fractures interrupt the tilted bedding. Cut dark
            # clefts into the stone rather than smoothing the whole contour.
            fault = noise.fractal(Vector((6*ca,6*sa,y*.007)),.67,2.16,5)
            rib = .076*abs(fault)-.089*exp(-32*abs(fault))
            lip = noise.fractal(Vector((2*ca,2*sa,band*.038)),.79,2.23,5)
            seam = .044*lip-.035*exp(-18*abs(lip))
            chip = noise.fractal(Vector((17*ca,17*sa,y*.133)),.81,2.1,5)
            grain = noise.fractal(Vector((31*ca,31*sa,y*.37)),.66,2.16,4)
            fracture = rib+seam+.023*chip+.009*grain
            u = ca*(1.+fracture*(.16+.84*abs(sa)))
            u = max(-1.024,min(1.024,u))
            px = (left+right)*.5 + radius*u + min(1.,radius*.087)*(.87*chip+.37*grain)
            py = y + min(1.,radius*.041)*(.55*chip+.21*grain)
            thick = (2.03*radius+11*ramp(0,45,radius))
            d = depth + sa*thick*(1+fracture)+19*sin(y*.018)
            points.append(world(*from_frame(px,py,d)))
            # Four texels of bleed suppression at each crest. The material
            # adds fresh triplanar detail over these mapped beds at close range.
            texel = (left+right)*.5 + u*max(.1,radius*.96-4.8)
            uv.append((max(3,min(1020,texel))/1024,1-max(391,y)/1376))
            if i:
                k = i*sides+j
                n = i*sides+(j+1)%sides
                faces.append((k-sides,n-sides,n,k))
    faces.extend([tuple(reversed(range(sides))),tuple(range(len(points)-sides,len(points)))])
    return surface(name,points,faces,uv,(.068,.086,.115))


def grid(name,xs,ys,floor,water=False):
    points,faces,uv = [],[],[]
    n = len(ys)
    for i,x in enumerate(xs):
        for j,y in enumerate(ys):
            k = i*n+j
            points.append(world(x,y,floor(x,y)))
            uv.append((y,-x) if water else (x*.25,-y*.25))
            if i and j:
                faces.append((k-n-1,k-n,k,k-1))
    return surface(name,points,faces,uv,(.2,.3,.4) if water else (.14,.155,.16))


def samples(*spans):
    return [a+(b-a)*j/n for a,b,n in spans for j in range(n)]+[spans[-1][1]]


def highlands(x,y):
    z = height(x,y)
    # Preserve continuous grades in the playable area. Outside it, break up
    # the contour into an eroded headland and long receding foothills.
    outer = max(ramp(830,2140,abs(y)),ramp(3130,4760,x),ramp(280,1420,-x))
    if outer>0:
        relief = noise.fractal(Vector((x*.0024,y*.0019,3.7)),.69,2.09,6)
        crack = noise.fractal(Vector((x*.0047,y*.0061,2.1)),.74,2.15,5)
        z += outer*(49*relief-24*abs(crack)+12)
    return z


def geology():
    spire('SM_WestSpire',WEST,2540,-1)
    spire('SM_EastSpire',EAST,2580,1)
    xs = samples((-4600,-300,126),(-300,-40,39),(-40,-6,30),(-6,28,136),
                 (28,90,52),(90,330,60),(330,3010,335),(3010,7200,148))
    ys = samples((-4900,-900,156),(-900,-110,99),(-110,-41,30),(-41,41,164),
                 (41,110,30),(110,900,99),(900,4900,156))
    grid('SM_Outwash',xs,ys,highlands)


def author():
    if BOOK.exists() or bpy.data.filepath:
        raise RuntimeError('Use a new file for the initial sculpture')
    bpy.ops.object.select_all(action='SELECT')
    bpy.ops.object.delete()
    SCENE.unit_settings.system = 'METRIC'
    SCENE.unit_settings.scale_length = .01
    geology()
    watcher = build_figure()
    watcher.data.transform(Matrix.Translation(world(*WATCHER)) @
        Matrix.Rotation(-pi/2,4,'Z') @ Matrix.Scale(SCALE*100,4))
    watcher.name = 'SM_Watcher'
    coat(watcher,(.113,.195,.289))
    grid('SM_Shallows',[13.,19.4],[-37.,37.],lambda x,y: WATER,True)
    bpy.ops.object.camera_add(location=world(0,0,EYE))
    camera = bpy.context.object
    camera.name = 'Strand'
    camera.rotation_euler = Vector((cos(PITCH),0,sin(PITCH))).to_track_quat('-Z','Y').to_euler()
    camera.data.clip_start,camera.data.clip_end = 10,1450000
    camera.data.sensor_fit = 'VERTICAL'
    camera.data.lens = camera.data.sensor_height/(2.*.62486935)
    SCENE.camera = camera
    SCENE.render.engine = 'BLENDER_WORKBENCH'
    SCENE.render.resolution_x,SCENE.render.resolution_y = 1536,864
    SCENE.render.resolution_percentage = 100
    for area in bpy.context.screen.areas:
        if area.type != 'VIEW_3D': continue
        view = area.spaces.active
        view.clip_end,view.clip_start = 1450000,10
        view.region_3d.view_perspective = 'CAMERA'
        view.region_3d.view_camera_zoom = 12.
        view.overlay.show_overlays = False
        view.shading.color_type = 'MATERIAL'
        view.shading.show_cavity = True
    SCENE.display.shading.color_type = 'MATERIAL'
    SCENE.display.shading.show_cavity = True
    bpy.ops.object.select_all(action='DESELECT')
    bpy.ops.wm.save_as_mainfile(filepath=str(BOOK),compress=True)


def export():
    if Path(bpy.data.filepath) != BOOK:
        raise RuntimeError('Open Stillreach.blend first')
    destination = ROOT/'Saved/StillreachImport'
    destination.mkdir(exist_ok=True,parents=True)
    for obj in SCENE.objects:
        if obj.type != 'MESH': continue
        if obj.name=='SM_Watcher' and obj.parent:
            export_gesture(obj,destination)
            continue
        bpy.ops.object.select_all(action='DESELECT')
        obj.select_set(True)
        bpy.context.view_layer.objects.active = obj
        bpy.ops.export_scene.fbx(filepath=str(destination/(obj.name+'.fbx')),use_selection=True,
            axis_forward='-Y',axis_up='Z',object_types={'MESH'},mesh_smooth_type='FACE',
            bake_anim=False,colors_type='LINEAR',path_mode='STRIP')
    bpy.ops.object.select_all(action='DESELECT')


def export_gesture(body,destination):
    rig = body.parent
    for name,animated in [('SK_Watcher',False),('A_Convergence',True)]:
        bpy.ops.object.select_all(action='DESELECT')
        rig.data.pose_position = 'POSE' if animated else 'REST'
        rig.select_set(True)
        body.select_set(not animated)
        bpy.context.view_layer.objects.active = rig
        bpy.context.view_layer.update()
        bpy.ops.export_scene.fbx(filepath=str(destination/(name+'.fbx')),use_selection=True,
            object_types={'ARMATURE'} if animated else {'ARMATURE','MESH'},
            axis_forward='-Y',axis_up='Z',use_space_transform=False,apply_unit_scale=True,
            add_leaf_bones=False,use_armature_deform_only=True,mesh_smooth_type='FACE',
            colors_type='LINEAR',path_mode='STRIP',bake_anim=animated,bake_anim_use_all_bones=True,
            bake_anim_use_nla_strips=False,bake_anim_use_all_actions=False,
            bake_anim_step=1.,bake_anim_simplify_factor=0.)


def gesture():
    from stillreach_gesture import rig_watcher
    if Path(bpy.data.filepath)!=BOOK: raise RuntimeError('Open Stillreach.blend')
    body = SCENE.objects['SM_Watcher']
    rig = rig_watcher(body)
    SCENE.frame_set(313)
    bpy.ops.object.select_all(action='DESELECT')
    print('Stillreach bones',len(rig.data.bones),flush=True)
    export_gesture(body,ROOT/'Saved/StillreachImport')
    # Review the open palms from the approach. The saved camera stays put.
    cam = SCENE.camera
    origin, lens, path = cam.matrix_world.copy(),cam.data.lens,SCENE.render.filepath
    cam.location = world(1650,0,942)
    cam.rotation_euler = Vector((1,0,0)).to_track_quat('-Z','Y').to_euler()
    cam.data.lens = 32.
    SCENE.render.filepath = str(ROOT/'Saved/Screenshots/Stillreach/Gesture.png')
    bpy.ops.render.render(write_still=True)
    cam.matrix_world,cam.data.lens,SCENE.render.filepath = origin,lens,path
    bpy.ops.object.select_all(action='DESELECT')
    bpy.ops.wm.save_as_mainfile(filepath=str(BOOK),compress=True)
    bpy.app.timers.register(close_session,first_interval=22.)


def first_pass():
    try:
        if '--gesture' in sys.argv:
            gesture()
            print('Stillreach: gesture exported',flush=True)
            return
        if '--relief' in sys.argv:
            if Path(bpy.data.filepath) != BOOK: raise RuntimeError('Check the active file')
            for name in ('SM_WestSpire','SM_EastSpire','SM_Outwash'):
                bpy.data.objects.remove(bpy.data.objects[name],do_unlink=True)
            geology()
            bpy.ops.wm.save_as_mainfile(filepath=str(BOOK),compress=True)
        else:
            author()
        export()
        SCENE.render.filepath = str(ROOT/'Saved/Screenshots/Stillreach/Silhouettes.png')
        bpy.ops.render.render(write_still=True)
        print('Stillreach: exported',flush=True)
    except Exception:
        traceback.print_exc()
        return
    bpy.app.timers.register(close_session,first_interval=16.)


def close_session():
    if not bpy.data.is_dirty and Path(bpy.data.filepath)==BOOK:
        bpy.ops.wm.quit_blender()


if __name__ == '__main__':
    if '--sculpt' in sys.argv or '--relief' in sys.argv or '--gesture' in sys.argv:
        bpy.app.timers.register(first_pass,first_interval=.8)
    else:
        export()
