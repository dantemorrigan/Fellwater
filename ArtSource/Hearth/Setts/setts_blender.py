"""Re-export Setts.blend, or lay the original courses in a fresh Blender scene."""
from bisect import bisect_right
from functools import lru_cache
from math import atan, cos, hypot, sin
from pathlib import Path
from random import Random
import sys

import bpy
from mathutils import Vector

HERE = Path(__file__).resolve().parent
sys.dont_write_bytecode = True
sys.path.insert(0,str(HERE.parents[2]/'Tools'))
from chapel_blender import Section
from hearth_survey import lane, terrain_axes
from terrain_finish import stations
from topography import smooth
from trail_verges import terrain
from vespers_paving import stone
from vespers_site import verge


# Bounds along the road, signed offset, surviving width in metres and fraction
# of original setts left in place. Broad aprons sit in the pools of lamplight.
RUNS = {
    'CroftSetts': [
        (2.9,7.7,.34,2.44,.86), (9.2,10.6,-.61,1.04,.63),
        (11.2,15.4,-.14,2.85,.91), (16.6,21.7,.21,2.44,.82),
        (23.2,24.6,.62,.87,.57), (25.7,31.8,-.23,2.65,.92),
        (32.5,37.4,.16,2.73,.89), (38.1,39.8,-.28,1.58,.69),
        (40.8,47.5,-.12,2.86,.96), (48.7,53.2,.29,2.44,.88),
    ],
    'VespersSetts': [
        (55.4,57.7,.43,1.67,.73), (58.6,62.6,-.28,2.35,.89),
        (64.8,69.4,.21,2.51,.91), (71.9,75.8,-.2,2.14,.83),
        (78.7,83.4,.39,1.98,.81), (86.3,87.8,-.48,1.51,.73),
        (88.4,91.8,.28,2.33,.87), (94.1,98.2,-.2,2.49,.88),
        (100.7,102.3,.44,1.16,.59), (104.8,111.6,-.03,2.76,.93),
    ],
    'FirstBendSetts': [
        (114.3,117.9,-.33,1.74,.76), (121.1,123.4,.56,1.15,.63),
        (132.9,136.8,.09,2.07,.74), (151.7,153.4,-.49,1.12,.65),
        (164.3,168.8,.16,1.8,.68), (184.4,186.1,.55,.98,.67),
    ],
    'PassSetts': [
        (207.7,211.6,-.06,1.86,.7), (218.8,222.3,-.3,1.58,.67),
        (247.1,248.7,.45,1.19,.59), (265.6,269.9,.02,1.93,.76),
        (290.3,291.8,-.42,1.15,.66), (316.2,320.1,.23,1.73,.8),
    ],
    'RidgeSetts': [
        (343.3,345.1,.51,1.25,.68), (359.6,364.4,-.13,2.07,.79),
        (379.3,381.4,.26,1.51,.67), (399.9,405.1,-.14,2.03,.77),
        (417.4,419.6,-.41,1.27,.62), (427.6,431.7,.08,1.88,.79),
    ],
    'PortcullisSetts': [
        (434.2,440.3,.06,2.26,.82), (442.2,444.1,.43,1.4,.7),
        (445.6,451.7,-.12,2.22,.85), (453.3,457.4,.09,2.26,.86),
        (458.6,462.3,-.12,2.32,.9), (463.,469.26,0,3.02,.98),
    ],
}
ground = terrain('Hearth')
xs,ys = terrain_axes()
track = stations('SM_HearthVale')


@lru_cache(maxsize=32768)
def rut(i,j):
    # Match DaleEditing::PressTrail at the grid vertices before interpolation.
    x,y = xs[i],ys[j]
    n = bisect_right(track,(x,float('inf')))
    if not 0<n<len(track):
        return 0.
    a,b,w,h = track[n-1]
    c,d,q,k = track[n]
    t = (x-a)/(c-a)
    side = abs(y-b-t*(d-b))/hypot(1,(d-b)/(c-a))
    width = w+t*(q-w)
    return (h+t*(k-h))*(1-smooth(.14*width,width,abs(side-.69)))


def road(x,y):
    i,j = bisect_right(xs,x)-1,bisect_right(ys,y)-1
    u,v = (x-xs[i])/(xs[i+1]-xs[i]), (y-ys[j])/(ys[j+1]-ys[j])
    middle = rut(i+1,j) if u>v else rut(i,j+1)
    delta = (1-max(u,v))*rut(i,j)+abs(u-v)*middle+min(u,v)*rut(i+1,j+1)
    return 100*ground(x,y)-delta


def centre(x):
    # The battlements face due west, while the last survey spline drifts left.
    return lane(x)*(1-smooth(463.,469.,x))


def heading(x):
    return atan((centre(x+.1)-centre(x-.1))/.2)


