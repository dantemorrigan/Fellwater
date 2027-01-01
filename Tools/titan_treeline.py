"""Snow-laden stands on the sheltered sides of the two cirques."""
from collections import defaultdict
from math import atan2, cos, degrees, hypot, radians, sin, tau
from random import Random

import unreal as u
from blackspire import custom
from dale import assets, plant_paths, scan, spawn, transform
from moonfall_materials import graph, link, node, props, save
from titan_survey import LANDMARKS, VIEWS, lane


DEST = '/Game/Titans/Treeline/'
PINES = '/Game/ThirdParty/PN_interactiveSpruceForest/Meshes/'
FIR = PINES+'full/high/spruce_full_01'
SPRUCE = PINES+'half/high/spruce_half_01'
OLD = PINES+'half/high/spruce_half_02'
YOUNG = PINES+'small/spruce_small_02'

# Preserve the scanned needles, including their cutout and individual trees'
# variation. Ice gathers at the ends of boughs and catches on the west side.
FROST = """
float3 n = normalize(BranchNormal);
float3 p = WorldCm*.01;
float luma = saturate(dot(Original.rgb,float3(1.37,3.65,.94)));
float veil = sin(p.z*5.35+p.x*1.8-p.y*2.16);
float wind = .14*veil+.091*sin(13.8*p.z+5.46*p.y)+.064*cos(8.*p.x+9.74*p.y);
float exposure = .56*n.z + .22*abs(n.z) - .19*n.x;
float ice = smoothstep(.23,.76,exposure+wind+luma*.78+Laden);
float3 spruce = Original.rgb*float3(.61,.76,.89)+float3(.041,.061,.085);
float lit = saturate(.35+.97*luma+.27*exposure+wind);
float3 powder = lerp(float3(.34,.46,.58),float3(.93,.96,.99),lit);
return lerp(spruce,powder,ice);
"""


def shrub_winter(mat):
    # Bind both the shell and its underlying leaf blend. On reimport the
    # parameter expression can have any number or a different outer.
    path = DEST+'MPC_Season'
    if assets.does_asset_exist(path):
        season = u.load_asset(path)
    else:
        season = assets.duplicate_asset('/Game/Frostscape/WorldSettings/MPC_Season',path)
        values = [v.copy() for v in season.get_editor_property('scalar_parameters')]
        for value in values:
            if str(value.get_editor_property('parameter_name'))=='WinterAmount':
                value.set_editor_property('default_value',1.)
        season.set_editor_property('scalar_parameters',values)
        if not assets.save_loaded_asset(season,False):
            raise RuntimeError(path)
    local = mat.get_path_name().split('.')[0]+'.'
    bindings = []
    for expr in u.ObjectIterator(u.MaterialExpressionCollectionParameter):
        if not expr.get_path_name().startswith(local):
            continue
        collection = expr.get_editor_property('collection')
        if collection and collection.get_name()=='MPC_Season':
            bindings.append(expr)
    u.log(f'Titans: {len(bindings)} local season bindings on {mat.get_name()}')
    changed = False
    for expr in bindings:
        if expr.get_editor_property('collection')!=season:
            expr.set_editor_property('collection',season)
            changed = True
    return changed


def winter_instance(mat,origin):
    def adjust(kind,name,value):
        get = getattr(graph,'get_material_instance_'+kind+'_parameter_value')
        if abs(get(mat,name)-value)<.0001:
            return False
        return getattr(graph,'set_material_instance_'+kind+'_parameter_value')(mat,name,value)

    if '/PN_interactiveSpruceForest/' in origin:
        slot = origin.rsplit('_',1)[-1]
        load = {'leaf':.58,'imposter':.48,'branch':.36,'trunk':.036}
        if slot in load:
            return adjust('scalar','Rime load',load[slot])
    if origin.endswith(('_Leaves','_Bark')):
        changed = False
        switches = set(map(str,graph.get_static_switch_parameter_names(mat)))
        if 'Use Snow' in switches:
            changed |= adjust('static_switch','Use Snow',True)
        scalars = set(map(str,graph.get_scalar_parameter_names(mat)))
        for key,value in [('Snow Opacity',1.),('Snow Brightness',1.17),('Desaturation Amount',.82)]:
            if key in scalars:
                changed |= adjust('scalar',key,value)
        if origin.endswith('_Leaves') and 'Brightness' in scalars:
            light = graph.get_material_instance_scalar_parameter_value(mat,'Brightness')
            changed |= adjust('scalar','Brightness',max(1.34,light))
        return changed
    return False


