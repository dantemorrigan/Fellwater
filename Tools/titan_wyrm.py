"""The tarn and the sword ridge, in local metres with the snout facing -X.

Keep the skull, mandible and each rib separate in the Blender collections.
The circumferential sections below follow the bone, not the slope of the ground.
"""
from math import cos, radians, sin, tau
from random import Random

import numpy as np


COLORS = dict(Bone=(.53, .45, .32), Dark=(.048, .035, .023), Steel=(.20, .23, .27),
              Rust=(.19, .079, .028), Brass=(.45, .26, .11), Wood=(.09, .05, .04))


def spline(points, divisions):
    p = np.asarray(points, float)
    if divisions == 1:
        return p
    padded = np.concatenate(([p[0]], p, [p[-1]]))
    a, b, c, d = (padded[i:i+len(p)-1] for i in range(4))
    t = np.arange(divisions)[:, None, None] / divisions
    sections = b + .5*t*((c-a)+t*((2*a-5*b+4*c-d)+t*(-a+3*b-3*c+d)))
    return np.concatenate((sections.transpose(1, 0, 2).reshape(-1, p.shape[1]), p[-1:]))


def unit(v):
    return v / np.linalg.norm(v, axis=-1, keepdims=True)


def refine_bone(obj):
    # Keep each tooth, bar of the orbit and rib as its own closed shell.
    # The cap loops are the broken ends and fine tips of the original lofts.
    mesh = obj.data
    ends = np.zeros(len(mesh.edges), dtype='f')
    tips = np.zeros(len(mesh.vertices), dtype='f')
    for face in mesh.polygons:
        if len(face.vertices)==4:
            continue
        for i in face.loop_indices:
            loop = mesh.loops[i]
            ends[loop.edge_index] = 1.
            tips[loop.vertex_index] = 1.
    mesh.attributes.new('crease_edge','FLOAT','EDGE').data.foreach_set('value',ends)
    mesh.attributes.new('crease_vert','FLOAT','POINT').data.foreach_set('value',tips)
    mesh.update()
    rounding = obj.modifiers.new('Weathered bone','SUBSURF')
    rounding.subdivision_type = 'CATMULL_CLARK'
    rounding.levels = rounding.render_levels = 1
    rounding.use_creases = True
    # The FBX triangles should follow the rounded surface, not define its cage.
    obj.modifiers.new('Export diagonals','TRIANGULATE')


