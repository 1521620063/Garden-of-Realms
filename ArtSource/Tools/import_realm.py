"""UE editor Python. Import the five project FBXs with the native FBX factory."""
import json
from pathlib import Path
import unreal as ue

base = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))/'ArtSource'/'Samples'
data = json.loads((base/'Samples.json').read_text(encoding='utf-8'))
tools = ue.AssetToolsHelpers.get_asset_tools()
assets = ue.get_editor_subsystem(ue.EditorAssetSubsystem)
static = ue.get_editor_subsystem(ue.StaticMeshEditorSubsystem)
skin = ue.get_editor_subsystem(ue.SkeletalMeshEditorSubsystem)


def put(obj, **props):
    for key,value in props.items():
        obj.set_editor_property(key,value)
    return obj


palette = {}
lib = ue.MaterialEditingLibrary
root = '/Game/Environment/RealmPalette'


def swatch(name):
    if name in palette:
        return palette[name]
    translucent = name in ('veil', 'lab_glass')
    train = name.startswith('train')
    master = 'M_RealmTrain' if train else 'M_RealmVeil' if translucent else 'M_RealmSample'
    if not assets.does_asset_exist(root+'/'+master):
        mat = tools.create_asset(master,root,ue.Material,ue.MaterialFactoryNew())
        put(mat,used_with_skeletal_mesh=True,used_with_instanced_static_meshes=not translucent)
        if train:
            # Custom primitive data defaults to zero, so the rails and the reference stay opaque.
            put(mat, blend_mode=ue.BlendMode.BLEND_MASKED, dither_opacity_mask=True, opacity_mask_clip_value=.5)
            fade = lib.create_material_expression(mat, ue.MaterialExpressionScalarParameter, -660, 420)
            put(fade, parameter_name='DepartureFade', use_custom_primitive_data=True, primitive_data_index=0)
            inverse = lib.create_material_expression(mat, ue.MaterialExpressionOneMinus, -390, 420)
            assert lib.connect_material_expressions(fade, '', inverse, '')
            assert lib.connect_material_property(inverse, '', ue.MaterialProperty.MP_OPACITY_MASK)
        if translucent:
            put(mat, blend_mode=ue.BlendMode.BLEND_TRANSLUCENT, two_sided=True)
            opacity = lib.create_material_expression(mat, ue.MaterialExpressionConstant, -420, 340)
            put(opacity, r=.64)
            assert lib.connect_material_property(opacity, '', ue.MaterialProperty.MP_OPACITY)
        for param,kind,prop,y in [
            ('Tint',ue.MaterialExpressionVectorParameter,ue.MaterialProperty.MP_BASE_COLOR,-360),
            ('Glow',ue.MaterialExpressionVectorParameter,ue.MaterialProperty.MP_EMISSIVE_COLOR,-160),
            ('Metal',ue.MaterialExpressionScalarParameter,ue.MaterialProperty.MP_METALLIC,40),
            ('Finish',ue.MaterialExpressionScalarParameter,ue.MaterialProperty.MP_ROUGHNESS,240)]:
            if translucent and param in ('Metal', 'Finish'):
                continue
            node = lib.create_material_expression(mat,kind,-420,y)
            put(node,parameter_name=param)
            assert lib.connect_material_property(node,'',prop)
        lib.recompile_material(mat)
        assert assets.save_loaded_asset(mat,False)
    mat = assets.load_asset(root+'/'+master)
    instance_name = 'MI_Realm_'+name
    if assets.does_asset_exist(root+'/'+instance_name):
        inst = assets.load_asset(root+'/'+instance_name)
    else:
        inst = tools.create_asset(instance_name,root,ue.MaterialInstanceConstant,
                                  ue.MaterialInstanceConstantFactoryNew())
    lib.set_material_instance_parent(inst,mat)
    h = data['Palette'][name]
    rgb = [((int(h[i:i+2],16)/255+.055)/1.055)**2.4 for i in (0,2,4)]
    glow = .5 if name in ('lamp','amber','coldwick','ridgeLamp') else .66 if name == 'veil' else 0.
    lib.set_material_instance_vector_parameter_value(inst,'Tint',ue.LinearColor(*rgb,1.))
    lib.set_material_instance_vector_parameter_value(inst,'Glow',ue.LinearColor(*(c*glow for c in rgb),1.))
    if not translucent:
        lib.set_material_instance_scalar_parameter_value(inst,'Metal',.45 if name in ('steel','gold','track','graphite') else 0.)
        lib.set_material_instance_scalar_parameter_value(inst,'Finish',.27 if name in ('glass','lamp','ceramic') else .65)
    lib.update_material_instance(inst)
    assert assets.save_loaded_asset(inst,False)
    palette[name] = inst
    return inst