def course(part,rng,start,end,offset,width,chance):
    x = start
    while x<end-.18:
        turn = heading(x)
        length = min(rng.uniform(.315,.47),(end-x)/cos(turn))
        mid = x+.5*length*cos(turn)
        x += length*cos(turn)
        turn = heading(mid)
        curvature = (heading(mid+.2)-heading(mid-.2))*cos(turn)/.4
        left = offset-width/2+rng.uniform(-.1,.16)
        right = offset+width/2+rng.uniform(-.15,.1)
        count = max(2,round((right-left)/rng.uniform(.45,.57)))
        joints = [left]+[left+(right-left)*(i+rng.uniform(-.26,.26))/count for i in range(1,count)]+[right]
        for i,(a,b) in enumerate(zip(joints,joints[1:])):
            edge = i==0 or i==count-1
            ragged = (.14 if edge else 0.)+(.31 if min(mid-start,end-mid)<.47 else 0.)
            if rng.random()>chance-ragged:
                continue
            cross = (a+b)/2
            u,v = mid-cross*sin(turn),centre(mid)+cross*cos(turn)
            if 75<u<96 and verge(-9.65-v,u-87.1)<.92:
                continue
            # Follow the shorter inside radius and leave deep, irregular mud seams.
            half = (length*(1-curvature*cross)-rng.uniform(.015,.036))*.5
            span = (b-a-rng.uniform(.016,.044))*.5
            twist = .07 if edge else .033
            angle = turn+rng.uniform(-twist,twist)
            dx = (road(u+.17,v)-road(u-.17,v))/34
            dy = (road(u,v+.17)-road(u,v-.17))/34
            z = road(u,v)+rng.uniform(.25 if edge else .85,2.03)
            for p,q in ((half,span),(-half,span),(-half,-span),(half,-span)):
                du,dv = p*cos(angle)-q*sin(angle),p*sin(angle)+q*cos(angle)
                z = min(z,road(u+du,v+dv)+3.1-100*(du*dx+dv*dy))
            finish = rng.choice(('Fellstone','Fellstone','Shale','Dressed'))
            if edge and rng.random()<.33:
                finish = 'Greenstone'
            bounds = (100*(u-half),100*(u+half),100*(v-span),100*(v+span))
            stone(part,rng,bounds,z,finish,depth=10,wear=rng.uniform(1.05,1.85),
                  angle=angle,slope=(dx,dy))


def build():
    if set(bpy.context.scene.objects.keys())-{'Camera','Light','Cube'}:
        raise RuntimeError('Use an empty scene to lay the first courses')
    bpy.ops.object.select_all(action='SELECT')
    bpy.ops.object.delete()
    scene = bpy.context.scene
    scene.unit_settings.system = 'METRIC'
    scene.unit_settings.scale_length = .01
    for i,(name,runs) in enumerate(RUNS.items()):
        collection = bpy.data.collections.new(name)
        scene.collection.children.link(collection)
        rng = Random(587+i)
        for start,end,offset,width,chance in runs:
            part = Section(f'Station {start:.1f}')
            course(part,rng,start,end,offset,width,chance)
            if part.faces:
                part.finish(collection)
    for area in bpy.context.screen.areas:
        if area.type=='VIEW_3D':
            view = area.spaces.active
            view.clip_start,view.clip_end = 1.,74000.
            view.overlay.show_overlays = False
            view.shading.color_type = 'MATERIAL'
            view.shading.show_cavity = True
            view.shading.cavity_type = 'BOTH'
            view.region_3d.view_location = (4400,667,-10)
            view.region_3d.view_distance = 705
            view.region_3d.view_rotation = Vector((1,.19,-.72)).to_track_quat('-Z','Y')


def export():
    bpy.context.view_layer.update()
    for name in RUNS:
        bpy.ops.object.select_all(action='DESELECT')
        for obj in bpy.data.collections[name].objects:
            obj.select_set(True)
            bpy.context.view_layer.objects.active = obj
        bpy.ops.export_scene.fbx(filepath=str(HERE/(name+'.fbx')),use_selection=True,
                                 bake_anim=False,axis_forward='-Y',axis_up='Z',mesh_smooth_type='FACE',
                                 object_types={'MESH'},colors_type='LINEAR',path_mode='STRIP')
    bpy.ops.object.select_all(action='DESELECT')


if __name__ == '__main__':
    new = not bpy.data.filepath
    if new:
        build()
    elif Path(bpy.data.filepath).resolve() != HERE/'Setts.blend':
        raise RuntimeError('Use Setts.blend to re-export the edited courses')
    export()
    if new:
        bpy.ops.wm.save_as_mainfile(filepath=str(HERE/'Setts.blend'),compress=True)