class Part:
    def __init__(self, name, seed=11):
        self.name = name
        self.rng = Random(seed)
        self.verts, self.faces, self.surfaces = [], [], []

    def loft(self, sections, surface='Bone'):
        rings = np.asarray(sections)
        count, n = rings.shape[:2]
        start = len(self.verts)
        self.verts.extend(rings.reshape(-1, 3).tolist())
        # Wind for the Y reflection when linking to the Blender scene.
        self.faces.append(tuple(range(start, start+n)))
        for j in range(count-1):
            base = start+j*n
            for i in range(n):
                a, b = base+i, base+(i+1)%n
                self.faces.append((a, a+n, b+n, b))
        last = start+(count-1)*n
        self.faces.append(tuple(reversed(range(last, last+n))))
        self.surfaces.extend([surface] * (len(self.faces)-len(self.surfaces)))

    def bone(self, controls, across=(0, 1, 0), *, side=1, steps=3, sides=14, wear=.07,
             surface='Bone'):
        # Each station has its own width and depth. Parallel transport keeps
        # the thin edges of the ribs continuous around the turn of the chest.
        profile = spline(controls, steps)
        center = profile[:, :3]
        tangents = unit(np.gradient(center, axis=0))
        u = np.empty_like(tangents)
        for i, t in enumerate(tangents):
            ref = u[i-1] if i else across
            u[i] = unit(ref - np.dot(t, ref)*t)
        v = np.cross(tangents, u)
        a = np.arange(sides)[None, :] * (tau/sides)
        p = np.arange(len(profile))[:, None]
        f = self.rng.uniform(0, tau)
        # Fluting, a longitudinal keel and the raised, pitted bone at joints.
        radius = 1 + wear*(np.cos(3*a+f+.07*p) + .47*np.sin(5*a-.23*p)
                           + .38*np.cos(9*a+.57*p+f) + .48*np.cos(.98*p+f))
        w, h = np.maximum(profile[:, 3:5].T, .014)
        row = (center[:, None] + u[:, None]*(w[:, None]*radius*np.cos(a))[:, :, None]
               + v[:, None]*(h[:, None]*radius*np.sin(a))[:, :, None])
        self.loft(row if side > 0 else row[:, ::-1]*(1, -1, 1), surface)

    def link(self, collection, pose=None):
        import bpy
        import bmesh
        p = np.array(self.verts)
        if pose:
            p = pose(p)
        mesh = bpy.data.meshes.new(self.name)
        mesh.from_pydata((p * (100, -100, 100)).tolist(), [], self.faces)
        names = list(dict.fromkeys(self.surfaces))
        for name in names:
            mat = bpy.data.materials.get(name)
            if not mat:
                mat = bpy.data.materials.new(name)
                mat.diffuse_color = (*COLORS[name], 1.)
            mesh.materials.append(mat)
        for face, surface in zip(mesh.polygons, self.surfaces):
            face.material_index = names.index(surface)
            face.use_smooth = surface in ('Bone', 'Dark') and len(face.vertices) == 4
        if 'Bone' not in names:
            bm = bmesh.new()
            bm.from_mesh(mesh)
            bmesh.ops.triangulate(bm, faces=bm.faces[:])
            bm.to_mesh(mesh)
            bm.free()
        mesh.update()
        obj = bpy.data.objects.new(self.name, mesh)
        collection.objects.link(obj)
        if 'Bone' in names:
            refine_bone(obj)


