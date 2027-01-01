"""UE Python. Rebuild original BAY surfaces, marker paints and the saved map bindings."""
from pathlib import Path
import unreal as ue

root = '/Game/Environment/Bay'
surface = root + '/Surface'
signals = root + '/Signals'
source = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir())) / 'ArtSource' / 'Samples' / 'BaySurface'
lib = ue.MaterialEditingLibrary
tools = ue.AssetToolsHelpers.get_asset_tools()
assets = ue.get_editor_subsystem(ue.EditorAssetSubsystem)
level = ue.get_editor_subsystem(ue.LevelEditorSubsystem)

# Pattern, repeat in cm, roughness, linear colors at the dark and light ends.
finishes = {
    'Grass': ('Meadow', 3600, .89, (.115, .242, .073), (.445, .536, .228)),
    'Moss': ('Meadow', 2100, .91, (.096, .191, .046), (.329, .434, .156)),
    'Pine': ('Meadow', 1250, .82, (.010, .094, .052), (.030, .170, .128)),
    'Fern': ('Meadow', 1300, .82, (.080, .160, .055), (.171, .285, .127)),
    'Jade': ('Meadow', 1400, .72, (.030, .196, .141), (.052, .286, .195)),
    'Pond': ('Ripple', 3200, .49, (.006, .047, .083), (.034, .228, .271)),
    'Aqua': ('Ripple', 1750, .52, (.084, .536, .646), (.156, .764, .815)),
    'Road': ('Paving', 1500, .85, (.353, .269, .162), (.658, .569, .405)),
    'Tile': ('Paving', 1260, .78, (.536, .517, .399), (.867, .823, .672)),
    'Rock': ('Shingle', 1570, .86, (.092, .136, .148), (.324, .353, .320)),
    'Clay': ('Shingle', 1180, .79, (.516, .080, .039), (.672, .147, .065)),
    'Gold': ('Shingle', 800, .57, (.722, .345, .042), (.914, .506, .090)),
    'Iron': ('Shingle', 960, .63, (.022, .043, .045), (.052, .082, .096)),
}

# Preserve seat order and signal colors exactly. No world-space patterns on mobile units.
markers = {
    'Aqua': (.106156, .737205, .851252), 'Clay': (.625345, .098689, .035614),
    'Gold': (.851252, .436813, .056374), 'Jade': (.037029, .238828, .166872),
    'Tile': (.796917, .701169, .476177), 'Iron': (.034230, .063815, .069727),
}


def put(obj, **fields):
    for key, value in fields.items():
        obj.set_editor_property(key, value)
    return obj


def get_or_create(folder, name, kind, factory):
    path = folder + '/' + name
    obj = assets.load_asset(path) if assets.does_asset_exist(path) else tools.create_asset(name, folder, kind, factory())
    assert isinstance(obj, kind), path
    return obj


def import_pattern(name):
    key = 'T_Bay_' + name
    task = put(ue.AssetImportTask(), filename=str(source / (key + '.png')), automated=True,
               replace_existing=True, replace_existing_settings=True, destination_path=surface, destination_name=key)
    tools.import_asset_tasks([task])
    path = surface + '/' + key
    assert list(task.imported_object_paths) == [path + '.' + key], key
    texture = assets.load_asset(path)
    put(texture, compression_settings=ue.TextureCompressionSettings.TC_MASKS, srgb=False)
    assert assets.save_loaded_asset(texture, False)
    return texture


