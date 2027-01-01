"""Install the editable Blackspire interior into a new level in UE 5.9.
Use the legacy FBX factory. Keep edits in the saved map on subsequent imports.
"""
from collections import defaultdict
from math import cos, sin, pi, tau
from pathlib import Path
from random import Random
import sys

sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).resolve().parent))
import unreal as u
from dale import ROOT, actors, assets, editor, groups, levels, plant_paths, scan, spawn, transform, V, Rot, xyz
from knight import fbx_options
from moonfall import lighting, prop
from hall_surface import DEST, SIZE, finishes
from hall_plan import layout

MAP=DEST+'/GreatHall'
MOVING=('Lever','Rail','NorthLid','SouthLid')
FLOOR=('Flags','Crossing','SevenSteps','Cavern')
COSMETIC=('Spalls','Procession','Corona','Standard','Irons','OssuaryPassage','LastKing','Skulls',
          'Vault','BrokenWeb','Aisle','Transverse','Lever')
NANITE=('HighPier','Respond','SplitPier','WestDoor','EastWindow','Arcade','Fracture','BlindBay',
        'Vault','BrokenWeb','Aisle','Transverse','Skulls','LastKing','BreachFall','Spalls','OssuaryPassage')


def model(name,palette,refit=False):
    path=DEST+'/'+name
    if not refit and assets.does_asset_exist(path):
        return u.load_asset(path)
    task=u.AssetImportTask()
    task.filename=str(ROOT/'ArtSource/Blackspire'/(name+'.fbx'))
    task.destination_path=DEST
    task.destination_name=name
    task.automated=True
    task.replace_existing=task.replace_existing_settings=refit
    task.factory=u.FbxFactory()
    opt=fbx_options(False)
    opt.reset_to_fbx_on_material_conflict=True
    opt.static_mesh_import_data.reorder_material_to_fbx_order=True
    opt.static_mesh_import_data.build_nanite=name in NANITE
    opt.static_mesh_import_data.vertex_color_import_option=u.VertexColorImportOption.REPLACE
    task.options=opt
    u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    mesh=next(m for m in task.get_objects() if isinstance(m,u.StaticMesh))
    for i,slot in enumerate(mesh.get_editor_property('static_materials')):
        surface=str(slot.material_slot_name).split('.')[0].split('_')[0]
        mat=palette[surface]
        if not mat:
            raise RuntimeError('Missing finish '+surface)
        mesh.set_material(i,mat)
    mesh.get_editor_property('body_setup').set_editor_property(
        'collision_trace_flag',u.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
    if not assets.save_loaded_asset(mesh,False):
        raise RuntimeError(path)
    u.log(f'Blackspire: {name} {mesh.get_bounding_box()}')
    return mesh


def architecture(palette):
    placed=defaultdict(int)
    for name,x,y,z,yaw in layout():
        mesh=model(name,palette)
        placed[name]+=1
        folder='Hall'
        if name in MOVING+('Winch','Winding','Crossing'):
            folder='Well'
        elif name in ('Cavern','Skulls','OssuaryPassage','DeadGate'):
            folder='Catacombs'
        elif name in ('BreachFall','Spalls','SouthFall','NorthFall','Ascent'):
            folder='Collapse'
        elif name in ('Cresset','Corona','Standard','Throne','LastKing','Irons','Procession'):
            folder='Court'
        item=prop(f'{name} {placed[name]}',folder+'/'+name,mesh,V(x,y,z),yaw,name not in COSMETIC)
        comp=item.static_mesh_component
        if name in FLOOR:
            comp.set_editor_property('component_tags',['GreatHallFloor'])
        if name in MOVING:
            comp.set_mobility(u.ComponentMobility.MOVABLE)
            item.set_editor_property('tags',['Hall'+name])
            comp.set_editor_property('component_tags',['Hall'+name])
        if name in ('Spalls','OssuaryPassage'):
            comp.set_visible_in_ray_tracing(False)
    for s in (-1,1):
        # A continuous core inside each collapsed stair prevents the pawn
        # from slipping between overlapping fragments or climbing a joint.
        obj=prop('Buried stair core','Collapse',u.load_asset('/Engine/BasicShapes/Cube'),
                 V(4970,1170*s,460))
        obj.set_actor_scale3d(V(6.4,7.1,8.8))
        body=obj.static_mesh_component
        obj.set_actor_hidden_in_game(True)
        body.set_hidden_in_game(True)
        body.set_visibility(False)
        body.set_cast_shadow(False)
        body.set_visible_in_ray_tracing(False)
    u.log(f'Blackspire: {len(placed)} modules, {sum(placed.values())} placements')


def weathering():
    paths=plant_paths()
    rng=Random(1087)
    ivy,moss,ferns,rubble=[defaultdict(list) for _ in range(4)]
    def tuft(x,y,z,k):
        mesh=scan('IcelandicMossClusters_'+rng.choice(('00','02','06')))
        moss[mesh].append(transform(x,y,z-.041*k,rng.randrange(360),k,1.21*k,.8*k))
    def trail(x,y,z,angle,h,width):
        path='/Game/Megascans/3D_Plants/CreeperIvy/SM_CreeperIvy_'+rng.choice(('02','06','05','09'))
        ivy[path].append(transform(x,y,z,angle+rng.uniform(-9,9),width,1.36,-h*1.49,3,-4))
    # The north break is the wettest bay. Root the ivy in the last course
    # of the gallery and carry it down the surviving arrises at the breach.
    for x,s,width,fall in [(6.3,-1,1.6,3.1),(13.6,1,2.2,2.7),(18.3,-1,1.9,4.1),
            (25.7,-1,4.1,5.6),(29.6,-1,5.7,7.44),(33.6,-1,3.2,3.82),(35.8,-1,2.6,5.9),
            (44.8,1,3.8,4.42),(49.1,1,2.6,4.31),(56.3,-1,2.4,2.9),(64.3,1,3.1,3.9)]:
        for i in range(round(width*4.5)):
            dx=rng.uniform(-.5,.5)*width
            trail(x+dx,s*6.64,11.64,0 if s==1 else 180,fall*rng.uniform(.18,1.),rng.uniform(1.28,3.))
            tuft(x+dx,s*6.82,11.71,1.45)
    for x,s in [(6,1),(16,-1),(26,-1),(36,-1),(46,1),(56,1),(66,-1)]:
        for k in range(21):
            angle=k*tau/21
            r=rng.uniform(1.25,1.55)
            tuft(x+r*cos(angle),s*7.4+r*sin(angle),0,rng.uniform(.59,1.65))
            if k%3==1:
                ferns[paths['ferns'][k%2]].append(transform(x+1.33*cos(angle),s*7.4+1.33*sin(angle),-.06,k*19,.67,.67,.77))
            if k%2==1:
                trail(x+cos(angle),s*7.4+sin(angle),5.81,k*360/21-90,rng.uniform(.47,2.33),1.64)
                tuft(x+.86*cos(angle),s*7.4+.86*sin(angle),1.13,.73)
    # The broken web has lost its middle three lights. Root the vines
    # on the stone cheeks and the surviving ribs, clear of the hollow.
    for x,z,h in [(27.1,15.54,3.1),(34.94,15.54,4.17),(34.72,21.7,3.52),(27.39,20.1,5.22)]:
        for k in range(10):
            trail(x+rng.uniform(-.27,.27),-7.04,z,180,rng.uniform(.9,h),2.08)
    for x,y,w,d,n in [(4.3,-9.2,3.,2.,25),(11.,11.3,4.,3.,32),(16.7,-5.7,2.,2.,26),
            (25.3,-6.6,4.,2.8,47),(28.46,-4.44,4.7,2.,39),(30.3,-9.4,3.6,3.5,26),
            (45.8,6.4,3.,2.4,32),(48.8,6.8,3.1,1.9,27),(40.8,12.,1.9,4.,19),
            (41.7,-11.,1.8,4.,27),(67.5,9.7,4.,3.,16),(2.,12.8,1.9,4.,15),
            (61.8,-5.14,1.6,1.,21),(65.2,5.,2.1,1.,16)]:
        for i in range(n):
            a,b=x+rng.uniform(-w,w)*.67,y+rng.uniform(-d,d)*.67
            k=rng.uniform(.48,1.6)
            tuft(a,b,0,k)
            if i%3==0:
                ferns[paths['ferns'][i%2]].append(transform(a,b,-.06,i*131,k*.6,k*.6,k*.81))
            if i%2:
                path=scan('MossyStonesPack_0'+str(i%4))
                rubble[path].append(transform(a,b,-.062,i*73,k*.53,k*.61,k*.41))
        drift=spawn(u.DecalActor,'Silt on the stones','Seepage',xyz(x,y,.01),-90,27*n)
        drift.get_component_by_class(u.DecalComponent).set_decal_material(u.load_asset('/Game/Footing/M_DriftScree'))
        drift.get_component_by_class(u.DecalComponent).set_editor_properties(
            dict(decal_size=V(12,w*67,d*70),fade_screen_size=.004))
    for name,batch,end in [('Hanging ivy',ivy,6100),('Moss',moss,3500),('Ferns',ferns,3100),('Scree',rubble,4300)]:
        groups('Seepage/'+name,batch,end,name!='Moss',False)
    outcrops()


def outcrops():
    # Fit scanned faces around the structural collision of the chamber.
    # Keep the floor, the two mouths of the well and the portal clear.
    for i,(x,y,z,w,d,h,yaw) in enumerate([
            (48.4,11.4,6.6,5.8,6.4,4.1,15),(49.2,-11.6,5.4,6.,6.9,5.7,46),
            (52.4,-13.6,7.8,5.7,4.4,4.8,-4),(50.7,13.3,7.2,5.4,5.,4.4,34),
            (46.1,10.2,2.53,3.8,3.,2.5,41),(47.,-11.9,2.58,3.1,4.4,3.4,15),
            (47.1,9.65,2.58,3.81,3.47,3.86,-47),(49.6,9.35,5.61,4.7,3.8,4.9,9),
            (47.5,-9.5,4.7,5.7,4.,4.71,-46),(47.5,-8.9,2.1,3.4,3.95,3.9,57),
            (45.4,12.3,3.24,3.9,3.8,3.9,13),(45.93,-13.51,3.7,3.,3.4,4.5,48),
            (2.2,-4.8,-6.2,5.,4.1,6.,12),(2.2,4.,-6.,3.6,4.5,5.7,-23),
            (6.31,5.57,-6.38,5.1,3.82,5.61,-41),(6.94,-6.1,-6.12,6.,3.9,6.31,78),
            (9.9,6.,-6.6,4.2,4.,4.6,43),(9.4,-5.5,-6.,4.,3.,5.8,17),
            (13.8,-5.4,-6.3,6.7,4.3,4.7,25),(14.9,5.2,-6.4,5.,3.1,4.9,-12),
            (19.,-5.6,-6.5,4.,6.,5.,46),(23.,5.8,-6.7,4.8,3.9,4.,25),
            (25.6,-3.8,-6.8,5.,3.2,3.7,31),(27.2,6.6,-6.7,5.7,3.3,5.,15),
            (20.04,4.52,-6.27,4.23,3.52,5.2,-36),(17.52,4.23,-7.1,3.43,2.12,3.74,12),
            (22.7,-4.84,-6.5,4.53,3.92,5.72,29),(27.88,-2.48,-6.5,3.62,3.2,5.36,19),
            (29.95,-1.94,-7.3,3.41,2.9,3.72,-24),(28.79,6.39,-6.88,3.49,3.11,4.75,-10),
            (7.3,6.65,-6.75,3.9,3.55,4.8,31),(12.59,-6.11,-6.62,3.2,2.95,4.81,-18),
            (19.08,5.75,-6.87,4.25,3.53,4.35,23),(29.44,6.98,-6.57,3.68,3.74,4.51,42)]):
        # These scans have open undersides. Bury their cut surfaces in
        # the bedrock and leave the continuous Blender vault overhead.
        if z<0:
            z=min(z,-8.4+.34*h)
        rock=u.load_asset(scan('IcelandicBoulder' if i%3!=1 else 'HovsBeachRock'))
        bounds=rock.get_bounds()
        e=bounds.box_extent
        pose=transform(x,y,z,yaw,w*50/e.x,d*50/e.y,h*50/e.z,(-6,12,4,-8)[i%4],(12,-8,6)[i%3])
        offset=pose.transform_location(bounds.origin)-pose.translation
        item=prop('Basalt face','Collapse' if z>0 else 'Catacombs/Basalt',rock,xyz(x,y,z)-offset,yaw,z<0)
        item.set_actor_rotation(pose.rotation.rotator(),False)
        item.set_actor_scale3d(pose.scale3d)
        if z<0:
            centre,extent=item.get_actor_bounds(False)
            if centre.z-extent.z>-840.:
                raise RuntimeError('Exposed rock base at '+str(centre))


def suspended(palette):
    rng=Random(14451)
    plane=u.load_asset('/Engine/BasicShapes/Plane')
    def batch(name,finish,poses,reach):
        actor=spawn(u.Actor,name,'Air')
        comp=u.DaleEditing.plant_group(actor,plane,poses,reach,False,False)
        comp.set_material(0,palette[finish])
        comp.set_evaluate_world_position_offset(True)
        u.log(f'Blackspire: {name}, {len(poses)} motes')
    spots=[]
    for x,y,z,w,d,h,n in [(63,-2.8,4.,6,3.5,3.,470),
            (58,-4,8.,9,3,4.5,430),(27,-5.6,13,6,3.8,7,770)]:
        for i in range(n):
            spot=[a+rng.uniform(-b,b) for a,b in ((x,w),(y,d),(z,h))]
            spots.append(transform(*spot,0,SIZE,SIZE,SIZE))
    batch('Dust in the shafts','Dust',spots,1390)


def moonbeam(label,pos,cd,reach,cone):
    # Place the shaft on the room side of each real opening. All three
    # follow the moon direction of Hearth's M_Starlight and cast shadows.
    obj=spawn(u.SpotLight,label,'Light/Hall',xyz(*pos))
    obj.set_actor_rotation(u.MathLibrary.make_rot_from_x(V(-1.,-.322,-.593)),False)
    lamp=obj.get_component_by_class(u.SpotLightComponent)
    lamp.set_mobility(u.ComponentMobility.MOVABLE)
    lamp.set_light_color(u.LinearColor(.42,.63,.94,1))
    lamp.set_editor_properties(dict(intensity_units=u.LightUnits.CANDELAS,intensity=cd,
        inner_cone_angle=cone*.29,outer_cone_angle=cone,attenuation_radius=reach*100,
        source_radius=36.,soft_source_radius=62.,cast_shadows=True,cast_volumetric_shadow=True,
        volumetric_scattering_intensity=.54,specular_scale=.52))


def night():
    dome=prop('Cloud break','Air',u.load_asset('/Engine/EngineSky/SM_SkySphere'),V(),solid=False)
    sky=dome.static_mesh_component
    dome.set_actor_scale3d(V(1,1,1)*(600000/sky.get_editor_property('static_mesh').get_bounds().sphere_radius))
    sky.set_material(0,u.load_asset('/Game/Hearth/M_Starlight'))
    sky.set_cast_shadow(False)
    sky.set_visible_in_ray_tracing(False)
    lighting(vale=True)
    for item in actors.get_all_level_actors():
        if isinstance(item,u.DirectionalLight):
            item.set_actor_rotation(u.MathLibrary.make_rot_from_x(V(-1.,-.322,-.593)),False)
            key=item.get_component_by_class(u.DirectionalLightComponent)
            key.set_light_color(u.LinearColor(.51,.69,.89,1.))
            key.set_editor_properties(dict(intensity=3.4,light_source_angle=2.2,volumetric_scattering_intensity=.82))
        elif isinstance(item,u.SkyLight):
            item.get_component_by_class(u.SkyLightComponent).set_editor_property('intensity',.24)
        elif isinstance(item,u.ExponentialHeightFog):
            fog=item.get_component_by_class(u.ExponentialHeightFogComponent)
            fog.set_editor_properties(dict(fog_density=.053,start_distance=100.,fog_height_falloff=.17,
                fog_inscattering_luminance=u.LinearColor(.024,.032,.041,1.),
                volumetric_fog_distance=8600.,volumetric_fog_extinction_scale=1.48,
                volumetric_fog_scattering_distribution=.34,volumetric_fog_albedo=u.Color(198,199,196,255)))
        elif isinstance(item,u.PostProcessVolume):
            settings=item.get_editor_property('settings')
            settings.set_editor_properties(dict(color_offset_shadows=u.Vector4(.004,.004,.006,0.),
                color_gain_highlights=u.Vector4(1.,.988,.93,1.),vignette_intensity=.35,
                bloom_intensity=.39,film_grain_intensity=.22,ambient_occlusion_radius=68.))
            item.set_editor_property('settings',settings)
    reflected_light()


def reflected_light():
    moonbeam('Broken vault',(30.8,-4.7,24.4),1180.,31.,19.)
    moonbeam('Rose window',(71.05,-.3,15.46),1010.,32.,16.)
    moonbeam('Leaded lancets',(71.05,-.58,6.05),164.,16.,27.)
    # Non-emissive spray only where rain can enter. The stairwell and
    # underground corridor receive no baked-in pools or luminous haze.
    for name,x,y,z,r,density in [
            ('Rain through the vault',30,-3,7,9.4,.11),
            ('Mist behind the chair',65,1,5,7.2,.047)]:
        obj=spawn(u.LocalFogVolume,name,'Air',xyz(x,y,z))
        obj.set_actor_scale3d(V(1,1,1)*(r/5))
        fog=obj.get_component_by_class(u.LocalFogVolumeComponent)
        fog.set_editor_properties(dict(radial_fog_extinction=density,height_fog_extinction=.25,
            height_fog_falloff=819.,fog_albedo=u.LinearColor(.73,.78,.83,1),fog_phase_g=.24,
            fog_emissive=u.LinearColor(0,0,0,1)))


def join_hearth():
    """Place the edited masters once in Hearth, with no streaming level or second sky."""
    from blackspire import ashlar, masonry, restore_keep
    from hearth import MAP as hearth_map
    from hall_surface import stone, claret, old_stain, pane, graph

    if not editor.get_editor_world().get_path_name().startswith(hearth_map+'.'):
        if not levels.load_level(hearth_map):
            raise RuntimeError(hearth_map)
    original=actors.get_all_level_actors()
    if any(a.actor_has_tag('HallLever') for a in original):
        raise RuntimeError('The existing Blackspire interior must be edited in place')
    keep,=[a for a in original if a.get_actor_label()=='Blackspire']
    origin=keep.get_actor_location()
    if max(abs(origin.x-47000),abs(origin.y),abs(origin.z-12900))>.5:
        raise RuntimeError(f'Check the Hearth survey datum: {origin}')

    palette=finishes()
    texture=ashlar()
    masonry('M_Ashlar',texture,1.,.86)
    masonry('M_Archivolt',texture,.34,.28)
    for name,fn in [('DampStone',stone),('WetFlags',lambda m:stone(m,True)),
                    ('Claret',claret),('OldStain',old_stain),('PaleGlass',pane)]:
        material=u.load_asset(DEST+'/M_'+name)
        graph.delete_all_material_expressions(material)
        fn(material)
    for name in ('WestDoor','EastWindow','Rail','Winding','Cresset'):
        model(name,palette,True)
    restore_keep()
    current=actors.get_all_level_actors()
    for actor in current:
        if isinstance(actor,u.DirectionalLight):
            actor.set_actor_rotation(u.MathLibrary.make_rot_from_x(V(-1.,-.322,-.593)),False)
    lamps=[a for a in current if str(a.get_folder_path())=='Gate light']
    if lamps:
        actors.destroy_actors(lamps)
    terrain=u.load_asset('/Game/Dale/SM_HearthVale')
    count=u.DaleEditing.excavate_blackspire(terrain)
    if count<0:
        raise RuntimeError('Check the original Hearth plateau')
    u.log(f'Blackspire: {count} survey points lowered')
    # Only the old outdoor banks can overlap the new aisle.
    for item in actors.get_all_level_actors():
        if str(item.get_folder_path()) not in ('Blackspire banks','Blackspire debris'):
            continue
        comp=item.get_component_by_class(u.InstancedStaticMeshComponent)
        if comp:
            for i in reversed(range(comp.get_instance_count())):
                p=comp.get_instance_transform(i,True).translation-origin
                if p.x>=0 and abs(p.y)<1630:
                    comp.remove_instance(i)

    outside={a.get_path_name() for a in actors.get_all_level_actors()}
    architecture(palette)
    weathering()
    suspended(palette)
    reflected_light()
    placed=[]
    for actor in actors.get_all_level_actors():
        if actor.get_path_name() in outside:
            continue
        destination=actor.get_actor_location()+origin
        actor.set_actor_location(destination,False,True)
        error=actor.get_actor_location()-destination
        if max(abs(error.x),abs(error.y),abs(error.z))>.5:
            raise RuntimeError('Could not place '+actor.get_actor_label())
        actor.set_folder_path('Citadel/Interior/'+str(actor.get_folder_path()))
        placed.append(actor)
    for tag in MOVING:
        part,=[a for a in placed if a.actor_has_tag('Hall'+tag)]
        u.log(f'Blackspire: {tag} {part.get_actor_location()}')
    if not assets.save_loaded_asset(terrain,False):
        raise RuntimeError('Cannot save the excavated survey')
    actors.set_selected_level_actors([])
    editor.set_level_viewport_camera_info(origin+V(-425,0,165),Rot(0,8,0))
    levels.editor_set_game_view(True)
    levels.editor_invalidate_viewports()
    if not levels.save_current_level():
        raise RuntimeError('Cannot save '+hearth_map)
    u.log(f'Blackspire: installed {len(placed)} interior actors in Hearth')


def create():
    if assets.does_asset_exist(MAP):
        raise RuntimeError('GreatHall exists. Edit the saved level directly.')
    palette=finishes()
    for name in dict.fromkeys(r[0] for r in layout()):
        model(name,palette)
    if not levels.new_level(MAP):
        raise RuntimeError('Cannot create '+MAP)
    architecture(palette)
    weathering()
    suspended(palette)
    night()
    spawn(u.PlayerStart,'Inside the gate','Entry',V(320,0,100))
    for name,x,y,z,pitch,yaw in [('Threshold',320,0,166,9,0),('Arcade',1800,328,166,17,-18),
            ('Breach',3100,128,166,45,-97),('Throne',6060,0,278,6,0)]:
        item=spawn(u.CameraActor,name,'Entry',V(x,y,z),pitch,yaw)
        item.set_editor_property('tags',[u.Name(name)])
        item.get_component_by_class(u.CameraComponent).set_editor_properties(dict(field_of_view=78.,constrain_aspect_ratio=False))
    actors.set_selected_level_actors([])
    editor.set_level_viewport_camera_info(V(420,-270,185),Rot(0,14,5))
    levels.editor_set_game_view(True)
    levels.editor_invalidate_viewports()
    if not levels.save_current_level():
        raise RuntimeError('Cannot save '+MAP)
    u.log('Blackspire: saved '+MAP)


if __name__=='__main__':
    create()