def vault(skull):
    # Each side of the skull roof thins to a curled edge above the orbits.
    # Centre-line keel, paired sutures, frontal plates, undercut palate.
    half = [(0, 1), (.095, .89), (.24, .85), (.41, .75), (.58, .82),
            (.78, .65), (1, .24), (.9, .08), (.57, .14), (.38, -.22), (0, -.26)]
    section = np.array(half + [(-y, z) for y, z in half[-2:0:-1]])
    roof = spline([(-17.7, 12, .36, .78), (-16.4, 12.6, 2.1, 2.9),
                   (-14.8, 13.5, 1.82, 3.1), (-12.1, 13.6, 1.52, 3.85),
                   (-9, 13.2, 2.68, 4.1), (-6, 12.2, 3.87, 5.4),
                   (-3.4, 12, 4.52, 6.2), (-1, 11.6, 4.14, 7.8),
                   (2.8, 11.25, 4.58, 9.04), (5.9, 10.7, 7.68, 8.82),
                   (8.6, 10.44, 8.4, 8.1), (11.2, 9.6, 6.8, 6.7),
                   (13.6, 10.3, 4.55, 3.38), (14, 10.4, 2.12, 1.2)], 5)
    rows = []
    for i, (x, z, w, h) in enumerate(roof):
        yz = section*(w, h)
        yz[:, 1] += .117*np.sin(yz[:, 0]*3+i*1.27) + .08*np.cos(yz[:, 0]+i*.39)
        rows.append(np.column_stack((np.full(len(yz), x), yz))[::-1] + (0, 0, z))
    skull.loft(rows)
    skull.bone([(-16.1, 0, 14.8, .09, .14), (-12, 0, 17, .38, .67),
                (-7, 0, 17.03, .56, .69), (-1, 0, 18.95, .7, .84),
                (4, 0, 19.96, .65, 1.13), (7, 0, 19.22, .52, 1.89),
                (11.5, 0, 18.15, .06, .05)])
    skull.bone([(2, 0, 11.2, 1.1, 1.4), (7.6, 0, 11, 4.5, 3.84),
                (10, 0, 10.56, 6.13, 4.26), (13.5, 0, 10, 3.6, 3)], sides=22)
    for side in (-1, 1):
        # The lacrimal, jugal and postorbital bars enclose a deep orbit.
        skull.bone([(-1.3, 3.47, 13.11, 1.12, 2.28), (1.88, 3.62, 13.27, 2.04, 3.96),
                    (5.25, 3.7, 13.14, 1.91, 3.39), (6.2, 3.2, 13.32, 1.41, 1.52)],
                   side=side, surface='Dark')
        skull.bone([(-3, 5.44, 10.75, 1.7, 1.5), (-3.43, 5.75, 13.86, 1.56, 1.3),
                    (-2.08, 6.13, 15.93, 1.19, 1.6), (1.15, 7.37, 17.6, 1.55, 1.37),
                    (5.8, 8, 17.64, 2, 1.96), (8.82, 7.53, 14.3, 2.5, 2.6),
                    (8.45, 7.84, 10.08, 2.25, 1.6), (7.8, 8.11, 7.2, 2.15, 1.9)],
                   side=side, sides=20, steps=5)
        skull.bone([(-4, 5.3, 11.9, 1.2, .94), (-.45, 7.3, 10.73, 1.25, .95),
                    (3.9, 8.33, 9.57, 1.14, .92), (5.84, 8.1, 10.84, 1.43, 1.9),
                    (5.42, 8.04, 14.8, 1.21, 1.1), (4.62, 7.62, 17.82, 1.45, 1.7)],
                   side=side, sides=16, steps=4)
        skull.bone([(-3.7, 5.7, 14.33, .3, .14), (-1, 7.11, 16.58, 1, 1),
                    (2, 8.75, 18.47, .74, 1.54), (6.4, 9.73, 21.47, .09, .08)],
                   side=side)
        # Leave the nasal opening and antorbital fenestra open to the light.
        skull.bone([(-16.75, .25, 13.58, .63, 1.22), (-16, 2.65, 14.2, .85, 1.22),
                    (-12.75, 3.74, 15.75, .65, .77), (-10.11, 3.93, 13.82, 1.05, 1.43),
                    (-8, 3.1, 14.32, 1.28, 1.84), (-5.72, 3, 14.71, 1.5, 1.67)],
                   across=(1, 0, 0), side=side)
        skull.bone([(-10.57, 4, 12.53, .96, 1), (-7.14, 5.1, 15.39, 1, .85),
                    (-4.95, 5.44, 16.29, 1.33, .88), (-1.42, 5.24, 17.86, 1.44, .76),
                    (4.01, 4.28, 18.69, 2.41, 1.4)], side=side)
        skull.bone([(-1, 6, 9.54, 1.68, 1.55), (3.6, 7, 7.53, 1.45, 1.05),
                    (6.2, 8.26, 6.87, 2.57, 2.24), (10, 8.89, 7.64, 1.56, 1.98),
                    (16, 10.6, 8.92, .13, .11)], side=side)
        skull.bone([(6.84, 7, 15.2, 2.1, 2), (10, 8.3, 14.44, 2.5, 1.8),
                    (12, 9.6, 14.12, 1.84, 1.34), (19, 11.4, 16.6, .1, .09)],
                   side=side)
        horn = [(2.6, 5.8, 15.2, 2.2, 2.6), (5.69, 7.69, 17.62, 3.3, 3.1),
                (8.33, 10.36, 19.23, 2.42, 2.14), (11.65, 13.46, 20.48, 1.6, 1.46),
                (14.77, 15.94, 22.61, .96, .84), (18.42, 17.61, 26.78, .08, .07)]
        if side < 0:
            horn[-2:] = [(14.24, 15.64, 22.09, 1.09, 1.22),
                         (15.41, 16.21, 23.61, .7, .84)]
        skull.bone(horn, across=(0, 0, 1), steps=7, sides=22, side=side, wear=.112)
        # Jagged temporal frill over the upper neck. The broken side still
        # carries a sliver of bone that has split away from the main horn.
        skull.bone([(6.47, 7.64, 19.71, .54, .38), (9.1, 10.91, 21.22, .66, .36),
                    (12.73, 14.76, 22.53, .3, .24), (14.41, 15.6, 24.17, .1, .09)],
                   side=side, across=(0, 0, 1))
        for x, y, z, dx, dy, dz in [(7.3, 7.7, 16, 5.3, 4.8, 1.2), (7, 8, 15, 4, 5, -.4),
                                   (8, 8, 13, 2.9, 4.6, -2), (8, 8, 8, 3, 5.8, .34),
                                   (3.5, 7, 9, 3, 3.3, .7), (-6.82, 4, 15, 2.6, 2.83, 2.48)]:
            dz += skull.rng.uniform(-.56, .56)
            skull.bone([(x, y, z, 1.24, 1.57), (x+dx*.38, y+dy*.36, z+dz*.29, 1.08, .7),
                        (x+dx, y+dy, z+dz, .055, .045)], side=side, across=(1, 0, 0),
                       wear=.163, sides=10)


