"""Editor operations for Fellwater. All coordinates are in metres."""
from pathlib import Path
from math import atan2, degrees, sin, cos, hypot, radians
import random
import json

import unreal as u
from topography import surface, stream, width, level, wall, curve, CROSS, smooth

ROOT=Path(__file__).resolve().parents[1]
MAP='/Game/Dale/Fellwater'
assets=u.EditorAssetLibrary
editor=u.get_editor_subsystem(u.UnrealEditorSubsystem)
actors=u.get_editor_subsystem(u.EditorActorSubsystem)
levels=u.get_editor_subsystem(u.LevelEditorSubsystem)
V=u.Vector
Rot=u.Rotator
VIEWS={
    'Wall':(0,0,1.68,4,-9),
    'Brook':(6.1,stream(6.1)-width(6.1)*1.145,1.64,39,-23),
    'Ridge':(31.5,-2.2,1.67,-17,-5),
    'Glade':(23.5,5.35,1.67,98,9)
}


def xyz(x,y,z):
    return V(x*100,y*100,z*100)


def spawn(cls,name,folder,location=None,pitch=0,yaw=0):
    a=actors.spawn_actor_from_class(cls,location or V(),Rot(0,pitch,yaw))
    a.set_actor_label(name)
    a.set_folder_path(folder)
    return a


def require_level():
    if not editor.get_editor_world().get_path_name().startswith(MAP+'.'):
        raise RuntimeError('Open Fellwater first')


def clear(folder):
    require_level()
    batch=[a for a in actors.get_all_level_actors() if str(a.get_folder_path())==folder]
    if batch: actors.destroy_actors(batch)


def options(obj,**params):
    for k,v in params.items():
        try: obj.set_editor_property(k,v)
        except Exception as e: u.log_warning(f'DALE {k}: {e}')


def lighting():
    import overcast
    folder='Daylight'
    clear(folder)
    spawn(u.SkyAtmosphere,'Maritime atmosphere',folder,V(0,0,0))
    spawn(u.VolumetricCloud,'Cumulus',folder,V(0,0,850))
    spawn(u.DirectionalLight,'Afternoon sun',folder,V(0,0,640))
    spawn(u.SkyLight,'Open sky',folder,V(0,0,520))
    spawn(u.ExponentialHeightFog,'Valley air',folder,V(0,0,25))
    spawn(u.PostProcessVolume,'Daylight exposure',folder,V(0,0,810))
    overcast.apply()


def shot_position(name):
    x,y,d,yaw,pitch=VIEWS[name]
    return xyz(x,y,surface(x,y)+d),Rot(0,pitch,yaw)


def cameras():
    clear('Viewpoints')
    for name in VIEWS:
        eye,r=shot_position(name)
        a=spawn(u.CameraActor,name,'Viewpoints',eye,r.pitch,r.yaw)
        a.set_editor_property('tags',[u.Name(name)])
        cam=a.get_component_by_class(u.CameraComponent)
        options(cam,field_of_view=78.,constrain_aspect_ratio=False)
    spawn(u.PlayerStart,'Field gate','Viewpoints',xyz(-.5,.35,surface(-.5,.35)+1.16))


def focus(name):
    actors.set_selected_level_actors([])
    levels.editor_set_game_view(True)
    editor.set_level_viewport_camera_info(*shot_position(name))


def terrain():
    import ground,water
    for name,is_water,module in [('SM_Dale',False,ground),('SM_Beck',True,water)]:
        mat=module.build()
        path='/Game/Dale/'+name
        mesh=u.load_asset(path) if assets.does_asset_exist(path) else u.DaleEditing.import_grid(name,mat,is_water)
        if not mesh: raise RuntimeError('Could not build '+name)
        if not assets.save_loaded_asset(mesh,False): raise RuntimeError('Saving '+name)
        folder='Water' if is_water else 'Terrain'
        clear(folder)
        a=spawn(u.StaticMeshActor,'Long Beck' if is_water else 'The fells',folder)
        comp=a.static_mesh_component
        comp.set_static_mesh(mesh)
        comp.set_collision_profile_name('NoCollision' if is_water else 'BlockAll')
        if is_water:
            comp.set_cast_shadow(False)
            comp.set_visible_in_ray_tracing(False)


