"""Bake the two reflection-only sections from the GreenForest survey."""
from math import dist
from struct import Struct, pack

from blackwater_survey import wood_vertex
from forest_road import REPAIRS, ROOT, road_vertex


def write_section(stream, grid):
    # Same vertex layout and clockwise winding as the sedan and level.
    vertex = Struct('<8f4B')
    rows, cols = len(grid), len(grid[0])
    stream.write(pack('<ii', rows * cols, 6 * (rows - 1) * (cols - 1)))
    for i, row in enumerate(grid):
        for j, p in enumerate(row):
            a, b, c = delta(grid[max(0, i-1)][j], grid[min(rows-1, i+1)][j])
            x, y, z = delta(row[max(0, j-1)], row[min(cols-1, j+1)])
            normal = (b*z - c*y, c*x - a*z, a*y - b*x)
            length = dist(normal, (0, 0, 0))
            assert normal[2] > 0
            color = [round(min(1., max(0., t)) * 255) for t in p[5:]]
            stream.write(vertex.pack(*p[:3], *(n / length for n in normal), *p[3:5], *color))
    for i in range(rows-1):
        for j in range(cols-1):
            k = i * cols + j
            stream.write(pack('<6I', k, k+1, k+cols+1, k, k+cols+1, k+cols))
    print(rows, 'x', cols, 2 * (rows-1) * (cols-1), 'triangles')


def delta(p, q):
    return q[0]-p[0], q[1]-p[1], q[2]-p[2]


def bake():
    # Preserve the shoulder, crown, white lines and the common edge.
    distances = (-59, -34, -22, -14, -9, -7.1, -6.5, -5.8, -4.4, -3.75,
                 -3.45, -2, -.5, 0, .5, 2, 3.45, 3.75, 4.4, 5, 6.5, 8.5, 13, 22, 34, 59)
    stations = list(range(195, -1440, -2)) + [-1440]
    road = []
    for y in stations:
        repairs = [r for r in REPAIRS if abs(y-r[0]) < 1.4*r[2]]
        road.append([road_vertex(y, d, repairs) for d in distances])
    xs = [-2.5, -1, *range(21), *range(22, 95, 2), *range(95, 205, 6)]
    ys = [-y for y in stations if abs(y) <= 95]
    trail = [[wood_vertex(x, y, True) for y in ys] for x in xs]
    for y, p in zip(ys, trail[0]):
        assert dist(road[stations.index(-y)][0][:3], p[:3]) < .01

    with (ROOT / 'Content/Drive/MirrorGrade.bin').open('wb') as stream:
        stream.write(b'FMR1')
        write_section(stream, road)
        write_section(stream, trail)


if __name__ == '__main__':
    bake()