MAXILLA = [(-17.63, .16, 12.36, .7, 1.52), (-16.67, 2.28, 12.81, 1.31, 1.85),
           (-14.39, 3.61, 12.81, 1.11, 1.27), (-10.32, 4.16, 12.1, 1.24, 1.69),
           (-7.93, 4.66, 11.31, 1.14, 1.84), (-3.5, 5.69, 10.62, 1.31, 1.41),
           (.89, 6.86, 9.02, 1.1, 1.26), (4.66, 7.21, 7.53, 1.56, 1.25)]
MANDIBLE = [(-15.41, .08, 1, .78, 1.56), (-14.12, 2.52, 1, 1.21, 1.38),
            (-11.72, 3.45, 1.33, .95, 1.35), (-8.51, 4.33, 1.09, 1.14, 1.24),
            (-4.33, 5.2, 1.62, 1.07, 1.77), (-.31, 5.95, 1.77, .94, 1.24),
            (3.34, 6.94, 2.61, 1.42, 1.74), (7.61, 7.24, 4.31, 2.1, 1.84),
            (9.11, 7.19, 5.62, 1.42, 1.12)]


def jaw(part, upper):
    profile = MAXILLA if upper else MANDIBLE
    ridge = spline(profile, 32)
    lengths = np.r_[0, np.cumsum(np.linalg.norm(np.diff(ridge[:, :3], axis=0), axis=1))]
    up = -1 if upper else 1
    if not upper:
        part.bone([(-15.94, 0, 1.36, 1.68, .84), (-14.41, 0, 1.48, 3.37, 1.49),
                   (-13, 0, 1.12, 3.75, 1.04), (-10.27, 0, .82, .37, .41)])
    for side in (-1, 1):
        part.bone(profile, across=(0, 0, 1), steps=6, sides=20, side=side)
        if not upper:
            part.bone([(-3.12, 5.45, 1.5, .93, .91), (.72, 6.59, 3.38, 1.13, .98),
                       (2.8, 7.47, 5.34, .86, 1.4), (3.34, 7.68, 6.31, .58, 1.19),
                       (6.5, 7.67, 4.1, .96, 1.4)], side=side)
            part.bone([(3.2, 6.41, 2.35, .99, 1.6), (6.3, 7.27, 2.46, 1.56, 1.89),
                       (8.34, 7.53, 2.3, 1.07, 1.08), (12.9, 8.81, 1.68, .14, .09)],
                      side=side)
        # Deep sockets on either side of the longest fangs. Two broken teeth
        # and empty sockets break up the comb at the front of the mouth.
        d = .56
        for i, length in enumerate([1.81, 2.1, 1.18, 3.87, 2.52, 1.53, 1.69, 1.43, 1.82,
                                    2.83, 1.82, 1.67, 1.14, 2, 1.65, 1.39, 1.22, 1, .81, .71]):
            radius = .22 + .101*length
            x, y, z, h, _ = ridge[np.searchsorted(lengths, d)]
            d += radius*2+.16
            length *= part.rng.uniform(.78, 1.09) * (1 if upper else .79)
            z += up * .84*h
            part.bone([(x, y, z-up*.91, radius, radius), (x, y, z, radius*1.34, radius*1.34),
                       (x, y, z+up*.27, radius, radius)], steps=2, side=side)
            if i*side in ((-6, 5, -12, 17) if upper else (6, -5, 12, -17)):
                continue
            lean = .06 if upper else -.21
            tooth = [(x, y, z, radius*.97, radius),
                     (x+lean, y-.06, z+up*.47*length, radius*.71, radius*.82),
                     (x+2*lean+length*.21, y-.19, z+up*.91*length, radius*.24, radius*.31),
                     (x+2*lean+length*.32, y-.23, z+up*length, .03, .03)]
            if i*side in (1, -9):
                tooth = tooth[:2]
            part.bone(tooth, steps=3, sides=11, side=side, wear=.037)


