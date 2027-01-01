"""The two cirques, eroded backbone and graded road, for editing in Blender."""
import numpy as np
from titan_survey import lane


def smooth(a,b,t):
    f = np.clip((t-a)/(b-a),0.,1.)
    return f*f*(3.-2.*f)


def relief():
    # Keep detail at boot height. Relax the sampling towards the distant horns.
    def axis(pairs):
        return np.concatenate([np.arange(a,b,d) for (a,d),(b,_) in zip(pairs,pairs[1:])]).astype('f')
    xs = axis([(-3650,38),(-1520,10),(-112,3),(-32,1.23),(824,4),(1260,8),(2350,32),(4560,0)])
    ys = axis([(-3660,41),(-1670,8),(-228,3),(-102,.89),(86,2.3),(250,6),(760,10),(1600,38),(3660,0)])
    x,y = xs[:,None],ys[None,:]
    centre,bed = [np.array([lane(float(t),c) for t in xs],dtype='f')[:,None] for c in (1,2)]
    rng = np.random.default_rng(7419)
    table = rng.uniform(-1,1,(512,512)).astype('f')
    def weather(u,v):
        a,b = np.floor(u),np.floor(v)
        r,s = smooth(0,1,u-a),smooth(0,1,v-b)
        i,j = a.astype('i')&511,b.astype('i')&511
        return ((1-r)*((1-s)*table[i,j]+s*table[i,(j+1)&511])
                +r*((1-s)*table[(i+1)&511,j]+s*table[(i+1)&511,(j+1)&511]))
    def grain(d):
        return weather(x/d+11.1,y/d+42.9)
    fine,burr,ledge,fault = grain(3.1),grain(11),grain(36),grain(95)
    u = x + 57*grain(163) + 17*ledge + 6*burr
    v = y + 61*grain(219) - 16*ledge + 3*burr
    # Heights and horizontal reaches of individual summits. The saddles frame
    # the sword at the pass and open a notch behind the broken bridge.
    alps = np.zeros_like(fine)
    for a,b,h,r,w in [
        (-695,-45,726,830,632),(-612,-630,810,782,804),(-88,672,689,657,647),
        (100,-678,698,539,480),(512,-962,1110,701,881),(954,-660,760,420,477),
        (1244,-964,1160,511,695),(1670,-521,586,602,510),(1830,262,682,620,439),
        (1030,844,881,474,643),(306,1239,1097,692,723),(1673,1320,1206,673,921),
        (2762,-30,1346,877,1252),(2410,-1530,1735,1560,922),
        (756,-2210,1760,1320,1290),(-1107,-1520,1260,923,1100),(-1790,620,1280,1440,910),
        (-660,2015,1540,1204,1271),(797,2590,1478,1278,1411),(2550,1850,1521,1330,1290)]:
        alps = np.maximum(alps,h*(1-np.hypot((u-a)/r,(v-b)/w)))
    crest = np.zeros_like(fine)
    for d in (422,186,83,37,16,7):
        crest += (.30-abs(weather((u+.38*v)/d,(v-.41*u)/d)))*d*.51
    alps = alps + smooth(0,175,alps)*(crest+26*ledge+6*burr)
    # Keep erosion continuous at the edge of the finely sampled valley.
    # Unfiltered centimetre-scale ridges stretching across the sparse axis
    # would leave long vertical ribs on the far side of each saddle.
    def soften(mountains,stations):
        for j,t in enumerate(stations):
            a,b = np.searchsorted(stations,[t-12,t+12])
            if b-a < 4: continue
            w = np.exp(-((stations[a:b]-t)/5.6)**2)
            mountains[j] = np.average(mountains[a:b],axis=0,weights=w)
    soften(alps,xs)
    soften(alps.T,ys)
    # A steep north flank, a hanging valley at the foot of the seated giant,
    # and the long shelf beyond the water to carry the wyrm's spine.
    def mask(a,b,r,w):
        return np.hypot((x-a)/r,(y-b)/w)
    def join(z,target,f):
        return z+(target-z)*f
    z = 37+12*fault+4*ledge+burr
    z += 95*(1-smooth(-95,293,x)) + 107*smooth(196,438,abs(v))
    z += 48*(1-smooth(.1,1.27,mask(186,-198,137,106)))
    z += 83*(1-smooth(.1,1.28,mask(709,-8,218,184)))
    z = np.maximum(alps,z)
    z = join(z,85+.11*(x-192)-.06*(y+148)+2.9*ledge+.9*burr,
             1-smooth(.60,1.21,mask(177,-136,104,78)))
    z = join(z,93+.65*burr+1.5*ledge,1-smooth(.36,1.15,mask(114,49,35,30)))
    z = join(z,48+.04*(x-337)+3*ledge+1.1*burr,1-smooth(.5,1.2,mask(337,147,88,77)))
    ridge = abs(x-610-.19*(y-468))
    z = join(z,172+.16*(y-468)+12*fault+7*ledge+3*burr,
             (1-smooth(58,198,ridge))*smooth(321,445,y)*(1-smooth(896,1210,y)))
    z = join(z,32+.12*(y-174)+2*ledge+.7*burr,
             1-smooth(.57,1.26,mask(562,233,97,122)))
    # The ice is part of the collision surface. The west lip slopes down
    # from the settlement, with a ragged wind-scoured boundary.
    lake = mask(470,141,57,42)+.095*burr+.039*fine
    z = join(z,32.6+2*ledge+.34*burr,1-smooth(.86,1.93,lake))
    z = join(z,30.08+.013*fine,1-smooth(.87,1.17,lake))
    village = mask(420,25,66,66)
    gap = smooth(813,867,x)*(1-smooth(979,1024,x))
    cirque = mask(1120,-80,100,104)
    moat = smooth(1.05,1.57,cirque)*(1-smooth(1.7,3.55,cirque))
    z = join(z,-139+27*fault+14*ledge+4*burr,np.maximum(gap,moat)*(1-smooth(216,410,abs(y+80))))
    # The lower crag falls away in beds. Fracture the edges independently
    # at each height so the summit doesn't read as an extruded cylinder.
    cliff = cirque + .072*ledge + .046*burr + .016*fine
    high = 224.7 + 1.7*ledge + .72*burr
    shelf = 122 + 26*fault + 11*ledge + 7*burr
    z = join(z,shelf,1-smooth(1.24,1.57,cliff))
    z = join(z,high,1-smooth(1.,1.28,cirque+.018*fine-.047*burr))
    z = join(z,224.85,1-smooth(8,16,mask(1024,-80,1.,1.)))
    # Distinguish ankle-high wind lips from deep drifts farther from the cut.
    d = abs(y-centre)/np.hypot(1,np.gradient(centre[:,0],xs)[:,None])
    width = 2.1+.43*ledge+.20*burr+1.6*(1-smooth(.65,1.10,village))
    swale = weather(x*.064+y*.12,y*.37-x*.17)
    drift = (.23+.20*swale+.12*fine+.61*abs(burr)) * (1-smooth(3,13,d))
    shoulder = 16+7*ledge+3*burr + 35*smooth(476,613,x)
    ramp = bed + (y-centre)*.029*ledge + 1.72*burr*smooth(4,20,d) + 4*fault*smooth(7,33,d)
    z = join(z,ramp, (1-smooth(5,shoulder+6,d))*(1-smooth(815,833,x))*smooth(-96,-22,x))
    paved = (1-smooth(width-.52,width+.45,d))*(1-smooth(812,822,x))
    z += (.07*fine+.11*swale+.62*burr)*smooth(1,16,d)*smooth(.96,1.39,village)*smooth(.87,1.18,lake)
    z += drift*(1-paved)*smooth(.85,1.2,village)
    # Wind has packed ice against the buried pelvis and the right arm.
    z = join(z,96+4*ledge+burr,1-smooth(.43,1.08,mask(199,-165,47,33)))
    z = join(z,89+2*ledge+.44*burr,1-smooth(.35,1.16,mask(114,49,29,25)))
    z = join(z,32+.023*fine,1-smooth(.99,1.26,village))
    z = join(z,bed+.024*swale+.018*fine-.055,paved)
    z = join(z,191.9, (1-smooth(7,19,abs(y+80)))*smooth(801,811,x)*(1-smooth(816,820,x)))
    weights = np.stack((paved,1-smooth(.83,.93,lake),.51+.23*burr+.21*ledge,np.ones_like(z)),axis=-1)
    return xs,ys,z.astype('f'),weights.astype('f')


