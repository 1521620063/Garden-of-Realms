"""Generate OPEN data assets and a neutral land level in the isolated UE project."""
import math
import os
import unreal as ue

project = os.path.normcase(os.path.realpath(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir())))
assert project == os.path.normcase(os.path.realpath('D:/dev/GOR-Verify')), project
lib = ue.EditorAssetLibrary
levels = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
actors = ue.get_editor_subsystem(ue.EditorActorSubsystem)
assert not levels.is_in_play_in_editor()
assert not ue.EditorLoadingAndSavingUtils.get_dirty_map_packages()
v = ue.Vector


def radial(a, r):
    return v(round(math.cos(a) * r, 3), round(math.sin(a) * r, 3), 0)


def make_layout(n):
    key = 'OPEN_' + str(n)
    target = '/Game/Data/Maps/DA_' + key
    layout = ue.load_asset(target) if lib.does_asset_exist(target) else lib.duplicate_asset('/Game/Data/Maps/DA_BAY_2', target)
    assert layout
    step = math.tau / n
    phase = math.radians(-67.5 if n % 2 == 0 else 90)
    angles = [phase + i * step for i in range(n)]
    starts = [radial(a, 48000) for a in angles]
    # Refineries and the two unloading bays share the signed world Y axis.
    near = [p + v(0, 3600 if p.y > 0 else -3600, 0) for p in starts]
    flank = [p + radial(a + math.radians(118), 15000) for p, a in zip(starts, angles)]
    rich = [radial(a + step / 2, 16500) for a in angles]
    for key_name, value in [('LayoutId', key), ('HalfExtent', 60000.0), ('Starts', starts),
                            ('NearMines', near), ('Expansions', flank), ('RichMines', rich)]:
        layout.set_editor_property(key_name, value)
    assert lib.save_loaded_asset(layout, False)
    ue.log('GARDEN created ' + key + ' fields=' + str(len(near + flank + rich)))
    groups = {name: [[p.x, p.y, p.z] for p in layout.get_editor_property(name)]
              for name in ['Starts','NearMines','RichMines','Expansions']}
    groups['Rocks'] = []
    for p, rich_point in zip(starts, rich):
        x, y = p.x / 48000, p.y / 48000
        groups['Rocks'].extend([[x * 29300 - y * 6400, y * 29300 + x * 6400],
                                [x * 25800 + y * 6900, y * 25800 - x * 6900],
                                [rich_point.x * 46500 / 16500, rich_point.y * 46500 / 16500]])
    return groups


import json
with open(os.path.join(os.environ['TEMP'], 'OPEN-coords.json'), 'w', encoding='utf8') as coordinates:
    json.dump({n: make_layout(n) for n in (2, 3, 4, 5, 8)}, coordinates)

def ground_material():
    tools = ue.AssetToolsHelpers.get_asset_tools()
    directory = '/Game/Environment/Open'
    texture_file = os.path.join(os.environ['TEMP'], 'T_OpenGround.png')
    assert os.path.isfile(texture_file), 'Generate T_OpenGround.png with open_ground.py first'
    task = ue.AssetImportTask()
    for key, value in [('automated', True), ('save', True), ('replace_existing', True),
                       ('destination_path', directory), ('filename', texture_file)]:
        task.set_editor_property(key, value)
    tools.import_asset_tasks([task])
    texture = ue.load_asset(directory + '/T_OpenGround')
    assert texture
    name = 'M_OpenGround'
    path = directory + '/' + name
    mat = ue.load_asset(path) if lib.does_asset_exist(path) else tools.create_asset(name, directory, ue.Material, ue.MaterialFactoryNew())
    assert mat
    edit = ue.MaterialEditingLibrary
    edit.delete_all_material_expressions(mat)
    sample = edit.create_material_expression(mat, ue.MaterialExpressionTextureSample, -850, -60)
    sample.set_editor_property('texture', texture)
    # Mix the field-scale pattern with the original small-scale meadow surface for close camera views.
    fine = edit.create_material_expression(mat, ue.MaterialExpressionTextureSample, -850, 320)
    fine.set_editor_property('texture', ue.load_asset('/Game/Environment/Bay/Surface/T_Bay_Meadow'))
    uv = edit.create_material_expression(mat, ue.MaterialExpressionTextureCoordinate, -1120, 350)
    uv.set_editor_property('u_tiling', 95.)
    uv.set_editor_property('v_tiling', 95.)
    assert edit.connect_material_expressions(uv, '', fine, 'UVs')
    mix = edit.create_material_expression(mat, ue.MaterialExpressionLinearInterpolate, -330, 0)
    mix.set_editor_property('const_alpha', .145)
    assert edit.connect_material_expressions(sample, 'RGB', mix, 'A')
    assert edit.connect_material_expressions(fine, 'RGB', mix, 'B')
    assert edit.connect_material_property(mix, '', ue.MaterialProperty.MP_BASE_COLOR)
    rough = edit.create_material_expression(mat, ue.MaterialExpressionConstant, -330, 300)
    rough.set_editor_property('r', .91)
    assert edit.connect_material_property(rough, '', ue.MaterialProperty.MP_ROUGHNESS)
    errors = edit.recompile_material(mat)
    assert not errors, errors
    assert lib.save_loaded_asset(mat, False)
    return mat


ground = ground_material()

level_path = '/Game/Maps/L_OPEN'
if not lib.does_asset_exist(level_path):
    assert levels.new_level(level_path)
else:
    assert levels.load_level(level_path)
    for actor in actors.get_all_level_actors():
        if actor.get_actor_label().startswith('OpenField_'):
            assert actors.destroy_actor(actor)


def spawn(cls, label, pos, rotation=ue.Rotator()):
    a = actors.spawn_actor_from_class(cls, pos, rotation)
    assert a
    a.set_actor_label('OpenField_' + label)
    return a


floor = spawn(ue.StaticMeshActor, 'Terrain', v(0, 0, -50))
mesh = floor.static_mesh_component
mesh.set_static_mesh(ue.load_asset('/Engine/BasicShapes/Cube'))
floor.set_actor_scale3d(v(1200, 1200, 1))
mesh.set_material(0, ground)
sun = spawn(ue.DirectionalLight, 'Sun', v(0, 0, 24000), ue.Rotator(0, -51, -37))
sun.light_component.set_mobility(ue.ComponentMobility.MOVABLE)
sun.light_component.set_intensity(5.5)
sun.light_component.set_light_color(ue.LinearColor(1, .928, .82, 1))
sky = spawn(ue.SkyLight, 'Sky', v(0, 0, 29000))
sky.light_component.set_mobility(ue.ComponentMobility.MOVABLE)
sky.light_component.set_intensity(1.15)
spawn(ue.SkyAtmosphere, 'Air', v(0, 0, 0))
spawn(ue.PlayerStart, 'Start', v(0, 0, 130))
assert levels.save_current_level()
ue.log('GARDEN OPEN level saved')
