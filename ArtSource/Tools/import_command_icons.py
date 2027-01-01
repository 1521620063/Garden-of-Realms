"""Import the catalog's battle icons from the project's original, transparent RGBA masters."""
import csv
from pathlib import Path
import unreal as ue


root = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir())) / 'ArtSource'
assets = ue.get_editor_subsystem(ue.EditorAssetSubsystem)
tools = ue.AssetToolsHelpers.get_asset_tools()
folder = '/Game/UI/Icons'


def read_icons():
    with (root / 'AssetRegister.csv').open(encoding='utf-8-sig', newline='') as source:
        keys = [row['Key'] for row in csv.DictReader(source) if row['Batch'] in ('Icons', 'Abilities')]
    assert len(set(keys)) == len(keys) == 266
    for key in keys:
        file = root / 'Icons' / key[:3] / (key + '.png')
        header = file.read_bytes()[:26]
        assert header[:8] == bytes.fromhex('89504e470d0a1a0a'), key
        assert header[16:26] == bytes.fromhex('00000040000000400806'), key
        yield key, file


def import_icons():
    inputs = list(read_icons())
    tasks = []
    for key, file in inputs:
        task = ue.AssetImportTask()
        task.filename = str(file)
        task.destination_path = folder
        task.destination_name = key
        task.automated = True
        task.replace_existing = True
        task.replace_existing_settings = True
        task.save = False
        tasks.append(task)
    tools.import_asset_tasks(tasks)
    for (key, _), task in zip(inputs, tasks):
        path = f'{folder}/{key}'
        assert list(task.imported_object_paths) == [path + '.' + key], key
        texture = assets.load_asset(path)
        assert isinstance(texture, ue.Texture2D), key
        for prop, value in (
                ('compression_settings', ue.TextureCompressionSettings.TC_EDITOR_ICON),
                ('lod_group', ue.TextureGroup.TEXTUREGROUP_UI),
                ('mip_gen_settings', ue.TextureMipGenSettings.TMGS_NO_MIPMAPS),
                ('never_stream', True), ('srgb', True), ('filter', ue.TextureFilter.TF_BILINEAR)):
            texture.set_editor_property(prop, value)
        assert assets.save_loaded_asset(texture, False), key
    ue.log(f'GARDEN imported {len(inputs)} battle icons')


import_icons()