def build():
    import bpy
    xs,ys,z,paint = relief()
    m,n = z.shape
    points = np.empty((m,n,3),dtype='f')
    points[:,:,0],points[:,:,1],points[:,:,2] = xs[:,None],-ys[None,:],z
    k = np.arange(m*n,dtype='i').reshape(m,n)[:-1,:-1].ravel()
    triangles = (k[:,None] + np.array([0,n+1,n,0,1,n+1],dtype='i')).ravel()
    mesh = bpy.data.meshes.new('The two cirques')
    mesh['grid_size'] = (m,n)
    mesh.vertices.add(m*n)
    mesh.vertices.foreach_set('co',(points*100).ravel())
    mesh.loops.add(len(triangles))
    mesh.loops.foreach_set('vertex_index',triangles)
    mesh.polygons.add(len(triangles)//3)
    mesh.polygons.foreach_set('loop_start',np.arange(0,len(triangles),3,dtype='i'))
    mesh.update()
    mesh.polygons.foreach_set('use_smooth',np.ones(len(triangles)//3,dtype=bool))
    uv = mesh.uv_layers.new(name='Survey')
    uv.data.foreach_set('uv',(points.reshape(-1,3)[triangles,:2]/180).ravel())
    color = mesh.color_attributes.new(name='Track ice and shale',type='BYTE_COLOR',domain='POINT')
    color.data.foreach_set('color',paint.ravel())
    mat = bpy.data.materials.new('Rime')
    mat.diffuse_color = (.58,.68,.79,1)
    mesh.materials.append(mat)
    obj = bpy.data.objects.new('Glacier',mesh)
    group = bpy.data.collections.new('Glacier')
    bpy.context.scene.collection.children.link(group)
    group.objects.link(obj)
