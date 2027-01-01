"""Render project-owned Blender geometry as transparent sRGB roster PNGs.

Run in order from the project root. Use a scratch folder outside the repository.
    blender -b --factory-startup --disable-autoexec -t 3 --python-exit-code 1 --python ArtSource/Tools/render_roster_icons.py -- render SCRATCH
    python ArtSource/Tools/render_roster_icons.py finish SCRATCH
    python ArtSource/Tools/render_roster_icons.py check SCRATCH
Each command also accepts an optional space-separated subset of IDs after SCRATCH.
The finish and check stages require Pillow. The check writes review boards only
in SCRATCH. The finished PNGs contain no HUD framing, labels, badges or text.
"""
import argparse
import csv
from math import cos, radians, sin
from pathlib import Path
import sys

ART = Path(__file__).resolve().parents[1]
DATA = ART.parent / 'Docs/Data'
CIVS = ('FED', 'ARC', 'TAI', 'EMR', 'NGT')
# Damage overlays, selection marks, loose cargo, ability and projectile layers.
OMIT = {
    'ARC_U01': 'Cargo', 'ARC_U02': 'Spark', 'ARC_U06': 'Crack CrackFar',
    'ARC_B01': 'Crack', 'ARC_B12': 'Mark',
    'TAI_U01': 'Cargo', 'TAI_U09': 'Pill', 'TAI_B01': 'Crack',
    'EMR_U01': 'Cargo CargoR', 'EMR_U06': 'Wave', 'EMR_U15': 'Seed',
    'EMR_B04': 'Ripple', 'EMR_B11': 'Motes',
    'NGT_U01': 'Cargo', 'NGT_U02': 'Bolt', 'NGT_U03': 'Bolt Link',
    'NGT_U04': 'Bolt', 'NGT_U05': 'Bolt', 'NGT_U06': 'Corner',
    'NGT_U14': 'Stake', 'NGT_B01': 'Crack', 'NGT_B03': 'Sigil',
    'NGT_B07': 'SpillL SpillR Stream', 'NGT_B09': 'Flare Ray',
    'NGT_B10': 'BorderL BorderR', 'NGT_B12': 'Seal1 Seal2 Seal3 Seal4 Seal5',
}
# Elevation, azimuth in degrees. The +X axis is the unit's forward direction.
# Most entrances face -Y. All five cores and the module factory face +X.
VIEWS = {
    'FED_U01': (32, -49), 'FED_U02': (33, -46), 'FED_U06': (36, -53),
    'FED_U07': (31, -48), 'FED_U08': (34, -54), 'FED_U09': (44, -31),
    'FED_U10': (48, -38), 'FED_U11': (47, -34), 'FED_U13': (32, -47),
    'FED_U15': (40, -49), 'FED_B07': (34, -27), 'FED_B08': (43, -32),
    'ARC_U01': (28, -45), 'EMR_U01': (27, -53), 'EMR_U09': (27, -50),
    'TAI_U15': (52, -35), 'EMR_U10': (53, -47), 'NGT_U01': (31, -49), 'NGT_U15': (44, -40),
    'NGT_B06': (26, -154), 'NGT_B08': (33, -27), 'NGT_B10': (24, -28),
    'NGT_B12': (37, -75), 'NGT_B07': (30, -75), 'NGT_U11': (50, -47),
    'TAI_B12': (28, -22), 'TAI_U14': (27, -58), 'TAI_U07': (32, -41),
    'TAI_U10': (32, -47), 'TAI_U11': (30, -55), 'ARC_U11': (53, -44),
    'EMR_B03': (27, -50), 'EMR_B09': (32, -19), 'EMR_U05': (25, -57),
    'FED_U03': (23, 42), 'FED_U08': (38, -49), 'FED_B06': (38, -42),
}


def view(key):
    if key in VIEWS:
        return VIEWS[key]
    role = key[4:]
    if role in ('U10', 'U11'):
        return 43, -35
    if role.startswith('U'):
        return 22, -36
    if role == 'B01':
        return 29, -27
    if role in ('B05', 'B09'):
        return 29, -42
    return 32, -65


