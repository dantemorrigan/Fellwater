"""Setting out the Great Hall. Centimetres from the inside of the west gate, +Y right."""

# Leave a gap in the procession at the collapsed bays.
STANDARDS = [(615,-498,1070,0), (610,498,1070,0), (1600,496,1055,-6),
             (3595,-503,1012,9), (4600,503,1066,0), (5610,-490,1080,0),
             (5610,490,1080,0), (6920,-363,992,4), (6920,363,992,-4)]
FIRES = [(745,442,0), (1540,-452,0), (2490,474,0), (3850,-503,0),
         (4760,505,0), (5530,-440,0), (6172,294,112), (6660,-298,112),
         (2210,-1375,0), (3980,1420,0), (5880,-1290,0)]
TORCH_Z = 262
STAIRS_X = 4150
STAIRS_Y = 1170
PIERS = range(600,6601,1000)
STAINS = [(2731,176,78,41),(2358,-116,83,26),(2200,-49,151,13),
          (2092,-41,64,8),(1240,161,79,39),(926,-111,63,35),(677,-114,125,18)]


def layout():
    # Each row is a named Blender master with an editable placement in Unreal.
    # Secondary shafts on the aisles carry the springing below the high gallery.
    for x in range(600,7200,1200):
        for y in [-1200,-400,400,1200]:
            if x in (3000,4200) and abs(y)==400:
                continue
            yield 'Flags', x,y,0,180 if (x+y)%800 else 0
    yield 'WestDoor',0,0,0,0
    yield 'EastWindow',7200,0,0,180
    yield 'SevenSteps',0,0,0,0
    yield 'Throne',6400,0,112,0
    yield 'LastKing',6400,0,112,0
    yield 'Winch',6450,-265,112,0
    yield 'Lever',6450,-265,212,0
    for piece in ('Crossing','NorthLid','SouthLid','Rail','Winding'):
        yield piece,3600,0,0,0
    yield 'Cavern',0,0,-840,0
    yield 'OssuaryPassage',0,0,-840,0
    yield 'DeadGate',385,-35,-840,0
    for x,y,yaw in [(2850,425,-11),(2694,422,74),(2425,-168,60),(2508,-225,132),
                    (1900,180,58),(1819,211,41),(1918,249,25),(1230,361,-92),
                    (1006,339,0),(833,-362,93),(701,-377,165),(449,324,31),(526,286,-38)]:
        yield 'Skulls',x,y,-840.7,yaw
    yield 'Procession',255,0,0,0
    for x in PIERS:
        yield 'Transverse', x,0,0,0
        for s in (-1,1):
            broken = (x==2600 and s==-1) or (x==4600 and s==1)
            yield 'SplitPier' if broken else 'HighPier',x,s*740,0,(180 if x==4600 else 0)
            yield 'Respond',x,s*1600,0,0 if s==1 else 180
    for x in range(1100,6200,1000):
        yield 'BrokenWeb' if x==3100 else 'Vault',x,0,0,0
        for s in (-1,1):
            turn = 0 if s==1 else 180
            gap = x==3100 and s==-1
            yield 'Fracture' if gap else 'Arcade',x,s*740,0,turn
            yield 'Aisle',x,s*1170,0,turn
            yield 'BlindBay',x,s*1600,0,turn
    for s in (-1,1):
        for x in (100,7100):
            yield 'BlindBay',x,s*1600,0,0 if s==1 else 180
        yield 'Ascent',STAIRS_X,s*STAIRS_Y,0,0
    yield 'SouthFall',0,0,0,0
    yield 'NorthFall',0,0,0,0
    yield 'BreachFall',0,0,0,0
    yield 'Spalls',0,0,0,0
    yield 'Irons',0,0,0,0
    for x,y,z,yaw in STANDARDS:
        yield 'Standard',x,y,z,yaw
    for x,angle in [(1100,12),(2100,24),(4100,3),(5100,26)]:
        yield 'Corona',x,0,1668,angle
    for i,(x,y,z) in enumerate(FIRES):
        yield 'Cresset',x,y,z if z else -.65,i*37