def save():
    actors.set_selected_level_actors([])
    if not levels.save_current_level(): raise RuntimeError('Saving level failed')


def scan(key):
    return '/Game/Megascans/3D_Assets/'+key.split('_')[0]+'/SM_'+key


def boundaries():
    folder='Dry stone walls'
    clear(folder)
    m=u.load_asset(scan('MossyStoneWallC_01'))
    tools=u.get_editor_subsystem(u.StaticMeshEditorSubsystem)
    if not tools.get_simple_collision_count(m):
        tools.add_simple_collisions(m,u.ScriptingCollisionShapeType.BOX)
        assets.save_loaded_asset(m,False)
    rng=random.Random(564)
    for name,start,end,fn in [
            ('Lambing fold',-47.,196.,lambda v:(v,wall(v))),
            ('High wall',-117.,20.,lambda v:(curve(CROSS,v),v)),
            ('East meadow',19.,122.,lambda v:(v,stream(v)+12.+.22*v+5*sin(.11*v)))]:
        s=start
        n=1
        while s<end:
            x,y=fn(s)
            step=rng.uniform(2.66,3.34)
            dx,dy=fn(s+step)
            s+=step*step/hypot(dx-x,dy-y)
            a,b=fn(s)
            length=hypot(a-x,b-y)
            z=surface(x,y)
            h=surface(a,b)
            z0=min((z+h)*.5,surface((x+a)/2,(y+b)/2))
            pitch=degrees(atan2(h-z,length))
            yaw=degrees(atan2(b-y,a-x))
            if n%5 in (1,3):
                yaw+=180
                pitch=-pitch
            loc=xyz((a+x)/2,(b+y)/2,z0-.048)
            piece=spawn(u.StaticMeshActor,f'{name} {n:02d}',folder,loc,pitch,yaw)
            piece.static_mesh_component.set_static_mesh(m)
            piece.static_mesh_component.set_collision_profile_name('BlockAll')
            piece.set_actor_scale3d(V((hypot(length,h-z)+.225)/3.475,rng.uniform(.89,.995),rng.uniform(1.02,1.12)))
            n+=1


def transform(x,y,z,yaw,sx,sy,sz,pitch=0,roll=0):
    t=u.Transform()
    t.translation=xyz(x,y,z)
    t.rotation=Rot(roll,pitch,yaw).quaternion()
    t.scale3d=V(sx,sy,sz)
    return t


def groups(folder,batches,end=0,shadow=True,solid=False):
    for path,placements in batches.items():
        if not placements: continue
        mesh=u.load_asset(path)
        if not mesh: raise RuntimeError(path)
        obj=spawn(u.Actor,path.split('/')[-1].replace('SM_',''),folder)
        component=u.DaleEditing.plant_group(obj,mesh,placements,end,shadow,solid)
        if not component: raise RuntimeError(path)
        u.log(f'DALE {folder} / {mesh.get_name()} - {len(placements)} instances')


