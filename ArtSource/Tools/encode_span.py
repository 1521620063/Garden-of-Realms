"""Make the playable BAY span comparison and reel from one BridgeViewport run."""
from pathlib import Path
import re
import sys

import imageio_ffmpeg as ffmpeg
from PIL import Image, ImageDraw, ImageFont, ImageOps


def encode(prefix, log, output):
    report = log.read_text(encoding='utf-8', errors='replace')
    ends = {int(i): int(s) for i, s in re.findall(r'Bridge phase (\d+) step (\d+)', report)}
    rays = {int(i): tuple(map(float, (x, y, u, v, z))) for i, x, y, u, v, z in re.findall(
        r'Bridge ray (\d+) pixel ([\d.]+) ([\d.]+) X=([-\d.]+) Y=([-\d.]+) Z=([-\d.]+)', report)}
    if (sorted(ends) != list(range(12)) or sorted(rays) != list(range(2, 12))
            or not re.search(r'Result=\{Success\}.*GardenOfRealms.Art.BridgeViewport', report)):
        raise ValueError('Incomplete BridgeViewport run')
    frames = {}
    for path in prefix.parent.glob(prefix.name + 'clip-*-*.png'):
        phase, step = map(int, path.stem.rsplit('-', 2)[1:])
        if not 1 <= phase <= 5 or not ends[phase - 1] < step < ends[phase] or step in frames:
            raise ValueError(f'Mixed runs at {path}')
        frames[step] = (phase, path)
    if {phase for phase, _ in frames.values()} != set(range(1, 6)):
        raise ValueError('Missing movement, inspection or damage frames')
    title = ImageFont.truetype('C:/Windows/Fonts/msyhbd.ttc', 25)
    label = ImageFont.truetype('C:/Windows/Fonts/msyh.ttc', 20)
    ink, gold, paper = '#10252e', '#f9cc72', '#edf5f4'

    def mark(draw, phase, dx, dy):
        x, y, u, v, z = rays[phase]
        x, y = round(x) + dx, round(y) + dy
        for radius, color, width in ((12, ink, 5), (11, gold, 3)):
            draw.ellipse((x-radius, y-radius, x+radius, y+radius), outline=color, width=width)
        draw.ellipse((x-2, y-2, x+2, y+2), fill=gold)
        return f'落点  ({u/100:.2f}, {v/100:.2f}, {z/100:.2f}) 米'

    board = Image.new('RGB', (1650, 1540), ink)
    pen = ImageDraw.Draw(board)
    pen.text((24, 17), '白鹭湾    /    九拱桥单跨', font=title, fill=gold)
    pen.text((1625, 22), '同屏射线    ·    桥面受击后每车 90 / 125    ·    旧路每车 125 / 125', anchor='ra', font=label, fill=paper)
    for row, width in enumerate((45, 100, 180)):
        y = 68 + row * 490
        for side, name in enumerate(('deck', 'lower')):
            phase = 8 - row + 3 * side
            with Image.open(prefix.parent / f'{prefix.name}{name}-{width}.png') as shot:
                if shot.size != (1280, 722):
                    raise ValueError(shot.size)
                rgb = shot.convert('RGB')
            gray = ImageOps.grayscale(rgb)
            for img, suffix in ((rgb, ''), (gray, '-gray')):
                dest = output / f'M06-BAY-{name}-{width}{suffix}.png'
                img.save(dest)
                with Image.open(dest) as check:
                    if check.tobytes() != img.tobytes():
                        raise ValueError(dest)
            x = 22 + side * 814
            board.paste(rgb.crop((240, 100, 1040, 550)), (x, y + 32))
            position = mark(pen, phase, x - 240, y + 32 - 100)
            text = '桥下旧路' if side else '桥面'
            pen.text((x, y), f'{width} 米    /    {text}                      {position}', font=label, fill=paper)
    board.save(output / 'M06-BAY-views.png')
    dest = str(output / 'M06-BAY.mp4')
    video = ffmpeg.write_frames(dest, (1280, 800), fps=20, codec='libx264', quality=8,
                                output_params=['-movflags', '+faststart'])
    video.send(None)
    try:
        for step in range(min(frames), ends[5] + 1):
            if step in frames:
                source = step
            phase, path = frames[source]
            with Image.open(path) as shot:
                screen = Image.new('RGB', (1280, 800), ink)
                screen.paste(shot.convert('RGB').crop((0, 1, 1280, 721)))
            draw = ImageDraw.Draw(screen)
            caption = '双向分流    /    桥面与旧路各 10 辆'
            if phase > 1:
                level = '桥下旧路' if phase in (3, 5) else '桥面'
                health = 90 if phase == 4 else 125
                moment = '攻击前' if phase < 4 else '攻击后'
                caption = f'{level}    ·    {moment}    ·    每车 {health} / 125         ' + mark(draw, phase, 0, -1)
            draw.text((28, 739), '白鹭湾    /    九拱桥', font=title, fill=gold)
            draw.text((303, 743), caption, font=label, fill=paper)
            draw.text((1250, 756), f'{(source - min(frames)) / 20:.2f} 秒', anchor='rm', font=label, fill='#abd6ca')
            video.send(screen.tobytes())
    finally:
        video.close()
    decoded = ffmpeg.read_frames(dest)
    info = next(decoded)
    count = sum(1 for _ in decoded)
    if count != ends[5] - min(frames) + 1 or info['size'] != (1280, 800):
        raise ValueError('Incomplete reel')
    print('BAY', len(frames), 'captures', count, 'frames', count / 20, 'seconds')


if __name__ == '__main__':
    encode(*map(Path, sys.argv[1:]))
