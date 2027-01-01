"""The Watcher, sculpted in the frontal view of the supplied 640 x 904 study.

The section elevations are measured down from the top edge of the image.
Front faces -Y in Blender. The body is 100 m from crown to lower leg tip.
"""
from math import cos, exp, sin, tau

import bpy
from mathutils import Vector


# Rows give image y, left and right silhouette, front and back depth.
# Keep the tilt of the head separate from the turn of the rib cage.
TRUNK = [
    (69, 301, 306, -8, -4),
    (71, 293, 314, -16, 3),
    (77, 286, 322, -23, 10),
    (86, 282, 326, -27, 14),
    (97, 278, 326, -30, 16),
    (111, 275, 324, -32, 16),
    (124, 275, 320, -32, 11),
    (133, 277, 315, -30, 8),
    (141, 280, 308, -25, 8),
    (148, 280, 304, -18, 9),
    (153, 279, 303, -14, 10),
    (163, 270, 303, -14, 15),
    (169, 259, 304, -16, 20),
    (172, 233, 305, -20, 24),
    (178, 218, 316, -24, 27),
    (185, 211, 329, -30, 31),
    (194, 211, 341, -34, 33),
    (204, 216, 345, -36, 35),
    (218, 222, 336, -36, 33),
    (232, 225, 332, -34, 29),
    (247, 231, 328, -30, 27),
    (265, 238, 322, -25, 25),
    (282, 242, 316, -21, 24),
    (300, 247, 311, -18, 23),
    (309, 245, 312, -18, 23),
    (322, 241, 317, -19, 27),
    (339, 237, 323, -21, 31),
    (351, 235, 325, -22, 32),
    (364, 238, 321, -20, 30),
    (377, 250, 311, -17, 23),
    (386, 269, 298, -12, 18),
    (391, 278, 290, -6, 9),
    (393, 282, 286, -2, 5),
]

NEAR_ARM = [
    (172, 211, 217, -10, -6), (175, 205, 227, -19, 0),
    (183, 200, 233, -26, 6), (196, 194, 234, -31, 10),
    (208, 189, 226, -28, 11), (220, 186, 219, -24, 10),
    (237, 186, 213, -22, 7), (252, 182, 210, -23, 9),
    (270, 178, 207, -26, 10), (289, 173, 201, -25, 9),
    (312, 168, 193, -20, 8), (330, 164, 190, -17, 10),
    (340, 162, 189, -16, 11), (350, 163, 186, -17, 7),
    (364, 161, 183, -23, 5), (382, 159, 184, -27, 4),
    (400, 162, 183, -27, 1), (413, 164, 181, -24, -2),
    (441, 163, 175, -23, -6), (466, 160, 173, -22, -7),
    (489, 156, 172, -23, -7), (501, 154, 169, -24, -8),
    (509, 153, 171, -25, -10), (525, 152, 179, -29, -9),
    (541, 150, 181, -30, -8), (552, 148, 176, -29, -10),
    (565, 145, 168, -27, -11), (576, 143, 167, -25, -11),
    (586, 145, 166, -23, -12), (596, 152, 162, -20, -15),
]

FAR_ARM = [
    (191, 332, 337, 5, 9), (194, 326, 349, -1, 16),
    (201, 322, 355, -6, 22), (212, 322, 356, -9, 24),
    (225, 326, 355, -4, 24), (241, 331, 353, 0, 24),
    (262, 331, 351, 0, 23), (282, 332, 351, 2, 23),
    (303, 333, 353, 5, 26), (322, 334, 357, 7, 29),
    (338, 336, 358, 6, 29), (353, 334, 361, -1, 29),
    (365, 334, 364, -3, 29), (380, 339, 362, -2, 22),
    (403, 347, 363, -1, 16), (428, 352, 366, -2, 13),
    (455, 353, 368, -3, 11), (480, 353, 369, -4, 11),
    (503, 349, 368, -6, 12), (522, 351, 367, -6, 11),
    (539, 348, 369, -10, 12), (554, 346, 371, -13, 11),
    (571, 344, 376, -13, 9), (584, 351, 376, -13, 8),
    (597, 357, 375, -11, 7), (605, 363, 372, -7, 4),
]