def frozen_surface(source,cache):
    # Preserve the source UVs, pivot painter, opacity and player contact.
    path = DEST+source.get_name()
    if path in cache:
        return cache[path]
    origin = source.get_path_name().split('.')[0]
    new = not assets.does_asset_exist(path)
    if isinstance(source,u.MaterialInstance):
        parent = frozen_surface(source.get_editor_property('parent'),cache)
        result = assets.duplicate_asset(origin,path) if new else u.load_asset(path)
        changed = new or result.get_editor_property('parent')!=parent
        if changed:
            graph.set_material_instance_parent(result, parent)
        changed |= winter_instance(result,origin)
        if changed:
            graph.update_material_instance(result)
    elif origin.startswith('/Game/Frostscape/'):
        result = assets.duplicate_asset(origin,path) if new else u.load_asset(path)
        changed = shrub_winter(result) or new
        if changed:
            graph.recompile_material(result)
    elif not new:
        result = u.load_asset(path)
        changed = False
        mix = graph.get_material_property_input_node(result,props.MP_BASE_COLOR)
        if isinstance(mix,u.MaterialExpressionCustom) and mix.get_editor_property('description')=='Snow lodged on boughs':
            if mix.get_editor_property('code')!=FROST:
                mix.set_editor_property('code',FROST)
                graph.recompile_material(result)
                changed = True
    elif graph.get_material_property_input_node(source,props.MP_BASE_COLOR):
        result = assets.duplicate_asset(origin,path)
        old = graph.get_material_property_input_node(result,props.MP_BASE_COLOR)
        pin = graph.get_material_property_input_node_output_name(result,props.MP_BASE_COLOR)
        base = node(result,'Multiply',-1350,3350,const_b=1.)
        link(old,base,'A',pin)
        mix = custom(result,'Snow lodged on boughs',-875,3330,FROST,dict(
            Original=base,BranchNormal=node(result,'VertexNormalWS',-1350,3500),
            WorldCm=node(result,'WorldPosition',-1350,3650),
            Laden=node(result,'ScalarParameter',-1350,3820,parameter_name='Rime load',default_value=-.06)))
        save(result,{props.MP_BASE_COLOR:mix})
        changed = False
    else:
        return source
    if changed and not assets.save_loaded_asset(result,False):
        raise RuntimeError(path)
    cache[path] = result
    return result


# Centre, long radius, cross radius, heading, potential stems, upper height.
# Tall trees collect in the hollows and break up before the exposed east ramp.
STANDS = [
    (-24,30,48,22,-20,102,14), (-23,-64,59,29,47,136,17),
    (18,16,11,7,24,24,6), (16,-33,27,11,-33,46,10), (48,37,32,12,14,86,14),
    (59,-68,41,21,-24,142,18), (83,-22,37,12,11,77,13), (69,65,41,16,-13,88,14),
    (121,89,54,23,7,141,16), (123,-103,56,18,-53,126,15),
    (145,-38,41,14,-38,107,12), (153,26,28,11,-36,56,11),
    (187,48,34,24,18,125,17), (221,6,40,19,28,118,15),
    (220,-79,52,22,32,191,16), (239,-158,55,32,-34,171,19),
    (253,104,63,28,46,165,15), (260,36,27,14,29,65,13),
    (294,-64,59,36,9,195,21), (322,-26,51,21,-5,143,14),
    (306,70,36,20,21,106,13), (361,94,46,18,16,99,13),
    (369,-82,93,36,16,230,19), (409,-43,61,18,-4,128,15),
    (408,101,33,13,33,65,12), (421,196,59,17,20,126,15),
    (470,-63,46,24,43,128,16), (478,206,33,15,-27,53,12),
    (501,68,29,22,46,84,12), (527,-30,39,23,-24,107,15),
    (542,126,47,19,62,116,13), (558,37,64,24,31,127,16),
    (569,-102,93,35,-21,191,18), (599,175,64,26,-17,149,15),
    (617,-74,56,18,18,136,13), (619,88,78,29,17,201,17),
    (654,42,36,16,-17,81,11), (664,-32,39,14,-41,82,12),
    (707,18,39,17,-42,66,10), (708,-114,59,23,3,75,10),
    (730,69,68,24,22,76,12), (749,-29,28,9,-40,35,7),
]