def stonework():
    clear('Crags')
    rng=random.Random(974)
    rand=rng.uniform
    boulder,block,slab=map(scan,['IcelandicBoulder','HovsBeachRock','IcelandicMossyRocks'])
    meshes={boulder:[],block:[],slab:[]}

    def rock(x,y,span,dip,azimuth,kind,aspect=.82):
        length={boulder:2.56,block:1.24,slab:3.02}[kind]
        scale=span/length
        meshes[kind].append(transform(x,y,surface(x,y)-dip*span,azimuth,scale*rand(.72,1.16),
                                      scale,scale*aspect,rand(-12,14),rand(-11,11)))
    # Horizontal bands of exposed strata, with individual stones stepping down into the pasture.
    for x,y,l,w,strike,size,count in [
        (210,-110,85,26,47,17,74),(213,-63,52,12,62,9.6,45),
        (163,-67,63,9,38,6.5,36),(125,-49,30,9,48,4.9,21),
        (119,-101,60,13,30,8,27),(268,-20,54,16,-22,11,32),
        (169,118,77,23,-55,15,62),(205,91,58,18,-32,11,45),
        (143,96,42,8,-32,4,20),(291,94,68,32,-49,11,31),
        (-80,-55,77,21,27,12,40),(-104,82,89,26,-37,11,38),
        (75,-34,26,6,-10,3.4,19),(36,-22,21,6,-19,2.7,16),
        (47,36,18,3,-35,2.1,15),(86,45,16,5,7,2.8,13)]:
        c,s=cos(radians(strike)),sin(radians(strike))
        for i in range(count):
            a,b=rand(-.5,.5)*l,rand(-.5,.5)*w
            rock(x+c*a-b*s,y+s*a+c*b,rand(.28,1.18)*size,rand(.14,.32),strike+90+rand(-21,21),
                 rng.choice([boulder,boulder,boulder,block]),rand(.58,1.24))
    for x,y,r,az in [(19,-9,1.26,48),(28,-13,2.1,21),(51,-12,3.3,109),(63,-21,2.2,82),
                     (14,14,1.13,165),(15,14.5,1.2,101),(23,11,1.26,28),(8,-7,.89,74),
                     (36.5,-18,3.65,129),(43,-25,5,118),(59,22,2.15,-45),(61,24,3.1,-15),
                     (-5,15,2.6,56),(-13,-10,1.7,100),(3,14,1.65,57)]:
        rock(x,y,r,.13,az,boulder)
        rock(x-.51*r,y+.23*r,r*.84,.06,az+5,slab)
    groups('Crags',meshes,solid=True)

    clear('Beck stones')
    chips={scan(f'MossyStonesPack_0{i}'):[] for i in range(4)}
    keys=list(chips)
    def pebble(x,y,size,dip=.16):
        i=rng.randrange(4)
        k=size/[.22,.29,.24,.157][i]
        chips[keys[i]].append(transform(x,y,surface(x,y)-size*dip,rand(-180,180),
                             k*rand(.73,1.14),k,k*rand(.75,1.14),rand(-23,18),rand(-14,18)))
    for center,spread,n in [(9,8,1990),(2,18,1800),(31,23,1080),(64,14,350)]:
        for _ in range(n):
            x=rand(center-spread,center+spread)
            k=rand(-1.35,1.35)
            y=stream(x)+width(x)*k
            pebble(x,y,.035+.145*rng.random()**2.6)
    for _ in range(390):
        x=rand(-9,45)
        y=stream(x)+width(x)*rng.choice([-1,1])*rand(.90,1.42)
        pebble(x,y,rand(.14,.58),.205)
    for x,y,r in [(6.9,7.78,.56),(7.05,7.35,.41),(8.14,6.82,.76),(8.27,7.34,.37),
                  (8.72,8.38,.59),(9.05,9.2,1.03),(9.33,9.27,.58),(9.70,8.15,.72),
                  (10.79,7.75,.31),(11.52,9.29,1.1),(12.8,8.5,.68),(13,8.03,.49),
                  (15.66,10,.73),(16.34,8.62,1.08),(19.75,10.67,.92),(23,7.1,.8)]:
        pebble(x,y,r,.12)
    groups('Beck stones',chips,8600,True,False)


def plant_paths():
    return json.loads((ROOT/'Tools/plants.json').read_text())