NEAR_LEG = [
    (345, 247, 254, -7, 0), (350, 239, 264, -16, 13),
    (362, 232, 273, -24, 19), (377, 231, 277, -27, 19),
    (399, 233, 277, -29, 17), (424, 235, 276, -28, 14),
    (448, 236, 275, -26, 12), (477, 239, 275, -25, 10),
    (502, 242, 276, -24, 7), (525, 247, 279, -24, 6),
    (543, 251, 280, -26, 6), (555, 251, 280, -24, 6),
    (578, 251, 281, -21, 9), (604, 254, 281, -19, 10),
    (630, 259, 281, -16, 6), (660, 263, 281, -13, 4),
    (689, 266, 281, -11, 2), (712, 269, 276, -9, -2),
    (730, 271, 272, -8, -7),
]

FAR_LEG = [
    (342, 308, 313, 3, 9), (350, 298, 321, -4, 21),
    (364, 289, 325, -9, 27), (377, 282, 325, -11, 30),
    (390, 280, 324, -10, 32), (407, 286, 320, -5, 34),
    (426, 287, 316, 0, 33), (449, 286, 316, 3, 34),
    (477, 286, 317, 4, 35), (507, 286, 318, 5, 38),
    (531, 285, 318, 5, 38), (550, 283, 319, 5, 38),
    (568, 280, 316, 6, 39), (594, 277, 308, 9, 38),
    (620, 276, 302, 12, 35), (649, 276, 296, 15, 32),
    (675, 277, 290, 18, 31), (696, 279, 286, 20, 26),
    (712, 283, 284, 21, 22),
]


def bell(t):
    return exp(-t*t)


def torso(u, v, a, facing):
    """Relief along the breastbone, clavicles, flank and hip crests."""
    if v < 143:
        # A convex, featureless mask above a narrowing jaw.
        return 3 * bell((v - 111)/21) * facing**3 + 1.4 * bell((v - 135)/8) * facing
    x = u - (286 - (v - 179)*0.043)
    r = abs(x)
    y = v - 0.13*x
    relief = 2.3 * bell((r - 8 - 0.28*(y - 149))/3.2) * bell((y - 165)/15)
    relief += 3.8 * bell((y - 188 + 0.18*r)/3.6) * bell((r - 32)/23)
    relief -= 2.9 * bell(x/4) * bell((y - 204)/27)
    relief += 5.3 * bell((r - 29)/22) * bell((y - 207)/15)
    relief -= 2.4 * bell((y - 224 + 0.007*(r - 24)**2)/3.2) * bell((r - 27)/22)
    for rib in (235, 247, 259, 271):
        relief += 1.9 * bell((y - rib + 0.20*r)/3.7) * bell((r - 29)/17)
    relief += 2.8 * bell((r - 11)/9) * bell((y - 277)/39)
    relief -= 1.7 * bell(x/3.3) * bell((v - 297)/42)
    relief += 3.8 * bell((r - 28 + (v - 330)*0.51)/5) * bell((v - 339)/23)
    relief += 2.3 * bell((r - 20)/8) * bell((y - 311)/27)
    spine = 3.4 * bell((r - 10)/7) * bell((v - 229)/64)
    return relief * facing**1.5 - spine * max(0, sin(a))**2


def arm(u, v, a, facing):
    side = -1 if u < 278 else 1
    y = v - (13 if side > 0 else 0)
    twist = a + side * (y - 339)*0.012
    relief = 2.4 * bell((y - 207)/23) * cos(3*twist)
    relief += 2.1 * bell((y - 275)/43) * cos(2*twist)
    relief += 1.6 * bell((y - 369)/28) * sin(3*twist)
    relief += 1.2 * bell((y - 426)/68) * cos(5*twist)
    relief += 1.1 * bell((y - 543)/38) * cos(8*twist)
    return relief * (facing - max(0, sin(a)))


def leg(u, v, a, facing):
    phase = a + (1 if u > 281 else -1) * (v - 370)*0.005
    relief = 2.8 * bell((v - 420)/63) * cos(3*phase)
    relief += 1.7 * bell((v - 469)/46) * cos(5*phase)
    relief += 3.5 * bell((v - 547)/13) * facing**3
    relief += 2.4 * bell((v - 609)/48) * cos(3*phase)
    return relief * (facing - max(0, sin(a)))


