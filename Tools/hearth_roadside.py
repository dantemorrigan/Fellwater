"""Fit the overturned carts and woodland remains. The caller saves Hearth."""
from math import atan, cos, degrees, hypot, radians, sin
from pathlib import Path
import sys

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import unreal as u
from dale import ROOT, V, Rot, actors, assets, editor, xyz
from hearth import MAP, tools
from hearth_ridges import surface
from knight import fbx_options
from moonfall import prop

SOURCE = ROOT / 'ArtSource/Hearth/Roadside'
DEST = '/Game/Hearth/Roadside'
TAG = 'HearthRoadside'
FOLDER = 'High road/Lost convoy'

# World coordinates are metres. Each loose object gets its own contact plane.
WRECKS = [
    ('CiderDray',136,-3,56,1.),
    ('Felloe',136.84,-4.18,122,1.),
    ('SpiltCask',136.03,-5.09,14,1.),
    ('SpiltCask',137.66,-3.31,-83,.94),
    ('BrokenAxle',222,-27.08,-163,1.05),
    ('Felloe',221.12,-26.06,25,1.05),
    ('WaysideChest',223.52,-25.92,42,1.),
    ('SpiltCask',222.17,-25.54,-72,.97),
    ('CiderDray',319,-22.9,-14,.91),
    ('Felloe',319.97,-24.21,86,.91),
    ('WaysideChest',317.62,-23.26,27,.94),
    ('SpiltCask',318.56,-24.31,51,.89),
]

# A few scattered bones between groves. Offsets and angles are local to each find.
FINDS = [
    (154,-1.83,0, [('Skull',0,0,-7),('Ribs',.31,-.19,32),('Femur',-.25,-.37,67),
                   ('Humerus',.43,.14,-9),('Femur',.01,-.65,146)]),
    (119,-31.72,62, [('Skull',0,0,31),('Humerus',.18,.17,132),('Femur',.31,-.13,-12)]),
    (161,32,179, [('Ribs',0,0,22),('Humerus',-.33,.19,81),('Skull',.19,.28,17),
                  ('Femur',-.11,-.31,5),('Femur',-.47,-.52,41)]),
    (203,3,-91, [('Skull',0,0,7),('Skull',.29,-.1,-52),('Humerus',.15,.22,24)]),
    (249,-44,12, [('Skull',0,0,0),('Femur',.04,.24,11),('Ribs',-.28,-.2,115)]),
    (365,2.7,47, [('Humerus',0,0,143),('Skull',.34,.16,5),('Femur',.46,-.28,-42)]),
]


def model(name):
    path = DEST+'/'+name
    if assets.does_asset_exist(path):
        return u.load_asset(path)
    job = u.AssetImportTask()
    job.filename = str(SOURCE/(name+'.fbx'))
    job.destination_path = DEST
    job.automated = True
    job.factory = u.FbxFactory()
    opt = fbx_options(False)
    opt.static_mesh_import_data.vertex_color_import_option = u.VertexColorImportOption.REPLACE
    job.options = opt
    tools.import_asset_tasks([job])
    mesh = next(m for m in job.get_objects() if isinstance(m,u.StaticMesh))
    for i,slot in enumerate(mesh.get_editor_property('static_materials')):
        key = str(slot.material_slot_name).split('.')[0].split('_')[0]
        mat = u.load_asset('/Game/Moonfall/Chapel/M_Chapel'+key)
        if not mat:
            raise RuntimeError(f'Check Roadside material {key} on {name}')
        mesh.set_material(i,mat)
    if name in ('CiderDray','BrokenAxle','WaysideChest','SpiltCask'):
        mesh.get_editor_property('body_setup').set_editor_property(
            'collision_trace_flag',u.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
    if not assets.save_loaded_asset(mesh,False):
        raise RuntimeError('Could not save '+path)
    u.log(f'Roadside mesh {name} {mesh.get_bounding_box()}')
    return mesh


def clear_understory(level, marks):
    # Leave trunks, stones and the grass between finds intact.
    allowed = {'Thorn brakes','Pasture','Bent grass','Wild verge','Hill heath',
               'High road - fern banks','High road - thorn cover'}
    total = 0
    for actor in level:
        if str(actor.get_folder_path()) not in allowed:
            continue
        for group in actor.get_components_by_class(u.InstancedStaticMeshComponent):
            indices = set()
            for x,y,r in marks:
                for i in group.get_instances_overlapping_sphere(xyz(x,y,surface(x,y)),100*r+95,True):
                    p = group.get_instance_transform(i,True).translation
                    if hypot(.01*p.x-x,.01*p.y-y)<r:
                        indices.add(i)
            if indices:
                group.modify()
                if not group.remove_instances(sorted(indices,reverse=True)):
                    raise RuntimeError('Could not thin '+actor.get_actor_label())
                total += len(indices)
    u.log(f'Roadside cleared {total} grass and shrub instances beneath props')


def fit():
    if not editor.get_editor_world().get_path_name().startswith(MAP+'.'):
        raise RuntimeError('Open Hearth first')
    names = {m[0] for m in WRECKS} | {'Vale'+b[0] for _,_,_,bones in FINDS for b in bones}
    meshes = {name:model(name) for name in sorted(names)}
    level = actors.get_all_level_actors()
    old = [a for a in level if a.actor_has_tag(TAG) and str(a.get_folder_path()).startswith(FOLDER+'/')]
    if old:
        actors.destroy_actors(old)
    marks = []

    def seat(name,x,y,yaw,size,folder,radius,sink,solid):
        a = radians(yaw)
        dx,dy = radius*cos(a),radius*sin(a)
        grade = (surface(x+dx,y+dy)-surface(x-dx,y-dy))/(2*radius)
        bank = (surface(x+dy,y-dx)-surface(x-dy,y+dx))/(2*radius)
        roll = degrees(atan(bank/hypot(1,grade)))
        pos = xyz(x,y,surface(x,y)-sink)
        actor = prop(f'{name} {x:.2f}',FOLDER+'/'+folder,meshes[name],pos,yaw,solid=solid)
        actor.set_actor_rotation(Rot(roll,degrees(atan(grade)),yaw),False)
        actor.set_actor_scale3d(V(size,size,size))
        if name == 'ValeHumerus':
            # Rest the shoulder and elbow on the same bank, around the FBX pivot.
            actor.add_actor_local_offset(V(-12.6,0,-4.72),False,False)
            actor.add_actor_local_rotation(Rot(0,-55,0),False,False)
        actor.set_editor_property('tags',[TAG])
        actor.static_mesh_component.set_cull_distance(19000. if radius>.6 else 6300.)
        marks.append((x,y,radius+.18))

    for name,x,y,yaw,size in WRECKS:
        dray = name in ('CiderDray','BrokenAxle')
        seat(name,x,y,yaw,size,'Wrecks',.93 if dray else .36,.038 if dray else .025,name!='Felloe')
    for i,(x,y,yaw,bones) in enumerate(FINDS):
        a = radians(yaw)
        for kind,along,across,angle in bones:
            px,py = x+along*cos(a)-across*sin(a),y+along*sin(a)+across*cos(a)
            seat('Vale'+kind,px,py,yaw+angle,1.,f'Grove {i+1:02d}',.14,.013,False)
    clear_understory(level,marks)
    u.log(f'Roadside fitted {len(WRECKS)} cart and cargo pieces, {len(marks)-len(WRECKS)} bones')