# Separate tongues on the fans below the avalanche channels. Keep the dry
# crest bare and run narrow fingers of timber onto the broken rock shelves.
UPPER_STANDS = [
    # The north wall behind the seated king, then the shelf above the village.
    (-31,-178,67,26,34,92,21), (60,-171,63,18,-48,85,19),
    (33,-268,94,33,35,161,23), (126,-243,67,29,-22,107,21),
    (183,-312,113,21,17,153,22), (247,-273,47,32,63,108,17),
    (64,-405,99,39,12,142,25), (213,-446,83,27,-14,105,21),
    (323,-365,121,44,37,184,22), (382,-251,71,24,71,103,18),
    (322,-181,83,36,-16,141,17), (452,-162,76,33,24,139,21),
    (468,-359,93,42,-16,152,24), (512,-291,43,27,-36,80,18),
    (546,-208,59,21,-32,102,18), (600,-351,97,29,56,162,21),
    (628,-427,82,23,35,93,21), (693,-281,87,42,-24,140,21),
    (694,-212,64,29,19,85,17), (760,-411,114,52,74,211,24),
    (811,-286,67,29,70,131,19), (906,-484,88,27,-8,115,20),
    # Tree islands across the south rim, separated by the exposed dragon beds.
    (-29,168,72,21,38,135,19), (74,136,66,28,20,109,20),
    (134,183,81,23,-39,113,20), (201,213,57,20,29,92,19),
    (50,276,91,39,18,148,23), (151,343,97,27,46,123,22),
    (253,286,59,24,10,96,19), (274,379,53,34,33,87,21),
    (226,504,115,47,37,191,24), (167,574,94,22,-37,109,22),
    (344,247,60,23,-39,79,18), (414,314,89,31,-26,126,18),
    (365,396,51,34,8,115,21), (466,369,57,24,-21,96,21),
    (474,283,57,21,48,88,20), (531,342,46,16,6,46,17),
    (399,565,103,42,-48,162,24), (534,618,56,21,17,66,19),
    (645,317,49,26,31,79,17), (702,212,75,28,-24,95,20),
    (730,294,64,24,20,73,21), (768,395,91,27,71,113,21),
    (849,320,73,32,51,146,25), (921,297,115,33,11,141,24),
    (1072,287,81,19,-28,113,21),
    # Sheltered pockets either side of the final climb.
    (562,-62,26,9,58,39,12), (610,38,46,13,38,62,14),
    (652,-138,61,23,56,76,14), (699,117,68,28,-42,118,18),
    (728,-5,31,14,-54,55,13), (765,-131,39,13,17,73,15),
    (776,-20,37,11,-11,55,12), (788,119,53,21,24,85,19),
    (797,-188,55,17,-18,75,15), (815,-38,24,9,-25,27,9),
    # Distant broken slopes visible behind either flank of Crownfall.
    (1124,-461,109,42,-33,162,24), (1258,-456,71,32,66,116,23),
    (1346,-346,91,29,-28,148,23), (1417,-268,57,30,41,102,25),
    (1482,-204,113,26,-31,153,23), (1570,-316,87,42,-34,165,25),
    (1406,159,102,34,58,178,23), (1463,69,77,29,-22,135,24),
    (1510,233,121,37,63,175,23), (1641,61,88,41,-37,142,25),
    (1644,179,71,28,5,103,22),
    (1435,-418,78,23,45,132,26), (1342,-382,57,19,21,90,23),
    (1489,287,55,23,-3,119,26), (1466,398,59,18,8,95,24),
    (1546,170,61,22,64,93,23), (1556,-131,50,18,46,91,23),
    (1097,-177,24,7,-8,37,11), (1092,18,27,8,4,43,12),
    # The high notch visible above the shoulder of the sentinel and the
    # wind-scoured fan immediately beyond the ice.
    (252,250,48,16,48,80,18), (212,274,29,18,21,62,18),
    (183,314,47,21,77,103,19), (258,172,38,17,33,65,14),
    (495,241,41,16,36,75,16), (524,305,42,27,-19,91,15),
    (539,393,27,18,12,44,14), (708,367,61,29,47,94,22),
]