def roster():
    result = {}
    for table, field, count in (('Units', 'UnitId', 75), ('Buildings', 'BuildingId', 60)):
        with (DATA / (table+'.csv')).open(encoding='utf-8-sig') as f:
            rows = list(csv.DictReader(f))
        if len(rows) != count:
            raise ValueError(f'Unexpected number of {table}')
        for row in rows:
            key = row[field]
            if (key in result or row['IconKey'] != key+'_Icon' or row['MeshKey'] != key+'_Mesh'
                    or row['CivilizationId'] != key[:3] or key[:3] not in CIVS):
                raise ValueError(f'Unexpected icon or mesh identity {key}')
            result[key] = ART / 'Icons' / key[:3] / (row['IconKey']+'.png')
    return result


def render(key, source, dest):
    import bpy
    from mathutils import Vector

    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.render.engine = 'CYCLES'
    scene.cycles.device = 'CPU'
    scene.cycles.samples = 9
    scene.cycles.use_denoising = False
    scene.cycles.max_bounces = 2
    scene.cycles.seed = 133
    scene.render.resolution_x = scene.render.resolution_y = 256
    scene.render.resolution_percentage = 100
    scene.render.film_transparent = True
    scene.render.image_settings.file_format = 'PNG'
    scene.render.image_settings.color_mode = 'RGBA'
    scene.render.image_settings.color_depth = '8'
    scene.render.image_settings.compression = 12
    scene.view_settings.view_transform = 'AgX'
    scene.view_settings.look = 'AgX - Medium High Contrast'
    scene.view_settings.exposure = .43 if key.startswith('NGT') else -.08
    scene.world = bpy.data.worlds.new('Studio')
    sky = scene.world.node_tree.nodes.get('Background')
    sky.inputs[0].default_value = (.55, .61, .71, 1)
    sky.inputs[1].default_value = .66
    hidden = set(OMIT.get(key, '').split())
    with bpy.data.libraries.load(str(source), link=False) as (src, dst):
        if hidden.difference(src.objects):
            raise ValueError(f'{key} stale layer names {hidden.difference(src.objects)}')
        dst.objects = [part for part in src.objects
                       if part not in hidden and not part.startswith(('UCX_', 'SOCKET_'))]
    for obj in dst.objects:
        scene.collection.objects.link(obj)
    bpy.context.view_layer.update()
    el, az = map(radians, view(key))
    forward = Vector((cos(az)*cos(el), sin(az)*cos(el), sin(el)))
    rotation = (-forward).to_track_quat('-Z', 'Y')
    inv = rotation.inverted().to_matrix()
    projected = []
    for obj in dst.objects:
        if obj.type == 'MESH':
            transform = inv @ obj.matrix_world.to_3x3()
            offset = inv @ obj.matrix_world.translation
            projected.extend(transform @ v.co + offset for v in obj.data.vertices)
    low = Vector(tuple(min(p[i] for p in projected) for i in range(3)))
    high = Vector(tuple(max(p[i] for p in projected) for i in range(3)))
    span = max(high.x-low.x, high.y-low.y)
    camera = bpy.data.objects.new('Photo', bpy.data.cameras.new('Lens'))
    scene.collection.objects.link(camera)
    scene.camera = camera
    camera.data.type = 'ORTHO'
    camera.data.ortho_scale = span * 1.081
    camera.data.clip_end = 20000
    camera.rotation_euler = rotation.to_euler()
    camera.location = rotation @ ((low+high)*.5) + forward*6000
    # Key, fill and cold rim are defined in camera space for consistent silhouettes.
    for name, position, strength, color in (
            ('Key', (-.61, .88, .81), 4.05, (1, .916, .82)),
            ('Fill', (.84, .13, .77), 1.75, (.71, .87, 1)),
            ('Rim', (.38, .53, -.77), 5.28, (.75, .901, 1))):
        light = bpy.data.lights.new(name, 'SUN')
        light.energy = strength
        light.angle = .245
        light.color = color
        obj = bpy.data.objects.new(name, light)
        scene.collection.objects.link(obj)
        obj.rotation_euler = (rotation @ -Vector(position)).to_track_quat('-Z', 'Y').to_euler()
    scene.render.filepath = str(dest)
    bpy.ops.render.render(write_still=True)


