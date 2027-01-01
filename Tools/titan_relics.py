"""Weathered arms and scattered remains below the three giants and on the ice.

Bones use the original Roadside pivots and CC0 source documented in
ArtSource/Hearth/Roadside/SOURCES.md. Keep the knight's assets untouched.
"""
from collections import defaultdict
from math import atan2, cos, degrees, radians, sin
from random import Random

import unreal as u
from dale import Rot, V, actors, editor, scan, spawn, transform, xyz
from moonfall import prop
from titan_survey import lane


# Mesh, east, south, pivot height relative to snow (metres), scale, yaw,
# pitch, roll. The longsword's pivot is the guard and +Z points to the tip.
# At Visor and Tarn, bury the whole hilt so only a shard of blade shows.
WRECKS = {
    'Pass': [
        ('HelmShadow', 8.7,3.28, -.1, 3.4, 147,36,-24),
        ('Longsword', 11.6,4.23, 1.49, 5.35, -26,172,19),
        ('Femur', 7.74,-5.69, -.14, 6.3, -11,-7,7),
        ('Humerus', 8.88,-6.26, -.69, 6.3, -38,-19,24),
        ('Ribs', 31.8,-29.9, -3.63, 41, -28,13,-32),
        ('Femur', 23.6,-18.4, -.98, 22, -46,-9,12),
        ('Scabbard', 24.7,-20.8, 1.05, 7.2, -37,-112,-6),
    ],
    'Visor': [
        ('Grip', 92.6,20.84, .05, 7.7, 205,-18,32),
        ('Scabbard', 93.9,22.47, .27, 6.8, 35,-108,-8),
        ('Femur', 90.8,25.63, -.37, 11.6, -12,-9,16),
        ('Humerus', 91.3,27.24, -1.42, 11.9, 124,-27,11),
        ('Longsword', 118.2,29.4, -.96, 6.9, 7,-30,-13),
        ('Femur', 124.1,31.7, -1.06, 21, 23,23,-12),
    ],
    'Lament': [
        ('HelmShadow', 113.3,10.74, .07, 6.8, 15,-27,43),
        ('Femur', 114.9,9.87, -.54, 7.5, 128,5,-5),
        ('Longsword', 125.24,9.26, 4.65, 11, 138,147,-22),
        ('Grip', 124.7,10.18, .08, 7.2, -34,6,-33),
        ('Ribs', 114.2,-31.7, -5.73, 62, 132,7,-34),
        ('Humerus', 115.1,-23.4, -8.93, 49, -72,-19,20),
        ('Femur', 125.7,-35.3, -1.8, 47, -57,-12,-8),
    ],
    'Watch': [
        ('Humerus', 294.75,12.14, -1.31, 9.2, 162,-23,-5),
        ('Femur', 297.31,13.99, -.26, 8, 32,4,12),
        ('Longsword', 304.34,19.87, 3.61, 9.9, 87,157,12),
        ('HelmShadow', 340.7,45.18, .63, 28, 131,31,24),
        ('Scabbard', 333.5,50.6, 2.13, 17, -15,-116,-4),
        ('Femur', 328.1,81.33, -.99, 32, 198,-11,-2),
        ('Ribs', 341.7,88.5, -6.1, 56, 52,13,22),
    ],
    'Tarn': [
        ('Longsword', 484.31,132.35, -.41, 2.36, 49,-15,17),
        ('Grip', 484.98,132.11, .03, 2.72, 54,-8,11),
        ('Humerus', 479.47,141.02, -2.18, 12.2, 156,-14,-17),
        ('Femur', 479.87,143.93, -.72, 14, 18,5,0),
        ('Ribs', 506.9,138.24, -4.3, 32, 196,-12,26),
        ('Femur', 510.31,143.94, -1.57, 30, 139,8,17),
        ('Scabbard', 491.73,167.53, 1.38, 12, 77,-123,26),
    ],
}


# A single drift follows the windward side of each larger heap. Rock
# splinters are concentrated around the break, thinning away from it.
# x, y, bearing, length, width, height, outlying stone count.
SPALLS = {
    'Pass': [(8.1,-5.92,-9,3.4,1.16,.3,15), (10.6,4.55,17,4.7,1.19,.47,19),
             (28.7,-25.6,-55,8.8,3.6,1.14,18)],
    'Visor': [(92.2,22.34,51,4.2,1.47,.32,16), (91.1,26.35,-25,3.5,1.2,.43,13),
              (118.4,29.5,14,6.4,2.72,.61,23)],
    'Lament': [(113.9,10.92,-13,3.4,1.68,.52,13), (124.5,8.4,-32,4.95,1.52,.66,18),
               (114.3,-26.8,-14,9.3,3.78,1.44,24)],
    'Watch': [(295.6,12.67,34,3.84,1.48,.5,16), (304.8,20.11,48,4.15,1.94,.53,21),
              (335.2,85.5,16,11.1,3.33,1.21,22)],
    'Tarn': [(484.2,132.4,28,2.14,1.03,.16,11), (479.7,143.93,11,5.9,1.84,.28,17),
             (506.5,140.1,106,8.26,2.5,.56,14)],
}


