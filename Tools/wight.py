"""Import Wight art with UE 5.9's legacy FBX factory.

Pass -RefitWight to replace the bind mesh and refresh its tissue and rag shaders.
"""
from pathlib import Path
import runpy
import wave
import array
import unreal as u

root = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
src = root / 'ArtSource/Wight'
dst = '/Game/Dale/Wight'
knight = runpy.run_path(str(root / 'Tools/knight.py'))
import_file = knight['import_file']
import_file.__globals__['DEST'] = dst
save = knight['save']
existing = knight['existing']
graph = u.MaterialEditingLibrary
P = u.MaterialProperty
refit = '-RefitWight' in u.SystemLibrary.get_command_line()

# Tint, roughness range and relief of the tissue at the wound margin.
tissues = {
    'Dermis': ((1.09, 1.04, .96), .36, .61, 1.58),
    'Tendon': ((1.68, 1.62, 1.32), .22, .39, .74),
    'Clot': ((.55, .018, .022), .095, .27, .68),
    'Fascia': ((1.05, .68, .61), .16, .38, 1.12),
}

# Surface, linear tint of the albedo, metallic response, roughness at low and high wear.
finishes = {
    'Iron': ('Patina', (1.14,1.06,.93), .82,.23,.58),
    'Polish': ('Patina', (2.,1.97,1.84), .88,.14,.42),
    'Gilt': ('Patina', (2.3,1.32,.36), .84,.18,.41),
    'Black': ('Patina', (.28,.22,.19), .67,.25,.57),
    'Pallor': ('Patina', (1.96,1.79,1.42), .39,.24,.52),
    'Vein': ('Sinew', (.42,.21,.27), 0,.18,.36),
    'Ichor': ('Sinew', (.66,.027,.032), 0,.11,.32),
    'Ivory': ('Patina', (1.79,1.49,1.05), 0,.21,.53),
    'Pit': (None, (.008,.002,.003), .02,.44,.44),
    'Rose': (None, (.89,.28,.27), 0,.135,.135),
    'Capillary': (None, (.38,.014,.025), 0,.22,.22),
    'Cornea': (None, (.69,.57,.42), 0,.115,.115),
    'Iris': (None, (.018,.006,.004), .1,.08,.08),
    'Rag': ('Leather', (.32,.44,.61), 0,.66,.93),
    'Belt': ('Leather', (.63,.42,.34), 0,.37,.8),
}


def make_surface(label, maps):
    name = 'M_' + label
    mat = existing(name)
    if mat and not (refit and label == 'Rag'):
        return mat
    if mat:
        graph.delete_all_material_expressions(mat)
    else:
        mat = u.AssetToolsHelpers.get_asset_tools().create_asset(name, dst, u.Material, u.MaterialFactoryNew())
    graph.set_base_material_usage(mat, u.MaterialUsage.MATUSAGE_SKELETAL_MESH, True)
    if label in ('Rag','Iron','Belt','Black','Polish'):
        mat.set_editor_property('two_sided', True)

    def node(kind,x,y,**fields):
        obj = graph.create_material_expression(mat,getattr(u,'MaterialExpression'+kind),x,y)
        for field, value in fields.items():
            obj.set_editor_property(field,value)
        return obj

    def link(a,b,slot,out=''):
        if not graph.connect_material_expressions(a,out,b,slot):
            raise RuntimeError(f'{name}: {slot}')

    def finish(a,prop):
        if not graph.connect_material_property(a,'',prop):
            raise RuntimeError(name)

    def sample(tex,channel,y):
        virtual = 'VIRTUAL_' if tex.get_editor_property('virtual_texture_streaming') else ''
        sampler = getattr(u.MaterialSamplerType,'SAMPLERTYPE_'+virtual+channel)
        return node('TextureSample',-1180,y,texture=tex,sampler_type=sampler)

    family,tint,metal,lo,hi = finishes[label]
    color = node('VectorParameter',-910,-350,parameter_name='Tint',default_value=u.LinearColor(*tint,1))
    if family:
        base = sample(maps[family],'COLOR',-700)
        scaled = node('Multiply',-550,-520)
        link(color,scaled,'A')
        link(base,scaled,'B')
        color = scaled
        leather = family != 'Patina'
        mask = sample(maps['Leather_Roughness' if leather else 'Steel_Roughness'],'MASKS',-80)
        rough = node('LinearInterpolate',-440,-20,const_a=lo,const_b=hi)
        link(mask,rough,'Alpha','R')
        normal = sample(maps['Leather_Normal' if leather else 'Steel_Normal'],'NORMAL',340)
        relief = .56 if leather else .78
        scale = node('VectorParameter',-880,655,parameter_name='Relief',default_value=u.LinearColor(relief,relief,1,1))
        scaled = node('Multiply',-630,430)
        link(normal,scaled,'A')
        link(scale,scaled,'B')
        unit = node('Normalize',-350,410)
        link(scaled,unit,'')
        finish(unit,P.MP_NORMAL)
        if family == 'Patina' and metal:
            wear = sample(maps['Scratches005'],'MASKS',-1060)
            flecks = node('Multiply',-850,-970,const_b=.29)
            link(wear,flecks,'A','R')
            edge = node('Add',-300,-680)
            link(color,edge,'A')
            link(flecks,edge,'B')
            color = edge
    else:
        rough = node('Constant',-380,-30,r=lo)
    finish(color,P.MP_BASE_COLOR)
    finish(node('Constant',-380,-150,r=metal),P.MP_METALLIC)
    finish(rough,P.MP_ROUGHNESS)
    graph.recompile_material(mat)
    return save(mat)


