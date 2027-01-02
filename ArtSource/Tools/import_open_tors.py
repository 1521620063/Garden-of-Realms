"""Import OPEN terrain meshes in GOR-Verify. Override the source folder with GOR_OPEN_MESH_DIR."""
import os
from pathlib import Path
import unreal as ue

assert os.path.normcase(os.path.realpath(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))) == os.path.normcase(os.path.realpath('D:/dev/GOR-Verify'))
assert not ue.get_editor_subsystem(ue.LevelEditorSubsystem).is_in_play_in_editor()
lib = ue.EditorAssetLibrary
assets = ue.AssetToolsHelpers.get_asset_tools()
directory = '/Game/Environment/Open'
folder = Path(os.environ.get('GOR_OPEN_MESH_DIR', Path(__file__).resolve().parents[1] / 'Environment/Open'))
edit = ue.MaterialEditingLibrary
material = 'M_OpenTor'
path = directory + '/' + material
mat = ue.load_asset(path) if lib.does_asset_exist(path) else assets.create_asset(material, directory, ue.Material, ue.MaterialFactoryNew())
assert mat
edit.delete_all_material_expressions(mat)
colour = edit.create_material_expression(mat, ue.MaterialExpressionVertexColor, -500, -100)
assert edit.connect_material_property(colour, '', ue.MaterialProperty.MP_BASE_COLOR)
rough = edit.create_material_expression(mat, ue.MaterialExpressionConstant, -500, 180)
rough.set_editor_property('r', .92)
assert edit.connect_material_property(rough, '', ue.MaterialProperty.MP_ROUGHNESS)
mat.set_editor_property("two_sided", True)
mat.set_editor_property("used_with_instanced_static_meshes", True)
errors = edit.recompile_material(mat)
assert not errors, errors
assert lib.save_loaded_asset(mat, False)

for key in ('Spine', 'Saddle', 'Crescent'):
    name = 'SM_OpenTor_' + key
    file = folder / (name + '.fbx')
    assert file.is_file(), file
    task = ue.AssetImportTask()
    options = ue.FbxImportUI()
    for k, value in [('import_mesh', True), ('import_as_skeletal', False), ('import_textures', False),
                     ('import_materials', False), ('import_animations', False), ('automated_import_should_detect_type', False),
                     ('mesh_type_to_import', ue.FBXImportType.FBXIT_STATIC_MESH)]:
        options.set_editor_property(k, value)
    data = options.get_editor_property('static_mesh_import_data')
    data.set_editor_property('convert_scene', True)
    data.set_editor_property('convert_scene_unit', True)
    data.set_editor_property('combine_meshes', True)
    data.set_editor_property('auto_generate_collision', False)
    data.set_editor_property('generate_lightmap_u_vs', False)
    data.set_editor_property('vertex_color_import_option', ue.VertexColorImportOption.REPLACE)
    for k, value in [('automated', True), ('save', True), ('replace_existing', True), ('replace_existing_settings', True),
                     ('destination_path', directory), ('destination_name', name), ('filename', str(file)), ('options', options)]:
        task.set_editor_property(k, value)
    assets.import_asset_tasks([task])
    ue.log('OPEN_TOR ' + str(task.get_editor_property('imported_object_paths')))
    mesh = ue.load_asset(directory + '/' + name)
    assert isinstance(mesh, ue.StaticMesh)
    mesh.set_material(0, mat)
    size = mesh.get_bounds().box_extent
    assert 1950 < size.x < 2201 and 1950 < size.y < 2201 and 300 < size.z < 900, size
    assert lib.save_loaded_asset(mesh, False)
    ue.log(f'OPEN_TOR {name} bounds={size}')
ue.log("OPEN_TOR saved all three meshes")