def build_material(default):
    mat = get_or_create(surface, 'M_BaySurface', ue.Material, ue.MaterialFactoryNew)
    lib.delete_all_material_expressions(mat)
    put(mat, used_with_instanced_static_meshes=True)

    def node(kind, x, y, **props):
        return put(lib.create_material_expression(mat, kind, x, y), **props)

    def wire(src, dest, pin=''):
        assert lib.connect_material_expressions(src, '', dest, pin), (src, dest, pin)

    # A slight shear in Z keeps vertical quay faces from stretching into stripes.
    world = node(ue.MaterialExpressionWorldPosition, -2240, 0)
    xy = node(ue.MaterialExpressionComponentMask, -1990, -140, r=True, g=True, b=False, a=False)
    z = node(ue.MaterialExpressionComponentMask, -1990, 70, r=False, g=False, b=True, a=False)
    wire(world, xy)
    wire(world, z)
    shear = node(ue.MaterialExpressionMultiply, -1750, 80)
    wire(z, shear, 'A')
    wire(node(ue.MaterialExpressionConstant2Vector, -1990, 260, r=.53, g=.38), shear, 'B')
    position = node(ue.MaterialExpressionAdd, -1550, -120)
    wire(xy, position, 'A')
    wire(shear, position, 'B')
    uv = node(ue.MaterialExpressionMultiply, -1320, -90)
    wire(position, uv, 'A')
    wire(node(ue.MaterialExpressionScalarParameter, -1550, 180,
              parameter_name='TilesPerCm', default_value=1/3600), uv, 'B')
    large = node(ue.MaterialExpressionMultiply, -1110, 310, const_b=.173)
    wire(uv, large, 'A')
    mix = node(ue.MaterialExpressionLinearInterpolate, -615, 70, const_alpha=.29)
    for coord, pin, y in [(uv, 'A', -135), (large, 'B', 205)]:
        sample = node(ue.MaterialExpressionTextureSampleParameter2D, -935, y, parameter_name='Pattern',
                      texture=default, sampler_type=ue.MaterialSamplerType.SAMPLERTYPE_MASKS)
        wire(coord, sample)
        assert lib.connect_material_expressions(sample, 'R' if pin == 'A' else 'G', mix, pin)
    color = node(ue.MaterialExpressionLinearInterpolate, -260, -130)
    for key, pin, y in [('Shade', 'A', -440), ('Tint', 'B', -260)]:
        wire(node(ue.MaterialExpressionVectorParameter, -550, y, parameter_name=key), color, pin)
    wire(mix, color, 'Alpha')
    roughness = node(ue.MaterialExpressionScalarParameter, -275, 250, parameter_name='Finish', default_value=.8)
    assert lib.connect_material_property(color, '', ue.MaterialProperty.MP_BASE_COLOR)
    assert lib.connect_material_property(roughness, '', ue.MaterialProperty.MP_ROUGHNESS)
    lib.recompile_material(mat)
    assert assets.save_loaded_asset(mat, False)
    return mat


def instance(folder, name, parent, tint, finish, pattern=None, size=None, shade=None):
    item = get_or_create(folder, 'MI_' + name, ue.MaterialInstanceConstant, ue.MaterialInstanceConstantFactoryNew)
    lib.set_material_instance_parent(item, parent)
    lib.set_material_instance_vector_parameter_value(item, 'Tint', ue.LinearColor(*tint, 1.))
    lib.set_material_instance_scalar_parameter_value(item, 'Finish', finish)
    if pattern:
        lib.set_material_instance_texture_parameter_value(item, 'Pattern', pattern)
        lib.set_material_instance_scalar_parameter_value(item, 'TilesPerCm', 1 / size)
        lib.set_material_instance_vector_parameter_value(item, 'Shade', ue.LinearColor(*shade, 1.))
    lib.update_material_instance(item)
    assert assets.save_loaded_asset(item, False)
    return item


def rebuild():
    assert level.load_level('/Game/Maps/L_BAY')
    world = ue.get_editor_subsystem(ue.UnrealEditorSubsystem).get_editor_world()
    meshes = []
    for actor in ue.GameplayStatics.get_all_actors_of_class(world, ue.StaticMeshActor):
        mesh = actor.static_mesh_component
        if not mesh.static_mesh:
            continue
        old = mesh.get_material(0)
        name = old.get_name()
        assert name.startswith('MI_') and name[3:] in finishes, name
        assert old.get_path_name() in [f'{folder}/{name}.{name}' for folder in ('/Game/Practice', surface)]
        meshes.append((mesh, name[3:]))
    assert len(meshes) == 1318 and {key for _, key in meshes} == set(finishes)

    textures = {k: import_pattern(k) for k in sorted({row[0] for row in finishes.values()})}
    base = build_material(textures['Meadow'])
    paint = assets.load_asset('/Game/Environment/RealmPalette/M_RealmSample')
    assert paint
    for key, color in markers.items():
        instance(signals, key, paint, color, .65)
    instances = {key: instance(surface, key, base, tint, finish, textures[pattern], size, shade)
                 for key, (pattern, size, finish, shade, tint) in finishes.items()}
    changed = 0
    for mesh, key in meshes:
        if mesh.get_material(0) != instances[key]:
            mesh.modify()
            mesh.set_material(0, instances[key])
            changed += 1
    if changed:
        assert level.save_current_level()
    ue.log(f'BAY rebound {changed} of {len(meshes)} meshes, {len(instances)} finishes, {len(markers)} paints')
    ue.log('BAY done')


rebuild()