def tissue(label, maps):
    name = 'M_' + label
    mat = existing(name)
    if mat and not refit:
        return mat
    if mat:
        graph.delete_all_material_expressions(mat)
    else:
        mat = u.AssetToolsHelpers.get_asset_tools().create_asset(name, dst, u.Material, u.MaterialFactoryNew())
    graph.set_base_material_usage(mat, u.MaterialUsage.MATUSAGE_SKELETAL_MESH, True)
    mat.set_editor_property('two_sided', label in ('Dermis', 'Clot'))

    def node(kind, x, y, **fields):
        obj = graph.create_material_expression(mat, getattr(u, 'MaterialExpression' + kind), x, y)
        for field, value in fields.items():
            obj.set_editor_property(field, value)
        return obj

    def output(prop, title, y, inputs, code):
        pins = []
        for key in inputs:
            pin = u.CustomInput()
            pin.set_editor_property('input_name', key)
            pins.append(pin)
        out = u.CustomMaterialOutputType
        expr = node('Custom', -440, y, inputs=pins, description=title, code=code,
                    output_type=out.CMOT_FLOAT1 if prop == P.MP_ROUGHNESS else out.CMOT_FLOAT3)
        for key, value in inputs.items():
            if not graph.connect_material_expressions(value, '', expr, key):
                raise RuntimeError(name + ' ' + key)
        if not graph.connect_material_property(expr, '', prop):
            raise RuntimeError(name)

    tint, lo, hi, depth = tissues[label]
    uv = node('TextureCoordinate', -1410, -170)
    skin = node('TextureSample', -1100, -440, texture=maps['Dermis'])
    tone = node('VectorParameter', -1100, -700, parameter_name='Tint', default_value=u.LinearColor(*tint, 1))
    inputs = {'SkinRGB': skin, 'Tone': tone}
    if label == 'Fascia':
        inputs['Muscle'] = node('TextureSample', -1100, -980, texture=maps['Sinew'])
        color = 'Muscle * (.53 + SkinRGB * 1.7)'
    else:
        color = 'SkinRGB * saturate(.66 + 1.65 * SkinRGB.g)'
    output(P.MP_BASE_COLOR, 'Vascular colour', -540, inputs, 'return Tone.rgb * ' + color + ';')
    output(P.MP_ROUGHNESS, 'Moist creases', -120, {'SkinRGB': skin},
           f'return lerp({lo}, {hi}, smoothstep(.07, .35, SkinRGB.g));')
    # A small finite difference of the pore map breaks up specular highlights.
    output(P.MP_NORMAL, 'Skin relief', 270, {
        'Pores': node('TextureObject', -1100, 120, texture=maps['Dermis']),
        'UV': uv, 'Depth': node('ScalarParameter', -1100, 420, parameter_name='Relief', default_value=depth)
    }, """
float2 d = float2(.0011, 0);
float dx = Texture2DSample(Pores,PoresSampler,UV-d.xy).g - Texture2DSample(Pores,PoresSampler,UV+d.xy).g;
float dy = Texture2DSample(Pores,PoresSampler,UV-d.yx).g - Texture2DSample(Pores,PoresSampler,UV+d.yx).g;
return normalize(float3(float2(dx,dy)*Depth,1));
""")
    graph.recompile_material(mat)
    return save(mat)