# Abscissa, drift, vertebral centre, lateral span, height of neural spine.
# The broken last thoracic vertebra twists away from the rest of the animal.
BACK = [
    (11, 0, 10.4, 0, 6), (16, -1, 11.3, 0, 6.5), (21, -2, 13.7, 0, 7.5),
    (26, -3.4, 16.8, 8, 9.7), (31, -4, 20.7, 11.8, 11.2),
    (36, -4.3, 24, 14.2, 13.5), (41.5, -4.3, 26.9, 16.9, 14.84),
    (47, -4, 28.7, 19.6, 15.81), (52.7, -3.2, 30.1, 21.63, 15.24),
    (58.4, -2.07, 31.2, 22.84, 14.93), (64, -.57, 32.32, 23.4, 13.48),
    (69.7, 1.1, 32.73, 23.24, 11.89), (75.5, 3.2, 32.85, 22.47, 12.1),
    (81, 5.1, 32.76, 21, 11.4), (86.5, 6.7, 32.39, 18.94, 10.53),
    (92, 7.5, 31.26, 16.37, 8.72), (97.5, 7.76, 29.6, 12.6, 8.56),
    (103, 7.21, 27.65, 8, 6.3), (108.5, 5.62, 25.74, 0, 7.91),
    (114, 3.9, 23.46, 0, 7.68), (119, 2, 20.91, 0, 6.3), (124, -.2, 18.57, 0, 5.6),
    (129, -2, 16.33, 0, 5.2), (134, -3.1, 14.88, 0, 5), (139, -4, 13.43, 0, 4.54),
    (144, -4.5, 11.77, 0, 4.2), (149, -4.88, 10.53, 0, 3.8)
]


def vertebra(part, height, i):
    # Flared centrum, neural arch and swept dorsal process.
    part.bone([(-3.5, 0, 0, 1.58, 1.34), (-2.57, 0, 0, 3.19, 3.07),
               (-2, 0, 0, 3.44, 3.25), (-.33, 0, 0, 2.93, 2.72),
               (1.8, 0, 0, 2.98, 2.79), (2.56, 0, .08, 3.41, 3.27),
               (3.03, 0, .1, 3.12, 3.02)], steps=2, sides=15, wear=.12)
    dx = part.rng.uniform(3.84, 6.7)
    dy = part.rng.uniform(-1.63, 1.64)
    crest = [(-.52, 0, 1.94, 2.14, 2.67), (.46, 0, 3.51, 1.54, 2.28),
             (dx*.39, .44*dy, height*.64, .86, 1.26),
             (dx*.79, .81*dy, height*.92, .49, .66),
             (dx, dy, height, .09, .07)]
    if i in (6, 13, 14):
        crest = crest[:3]
    part.bone(crest, sides=12, wear=.142)
    for s in (-1, 1):
        part.bone([(-.86, 1.5, .44, 2.02, 1.54), (-.44, 3.72, .7, 1.41, 1.11),
                   (1.1, 5.4, .73, 1.47, .92), (3.14, 6.35, .45, .17, .24)],
                  across=(1, 0, 0), side=s, sides=11, steps=2)


