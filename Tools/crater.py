"""Bake the struck state with the same survey, UVs and triangle strip as the valley.

Run as plain Python for the survey, then from the Unreal Python commandlet for
the mesh import. Existing assets are intentionally never overwritten.
"""
from pathlib import Path
from math import atan2, cos, sin, hypot
from struct import Struct, pack
from functools import lru_cache
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT/'Tools'))
from topography import curve, stream, width, surface, level, weights, smooth, land_axes, axis_samples

WORK = ROOT/'Saved/Work'
PROFILES = [('SM_DaleCrater', 'M_Pasture', False), ('SM_BeckCrater', 'M_Stream', True)]
# The visible triangles are also the walking surface. Spread the ejected
# gravel over a broad apron and keep both sides of the lip walkable.
BED = [(0,-.196),(.14,-.203),(.21,-.234),(.34,-.302),(.46,-.355),
       (.535,-.366),(.63,-.343),(.75,-.278),(.87,-.205),
       (.975,-.158),(1.065,-.15),(1.14,-.174),(1.26,-.237),
       (1.39,-.305),(1.56,-.37),(1.77,-.423),(2.02,-.465)]
# Unevenly blown-out lip. Angles in radians, radial offsets and heights in metres.
RIM = [(-3.45,-.053),(-3.14,-.078),(-2.61,.052),(-2.32,.105),(-2.04,.065),
       (-1.74,.02),(-1.49,-.069),(-1.16,-.053),(-.81,.049),(-.62,.096),
       (-.42,.074),(-.11,-.045),(.08,-.091),(.53,-.052),(.94,.077),
       (1.17,.065),(1.48,.018),(1.87,-.062),(2.05,-.078),(2.27,.027),
       (2.54,.073),(2.83,-.053),(3.14,-.078),(3.67,.052)]


def shape(x,y):
    a = atan2(y,x)
    r = hypot(x*.93+y*.039,y*1.06)
    lip = curve(RIM,a)
    grain = .64*sin(12*x+7*y)*cos(16*y-5*x)+.36*cos(23*y+11*x)
    r += smooth(.21,.95,r)*(.46*lip+.009*sin(13*a))
    return r,lip,grain


def strike(x,y,z,mask,water):
    if abs(x)>2.36 or abs(y)>2.1:
        return z,mask
    r,lip,grain = shape(x,y)
    if water:
        # A residual pool inside the basin. Transition to stream level
        # underneath the raised shelf so no sloping water plane is visible.
        return -.312+(.312+z)*smooth(.78,1.055,r),mask
    if r>2.02:
        return z,mask
    # Match the underside of the 15 cm cube, tilted -7/31/4 degrees.
    support = -.19575-.1415*x-.003*y
    scar = curve(BED,r)+grain*.005*smooth(.2,.7,r)
    scar += lip*.20*smooth(.55,1.,r)
    scar = support+(scar-support)*smooth(.103,.275,r)
    # Preserve the natural rise on either bank without folding the apron.
    edge = smooth(1.07,2.02,r)
    ash = smooth(.91,1.45,r)
    tint = .046+.11*(grain+.9)+.14*smooth(.59,1.04,r)
    char = (1.,.83-.5*ash,tint,1.)
    return scar+(z-scar)*edge, tuple(a+(b-a)*ash for a,b in zip(char,mask))


def samples(axis,centre,radius,pitch):
    for i,(lo,hi) in enumerate(zip(axis,axis[1:])):
        n = max(1,round((hi-lo)/pitch)) if lo<centre+radius and hi>centre-radius else 1
        for j in range(n):
            yield i,j/n
    yield len(axis)-2,1.


def bake(name,water):
    if water:
        xs=axis_samples([(-299,0),(-40,1),(90,.23),(420,1)])
        vs=[-3.25,-1.65,0,1.65,3.25]
    else:
        xs,vs=land_axes()
    axis=list(map(stream,xs))
    # Only add rows and columns along the two intersecting impact strips.
    # Samples beyond the crater stay on their original survey triangles.
    rows=list(samples(xs,23.,2.36,.047 if water else .032))
    cols=list(samples(vs,0.,2.36,.068 if water else .034))

    @lru_cache(maxsize=2048)
    def point(i,j):
        x,v,c=xs[i],vs[j],axis[i]
        y=v+c
        if water:
            return (x,y,level(x),x,v,1.,1.,1.,1.)
        z=surface(x,y,c)
        return (x,y,z,x/2.45,y/2.45,*weights(x,y,z,abs(v)/width(x)))

    entry=Struct('<9f')
    with (WORK/(name+'.grid')).open('xb') as f:
        f.write(pack('<ii',len(rows),len(cols)))
        for i,a in rows:
            for j,b in cols:
                p=point(i,j)
                if a or b:
                    mid=point(i+1,j) if a>b else point(i,j+1)
                    far=point(i+1,j+1)
                    p=tuple(u+(m-u)*max(a,b)+(v-m)*min(a,b) for u,m,v in zip(p,mid,far))
                x,y,z,u,v,*mask=p
                z,mask= strike(x-23.,y-7.56,z,mask,water)
                f.write(entry.pack(100*x,100*y,100*z,u,v,*mask))
    print(name,len(rows),len(cols))


def import_assets():
    import unreal as ue
    lib=ue.EditorAssetLibrary
    for name,mat,water in PROFILES:
        if lib.does_asset_exist('/Game/Dale/'+name):
            raise RuntimeError('Preserving existing '+name)
        mesh=ue.DaleEditing.import_grid(name,ue.load_asset('/Game/Dale/'+mat),water)
        if not mesh or not lib.save_loaded_asset(mesh,False):
            raise RuntimeError('Unable to save '+name)
        ue.log('Impact survey saved '+mesh.get_path_name())


if 'unreal' in sys.modules:
    import_assets()
elif __name__ == '__main__':
    WORK.mkdir(exist_ok=True,parents=True)
    for key,_,liquid in PROFILES:
        bake(key,liquid)