def voices():
    # Keep Sound's original files and import dry mono waves for spatial mixing.
    work = root / 'Saved/WightWork'
    work.mkdir(exist_ok=True)
    for name,recording in [('Notice','Snarl'),('Breath','Breath'),('Scream','Scream')]:
        if existing(name):
            continue
        path = work / (name+'.wav')
        with wave.open(str(src/'Audio'/(recording+'.wav')),'rb') as origin:
            assert origin.getnchannels() == 2 and origin.getsampwidth() == 2
            data = array.array('h',origin.readframes(origin.getnframes()))
            mono = array.array('h',((l+r)//2 for l,r in zip(data[::2],data[1::2])))
            assert max(mono)>500
            with wave.open(str(path),'wb') as out:
                out.setparams((1,2,origin.getframerate(),0,'NONE',''))
                out.writeframes(mono.tobytes())
        save(import_file(path,u.SoundWave))


def build():
    maps = {n: u.EditorAssetLibrary.load_asset('/Game/Dale/Knight/'+n) for n in
            ['Leather_BaseColor','Leather_Normal','Leather_Roughness','Steel_Normal','Steel_Roughness','Scratches005']}
    maps['Leather'] = maps['Leather_BaseColor']
    for n in ('Patina','Sinew'):
        maps[n] = knight['texture'](src/(n+'4K.png'),'COLOR')
    maps['Dermis'] = knight['texture'](src/'Dermis.png','COLOR')
    materials = {n:make_surface(n,maps) for n in finishes}
    materials.update({n:tissue(n,maps) for n in tissues})
    mesh = existing('SK_Wight')
    if not mesh or refit:
        options = knight['fbx_options'](True)
        options.skeleton = existing('SK_Wight_Skeleton')
        mesh = import_file(src/'SK_Wight.fbx',u.SkeletalMesh,options,replace=refit)
    slots = [slot.copy() for slot in mesh.get_editor_property('materials')]
    for slot in slots:
        key = str(slot.material_slot_name).split('.')[0].split('_')[0]
        slot.set_editor_property('material_interface',materials[key])
    mesh.set_editor_property('materials', slots)
    comp = u.SkeletalMeshComponent()
    comp.set_skeletal_mesh_asset(mesh)
    u.log(f'WIGHT {len(slots)} slots, {comp.get_num_bones()} bones')
    assert comp.get_num_bones() >= 48
    assert set(tissues).issubset({str(slot.material_slot_name).split('_')[0] for slot in slots})
    u.SkeletalMeshEditorSubsystem.set_allow_cpu_access(mesh, True)
    save(mesh.get_editor_property('skeleton'))
    save(mesh)
    if refit:
        u.log('WIGHT REFIT COMPLETE')
        return
    runpy.run_path(str(root / 'Tools/wight_scars.py'))['build_scars']()
    runpy.run_path(str(root / 'Tools/scabbard.py'))['import_assets']()
    voices()
    runpy.run_path(str(root / 'Tools/wight_fx.py'))['build_fx']()
    runpy.run_path(str(root / 'Tools/knight_finish.py'))['import_glove']()
    u.log('WIGHT IMPORT COMPLETE')


if __name__=='__main__':
    build()