def rib(part, width, depth, i, side):
    # Follow the capitulum out and back to a second contact at the tubercle.
    # Each of the long costal blades then curls underneath the sternum.
    scale = min(1., .59+width*.022)
    width *= part.rng.uniform(.96, 1.047)
    rake = (i-5)*.62 + part.rng.uniform(2, 4.51)
    part.bone([(-1.35, 1.52, 1.32, 1.02, .86), (-1.94, 4.15, 1.32, 1.44, 1.18),
               (-.32, width*.49, -.45, .83, .92)], across=(1, 0, 0), side=side)
    stations = [(-.64, 1.73, -.22, 1.26, 1.07), (.31, 4.46, .42, 1.82, 1.59),
                (.37, width*.46, -.28, 1.84, 1.14), (.26*rake, width*.75, -.18*depth, 1.42, 1.12),
                (.87*rake, width*.97, -.37*depth, 1.35, .98),
                (1.32*rake, width, -.62*depth, 1.24, .91),
                (1.38*rake, width*.84, -.82*depth, 1.01, .78),
                (1.29*rake, width*.61, -.98*depth, .82, .67),
                (.8*rake, width*.27, -1.08*depth, .41, .46)]
    broken = {-4: 5, -7: 7, -12: 4, -13: 6, -17: 7, 5: 4, 9: 7, 10: 6, 16: 5}
    if side*i in broken:
        stations = stations[:broken[side*i]]
        x, y, z, w, h = stations[-1]
        stations.append((x+.62, y+1.66, z-1.27, .52, .47))
        stations.append((x+1, y+2.25, z-2.51, .36, .13))
    part.bone([(x, y, z, w*scale, h*scale) for x, y, z, w, h in stations],
              across=(1, 0, 0), side=side, steps=4, sides=15, wear=.097)


def spine(collection, raised):
    back = np.asarray(BACK)
    if raised:
        back[:, 1] *= -1
        # Carry the underside of the neck round to the raised chin. At
        # the tarn the animal faces nearly straight down the axial line.
        back[:4, :2] = [(9.2, 11.4), (13.05, 7.82), (17.78, 5.45), (23.7, 4.1)]
        back[:4, 2] -= (3.09, 2.36, 1.82, .65)
        back[18:, 2] = [27.2, 26.8, 26.41, 26.95, 27.61, 26.39, 25.54, 24.05, 21.5]
    else:
        back[:2, 1] = (1.43, .19)
    tangents = unit(np.gradient(back[:, :3], axis=0))
    for i, (x, y, z, width, height) in enumerate(back):
        roll = radians(5*sin(i*.39) + (4 if raised else -3))
        k = min(1.03, 1.16 - .026*max(0, i-10))

        def place_rib(p):
            return (x, y, z) + p @ np.array([
                (1, 0, 0), (0, k*cos(roll), k*sin(roll)), (0, -k*sin(roll), k*cos(roll))])

        def place_joint(p):
            tangent = tangents[i]
            across = unit(np.cross((0, 0, 1), tangent))
            return (x, y, z) + p @ np.array([1.09*tangent, k*across, k*np.cross(tangent, across)])

        joint = Part(f'Vertebra {i+1:02}', 89*i+25)
        vertebra(joint, height, i)
        joint.link(collection, place_joint)
        if not width:
            continue
        for side in (-1, 1):
            rib_part = Part(f'Rib {i-2:02} {"L" if side<0 else "R"}', 31*i+14*side)
            rib(rib_part, width, z-.102*x+4, i, side)
            rib_part.link(collection, place_rib)


