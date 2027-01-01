"""Stations in metres. +X ascends the pass, +Y to the right when facing uphill."""
from bisect import bisect_right
from array import array
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
STUDY = ROOT/'Saved/Screenshots/Titans'
CACHE = ROOT/'Saved/Titans/relief.bin'
SOURCE = ROOT/'ArtSource/Titans'
# x, centre of the beaten path, elevation.
ROUTE = [
    (-100,-16,176),(-45,-14,124),(-12,0,116),(8,0,115),(39,-12,109),
    (75,5,99),(109,19,89),(148,6,77),(192,-28,63),(234,-32,55),
    (270,-14,50),(306,13,42),(350,25,32),(380,25,32),(475,25,32),
    (496,25,33),(522,17,43),(548,-9,59),(579,-26,77),(609,-20,93),
    (648,6,114),(678,7,133),(716,-34,154),(746,-65,171),(779,-80,188),
    (800,-80,192),(820,-80,192),(850,-80,190)
]

def lane(x, channel=1):
    i = min(len(ROUTE)-2, max(0,bisect_right([p[0] for p in ROUTE], x)-1))
    a,b = ROUTE[i:i+2]
    t = max(0,min(1,(x-a[0])/(b[0]-a[0])))
    def slope(k):
        p,q = ROUTE[max(k-1,0)], ROUTE[min(k+1,len(ROUTE)-1)]
        if k in (0,len(ROUTE)-1) or (ROUTE[k][channel]-p[channel])*(q[channel]-ROUTE[k][channel]) <= 0:
            return 0
        return (q[channel]-p[channel])/(q[0]-p[0])*(b[0]-a[0])
    return a[channel]+(b[channel]-a[channel])*t*t*(3-2*t) + t*(1-t)*((1-t)*slope(i)-t*slope(i+1))

# Each collection is a local master at the origin in its FBX.
LANDMARKS = {
    'Mourn':(192,-148,79,-39,1.),
    'Visor':(114,49,91,38,1.),
    'Sentinel':(337,147,46,46,1.06),
    'Tarn':(519,174,30,54,1.),
    'Wyrm':(610,468,176,79,4.2),
    'Crownfall':(1120,-80,225,0,1.),
    'SeveredSpan':(816,-80,192,0,1.),
    'StoneCroft':(387,37,31.93,0,1.),
    'WolfLodge':(435,12,31.93,191,1.),
    'Smokehouse':(403,39,31.93,12,1.),
    'SunVault':(416,13.5,32,-90,1.),
    'Beacon':(369,36,31.88,-42,1.),
    'CorniceBank':(387,41,32,0,1.)
}

# x, y (None is on the trail), yaw, pitch
VIEWS = {
    'Pass':(0,None,-11,8),
    'Visor':(89,None,52,3),
    'Lament':(114,None,-64,24),
    'Watch':(295,None,71,19),
    'Steeple':(396,None,-25,13),
    'Tarn':(477,129,49,10),
    'Devourer':(469,88,84,30),
    'Crown':(804,-75,-3,11),
    'Chasm':(873,-80,0,14)
}

class Ground:
    # Use the same triangle diagonal as the exported floor for seating props.
    def __init__(self):
        with CACHE.open('rb') as f:
            def read(n):
                data = array('f')
                data.fromfile(f,n)
                return data
            nx,ny = map(int,read(2))
            self.x,self.y,self.z = read(nx),read(ny),read(nx*ny)

    def __call__(self,x,y):
        i,j = bisect_right(self.x,x)-1,bisect_right(self.y,y)-1
        u,v = (x-self.x[i])/(self.x[i+1]-self.x[i]),(y-self.y[j])/(self.y[j+1]-self.y[j])
        n = len(self.y)
        k = i*n+j
        return ((1-max(u,v))*self.z[k] + min(u,v)*self.z[k+n+1]
                + max(0,u-v)*self.z[k+n] + max(0,v-u)*self.z[k+1])
