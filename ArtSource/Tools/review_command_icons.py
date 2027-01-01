"""Check original command artwork and compose comparison sheets at native UI sizes."""
import argparse
import csv
from hashlib import sha256
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont, ImageOps

ROOT = Path(__file__).resolve().parents[2]
FACTIONS = {'FED': '曙光联邦', 'ARC': '奥术议会', 'TAI': '太虚仙盟', 'EMR': '翡翠王庭', 'NGT': '永夜帝国'}
GROUPS = {'U': '单位', 'B': '建筑', 'T': '科技', 'A': '主动能力'}


def review():
    with (ROOT / 'ArtSource/AssetRegister.csv').open(encoding='utf-8-sig', newline='') as f:
        rows = [row for row in csv.DictReader(f) if row['Batch'] in ('Icons', 'Abilities')]
    assert len(rows) == 266
    images = {}
    pixels = {}
    for row in rows:
        item = row['OwnerId']
        assert item not in images and row['Key'] == item + '_Icon'
        source = ROOT / 'ArtSource/Icons' / item[:3] / (row['Key'] + '.png')
        with Image.open(source) as raw:
            assert raw.size == (64, 64) and raw.mode == 'RGBA', source
            image = raw.copy()
        alpha = image.getchannel('A')
        bounds = alpha.point(lambda x: 255 if x > 20 else 0).getbbox()
        assert bounds and min(bounds[:2]) >= 2 and max(bounds[2:]) <= 62, (item, bounds)
        small = image.resize((32, 32), Image.Resampling.LANCZOS)
        assert sum(small.getchannel('A').histogram()[128:]) >= 75, item
        mat = Image.new('RGB', (32, 32), '#152639')
        mat.paste(small, mask=small.getchannel('A'))
        fingerprint = sha256(mat.tobytes()).digest()
        assert fingerprint not in pixels, (pixels.get(fingerprint), item)
        pixels[fingerprint] = item
        images[item] = (image, small, row['NameZh'])
    return images


def sheet(images, code, fontdir):
    def font(size, bold=False):
        return ImageFont.truetype(str(fontdir / ('msyhbd.ttc' if bold else 'msyh.ttc')), size)

    plate = Image.new('RGB', (1568, 1540), '#0b1725')
    draw = ImageDraw.Draw(plate)
    draw.text((32, 25), FACTIONS[code], font=font(31, True), fill='#f4e6c8')
    draw.text((1536, 33), '白鹭湾前哨    /    64 px     ·     32 px     ·     32 px 灰度', anchor='rt',
              font=font(19), fill='#a5cdd7')
    top = 88
    for group, label in GROUPS.items():
        objects = sorted(key for key in images if key.startswith(code + '_' + group))
        draw.text((32, top), label, font=font(20, True), fill='#9de5cf')
        draw.line((118, top+16, 1536, top+16), fill='#254055', width=1)
        top += 40
        for i, item in enumerate(objects):
            x, y = 32 + (i % 6)*252, top + (i//6)*114
            large, small, name = images[item]
            draw.rectangle((x, y, x+243, y+105), fill='#152639')
            mono = ImageOps.grayscale(small).convert('RGB')
            for tile, dx, dy in ((large, 20, 6), (small, 117, 22), (mono, 185, 22)):
                alpha = large if tile is large else small
                plate.paste(tile, (x+dx, y+dy), alpha.getchannel('A'))
            draw.text((x+14, y+75), item[4:], font=font(15, True), fill='#91baca')
            draw.text((x+63, y+75), name, font=font(15), fill='#e4e7de')
        top += 114*((len(objects)+5)//6) + 16
    return plate.crop((0, 0, 1568, top+16))


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('out', type=Path)
    parser.add_argument('--fonts', type=Path, default=Path('C:/Windows/Fonts'))
    args = parser.parse_args()
    args.out.mkdir(parents=True, exist_ok=True)
    art = review()
    for faction in FACTIONS:
        sheet(art, faction, args.fonts).save(args.out / f'M07-{faction}-Icons.png')
    print('Validated', len(art), 'distinct icons at 64 px and 32 px')