def import_sample(entry):
    key = entry['MeshKey']
    folder = '/Game/'+entry['Folder']
    skeletal = bool(entry['Bones'])
    kind = ue.FBXImportType.FBXIT_SKELETAL_MESH if skeletal else ue.FBXImportType.FBXIT_STATIC_MESH
    options = put(ue.FbxImportUI(), automated_import_should_detect_type=False, mesh_type_to_import=kind,
                  import_mesh=True, import_as_skeletal=skeletal, import_animations=False, create_physics_asset=skeletal,
                  import_materials=False, import_textures=False, override_full_name=True)
    if skeletal and assets.does_asset_exist(folder+'/'+key+'_Skeleton'):
        put(options, skeleton=assets.load_asset(folder+'/'+key+'_Skeleton'),
            physics_asset=assets.load_asset(folder+'/'+key+'_PhysicsAsset'),create_physics_asset=False)
    settings = options.skeletal_mesh_import_data if skeletal else options.static_mesh_import_data
    put(settings, convert_scene=True, force_front_x_axis=False, convert_scene_unit=True,
        import_uniform_scale=1., normal_import_method=ue.FBXNormalImportMethod.FBXNIM_COMPUTE_NORMALS)
    if not skeletal:
        put(settings, combine_meshes=True, auto_generate_collision=False, generate_lightmap_u_vs=False)
    task = put(ue.AssetImportTask(), filename=str(base/(key+'.fbx')), destination_path=folder, destination_name=key,
               automated=True, replace_existing=True, replace_existing_settings=True, save=True, options=options,
               factory=ue.FbxFactory())
    tools.import_asset_tasks([task])
    ue.log('GARDEN import '+str(task.imported_object_paths))
    mesh = assets.load_asset(folder+'/'+key)
    assert mesh, key
    if skeletal:
        for name in ('skeleton','physics_asset'):
            dependency = mesh.get_editor_property(name)
            ue.log('GARDEN dependency '+str(dependency))
            assert dependency and assets.save_loaded_asset(dependency,False)
        ue.log('GARDEN rig '+str([str(x.material_slot_name) for x in mesh.materials]))
        if skin.get_lod_count(mesh)<3:
            assert skin.regenerate_lod(mesh,3)
    else:
        ue.log('GARDEN static '+str(mesh.get_bounding_box())+' '+str([str(x.material_slot_name) for x in mesh.static_materials]))
        settings = [put(ue.StaticMeshReductionSettings(),percent_triangles=p,screen_size=s)
                    for p,s in zip(entry['LOD'],(1.,.22,.08))]
        config = put(ue.StaticMeshReductionOptions(),auto_compute_lod_screen_size=False,reduction_settings=settings)
        static.set_lods(mesh,config)
    slots = list(mesh.materials if skeletal else mesh.static_materials)
    for i,slot in enumerate(slots):
        inst = swatch(str(slot.material_slot_name))
        if skeletal:
            slots[i] = put(slot,material_interface=inst)
        else:
            mesh.set_material(i,inst)
    if skeletal:
        put(mesh,materials=slots)
        assert all(s.material_interface and s.material_interface.get_name().startswith('MI_Realm_') for s in mesh.materials)
    assert assets.save_loaded_asset(mesh,False)
    return mesh


assemblies = ('Scout', 'RailTank', 'SiegeGun', 'Station', 'Collector', 'Familiar', 'Golem', 'Pyromancer', 'Sanctum', 'Puppet', 'Disciple', 'Swordmaster', 'SwordCannon', 'MountainGate', 'PackTrain', 'ElfScout', 'ArmoredBear', 'TimberBeast', 'SoulCart', 'WraithScout', 'BlackKnight', 'CorrosionCart', 'NightCourt', 'Rifleman', 'Lancer', 'Tracker', 'Escort', 'Drone', 'Falcon', 'Bomber', 'Optical', 'Jammer', 'Taiyue', 'SkyCarrier', 'Refinery', 'Barracks', 'Fusion', 'Sentry', 'ResearchLab', 'Airbase', 'SkyShield', 'Outpost', 'Quantum', 'Relay', 'Apprentice', 'FrostMage', 'StarMage', 'LightningWalker', 'Healer')
assemblies += ('Griffin', 'Wyvern', 'SpaceMage', 'Elementalist')
assemblies += ('Sentinel', 'Titan')
assemblies += ('Purifier', 'Academy', 'Reservoir', 'Prism', 'ArchiveHall', 'GolemWorks')
assemblies += ('SkyAltar', 'StormSpire')
assemblies += ('SpatialBeacon', 'HighCollege', 'Observatory')
assemblies += ('OuterDisciple', 'GreatSword', 'ThunderDisciple')
assemblies += ('SwordRider', 'CloudGuard', 'Herbalist', 'SkyJunk', 'Shade', 'FormationMaster', 'SwordLord', 'SkyDragon')
assemblies += ('CrystalKiln', 'DiscipleYard', 'SpiritCircle', 'SwordWard', 'ScriptureHall', 'SpiritForge', 'SwordPeak', 'ThunderArray', 'BranchSanctum')
assemblies += ('TribulationAltar', 'HeavenShrine')
assemblies += ('LongbowElf', 'VineGuard', 'HawkArcher')
assemblies += ('OrcRider', 'EagleKnight', 'ThunderEagle')
assemblies += ('LeafHunter', 'ForestPriest', 'AncientMammoth', 'WorldTree')
assemblies += ('CrystalShed', 'LifeSpring', 'VineTower', 'ElderCouncil', 'BeastPen', 'EagleNest', 'WindTree', 'MigrationCamp', 'AncientGrove', 'WorldBloom')
assemblies += ('NightInfantry', 'Nightmare', 'NamePriest', 'NightWings', 'NightVeil', 'NightBone', 'NightFurnace', 'NightGraveyard', 'NameTower', 'BoneWatch', 'MemoryGallery', 'BlackIronFoundry', 'NightWingNest', 'SoulSpire', 'NetherStele', 'AncientTomb', 'SoulPalace')
assemblies += ('BayStation', 'BayCauseway', 'BaySalt', 'BayRidge', 'BayPlaza', 'BayForest', 'BayShutter', 'BayTrain')
assembly = next((name for name in assemblies
                if f'-Realm{name}Parts' in ue.SystemLibrary.get_command_line()
                or (name == 'Rifleman' and '-RealmRifleman' in ue.SystemLibrary.get_command_line())), None)
