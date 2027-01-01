"""Check the M07 source register against data, exports and local UE content without writing files."""
from collections import Counter
import csv
import json
from pathlib import Path
import re

from PIL import Image

from draw_ability_icons import AUTOMATIC


ROOT = Path(__file__).resolve().parents[2]
SAMPLES = ROOT / 'ArtSource/Samples'
VERIFY = ROOT / 'Docs/Verification'
BAY = ROOT / 'Content/Environment/Bay'
ORIGINAL = 'Original Garden of Realms project '
LANDMARKS = {'BAY_BridgeSpan'} | {
    f'BAY_{area}_Mesh' for area in 'Station Causeway Salt Ridge Plaza Forest Shutter Train'.split()
}

# Samples.json predates per-assembly pivot lists. These four use separate FBX exports.
SAMPLE_PARTS = {
    'FED_U01_Mesh': ('Hauler', 'FED_U01', 'Chassis Arm Wheel Hopper Crystals'.split()),
    'FED_B07_Mesh': ('Factory', 'FED_B07', 'Shell Crane HatchL HatchR Relay Light Heavy Gate Drone'.split()),
    'EMR_B01_Mesh': ('Council', 'EMR_B01',
                     ['Base', 'Beacon'] + [f'Crown{i}' for i in range(5)] + [f'Seat{i}' for i in range(7)]),
    'BAY_BridgeSpan': ('Span', 'BAY_Span', ['Deck', 'Arch', 'Lower', 'Signal']),
}


def require(condition, message):
    if not condition:
        raise ValueError(message)


def unique(keys, label):
    counts = Counter(iter(keys))
    for key, count in counts.items():
        require(key and count == 1, f'{label}: {key!r} occurs {count} times')
    return set(counts)


def check_keys(label, actual, expected):
    keys = unique(actual, label)
    require(keys == expected, f'{label}: missing {sorted(expected - keys)}, extra {sorted(keys - expected)}')


def table(path, field):
    with (ROOT / path).open(encoding='utf-8-sig', newline='') as stream:
        rows = list(csv.DictReader(stream))
    unique((row[field] for row in rows), path)
    return {row[field]: row for row in rows}


def exports():
    result = {}
    for path in sorted(SAMPLES.rglob('*.json')):
        doc = json.loads(path.read_text(encoding='utf-8-sig'))
        for mesh in doc.get('Meshes', [doc]):
            key = mesh['MeshKey']
            require(key not in result, f'{path}: duplicate export {key}')
            result[key] = path, mesh
    return result


def headings():
    return Counter(title for name in ('M06.md', 'M07.md')
                   for title in re.findall(r'^#{2,3} (.+)$', (VERIFY / name).read_text(encoding='utf-8'), re.M))


def check_action(brief, action, titles):
    owner = brief['ObjectId']
    for field in ('RigFamilyZh', 'IdleZh', 'MoveOrBuildZh', 'ActionZh', 'HitAndExitZh', 'SocketKeys', 'FarCueZh'):
        require(brief[field].strip(), f'{owner}: empty {field}')
    require(action['NameZh'] == brief['NameZh'], f'{owner}: action name')
    for field in ('Runtime', 'Test'):
        path = Path(action[field])
        folder = 'Tests' if field == 'Test' else 'Art'
        require(path.suffix == '.cpp' and path.parent == Path('Source/GardenOfRealms/Private') / folder
                and (ROOT / path).is_file(),
                f'{owner}: {field} {path}')
    require(titles[action['Evidence']] == 1, f"{owner}: Evidence {action['Evidence']}")


def check_file(path):
    require(path.is_file() and path.stat().st_size > 0, f'Missing or empty: {path}')
    with path.open('rb') as stream:
        require(not stream.read(64).startswith(b'version https://git-lfs.github.com/'), f'LFS pointer: {path}')


def check_mesh(path, mesh, brief):
    key = mesh['MeshKey']
    for field, expected in [('Source', key + '.blend'), ('License', ORIGINAL + 'geometry'),
                            ('Scale', 100), ('Forward', '+X'), ('Up', '+Z'), ('LOD', [1, .52, .23])]:
        require(mesh.get(field) == expected, f'{key}: {field} must be {expected}')
    check_file(path.parent / mesh['Source'])
    check_file(path.parent / (key + '.fbx'))
    folder = ROOT / 'Content' / mesh['Folder']
    check_file(folder / (key + '.uasset'))
    if brief:
        for name in brief['SocketKeys'].split('+'):
            require(name in mesh['Socket'] and len(mesh['Socket'][name]) == 3, f'{key}: socket {name}')
    else:
        require(folder == BAY, f'{key}: Folder')
    if key == 'EMR_U09_Mesh':
        bones = unique(mesh['Bones'], key)
        require(len(bones) == 21 and mesh['Socket'].keys() <= bones, f'{key}: Bones')
        return {key}
    if key in SAMPLE_PARTS:
        assembly, prefix, parts = SAMPLE_PARTS[key]
    else:
        assembly, prefix = path.parent.name, key.removesuffix('_Mesh')
        parts = mesh['MovingParts'] if key == 'EMR_B03_Mesh' else mesh['Pivots']
        require(parts, f'{key}: no parts')
    directory = SAMPLES / assembly
    keys = unique((prefix + '_' + part for part in parts), key)
    # Multiple Night units share a directory. Restrict the inventory to this owner's prefix.
    check_keys(key, (p.stem for p in directory.glob(prefix + '_*.fbx') if p.stem != key), keys)
    for part in keys:
        check_file(directory / (part + '.fbx'))
        check_file(folder / assembly / (part + '.uasset'))
    return keys | {key}