def greatsword(collection):
    sword = Part('The nail of the north')
    # The central groove survives on both sides. The trailing edge is broken
    # below the crosspiece, exposing a run of heavily oxidised steel.
    half = [(-1, 0), (-.83, -.37), (-.28, -1), (-.21, -.94),
            (-.17, -.66), (.17, -.66), (.21, -.94), (.28, -1), (.83, -.37), (1, 0)]
    section = half + [(x, -y) for x, y in half[-2:0:-1]]
    sword.loft([[(w*x if x < .97 else w*x-chip, d*y, z) for x, y in section]
                for z, w, d, chip in [(3, .16, .1, 0), (13, 1.76, .45, 0), (32, 2.36, .61, 0),
                                      (33.4, 2.45, .67, 0), (34.8, 2.5, .72, .25),
                                      (35.1, 2.56, .73, .12), (35.4, 2.62, .74, .35),
                                      (35.7, 2.62, .74, 0), (44, 2.81, .84, 0),
                                      (44.34, 3.03, .94, 0), (47, 3.1, 1, 0)]], 'Steel')
    for side in (-1, 1):
        sword.bone([(0, 0, 47, 1.57, 1.61), (2.86*side, 0, 46.84, 1.42, 1.41),
                    (6.32*side, 0, 46.72, .94, .8), (9.7*side, 0, 46.37, .77, .71),
                    (11.3*side, 0, 46.33, 1.04, 1.48), (12.03*side, 0, 46.35, 1.25, 1.96)],
                   surface='Rust', steps=2, sides=8, wear=.021)
        sword.bone([(0, .84, 43.62, .21, .27), (0, 1.18, 46.14, 1.91, 1.21),
                    (0, 1.11, 47.73, 1.31, 1.26), (0, .84, 49.08, .22, .58)],
                   across=(1, 0, 0), surface='Brass', side=side, sides=6, steps=1, wear=.01)
    sword.bone([(0, 0, 47.5, 1.36, 1.26), (0, 0, 50.68, 1.16, 1.14),
                (0, 0, 55.56, .89, .89), (0, 0, 61.18, .94, .94)], surface='Wood', wear=.012)
    for z, w in [(48.56, 1.64), (49.67, 1.52), (54.43, 1.16), (59.63, 1.13)]:
        sword.bone([(0, 0, z-.38, w, w), (0, 0, z, w+.14, w+.14), (0, 0, z+.38, w, w)],
                   surface='Brass', wear=.012, sides=10)
    sword.bone([(0, 0, 60.05, 1.03, 1.03), (0, 0, 61.43, 2.13, 2.13),
                (0, 0, 62.27, 2.14, 2.14), (0, 0, 63.7, .87, .87), (0, 0, 64.34, .22, .22)],
               surface='Rust', wear=.024, sides=9, steps=1)

    def incline(p):
        a = radians(12)
        blade = (3.4, 0, 0) + p @ np.array([(cos(a), 0, sin(a)), (0, 1, 0), (-sin(a), 0, cos(a))])
        return turn_head(blade, True)

    sword.link(collection, incline)


HINGE = (7.5, 0, 6.4)


def turn_head(p, raised):
    yaw = radians(-72 if raised else 21)
    roll = radians(2.8 if raised else -5.4)
    pivot = (7.3, 17.6, 5.83) if raised else (7.5, 0, 7.5)
    turn = np.array([(cos(yaw), sin(yaw), 0), (-sin(yaw), cos(yaw), 0), (0, 0, 1)])
    tilt = np.array([(1, 0, 0), (0, cos(roll), sin(roll)), (0, -sin(roll), cos(roll))])
    return pivot + (p-HINGE) @ tilt @ turn


def head_pose(upper, raised):
    pitch = radians((28 if upper else 1.2) if raised else (-4.8 if upper else -1.5))
    nod = np.array([(cos(pitch), 0, -sin(pitch)), (0, 1, 0), (sin(pitch), 0, cos(pitch))])
    return lambda p: turn_head(HINGE + (p-HINGE) @ nod, raised)


def build():
    import bpy
    for name, raised in [('Tarn', False), ('Wyrm', True)]:
        collection = bpy.data.collections.new(name)
        bpy.context.scene.collection.children.link(collection)
        skull = Part('Cranium and horns', 311 if raised else 62)
        mandible = Part('Mandible', 413 if raised else 691)
        vault(skull)
        jaw(skull, True)
        jaw(mandible, False)
        skull.link(collection, head_pose(True, raised))
        mandible.link(collection, head_pose(False, raised))
        spine(collection, raised)
        if raised:
            greatsword(collection)