def plants():
    p=plant_paths()
    rng=random.Random(48)
    rand=rng.uniform
    folder='Shelter belts'
    clear(folder)
    oak='/Game/Dale/Broadleaf/tree_small_02_1k'
    spruce,fir=p['trees']
    bush,hawthorn=p['shrubs']
    trees={k:[] for k in [oak,spruce,fir,bush,hawthorn]}
    def tree(k,x,y,h):
        z=surface(x,y)
        scale=h/{oak:4.53,spruce:9.75,fir:16.72,bush:1.76,hawthorn:1.71}[k]
        wide=scale*rand(.87,1.18)
        trees[k].append(transform(x,y,z-.029*h,rand(-180,180),wide,wide,scale,rand(-3,3),rand(-3,3)))
    # Leave a clear gap over the meander. The solitary trees give the ridge its scale.
    for x,y,h in [(22,13,5.7),(25.2,15.7,4.1),(33,-14,4.5),(54,-18,5.6),
                  (44,11,6.9),(53,9.8,3.85),(60,10.2,8.6),(61,5.7,5.6),(70,8.3,4.5),
                  (79,11,8.2),(83,14,9.7),(87,10,5.9),(85,3,4.6),(72,-9,3.6),
                  (93,-6,6.6),(94,-10,5.4),(97,-14,7.1),(-3,13,5.8),(-8,16,6.6),
                  (-25,-11,6.1),(-18,-7,5.4),(-12,-6,4.9),(21,-31,6.0),(55,31,6.4)]:
        tree(oak,x,y,h)
    for x,y,h in [(68,9.5,8.1),(82,-9,7.4),(95,17,10),(52,35,8.6),(53,39,6.7),
                  (66,-35,7.4),(-16,4,7.7),(104,11,8.5),(101,-4,5.9)]:
        tree(spruce,x,y,h)
    for cx,cy,l,w,n in [(114,-27,21,8,19),(125,14,25,8,15),(141,50,25,8,12),
                       (52,-61,13,19,14),(-41,-23,12,17,17),(-26,41,14,12,15),(79,49,21,12,20)]:
        for i in range(n):
            x,y=cx+rand(-l,l),cy+rand(-w,w)
            if abs(y-stream(x))>3:
                tree(rng.choice([oak,oak,oak,spruce,fir]),x,y,rand(5.5,11.5))
    for cx,cy,n in [(18,13,5),(35,-9,3),(38,-14,6),(12,12.65,2),(27,4.6,3),
                    (31,13.4,5),(7,11.73,4),(55,11,6),(57,-2,5),(65,3,5),
                    (75,-11,7),(79,18,5),(70,35,7),(48,23,4),(4,-15,3),
                    (18,-11.6,3),(22,-17.4,2),(13,-3.4,2),(-4,5,2),(-18,14,5)]:
        for _ in range(n):
            x,y=cx+rand(-2.65,2.65),cy+rand(-1.32,1.32)
            if abs(y-stream(x))>width(x)+.6 and abs(y-wall(x))>.68:
                tree(rng.choice([bush,hawthorn]),x,y,rand(.54,1.72))
    groups(folder,trees)

    folder='Verge and bank flora'
    clear(folder)
    species=p['dry']+p['ferns']+p['herbs']+p['grass']
    border={k:[] for k in species}
    def tuft(kind,x,y,k):
        name=rng.choice(p[kind])
        border[name].append(transform(x,y,surface(x,y)-.019,rand(-180,180),
                                      k,k,k*rand(.76,1.09),rand(-6,6),rand(-5,5)))
    for x,y,k in [(2.2,-.96,.72),(5.3,-.91,.54),(7.3,-.55,.48),(10.8,-.36,.61),
                  (6.9,5.1,.53),(10.3,5.54,.75),(8.65,10.44,.81),(13,11.7,.48),
                  (27.1,-2.1,.65),(34.6,-4.38,.6),(42.5,-5.03,.75),(11,-1.34,.95)]:
        tuft('ferns',x,y,k)
    for i in range(320):
        x=rand(-16,81)
        sign=rng.choice([-1,1])
        on_wall=i%2==0
        y=wall(x)+sign*rand(.39,.8) if on_wall else stream(x)+sign*(width(x)*rand(1.31,1.76))
        for j in range(rng.randint(2,7)):
            kind=rng.choice(['grass','grass','dry','herbs','herbs','ferns'])
            tuft(kind,x+rand(-.47,.47),y+rand(-.2,.21),rand(.39,.82) if kind!='herbs' else rand(.73,1.37))
    for _ in range(720):
        x,y=rand(-13,66),rand(-19,21)
        if abs(y-stream(x))<width(x)+.8:continue
        kind=rng.choice(['herbs','grass','herbs','grass','dry'])
        for _ in range(rng.randint(1,5)):
            tuft(kind,x+rand(-.62,.62),y+rand(-.5,.5),rand(.41,.85))
    groups(folder,border,7800,False)


