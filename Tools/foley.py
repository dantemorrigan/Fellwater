"""Level, trim and loop the original Sound recordings for import into UE."""
import array
import math
import sys
import wave
from pathlib import Path

root=Path(__file__).resolve().parents[1]
sources=root/'ArtSource/Audio'
target=root/'Saved/Work/Audio'
target.mkdir(parents=True,exist_ok=True)
sr=48000


def load(name,mono):
    with wave.open(str(sources/(name+'.wav')),'rb') as w:
        assert w.getframerate()==sr and w.getsampwidth()==2 and w.getnchannels()==2
        data=array.array('h',w.readframes(w.getnframes()))
    if mono:
        return [(x+y)/2 for x,y in zip(data[::2],data[1::2])]
    return list(data)


def write(name,data,n):
    pcm=array.array('h',(round(x) for x in data))
    print(name,len(data)/(sr*n),max(map(abs,pcm)),round(math.sqrt(sum(x*x for x in pcm)/len(pcm))))
    with wave.open(str(target/(name+'.wav')),'wb') as w:
        w.setnchannels(n)
        w.setframerate(sr)
        w.setsampwidth(2)
        w.writeframes(pcm.tobytes())


def highpass(data,n,cutoff):
    a=math.exp(-2*math.pi*cutoff/sr)
    for ch in range(n):
        low=low2=0.
        for i in range(ch,len(data),n):
            low=a*low+(1-a)*data[i]
            high=data[i]-low
            low2=a*low2+(1-a)*high
            data[i]=high-low2


def loop(name,n,seconds,cutoff=0,region=None):
    data=load(name,n==1)
    if region:
        data=data[round(sr*region[0])*n:round(sr*region[1])*n]
    if cutoff:
        highpass(data,n,cutoff)
    length=int(sr*seconds)
    seam=length*n
    clean=data[seam:-seam]
    for i in range(seam):
        t=math.pi*.5*(i//n)/length
        clean.append(data[-seam+i]*math.cos(t)+data[i]*math.sin(t))
    gain=1830/math.sqrt(sum(x*x for x in clean)/len(clean))
    write(name,[28500*math.tanh(x*gain/28500) for x in clean],n)


def steps(name,times):
    data=load(name,True)
    for k,start in enumerate(times,1):
        part=data[int(sr*start):int(sr*(start+.58))]
        gain=25400/max(map(abs,part))
        leveled=[x*gain*min(1,i/75,(len(part)-i)/3600) for i,x in enumerate(part)]
        write(name+str(k),leveled,1)


def cuts(source,bank,regions,first=1,peak=23500,attack=.008):
    data=load(source,True)
    if bank=='Breath':
        highpass(data,1,165)
    if bank in ('Gravel','MenuLeaf'):
        # Soften the sharpest transients.
        data=[(a+2*b+c)/4 for a,b,c in zip(data,data[1:],data[2:])]
    if bank in ('ArmourWalk','ArmourRun'):
        # Dampen the brightest steel transients at the wearer's ear.
        highpass(data,1,125)
        for _ in range(2):
            data=[(a+2*b+c)/4 for a,b,c in zip(data,data[1:],data[2:])]
    for index,(start,end) in enumerate(regions,first):
        part=data[round(start*sr):round(end*sr)]
        gain=peak/max(map(abs,part))
        tail=min(.12,(end-start)*.22)*sr
        samples=[x*gain*min(1,i/(sr*attack),(len(part)-1-i)/tail)
                 for i,x in enumerate(part)]
        if bank=='MenuLeaf':
            # Bring up the paper brushing past the finger under the sharp snap.
            samples=[peak*math.tanh(3*x/peak) for x in samples]
            rms=math.sqrt(sum(x*x for x in samples)/len(samples))
            samples=[x*min(1,1740/rms) for x in samples]
        write(bank+str(index),samples,1)


def footsteps():
    cuts('ArmourWalk','ArmourWalk',[(.245,.51),(1.58,1.89),(3.067,3.33),
                                    (4.36,4.68),(5.735,6.015)],attack=.004)
    cuts('ArmourRun','ArmourRun',[(.43,.73),(2.095,2.395),(3.865,4.225),
                                  (5.39,5.72)],attack=.005)
    cuts('Earth','Earth',[(.092,.48),(1.19,1.62),(2.315,2.78),(3.403,3.86),
                         (4.46,4.91),(6.48,6.91)],attack=.005)
    cuts('LeafStep','LeafStep',[(.295,.724),(2.304,2.81),(4.343,4.86),(6.27,6.74)])


def menu():
    cuts('MenuLeaf','MenuLeaf',[(1.973,2.159),(3.654,3.824),(5.305,5.465)],attack=.004)
    # Seat the catch just ahead of each leather thump.
    source=load('MenuClasp',True)
    catch=source[round(2.289*sr):round(2.379*sr)]
    for index,(start,end) in enumerate([(.673,.925),(4.467,4.725)],1):
        body=source[round(start*sr):round(end*sr)]
        for i,sample in enumerate(catch):
            body[i]+=.43*sample*min(1,i/120,(len(catch)-1-i)/600)
        gain=23800/max(map(abs,body))
        write('MenuClasp'+str(index),[x*gain*min(1,i/100,(len(body)-1-i)/2000)
                                      for i,x in enumerate(body)],1)


def valley():
    # The outer gusts contain microphone knocks.
    loop('FellWind',2,1.18,125,(6.37,15.08))
    loop('Leaves',1,1.35,110)
    loop('MeadowLife',1,1.55,180)
    loop('Riffle',1,1.15)
    cuts('Turf','Grass',[(.217,.78),(1.80,2.42),(3.52,4.18),(5.15,5.81)],3)
    cuts('Shingle','Gravel',[(1.66,2.38),(3.57,4.32),(5.76,6.48)],3)
    cuts('Wade','Splash',[(.43,1.29),(1.63,2.45),(2.67,3.58),(4.46,5.25)],3)
    cuts('Boots','Boot',[(.18,.78),(2.85,3.47),(5.20,5.94),(7.63,8.28)])
    cuts('GrassBrush','Brush',[(.61,1.44),(3.14,3.99),(6.12,6.84),(6.86,7.58)],attack=.035)
    cuts('Gear','Gear',[(.24,1.09),(3.21,4.04),(5.75,6.49),(7.4,8.65)],attack=.025)
    cuts('Exertion','Breath',[(.91,2.15),(3.46,4.71),(6.38,7.72),(7.81,9.51)],attack=.12)
    cuts('Blackbird','Bird',[(.29,1.91),(5.89,8.94),(11.2,12.74)],peak=16800)
    cuts('Finch','Bird',[(.13,1.93),(6.28,8.15),(11.52,13.39)],4,peak=16800)


def original():
    loop('Meadow',2,1.8)
    loop('Stream',1,1.2)
    steps('Grass',[.221,2.008])
    steps('Gravel',[.288,2.719])
    steps('Splash',[1.739,3.488])


if __name__=='__main__':
    if '--steps-only' in sys.argv:
        footsteps()
    elif '--menu-only' in sys.argv:
        menu()
    else:
        if '--valley-only' not in sys.argv:
            original()
        valley()
        footsteps()
        menu()