def sections(rows, steps):
    """Cubic interpolation with bounded slopes at the silhouettes."""
    for i in range(len(rows)-1):
        left, right = rows[i:i+2]
        before = rows[max(0, i-1)]
        after = rows[min(i+2, len(rows)-1)]
        def slope(prev, cur, nxt):
            a, b = cur-prev, nxt-cur
            return 2*a*b/(a+b) if a*b > 0 else 0
        for j in range(steps):
            t = j/steps
            yield tuple(b + (c-b)*t*t*(3-2*t) + slope(a,b,c)*t*(1-t)**2
                        - slope(b,c,d)*t*t*(1-t)
                        for a,b,c,d in zip(before, left, right, after))
    yield rows[-1]


class Watcher:
    def __init__(self):
        self.verts = []
        self.faces = []
        self.uv = []
        self.drift = []

    def ring(self, points, texels, drift, first, last):
        start = len(self.verts)
        n = len(points)
        self.verts.extend(points)
        self.uv.extend((u/640, 1-v/904) for u,v in texels)
        self.drift.extend([drift] * n)
        if first:
            self.faces.append(tuple(range(start, start+n)))
        else:
            for i in range(n):
                p, q = start+i, start+(i+1)%n
                self.faces.append((p-n, p, q, q-n))
        if last:
            self.faces.append(tuple(reversed(range(start, start+n))))

    def carve(self, profile, shape, count):
        rows = list(sections(profile, 4))
        for i, (v, left, right, front, back) in enumerate(rows):
            points, texels = [], []
            center = (left + right)/2
            for k in range(count):
                a = tau*k/count
                u = center + 0.5*(right-left)*cos(a)
                depth = 0.5*(front+back) + 0.5*(back-front)*sin(a)
                depth -= shape(u, v, a, max(0, -sin(a)))
                points.append(((u-278)/6.61, depth/6.61, (730-v)/6.61))
                inset = min(2.0, 0.17*(right-left))
                texels.append((u - inset*cos(a), max(72, v)))
            self.ring(points, texels, 0, i == 0, i == len(rows)-1)

    def strand(self, profile, finger=False):
        count = 14 if finger else 8
        rows = list(sections(profile, 5))
        centers = [Vector((u-278, depth, 730-v))/6.61 for u,v,depth,r in rows]
        for i, (u,v,depth,radius) in enumerate(rows):
            t = i/(len(rows)-1)
            axis = (centers[min(i+1,len(rows)-1)] - centers[max(0,i-1)]).normalized()
            across = axis.cross(Vector((0,1,0))).normalized()
            out = across.cross(axis)
            points, texels = [], []
            for k in range(count):
                a = tau*k/count
                step = across*cos(a) + out*sin(a)*(0.82 if finger else 1)
                points.append(centers[i] + step*(radius/6.61))
                if finger:
                    texels.append((u + 0.55*radius*step.x, v - 0.55*radius*step.z))
                else:
                    texels.append((282 + 7*cos(a), 207 + t*90))
            self.ring(points, texels, 0 if finger else t*t, i == 0, i == len(rows)-1)

    def finish(self):
        mesh = bpy.data.meshes.new("Watcher")
        mesh.from_pydata(self.verts, [], self.faces)
        mesh.update()
        mesh.polygons.foreach_set("use_smooth", [True]*len(mesh.polygons))
        uv = mesh.uv_layers.new(name="UVMap")
        uv.data.foreach_set("uv", [f for loop in mesh.loops for f in self.uv[loop.vertex_index]])
        color = mesh.color_attributes.new(name="Drift", type='BYTE_COLOR', domain='POINT')
        color.data.foreach_set("color", [c for d in self.drift for c in (d, 0, 0, 1)])
        obj = bpy.data.objects.new("Watcher", mesh)
        bpy.context.collection.objects.link(obj)
        return obj