def meadow():
    folder='Upland grass'
    clear(folder)
    paths=plant_paths()['meadow']
    rng=random.Random(250)
    rand=rng.uniform
    patches={k:[] for k in paths}
    # Graduated patch spacing across the entire walkable field rather than a ring around the camera.
    for _ in range(260000):
        x=rand(-55,150)
        y=rand(-81,90)
        d=hypot(max(-10-x,x-49,0),max(abs(y-2)-13,0))
        if rng.random() > .95-.58*smooth(1,18,d)-.33*smooth(18,42,d)-.04*smooth(47,81,d): continue
        c=stream(x)
        edge=abs(y-c)/width(x)
        if edge<rand(1.17,1.49) or abs(y-wall(x))<.18: continue
        z=surface(x,y,c)
        name=paths[0 if rng.random()<.74 else 1]
        lush=.23*sin(x*.68+y*.94)+.18*sin(x*1.75-y*1.32)+.11*cos(y*.67)
        scale=rand(.93,1.38)*(1+.74*smooth(8,45,d))
        height=rand(.77,1.42)*(1+lush+.28*smooth(3,6,z))
        patches[name].append(transform(x,y,z-.036,rand(-180,180),scale,scale,height))
    groups(folder,patches,11200,False)



def leaf_area():
    mesh=u.load_asset('/Game/Dale/Broadleaf/tree_small_02_1k')
    leaves=mesh.get_material(1)
    options(leaves,opacity_mask_clip_value=.21)
    u.MaterialEditingLibrary.recompile_material(leaves)
    assets.save_loaded_asset(leaves,False)
    config=mesh.get_editor_property('nanite_settings')
    config.set_editor_property('shape_preservation',u.NaniteShapePreservation.PRESERVE_AREA)
    mesh.set_editor_property('nanite_settings',config)
    assets.save_loaded_asset(mesh,False)


def palette():
    graph=u.MaterialEditingLibrary
    for paths,slot,base,tint in [(plant_paths()['meadow'],0,2.33,(.71,1.2,.67)),
                                   (plant_paths()['shrubs'],1,1.6,(.92,1.12,.78))]:
        for path in paths:
            mat=u.load_asset(path).get_material(slot)
            for key,val in {'Brightness':base,'Normal Strength':.55,
                            'Specular Leafs':.22,'Light Influence Amount':.38,
                            'Contrast':.89,'SSS Amount':1.26}.items():
                graph.set_material_instance_scalar_parameter_value(mat,key,val)
            graph.set_material_instance_vector_parameter_value(mat,'Color Blend',u.LinearColor(*tint,1))
            graph.update_material_instance(mat)
            assets.save_loaded_asset(mat,False)
    lighting()
    focus('Wall')