def relics(meshes,palette,ground):
    if not editor.get_editor_world().get_path_name().startswith('/Game/Titans/TitanCliff.'):
        raise RuntimeError('Open TitanCliff before placing the battlefield remains')
    bones = ('Ribs','Humerus','Femur')
    models = {name:u.load_asset('/Game/Hearth/Roadside/Vale'+name) for name in bones}
    for name in ('Longsword','Grip','HelmShadow','Scabbard'):
        models[name] = u.load_asset('/Game/Dale/Knight/SM_'+name)
    stones = [u.load_asset(scan(key)) for key in ('HovsBeachRock','IcelandicBoulder')]
    if not all(models.values()) or not all(stones):
        raise RuntimeError('Missing Roadside, knight or moraine assets')

    tag = 'TitanBattleRemains'
    old = [a for a in actors.get_all_level_actors() if a.actor_has_tag(tag)]
    if old:
        actors.destroy_actors(old)
    rng = Random(8141)
    rand = rng.uniform
    finish = {'Ash':'Bone','Edge':'Steel','Steel':'Steel','Fuller':'Rust','Iron':'Rust',
              'Brass':'Brass','Hide':'Wood','Seam':'Brass','Cord':'Dark','Oxide':'Rust',
              'Gothic':'Rust','Charcoal':'Dark'}
    labels = {'HelmShadow':'Sallet','Grip':'Lost gauntlet','Ribs':'Shattered ribs'}

    for site,remains in WRECKS.items():
        folder = 'Remains/Battlefield/'+site
        for name,x,y,dz,k,yaw,pitch,roll in remains:
            mesh = models[name]
            label = labels.get(name,name)
            if name=='Longsword' and dz<0:
                label = 'Blade shard'
            actor = prop(label,folder,mesh,xyz(x,y,ground(x,y)+dz),yaw,False)
            actor.set_editor_property('tags',[tag])
            actor.set_actor_rotation(Rot(roll,pitch,yaw),False)
            actor.set_actor_scale3d(V(k,k,k))
            comp = actor.static_mesh_component
            for i,slot in enumerate(mesh.get_editor_property('static_materials')):
                key = str(slot.material_slot_name).split('.')[0].split('_')[0]
                comp.set_material(i,palette[finish.get(key,'Bone' if name in bones else 'Rust')])
            comp.set_cull_distance(min(38000.,9000.+k*1030.))

        batches = defaultdict(list)
        for x,y,yaw,length,width,height,count in SPALLS[site]:
            a = radians(yaw)
            dx,dy = cos(a),sin(a)
            radius = .42*length
            start = ground(x-dx*radius,y-dy*radius)
            end = ground(x+dx*radius,y+dy*radius)
            z = ground(x,y)
            if abs((start+end)*.5-z)<height:
                pitch = degrees(atan2(end-start,2*radius))
                batches['Drifts'].append(transform(x,y,z-.22*height,yaw,
                                           length/7,width/2.5,height,pitch))
            for _ in range(count):
                u1 = rand(-.61,.61)*length
                v1 = rand(-.88,.88)*width
                px,py = x+u1*dx-v1*dy,y+u1*dy+v1*dx
                if abs(py-lane(px))<2.94:
                    continue
                index = rng.randrange(2)
                span = length*(.026+.116*rng.random()**2)
                scale = span/(1.24,2.56)[index]
                batches[index].append(transform(px,py,ground(px,py)-.18*span,
                    yaw+rand(-72,72),scale,scale*rand(.55,1.2),scale*rand(.48,1.1),
                    rand(-16,16),rand(-21,23)))
        for group,poses in batches.items():
            drift = group=='Drifts'
            mesh = meshes['CorniceBank'] if drift else stones[group]
            actor = spawn(u.Actor,'Wind lips' if drift else 'Stone splinters',folder)
            actor.set_editor_property('tags',[tag])
            comp = u.DaleEditing.plant_group(actor,mesh,poses,13500,True,False)
            if not drift:
                for i in range(comp.get_num_materials()):
                    comp.set_material(i,palette['Granite'])
        u.log(f'Titans: {site} - {len(remains)} relics, {sum(map(len,batches.values()))} details')