def vistas(ground):
    # Keep a widening corridor to the subject at eye level. Farther down
    # the slope a crown may still fit below the sightline.
    views = []
    for camera, subject, lift, radius in [
            ('Pass','Mourn',39,49),('Pass','Crownfall',28,105),
            ('Pass','StoneCroft',3,41),('Visor','Visor',5,14),
            ('Lament','Mourn',39,49),('Watch','Sentinel',18,41),
            ('Devourer','Wyrm',38,70),('Tarn','Tarn',4,22),('Crown','Crownfall',9,89),
            ('Steeple','Crownfall',12,82),('Visor','Sentinel',34,37)]:
        x,y = VIEWS[camera][:2]
        y = lane(x) if y is None else y
        a,b,h = LANDMARKS[subject][:3]
        d = hypot(a-x,b-y)
        views.append((x,y,ground(x,y)+1.65,(a-x)/d,(b-y)/d,d,h+lift,radius))

    def obstructed(x,y,z,height):
        for a,b,h,c,s,d,top,r in views:
            t = ((x-a)*c+(y-b)*s)/d
            if 0 < t < 1 and abs((x-a)*s-(y-b)*c)<1.2+height*.18+t*r:
                if z+height > h+(top-h)*t:
                    return True
        return False
    return obstructed


def open_ground(x,y,r):
    if hypot((x-470)/1.33,y-141)<43+r or hypot(x-420,y-25)<62+r:
        return False
    if 359-r < x < 481+r and -27-r < y < 78+r:
        return False
    if abs(y-lane(x))<3.85+r or (448<x<494 and 71<y<113):
        return False
    for name,span in [('Visor',14),('Mourn',43),('Sentinel',32),('Tarn',23)]:
        a,b = LANDMARKS[name][:2]
        if hypot(x-a,y-b)<span+r:
            return False
    return True