def finish(key, src, dest):
    from PIL import Image, ImageEnhance, ImageFilter, PngImagePlugin

    with Image.open(src) as image:
        if image.mode != 'RGBA' or image.size != (256, 256):
            raise ValueError(f'{key} unexpected render format')
        bbox = image.getchannel('A').getbbox()
        if not bbox or min(bbox[:2]) < 2 or max(bbox[2:]) > 254:
            raise ValueError(f'{key} render clipped {bbox}')
        tile = image.crop(bbox)
    ratio = 58/max(tile.size)
    # Pillow resamples RGBA through associated alpha to avoid dark fringes.
    tile = tile.resize(tuple(round(n*ratio) for n in tile.size), Image.Resampling.LANCZOS)
    alpha = tile.getchannel('A').point(lambda a: 0 if a < 6 else a)
    rgb = ImageEnhance.Color(tile.convert('RGB')).enhance(1.19)
    rgb = rgb.filter(ImageFilter.UnsharpMask(radius=.91, percent=58, threshold=4))
    rgb.putalpha(alpha)
    icon = Image.new('RGBA', (64, 64))
    icon.alpha_composite(rgb, ((64-tile.width)//2, (64-tile.height)//2))
    meta = PngImagePlugin.PngInfo()
    meta.add(b'sRGB', bytes([0]))
    dest.parent.mkdir(exist_ok=True, parents=True)
    icon.save(dest, pnginfo=meta, optimize=True)


def check(entries, scratch):
    from PIL import Image, ImageDraw, ImageOps

    columns = 9 if len(entries) == 135 else 5
    rows = (len(entries)+columns-1)//columns
    board = Image.new('RGB', (columns*142, rows*96), '#19222E')
    draw = ImageDraw.Draw(board)
    seen = {}
    bounds = []
    for i, (key, path) in enumerate(entries.items()):
        with Image.open(path) as icon:
            if icon.mode != 'RGBA' or icon.size != (64, 64) or icon.info.get('srgb') != 0:
                raise ValueError(f'{key} format')
            pixels = icon.tobytes()
            if pixels in seen:
                raise ValueError(f'{key} duplicates {seen[pixels]}')
            seen[pixels] = key
            alpha = icon.getchannel('A')
            left, top, x2, y2 = alpha.getbbox()
            margin = min(left, top, 64-x2, 64-y2)
            area = sum(i*n for i, n in enumerate(alpha.histogram()))/255
            if margin < 3 or max(x2-left, y2-top) < 54 or area < 155:
                raise ValueError(f'{key} inadequate framing {margin=} {area=}')
            bounds.append((key, left, top, 64-x2, 64-y2, round(area, 1)))
            x, y = 4+i%columns*142, 4+i//columns*96
            small = icon.resize((32, 32), Image.Resampling.LANCZOS)
            board.paste(icon, (x, y), icon)
            board.paste(small, (x+73, y+3), small)
            board.paste(ImageOps.grayscale(small), (x+73, y+36), small)
            draw.text((x+8, y+68), key, fill='#B4C5D6')
    board.save(scratch/'RosterIconReview.png')
    with (scratch/'RosterIconBounds.csv').open('w', encoding='utf-8', newline='') as f:
        writer = csv.writer(f)
        writer.writerow(('Id', 'Left', 'Top', 'Right', 'Bottom', 'AreaPx'))
        writer.writerows(bounds)
    print(f'Unique RGBA sRGB icons: {len(entries)}, min margin: {min(min(r[1:5]) for r in bounds)}, '
          f'min area: {min(r[-1] for r in bounds)}')


def main(args):
    parser = argparse.ArgumentParser()
    parser.add_argument('step', choices=('render', 'finish', 'check'))
    parser.add_argument('scratch', type=Path)
    parser.add_argument('ids', nargs='*')
    options = parser.parse_args(args)
    scratch = options.scratch.resolve()
    scratch.mkdir(parents=True, exist_ok=True)
    icons = roster()
    names = options.ids or [key for civ in CIVS for key in icons if key.startswith(civ+'_')]
    if len(names) != len(set(names)) or set(names).difference(icons):
        raise ValueError('Repeated or unknown identity')
    if options.step == 'check':
        check({key: icons[key] for key in names}, scratch)
        return
    sources = {}
    for path in (ART / 'Samples').rglob('*_Mesh.blend'):
        key = path.stem.removesuffix('_Mesh')
        if key in sources:
            raise ValueError(f'Ambiguous source {key}')
        sources[key] = path
    for key in names:
        image = scratch/(key+'.png')
        if options.step == 'render':
            render(key, sources[key], image)
        else:
            finish(key, image, icons[key])
    print(options.step, len(names))


if __name__ == '__main__':
    main(sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else sys.argv[1:])
