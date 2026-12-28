"""Vespers chapel survey. Local metres measured inward from the open door."""
from math import hypot
from trail_verges import terrain

ground = terrain('Hearth')
# Two branches meet on the old apron. The outer stones vanish into turf.
LANE = [(-12.1,-10),(-9.95,-6.4),(-7.2,-4.25),(-5.3,-1.85),(-3.8,0),(-2.12,0)]
RETURN = [(-4.42,.04),(-4.7,1.9),(-5.55,3),(-6.06,4.55),(-5.84,6.86)]


def world(x, y, z=0.):
    return 87.1+y, -9.65-x, 2.94+z


def grade(x, y):
    a,b,c = world(x,y)
    return ground(a,b)-c


def verge(x,y):
    distance = 100.
    for route in (LANE, RETURN):
        for (a,b),(c,d) in zip(route,route[1:]):
            dx,dy = c-a,d-b
            k = min(1.,max(0.,((x-a)*dx+(y-b)*dy)/(dx*dx+dy*dy)))
            distance = min(distance,hypot(x-a-dx*k,y-b-dy*k))
    return distance
