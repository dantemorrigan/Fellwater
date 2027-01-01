"""Install the Hearth village and hill road in the open Hearth level."""
from pathlib import Path
import sys

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import unreal as u
from dale import ROOT, actors, assets, editor, save
from hearth import DEST, MAP, tools
from knight import fbx_options
import hearth_finishes, hearth_roofs, hearth_roadside, hearth_setts, hearth_supplies, hearth_watch


def sanctuary():
    # Replace only the furniture. The nave, glass and walking surface keep
    # their original transforms and the shafts through the roof stay intact.
    name = 'VespersFurnishings'
    task = u.AssetImportTask()
    task.filename = str(ROOT/'ArtSource/Hearth/VespersFurnishings.fbx')
    task.destination_path = DEST
    task.destination_name = name
    task.factory = u.FbxFactory()
    task.replace_existing = task.replace_existing_settings = task.automated = True
    opt = fbx_options(False)
    opt.static_mesh_import_data.vertex_color_import_option = u.VertexColorImportOption.REPLACE
    task.options = opt
    tools.import_asset_tasks([task])
    mesh = next(m for m in task.get_objects() if isinstance(m, u.StaticMesh) and m.get_name() == name)
    if abs(mesh.get_bounding_box().max.z - 309) > 3:
        raise RuntimeError('Check the altar scale')
    for i, slot in enumerate(mesh.get_editor_property('static_materials')):
        key = str(slot.material_slot_name).split('.')[0].split('_')[0]
        if key == 'Flame':
            key = 'Soot'  # A previous import may retain the unused slot.
        path = {'Fellstone': '/Game/Hearth/M_VespersStone',
                'Brass': '/Game/Dale/Knight/M_Brass',
                'Iron': '/Game/Dale/Knight/M_Iron'}.get(key, '/Game/Moonfall/Chapel/M_Chapel'+key)
        finish = u.load_asset(path)
        if not finish:
            raise RuntimeError('Missing finish for '+key)
        mesh.set_material(i,finish)
    mesh.get_editor_property('body_setup').set_editor_property(
        'collision_trace_flag',u.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
    if not assets.save_loaded_asset(mesh,False):
        raise RuntimeError('Could not save Vespers furniture')
    for actor in actors.get_all_level_actors():
        if not actor.actor_has_tag('Vespers') or not isinstance(actor,u.PointLight):
            continue
        label = actor.get_actor_label()
        if label in ('The remaining taper','Amber on the altar'):
            actors.destroy_actor(actor)
        elif label in ('Votive window','Reflection off the altar'):
            light = actor.get_component_by_class(u.PointLightComponent)
            light.modify()
            light.set_light_color(u.LinearColor(.58,.70,1.,1.) if label == 'Votive window'
                                  else u.LinearColor(.62,.73,1.,1.))
    u.log('Hearth: Vespers furniture and moonlight installed')


def install():
    if not editor.get_editor_world().get_path_name().startswith(MAP+'.'):
        raise RuntimeError('Open Hearth before fitting the village')
    hearth_finishes.prepare()
    hearth_roofs.fit()
    hearth_watch.fit()
    hearth_supplies.fit()
    hearth_setts.fit()
    hearth_roadside.fit()
    sanctuary()
    save()
    u.log('Hearth: saved village, chapel and high road')


if __name__ == '__main__':
    install()