if assembly:
    base = base / assembly
    manifests = {
        'NightInfantry': ('NGT_U03', 'NGT_U04', 'NGT_U05'),
        'NightWings': ('NGT_U10', 'NGT_U11'),
        'NightVeil': ('NGT_U12', 'NGT_U13'),
        'NightBone': ('NGT_U14', 'NGT_U15'),
    }.get(assembly, (assembly,))
    for manifest in manifests:
        entry = json.loads((base/(manifest+'.json')).read_text(encoding='utf-8'))
        data['Palette'].update(entry.get('Palette', {}))
        hull = import_sample(entry)
        for name in entry['Socket']:
            socket = hull.find_socket(name)
            assert socket, name
            ue.log(f'GARDEN socket {name} {socket.get_editor_property("relative_location")}')
        for name in entry['Pivots']:
            import_sample(dict(MeshKey=entry['MeshKey'].removesuffix('Mesh') + name, Folder=entry['Folder']+'/'+assembly,
                               Bones=[], LOD=entry['LOD']))
    ue.log('GARDEN imported '+assembly.lower())
elif '-RealmBridgeParts' in ue.SystemLibrary.get_command_line():
    base = base / 'Span'
    for part in ('Deck', 'Arch', 'Lower', 'Signal'):
        import_sample(dict(MeshKey='BAY_Span_' + part, Folder='Environment/Bay/Span',
                           Bones=[], LOD=[1., .52, .23]))
    ue.log('GARDEN imported bridge parts')
elif '-RealmCouncilParts' in ue.SystemLibrary.get_command_line():
    base = base / 'Council'
    for part in ['Base', 'Beacon'] + [f'Crown{i}' for i in range(5)] + [f'Seat{i}' for i in range(7)]:
        import_sample(dict(MeshKey='EMR_B01_' + part, Folder='Civilizations/Emerald/Council',
                           Bones=[], LOD=[1., .52, .23]))
    ue.log('GARDEN imported council parts')
elif '-RealmWorkshopDeck' in ue.SystemLibrary.get_command_line() or '-RealmWorkshopParts' in ue.SystemLibrary.get_command_line():
    base = base / 'Workshop'
    if '-RealmWorkshopParts' in ue.SystemLibrary.get_command_line():
        entry = json.loads((base/'Workshop.json').read_text(encoding='utf-8'))
        hull = import_sample(entry)
        for name in entry['Socket']:
            assert hull.find_socket(name), name
    parts = ('Deck',) if '-RealmWorkshopDeck' in ue.SystemLibrary.get_command_line() else entry['MovingParts']
    for part in parts:
        mesh = import_sample(dict(MeshKey='EMR_B03_' + part, Folder='Civilizations/Emerald/Workshop',
                                  Bones=[], LOD=[1., .52, .23]))
        if part == 'Deck':
            for name in ('Exit', 'Lift_L', 'Lift_R'):
                socket = mesh.find_socket(name)
                assert socket, name
                ue.log(f'GARDEN socket {name} {socket.get_editor_property("relative_location")}')
    ue.log('GARDEN imported workshop parts')
elif '-RealmFactoryParts' in ue.SystemLibrary.get_command_line():
    base = base / 'Factory'
    for part in ('Shell', 'Crane', 'HatchL', 'HatchR', 'Relay', 'Light', 'Heavy', 'Gate', 'Drone'):
        import_sample(dict(MeshKey='FED_B07_' + part, Folder='Civilizations/Federation/Factory',
                           Bones=[], LOD=[1., .52, .23]))
    ue.log('GARDEN imported factory parts')
elif '-RealmHaulerParts' in ue.SystemLibrary.get_command_line():
    base = base / 'Hauler'
    for part in ('Chassis', 'Arm', 'Wheel', 'Hopper', 'Crystals'):
        import_sample(dict(MeshKey='FED_U01_' + part, Folder='Civilizations/Federation/Hauler',
                           Bones=[], LOD=[1., .52, .23]))
    ue.log('GARDEN imported hauler parts')
else:
    for entry in data['Meshes']:
        import_sample(entry)
    ue.log('GARDEN imported five samples')