def uplands():
    """Sheltered pockets of scrub below the scree line and dry grasses on the shoulders."""
    folder='Fell slopes'
    clear(folder)
    rng=random.Random(356)
    rand=rng.uniform
    p=plant_paths()
    tufts={k:[] for k in p['meadow']+p['dry'][:3]}
    scrub={k:[] for k in p['shrubs']}
    stone={k:[] for k in map(scan,['IcelandicBoulder','IcelandicMossyRocks','HovsBeachRock'])}
    # Elongated patches along exposed shoulders, stone fans beneath them.
    shoulders=[
        (36,-22,23,13,-9,86),(58,-33,35,15,4,97),(93,-29,31,13,16,68),
        (115,-48,36,13,-15,69),(153,-49,47,22,-9,64),(182,-77,54,14,14,58),
        (220,-53,52,18,6,46),(236,-7,57,22,-20,44),
        (144,71,46,17,24,62),(178,94,50,27,55,65),(124,105,58,28,23,55),
        (89,64,31,17,11,53),(59,43,28,14,11,73),(52,79,36,12,19,54),
        (11,46,32,15,-12,66),(1,86,41,16,-11,50),(-12,132,49,26,5,40),
        (-48,45,36,20,-38,53),(-50,-41,39,21,4,45),(-7,-39,25,12,-7,58)]
    for cx,cy,rx,ry,angle,density in shoulders:
        c,s=cos(radians(angle)),sin(radians(angle))
        for j in range(density):
            a,b=rand(-rx,rx),rand(-ry,ry)
            x,y=cx+a*c-b*s,cy+a*s+b*c
            if abs(y-stream(x))<6:continue
            z=surface(x,y)
            if z<2:continue
            dry=rng.random()<.31
            for i in range(rng.randint(3,12)):
                xx,yy=x+rand(-4.5,4.5),y+rand(-1.8,1.8)
                zz=surface(xx,yy)
                if zz<1.8:continue
                k=rand(1.32,2.85)
                name=rng.choice(p['dry'][:3]) if dry else rng.choice(p['meadow'])
                size=k*.65 if dry else k
                tufts[name].append(transform(xx,yy,zz-.092,rand(-180,180),size,size,
                                             rand(.57,1.11) if dry else rand(1.3,2.5)))
            if rng.random()<.31:
                for i in range(rng.randint(2,6)):
                    xx,yy=x+rand(-2.7,2.7),y+rand(-1.33,1.33)
                    k=rand(.28,.95)
                    scrub[rng.choice(p['shrubs'])].append(transform(xx,yy,surface(xx,yy)-.16*k,
                                                          rand(-180,180),k,k,k*rand(.61,.91)))
            if rng.random()<.47:
                for j in range(rng.randint(4,15)):
                    xx,yy=x+rand(-4.5,4.5),y+rand(-2.4,2.4)
                    name=rng.choice(list(stone))
                    k=(.13+1.2*rng.random()**2)*(.74+.7*smooth(6,29,z))
                    flat='Mossy' in name
                    stone[name].append(transform(xx,yy,surface(xx,yy)-(.16 if flat else .38)*k,
                                             angle+rand(55,104),k,k*rand(.69,1.48),k*rand(.48,.88),
                                             rand(-20,15),rand(-14,19)))
    groups(folder,stone,0,True)
    groups(folder,scrub,27000,True)
    groups(folder,tufts,24500,False)



def sound_waves(focus_after=True):
    for file in sorted((ROOT/'Saved/Work/Audio').glob('*.wav')):
        task=u.AssetImportTask()
        task.filename=str(file)
        task.destination_path='/Game/Dale/Audio'
        task.automated=True
        task.replace_existing=True
        task.save=False
        u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
        wave=next(obj for obj in task.get_objects() if isinstance(obj,u.SoundWave))
        if file.stem in ('Stream','Meadow','FellWind','Leaves','Riffle','MeadowLife'):
            wave.set_editor_property('looping',True)
            wave.set_editor_property('virtualization_mode',u.VirtualizationMode.PLAY_WHEN_SILENT)
        if not assets.save_loaded_asset(wave,False): raise RuntimeError(file.name)
        u.log(f'DALE {wave.get_path_name()} sound saved')
    if focus_after:
        focus('Glade')