def stands(ground,heights):
    rng = Random(13866)
    rand = rng.uniform
    trees,scrub,litter,logs = [defaultdict(list) for _ in range(4)]
    bushes = plant_paths()['shrubs']
    clear_view = vistas(ground)
    eyes = [(x,lane(x) if y is None else y) for x,y,_,_ in VIEWS.values()]
    grid = defaultdict(list)

    def bush(x,y,k):
        if not open_ground(x,y,.61*k):
            return
        w = k*rand(.85,1.48)
        path,heading = rng.choice(bushes),rand(-180,180)
        # Shrubs have wide snow-covered tips on the windward side. Leave
        # space for those tips as the camera passes the helm and the rib arch.
        d = min(hypot(x-a,y-b) for a,b in eyes)
        z = ground(x,y)
        if d<7 or (80<x<109 and 15<y<39) or clear_view(x,y,z,2.55*k):
            return
        scale = min(1.,.052*d)
        k,w = k*scale,w*scale
        scrub[path].append(transform(x,y,z-.16*k,heading,w,w,k))

    for cx,cy,rx,ry,az,n,top in STANDS:
        c,s = cos(radians(az)),sin(radians(az))
        for _ in range(n):
            a,t = rand(0,tau),rng.random()**.61
            dx,dy = rx*t*cos(a),ry*t*sin(a)
            x,y = cx+dx*c-dy*s,cy+dy*c+dx*s
            z = ground(x,y)
            h = rand(.31,1.18)*top*(1-.37*t*t)
            if z>170 or not open_ground(x,y,.18*h) or clear_view(x,y,z,h):
                continue
            worst = max(abs(ground(x+i,y+j)-z) for i,j in [(-.8,0),(.8,0),(0,-.8),(0,.8)])
            if worst>.94:
                continue
            i,j = int(x//6),int(y//6)
            if any(hypot(x-p,y-q)<.77+.103*(h+k) for a in range(i-1,i+2) for b in range(j-1,j+2)
                   for p,q,k in grid[a,b]):
                continue
            grid[i,j].append((x,y,h))
            key = YOUNG if h<4.4 else FIR if h<8 or rng.random()<.68 else rng.choice((SPRUCE,OLD))
            size = h/heights[key]
            width = size*rand(.92,1.32)
            trees[key].append(transform(x,y,z-.037*h-.42*worst,rand(0,360),width,width,size,
                                        rand(-4,4),rand(-6,4)))
            if rng.random()<.57:
                for j in range(rng.randint(1,4)):
                    bush(x+rand(-3,3),y+rand(-3,3),rand(.65,1.85))

    def windfall(batch,path,x,y,yaw,size,dip,r):
        if not open_ground(x,y,r):
            return
        a,b = cos(radians(yaw))*r,sin(radians(yaw))*r
        z = ground(x,y)
        front,back = ground(x+a,y+b),ground(x-a,y-b)
        if abs(front+back-2*z)>.15+.14*r:
            return
        pitch = degrees(atan2(front-back,2*r))
        roll = degrees(atan2(ground(x+b,y-a)-ground(x-b,y+a),2*r))
        batch[path].append(transform(x,y,z-dip*size,yaw,size,size,size,pitch,roll))

    for x,side in [(8,1),(21,-1),(33,1),(53,-1),(70,1),(96,-1),(129,1),(154,-1),(182,1),
                   (207,-1),(231,1),(261,-1),(277,1),(319,-1),(348,1),(498,-1),(527,1),
                   (554,-1),(577,1),(613,-1),(632,1),(680,1),(719,-1),(746,1)]:
        y = lane(x)+side*rand(8.6,13.8)
        yaw = degrees(atan2(lane(x+2)-lane(x-2),4))+rand(-19,19)
        fir = rng.random()<.55
        windfall(logs,scan('FallenFirTree' if fir else 'MossyLog'),x,y,yaw,rand(.82,1.21),.18,4 if fir else 2)
        windfall(logs,scan('BrokenPineStump'),x-3,y+side*2,yaw+67,rand(.92,1.72),.12,.67)

    for _ in range(178):
        a,side = rand(-12,762),rng.choice([-1,1])
        for j in range(rng.randint(3,10)):
            x = a+rand(-5,5)
            y = lane(x)+side*rand(4.45,11.3)
            bush(x,y,rand(.52,1.63))
            path = (scan(f'Branch_{rng.randrange(3):02}') if j%2 else
                    f'/Game/Megascans/3D_Plants/DeadBranches/SM_DeadBranches_{rng.randrange(3):02}')
            windfall(litter,path,x+rand(-2,2),y,rand(0,360),rand(.75,2.1),.038,.63)
    slopes = high_timber(ground,heights,grid,clear_view,eyes,trees)
    return trees,scrub,logs,litter,slopes


def high_timber(ground,heights,grid,clear_view,eyes,trees):
    rng = Random(3581)
    rand = rng.uniform
    slopes = defaultdict(list)
    for cx,cy,rx,ry,az,n,top in UPPER_STANDS:
        c,s = cos(radians(az)),sin(radians(az))
        # Follow several irregular pockets within each stand. Leave an
        # unbroken strip for slides between the next pair of outcrops.
        for _ in range(0,n,16):
            along = rand(-.93,.93)
            across = rand(-.68,.68)*(1-along*along)**.5
            height = top*rand(.76,1.21)
            for _ in range(rng.randint(10,21)):
                dx = rx*along+rng.gauss(0,min(19,rx*.3))
                dy = ry*across+rng.gauss(0,min(11,ry*.32))
                x,y = cx+dx*c-dy*s,cy+dy*c+dx*s
                z = ground(x,y)
                if z<24 or z>354+43*sin(.025*x-.018*y):
                    continue
                if x>815 and abs(y+80)<51:
                    continue
                if 843<x<1285 and abs(y+80)<244 and (abs(y+80)<87 or z<220):
                    continue
                if hypot((x-592)*1.25,y-462)<97 or hypot(x-582,y-255)<54:
                    continue
                h = height*rand(.62,1.19)*min(1.,1.58-z*.0023)
                if any(hypot(x-a,y-b)<21 for a,b in eyes):
                    continue
                if not open_ground(x,y,4+.24*h) or clear_view(x,y,z,h):
                    continue
                slope = max(abs(ground(x+i,y+j)-z) for i,j in [(-2,0),(2,0),(0,-2),(0,2)])
                if slope>2.34:
                    continue
                i,j = int(x//6),int(y//6)
                if any(hypot(x-p,y-q)<1.2+.121*(h+k) for a in range(i-1,i+2) for b in range(j-1,j+2)
                       for p,q,k in grid[a,b]):
                    continue
                grid[i,j].append((x,y,h))
                key = FIR if rng.random()<.76 else OLD
                size = h/heights[key]
                width = size*rand(.82,1.21)
                # Keep full LODs and solid trunks on the walkable side of the pass.
                batch = trees if x<820 and abs(y-lane(x))<52 else slopes
                batch[key].append(transform(x,y,z-.055*h-.31*slope,rand(-180,180),
                                            width,width,size,rand(-4,4),rand(-3,3)))
    return slopes


def woodline(ground,palette):
    heights,materials = {},{}
    for path in (FIR,SPRUCE,OLD,YOUNG):
        bounds = u.load_asset(path).get_bounding_box()
        heights[path] = (bounds.max.z-bounds.min.z)*.01
    trees,scrub,logs,litter,slopes = stands(ground,heights)
    tools = u.get_editor_subsystem(u.StaticMeshEditorSubsystem)
    for label,batch,end,shadow,solid in [('Spruce',trees,76000,True,True),('Willow',scrub,13300,True,False),
                                         ('Windfall',logs,15900,True,True),('Twigs',litter,5100,False,False),
                                         ('High timber',slopes,146000,False,False)]:
        for path,poses in batch.items():
            mesh = u.load_asset(path)
            actor = spawn(u.Actor,mesh.get_name(),'Moraine/Woodline/'+label)
            group = u.DaleEditing.plant_group(actor,mesh,poses,end,shadow,solid)
            if batch is slopes:
                group.set_evaluate_world_position_offset(False)
                # Stop at the last actual branch model before the billboard.
                group.set_forced_lod_model(max(1,tools.get_lod_count(mesh)-1))
            else:
                group.set_world_position_offset_disable_distance(6700 if batch is trees else 3400)
            for i in range(group.get_num_materials()):
                original = group.get_material(i)
                if original:
                    group.set_material(i,frozen_surface(original,materials))
                elif batch is logs:
                    group.set_material(i,palette['Wood'])
        u.log(f'Titans: {label} {sum(map(len,batch.values()))} instances')