def check_icon(row):
    key = row['Key']
    path = Path('ArtSource/Icons') / key[:3] / (key + '.png')
    require(row['Source'] == path.as_posix(), f'{key}: Source')
    require(row['License'] == ORIGINAL + 'artwork', f'{key}: License')
    require(row['Package'] == '/Game/UI/Icons/' + key, f'{key}: Package')
    check_file(ROOT / 'Content/UI/Icons' / (key + '.uasset'))
    with Image.open(ROOT / path) as icon:
        require(icon.format == 'PNG' and icon.mode == 'RGBA' and icon.size == (64, 64)
                and icon.info.get('srgb') == 0, f'{key}: expected 64x64 sRGB RGBA PNG')
        require(icon.getchannel('A').getextrema() == (0, 255), f'{key}: alpha')
        return icon.tobytes()


def check_surfaces():
    surface = BAY / 'Surface'
    check_file(surface / 'M_BaySurface.uasset')
    for name in ('Meadow', 'Ripple', 'Paving', 'Shingle'):
        key = 'T_Bay_' + name
        with Image.open(SAMPLES / 'BaySurface' / (key + '.png')) as mask:
            require(mask.format == 'PNG' and mask.mode == 'RGB' and mask.size == (1024, 1024), key)
            mask.verify()
        check_file(surface / (key + '.uasset'))
    for folder, names in [(surface, 'Grass Moss Pine Fern Jade Pond Aqua Road Tile Rock Clay Gold Iron'),
                          (BAY / 'Signals', 'Aqua Clay Gold Jade Tile Iron')]:
        for name in names.split():
            check_file(folder / f'MI_{name}.uasset')


def check():
    register = table('ArtSource/AssetRegister.csv', 'Key')
    briefs = table('Docs/Data/AnimationBriefs.csv', 'ObjectId')
    actions = table(VERIFY / 'M07-ActionIndex.csv', 'ObjectId')
    titles = headings()
    units = table('Docs/Data/Units.csv', 'UnitId')
    buildings = table('Docs/Data/Buildings.csv', 'BuildingId')
    tech = table('Docs/Data/Technologies.csv', 'TechnologyId')
    abilities = table('Docs/Data/Abilities.csv', 'AbilityId')
    require(AUTOMATIC <= abilities.keys(), 'Unrecognized automatic ability')
    active = {k: v for k, v in abilities.items() if k not in AUTOMATIC}
    objects = units | buildings
    base = objects | tech
    check_keys('briefs', briefs, set(objects))
    check_keys('actions', actions, set(objects))
    meshes = exports()
    body_keys = {owner + '_Mesh' for owner in objects}
    check_keys('exports', meshes, body_keys | LANDMARKS)
    check_keys('register', register, body_keys | {owner + '_Icon' for owner in base | active})

    files = []
    for key, (path, mesh) in meshes.items():
        brief = None
        if key in body_keys:
            owner = key.removesuffix('_Mesh')
            brief, row = briefs[owner], register[key]
            for field in ('CivilizationId', 'Role', 'MeshKey', 'AbilityId'):
                require(brief[field] == objects[owner][field], f'{key}: {field}')
            require(brief['MeshKey'] == key, f'{key}: MeshKey')
            if owner in ('FED_U04', 'FED_U05'):
                require(mesh.get('SharedBody') == 'FED_U03', f'{key}: SharedBody')
            require(brief['NameZh'] == row['NameZh'] == objects[owner]['NameZh'], f'{key}: NameZh')
            require(row['FarCueZh'] == brief['FarCueZh'], f'{key}: FarCueZh')
            require(row['OwnerId'] == owner and row['Status'] == 'Accepted', f'{key}: owner or status')
            require(row['Source'] == (path.parent / mesh['Source']).relative_to(ROOT).as_posix(), f'{key}: Source')
            require(row['License'] == mesh['License'], f'{key}: License')
            require(row['Package'] == f"/Game/{mesh['Folder']}/{key}", f'{key}: Package')
            check_action(brief, actions[owner], titles)
        files.extend(check_mesh(path, mesh, brief))
    check_keys('FBX exports', files, unique((p.stem for p in SAMPLES.rglob('*.fbx')), 'FBX files'))

    pixels = {}
    for owner, item in (base | active).items():
        key = owner + '_Icon'
        row = register[key]
        if owner in base:
            require(item['IconKey'] == key, f'{key}: IconKey')
        require(row['NameZh'] == item['NameZh'] and row['OwnerId'] == owner, f'{key}: owner or title')
        require(row['Status'] == 'Accepted', f'{key}: status')
        data = check_icon(row)
        other = pixels.setdefault(data, key)
        require(other == key, f'{key}: identical to {other}')
    check_surfaces()
    return len(objects), len(base), len(active), len(LANDMARKS), len(files)


if __name__ == '__main__':
    print('Models {}, base icons {}, active icons {}, BAY assemblies {}, FBX {}'.format(*check()))