def far_fells():
    folder='High pastures'
    clear(folder)
    rng=random.Random(5134)
    rand=rng.uniform
    boulder,field,block=map(scan,['IcelandicBoulder','IcelandicMossyRocks','HovsBeachRock'])
    alpine={k:[] for k in (boulder,field,block)}
    p=plant_paths()
    birch='/Game/Dale/Broadleaf/tree_small_02_1k'
    green={key:[] for key in p['shrubs']+[birch,p['trees'][0]]}
    # Slabs below the rim, descending unevenly towards the valley floor.
    strata=[
        ((105,-76),(155,-42),(193,-28),(226,-24)),
        ((131,-70),(171,-54),(195,-41),(241,-43)),
        ((160,-86),(190,-63),(225,-65),(264,-53)),
        ((157,-34),(178,-21),(209,-11),(248,-9)),
        ((186,58),(194,85),(175,121),(165,156)),
        ((142,75),(137,111),(114,134),(108,146)),
        ((122,64),(152,84),(140,115),(121,155)),
        ((113,145),(83,168),(42,157),(17,160)),
        ((62,203),(33,187),(-12,174),(-52,143)),
        ((32,130),(-12,116),(-50,91),(-76,85)),
        ((38,179),(16,162),(-15,152),(-70,119)),
        ((48,101),(15,94),(-30,77),(-55,69)),
        ((95,137),(77,133),(65,114),(24,123)),
        ((-70,-38),(-98,-62),(-123,-81),(-134,-122))]
    for index,line in enumerate(strata):
        for (x0,y0),(x1,y1) in zip(line,line[1:]):
            az=degrees(atan2(y1-y0,x1-x0))
            for _ in range(11):
                along=rng.random()
                x=x0+(x1-x0)*along+rand(-5,5)
                y=y0+(y1-y0)*along+rand(-6,6)
                if abs(y-stream(x))<11: continue
                span=rand(2.0,6.7) if index%3 else rand(3.6,10.8)
                for j in range(rng.randint(3,8)):
                    xx,yy=x+rand(-.74,.74)*span,y+rand(-.48,.48)*span
                    k=span*rand(.14,.47)
                    name=rng.choice([boulder,field,boulder,block])
                    alpine[name].append(transform(xx,yy,surface(xx,yy)-k*(.13 if name==field else .45),
                                                   az+rand(64,112),k,k*rand(.92,1.63),k*rand(.56,.96),
                                                   rand(-14,19),rand(-23,8)))
                for j in range(rng.randint(4,14)):
                    xx,yy=x+rand(-10,10),y+rand(-9,9)
                    k=rand(.48,1.63)
                    green[rng.choice(p['shrubs'])].append(transform(xx,yy,surface(xx,yy)-.22*k,
                                                   rand(0,360),k*1.18,k,k*rand(.52,.91)))
    # Groups of wind-pruned trees climb the sheltered folds between exposed ridges.
    for x,y,count in [(110,-45,9),(136,-25,8),(175,-44,11),(220,-26,8),(165,74,13),
                      (119,92,11),(139,114,9),(106,119,9),(49,136,13),(23,109,14),
                      (-13,128,10),(-43,97,17),(-59,69,9),(3,72,8),(77,99,12),
                      (93,83,8),(55,82,11),(-35,50,7),(101,-76,10)]:
        for _ in range(count):
            xx,yy=x+rand(-13,13),y+rand(-6,6)
            name=rng.choice([birch,birch,p['trees'][0]])
            k=rand(.65,1.76) if name==birch else rand(.38,.99)
            green[name].append(transform(xx,yy,surface(xx,yy)-.30,rand(-180,180),k,k,k))
    groups(folder,alpine)
    groups(folder,green,0,True)
    focus('Glade')



def brook_oak():
    # The low lateral fork lies across the gap behind the hawthorn, between
    # the rocky bank and the larger oak. Keep the stream crossing open.
    clear('Low brook oak')
    oak='/Game/Dale/Broadleaf/tree_small_02_1k'
    fork=transform(21.12,14.35,surface(21.12,14.35)-.074,-64.5,.84,.84,.71)
    groups('Low brook oak',{oak:[fork]},solid=True)


def trunks():
    import solid_props
    solid_props.fit_trunks()
    for path in ['/Game/Dale/Broadleaf/tree_small_02_1k']+plant_paths()['trees']:
        mesh=u.load_asset(path)
        for obj in actors.get_all_level_actors():
            comp=obj.get_component_by_class(u.InstancedStaticMeshComponent)
            if comp and comp.get_editor_property('static_mesh')==mesh:
                obj.modify()
                comp.set_collision_profile_name('BlockAll')
        u.log('DALE collision '+mesh.get_name())
    focus('Wall')


def rebuild_layout():
    """Explicitly replace the authored groups from the layout source in this level."""
    require_level()
    terrain()
    boundaries()
    stonework()
    plants()
    meadow()
    uplands()
    far_fells()
    brook_oak()
    trunks()
    cameras()
    palette()
    import breeze, highlands, wildlife
    highlands.build()
    highlands.banks()
    highlands.west_face()
    highlands.needles()
    highlands.walking_detail()
    wildlife.build()
    breeze.apply()
    focus('Wall')
    save()
