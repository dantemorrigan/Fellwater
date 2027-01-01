"""Fit the three Roofworks.blend collections to existing Hearth crofts.

Export one FBX per collection, with the Cottage reference excluded. Keep
the shared origin, centimetres, -Y forward, Z up and linear vertex colours.
"""
import sys
from math import cos, radians, sin
from pathlib import Path

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import unreal as u
from dale import V, actors, editor
from hearth import MAP, model
from moonfall import prop


def fit():
    if not editor.get_editor_world().get_path_name().startswith(MAP + '.'):
        raise RuntimeError('Open Hearth before fitting the roofs')
    folder = 'Crofts/Roofworks'
    level = actors.get_all_level_actors()
    cottages = {a.get_actor_label(): a for a in level if str(a.get_folder_path()) == 'Crofts'}
    plots = {i: cottages[f'Croft {i:02d}'] for i in range(1, 13)}
    if any(a.static_mesh_component.static_mesh.get_name() not in ('Cottage','TallCroft') for a in plots.values()):
        raise RuntimeError('Check the replaced cottage before fitting the roof')
    finishes = {'Brass': u.load_asset('/Game/Dale/Knight/M_Brass'),
                'Azure': u.load_asset('/Game/Hearth/M_VespersAzure'),
                'Amber': u.load_asset('/Game/Hearth/M_VespersHoney')}
    loft = model('HartLoft', finishes)
    watch = model('WatchLantern', finishes)
    flue = model('TwinFlue', finishes)
    tall = model('TallCroft', nanite=True)
    upper = (3, 5, 7, 9)
    for i in upper:
        plots[i].modify()
        plots[i].static_mesh_component.set_static_mesh(tall)
    for mesh, height in [(loft, 731), (watch, 1148), (flue, 891), (tall, 967)]:
        box = mesh.get_bounding_box()
        u.log(f'Roofworks: {mesh.get_name()} {box}')
        if abs(box.max.z - height) > 2:
            raise RuntimeError('Check export scale and origin')
    for a in level:
        if str(a.get_folder_path()) == folder and a.actor_has_tag('Roofworks'):
            actors.destroy_actor(a)

    def place(i, mesh, along=0., size=1., rear=False):
        house = plots[i]
        scale = house.get_actor_scale3d()
        yaw = house.get_actor_rotation().yaw
        a = radians(yaw)
        # Keep the dormer sill on the 45 degree slope at every size.
        across = (1 if rear else -1) * 367 * (1-size)
        delta = V((along*cos(a)-across*sin(a))*scale.x,
                  (along*sin(a)+across*cos(a))*scale.y, (308*(1-size)+(252 if i in upper else 0))*scale.z)
        actor = prop(f'{i:02d} {mesh.get_name()} {along}', folder, mesh,
                     house.get_actor_location()+delta, yaw+(180 if rear else 0), solid=False)
        actor.set_actor_scale3d(scale * size)
        actor.set_editor_property('tags', ['Roofworks'])

    place(1, loft)
    place(2, loft, -235, .68)
    place(2, loft, 235, .68)
    place(2, watch, -130)
    place(3, flue)
    place(4, loft, -210, .84)
    place(5, watch, -330)
    place(5, loft, 22, 1., rear=True)
    place(6, loft, 155, .87)
    place(6, flue)
    place(7, loft, -206, .74, rear=True)
    place(7, loft, 80, .62)
    place(9, watch, -115)
    place(10, loft)
    place(10, flue)
    place(11, flue, 170)
    place(12, loft, -174, .72)
    u.log('Roofworks: four upper floors, seventeen roof additions')
