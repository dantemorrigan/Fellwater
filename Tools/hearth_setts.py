"""Install the worn sections of road from Setts.blend. The caller saves Hearth."""
from pathlib import Path
import sys

sys.dont_write_bytecode = True
sys.path.insert(0,str(Path(__file__).resolve().parent))
import unreal as u
from dale import ROOT, V, actors, assets, editor
from hearth import MAP, tools
from knight import fbx_options
from moonfall import prop

SOURCE = ROOT / 'ArtSource/Hearth/Setts'
DEST = '/Game/Hearth/Setts'
FOLDER = 'High road/Old paving'
TAG = 'HearthRoadSetts'
# Bounds in survey metres. Every export shares the actual terrain origin.
SECTIONS = (
    ('CroftSetts', 2.9, 53.2),
    ('VespersSetts', 55.4, 111.6),
    ('FirstBendSetts', 114.3, 186.1),
    ('PassSetts', 207.7, 320.1),
    ('RidgeSetts', 343.3, 431.7),
    ('PortcullisSetts', 434.2, 469.26),
)


def import_section(name,start,end):
    path = DEST+'/'+name
    existing = assets.does_asset_exist(path)
    if existing:
        mesh = u.load_asset(path)
    else:
        task = u.AssetImportTask()
        task.filename = str(SOURCE/(name+'.fbx'))
        task.destination_path = DEST
        task.automated = True
        task.factory = u.FbxFactory()
        opt = fbx_options(False)
        opt.static_mesh_import_data.build_nanite = True
        opt.static_mesh_import_data.vertex_color_import_option = u.VertexColorImportOption.REPLACE
        task.options = opt
        tools.import_asset_tasks([task])
        mesh = next(m for m in task.get_objects() if isinstance(m,u.StaticMesh))
        for i,slot in enumerate(mesh.get_editor_property('static_materials')):
            finish = str(slot.material_slot_name).split('.')[0].split('_')[0]
            mat = u.load_asset('/Game/Moonfall/Chapel/M_Chapel'+finish)
            if not mat:
                raise RuntimeError(f'Check paving material {finish} on {name}')
            mesh.set_material(i,mat)
    # Each mesh spans tens of metres, but a stone's crown is only 1–3 cm
    # above the lane. A reduced ray tracing proxy casts triangular shadows
    # through the surface. Keep all the source faces for these six strips.
    settings = mesh.get_editor_property('nanite_settings')
    target = u.NaniteFallbackTarget.PERCENT_TRIANGLES
    if not existing or settings.fallback_target != target or settings.fallback_percent_triangles != 1.:
        settings.set_editor_properties(dict(fallback_target=target, fallback_percent_triangles=1.))
        mesh.set_editor_property('nanite_settings', settings)
        if not assets.save_loaded_asset(mesh,False):
            raise RuntimeError('Could not save '+path)
    box = mesh.get_bounding_box()
    if abs(.01*box.min.x-start)>2.4 or abs(.01*box.max.x-end)>2.4:
        raise RuntimeError(f'Check the road origin and export scale of {name} {box}')
    u.log(f'High road paving {name} {box}')
    return mesh


def fit():
    if not editor.get_editor_world().get_path_name().startswith(MAP+'.'):
        raise RuntimeError('Open Hearth first')
    meshes = [import_section(*section) for section in SECTIONS]
    old = [a for a in actors.get_all_level_actors()
           if a.actor_has_tag(TAG) and str(a.get_folder_path())==FOLDER]
    if old:
        actors.destroy_actors(old)
    for mesh in meshes:
        # Preserve the smooth terrain collision and the knight's existing foot traces.
        actor = prop(mesh.get_name(),FOLDER,mesh,V(),solid=False)
        actor.set_editor_property('tags',[TAG])
    u.log(f'High road paving installed in {len(meshes)} sections')


if __name__ == '__main__':
    # Refresh mesh settings independently of the shared map.
    for section in SECTIONS:
        import_section(*section)