# Image x, image y, depth, radius. The index fingers break away from
# the others, leaving two long slivers of sky beneath the palms.
DIGITS = [
    [(169,526,-18,6), (175,544,-21,6), (185,565,-23,4.2), (191,581,-25,5.4),
     (189,594,-27,4.1), (194,615,-30,2.6), (196,625,-31,0.3)],
    [(160,565,-19,5), (163,583,-20,5.6), (161,605,-23,4.7), (163,625,-24,4),
     (168,641,-24,3.8), (168,658,-22,2.9), (172,675,-21,0.3)],
    [(154,568,-16,6), (154,586,-17,6.5), (156,606,-17,5.6), (161,634,-18,4.7),
     (163,648,-19,4.6), (165,663,-20,3.2), (168,672,-21,0.3)],
    [(150,568,-14,4), (149,579,-13,5.5), (151,593,-11,5.1), (156,619,-10,3.8),
     (161,643,-10,3.2), (161,655,-11,2.5), (160,670,-13,0.3)],
    [(355,552,-1,6), (350,573,-2,6.2), (344,587,-4,5), (342,609,-6,3.3),
     (338,635,-9,3.8), (339,651,-12,2), (342,661,-13,0.25)],
    [(360,572,-6,5.4), (360,591,-7,5.2), (362,616,-8,4.9), (363,642,-6,4.5),
     (360,662,-5,3.5), (361,673,-4,2), (359,681,-2,0.3)],
    [(365,576,-1,7), (366,597,-1,6.7), (367,623,-1,6.2), (368,649,0,5.8),
     (365,671,1,4), (359,687,4,0.3)],
    [(370,575,3,5.3), (371,594,5,5.4), (372,624,6,4.7), (372,645,7,4.6),
     (369,663,8,3.6), (366,675,8,2.6), (360,685,8,0.25)],
]

FILAMENTS = [
    [(246,202,19,4), (194,193,42,2.4), (155,161,70,2.1), (122,128,110,2.5),
     (86,89,134,1.8), (63,48,164,0.2)],
    [(204,198,41,1.8), (176,191,61,1.4), (151,175,73,1.1), (124,134,101,0.15)],
    [(243,212,17,4.2), (191,208,40,2.8), (150,205,64,2.2),
     (112,197,90,1.1), (83,190,117,0.15)],
    [(269,187,20,4.6), (226,157,43,3), (201,132,60,2.3), (179,94,84,2.2),
     (165,43,93,2), (153,-9,104,1.4), (146,-31,129,0.15)],
    [(225,156,42,1.6), (212,139,51,1.3), (197,125,65,1.3), (181,124,79,1.4),
     (175,112,85,1.1), (174,79,99,0.15)],
    [(251,191,12,3), (238,143,51,1.7), (218,75,79,2), (215,24,113,1.3),
     (219,-16,134,1.1), (215,-29,141,0.15)],
    [(304,182,21,3.2), (313,126,63,2.4), (325,77,86,1.7), (334,20,120,1.2),
     (335,-8,131,0.15)],
    [(297,199,21,5), (334,174,45,3.3), (372,144,71,2.5), (409,101,98,2.3),
     (436,49,128,1.5), (461,1,158,1.2), (473,-25,181,0.15)],
    [(321,173,50,1.8), (344,185,63,1.4), (356,178,70,1.1), (366,156,80,1.1),
     (377,140,84,0.2)],
    [(356,157,58,1.6), (390,130,84,1.4), (404,110,95,1.1), (426,63,116,0.18)],
    [(302,235,16,3.4), (360,248,48,1.8), (418,250,82,1.4), (472,241,114,2.2),
     (520,218,141,2.6), (560,198,143,3.2), (606,155,171,3.6), (641,128,188,1.4),
     (650,118,207,0.15)],
    [(253,250,15,6.3), (224,283,34,4.9), (212,315,50,2.6), (211,356,72,2),
     (220,411,95,1.7), (226,466,108,1.3), (231,512,112,0.9), (222,581,127,0.15)],
    [(261,294,14,5.3), (237,310,31,4.8), (225,332,47,3.1), (226,393,68,2.2),
     (232,448,86,1.6), (228,499,114,1.1), (232,550,124,1), (240,641,143,0.5),
     (246,699,153,0.15)],
    [(227,410,74,1.4), (223,422,83,1.2), (225,468,91,1.1), (221,519,107,1),
     (225,562,119,0.8), (218,641,139,0.7), (219,710,144,0.15)],
]


def build_figure():
    watcher = Watcher()
    watcher.carve(TRUNK, torso, 72)
    for profile in (NEAR_ARM, FAR_ARM):
        watcher.carve(profile, arm, 36)
    for profile in (NEAR_LEG, FAR_LEG):
        watcher.carve(profile, leg, 40)
    for digit in DIGITS:
        watcher.strand(digit, finger=True)
    for filament in FILAMENTS:
        watcher.strand(filament)
    return watcher.finish()
