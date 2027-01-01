"""Blender 5.3 refit of Blackspire.blend and selected GreatHall.blend masters.

Run once on the original castle. Keep the two saved scenes for subsequent edits.
"""
from pathlib import Path
from math import cos, sin
import sys
import bpy
import bmesh
from mathutils import Vector

ROOT=Path(__file__).resolve().parents[1]
KEEP=ROOT/'ArtSource/Hearth/Blackspire.blend'
HALL=ROOT/'ArtSource/Blackspire/GreatHall.blend'
sys.path.insert(0,str(ROOT/'Tools'))
sys.dont_write_bytecode=True


def trim(mesh,low,high):
    # Split only faces crossing the excavation planes. Preserve the UVs,
    # sculpted buttresses and painted stone variation outside the cut.
    faces=list(mesh.faces)
    for dim in range(3):
        for bound,sign in [(low[dim],1),(high[dim],-1)]:
            inside,edges=[],set()
            for face in faces:
                distances=[sign*(v.co[dim]-bound) for v in face.verts]
                if min(distances)>=-.0001:
                    inside.append(face)
                elif max(distances)>.0001:
                    edges.update(face.edges)
                    inside.append(face)
            if edges:
                normal=Vector((0,0,0))
                normal[dim]=1
                result=bmesh.ops.bisect_plane(mesh,geom=list(edges)+inside,
                    plane_co=normal*bound,plane_no=normal,dist=.0001)
                inside.extend(e for e in result['geom'] if isinstance(e,bmesh.types.BMFace))
            faces=[f for f in set(inside) if f.is_valid and sign*(f.calc_center_median()[dim]-bound)>=-.0001]
            if not faces:
                return
    bmesh.ops.delete(mesh,geom=faces,context='FACES')


def fracture(mesh,x,y,z,dx,dy):
    # Follow an oblique shear plane through the belfry. Recess the broken
    # bedding at the top and leave the individual spur shafts standing proud.
    cut=bmesh.ops.bisect_plane(mesh,geom=list(mesh.verts)+list(mesh.edges)+list(mesh.faces),
        plane_co=(x,y,z),plane_no=(dx,dy,1),dist=.0001,clear_outer=True)
    edges=[e for e in cut['geom_cut'] if isinstance(e,bmesh.types.BMEdge) and e.is_boundary]
    caps=bmesh.ops.holes_fill(mesh,edges=edges,sides=0)['faces']
    for v in {v for e in edges for v in e.verts}:
        a,b=v.co.x-x,v.co.y-y
        v.co.z+=82*sin(.009*a+.004*b)+46*cos(.019*b)+18*sin(.046*a+.023*b)
    bmesh.ops.triangulate(mesh,faces=caps)


def keep():
    import keep_blender
    if Path(bpy.data.filepath).resolve()!=KEEP:
        raise RuntimeError('Open Blackspire.blend')
    scene=bpy.context.scene
    cuts={'Belfry L':(4900,2200,7920,.56,-.28),
          'Barbican R':(1700,-2900,3210,-.61,.38),
          'Watch L':(3000,1400,4600,-.94,-.31),
          'Transept R':(6700,-2800,5690,.11,.66),
          'West lantern':(2800,0,3470,-.42,.15)}
    if not scene.get('OpenGatehouse'):
        if not set(cuts).issubset(bpy.data.objects.keys()):
            raise RuntimeError(str(bpy.data.objects.keys()))
        for obj in list(scene.objects):
            if obj.type!='MESH':
                continue
            mesh=bmesh.new()
            mesh.from_mesh(obj.data)
            mesh.transform(obj.matrix_world)
            if obj.name in cuts:
                fracture(mesh,*cuts[obj.name])
            if obj.name=='Portcullis':
                old={'Soot','Oak','Shale','Lime'}
                # Retain the stone archivolts. The two timber leaves are
                # independently hinged in Unreal, including all ironwork.
                fixed=[f for f in mesh.faces if obj.data.materials[f.material_index].name in old and
                       abs(f.calc_center_median().y)<427 and f.calc_center_median().z<1654]
                bmesh.ops.delete(mesh,geom=fixed,context='FACES')
                trim(mesh,(-36,-397,-4),(38,397,1650))
            trim(mesh,(.1,-1640,-1120),(7260,1640,2630))
            # The light well behind the east rose opens to the slope beyond.
            trim(mesh,(7160,-525,114),(11000,525,2238))
            # Take the ruined side of the lantern down to the broken vault.
            trim(mesh,(2570,96,2520),(3590,1240,5400))
            mesh.transform(obj.matrix_world.inverted())
            bmesh.ops.triangulate(mesh,faces=[f for f in mesh.faces if len(f.verts)>3])
            mesh.to_mesh(obj.data)
            mesh.free()
            obj.data.update()
            print('Conservation',obj.name,len(obj.data.polygons),flush=True)
        scene['OpenGatehouse']=True
        bpy.ops.wm.save_as_mainfile(filepath=str(KEEP),compress=True)
    keep_blender.export()
    scene.render.filepath=str(ROOT/'Saved/Screenshots/GreatHall/RestoredKeep.png')
    bpy.ops.render.render(write_still=True)


def hall(names=('WestDoor','EastWindow','Cresset','Rail','Winding')):
    if Path(bpy.data.filepath).resolve()!=HALL:
        bpy.ops.wm.open_mainfile(filepath=str(HALL),load_ui=False)
    import hall_blender as hall
    for name in names:
        master=bpy.data.objects[name]
        old=master.data
        detail=hall.Section(name)
        hall.DRAWINGS[name](detail)
        new=detail.finish(master.users_collection[0])
        data=new.data
        for linked in list(bpy.context.scene.objects):
            if linked.type=='MESH' and linked.data==old:
                linked.data=data
        bpy.data.objects.remove(new,do_unlink=True)
        if not old.users:
            bpy.data.meshes.remove(old)
        data.name=name
    bpy.context.view_layer.update()
    # Opening a second file invalidates the command-line window context.
    # FBX gets its selection through the new window's view layer.
    with bpy.context.temp_override(window=bpy.context.window_manager.windows[0]):
        hall.export(names)
    bpy.ops.wm.save_as_mainfile(filepath=str(HALL),compress=True)
    print('Blackspire meshes ready',flush=True)


if __name__=='__main__':
    bpy.context.preferences.filepaths.save_version=0
    keep()
    hall()
