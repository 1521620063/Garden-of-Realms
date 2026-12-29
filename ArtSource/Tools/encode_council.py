"""Make the council zoom sheet and shutdown reel from a passing single PIE run."""
from pathlib import Path
import re
import sys

import imageio_ffmpeg as ffmpeg
from PIL import Image, ImageDraw, ImageFont, ImageOps


def encode(prefix, log, output):
    report = log.read_text(encoding='utf-8', errors='replace')
    ends = {int(i): int(s) for i, s in re.findall(r'Council phase (\d+) frame (\d+)', report)}
    if sorted(ends) != list(range(7)) or not re.search(r'Result=\{Success\}.*GardenOfRealms.Art.CouncilViewport', report):
        raise ValueError('Missing passing CouncilViewport run')
    frames = {}
    for path in prefix.parent.glob(prefix.name + 'clip-*-*.png'):
        phase, step = map(int, path.stem.rsplit('-', 2)[1:])
        if not 3 <= phase <= 6 or not ends[phase - 1] < step <= ends[phase] or step in frames:
            raise ValueError(f'Mixed runs at {path}')
        frames[step] = (phase, path)
    if not all(ends[i] in frames for i in range(3, 7)):
        raise ValueError('Missing phase boundary')
    title = ImageFont.truetype('C:/Windows/Fonts/msyhbd.ttc', 26)
    label = ImageFont.truetype('C:/Windows/Fonts/msyh.ttc', 21)
    ink, gold, paper = '#102925', '#f6c878', '#edf5f4'
    board = Image.new('RGB', (1630, 1550), ink)
    pen = ImageDraw.Draw(board)
    pen.text((28, 17), '白鹭湾    /    兽背工坊与古树议厅', font=title, fill=gold)
    pen.text((1600, 23), '俯角 55°    ·    实机原始像素裁切', anchor='ra', font=label, fill=paper)
    for row, width in enumerate((45, 100, 180)):
        with Image.open(prefix.parent / f'{prefix.name}{width}.png') as shot:
            if shot.size != (1280, 722):
                raise ValueError(shot.size)
            rgb = shot.convert('RGB')
        gray = ImageOps.grayscale(rgb)
        rgb.save(output / f'M06-EMR-B01-{width}.png')
        gray.save(output / f'M06-EMR-B01-{width}-gray.png')
        y = 72 + row * 490
        for i, src in enumerate((rgb, gray)):
            x = 24 + i * 800
            pen.text((x, y), f'{width} 米     ' + ('灰度' if i else '彩色'), font=label, fill=paper)
            board.paste(src.crop((230, 135, 1010, 585)), (x, y + 33))
    board.save(output / 'M06-EMR-B01-views.png')
    dest = str(output / 'M06-EMR-B01.mp4')
    video = ffmpeg.write_frames(dest, (1280, 800), fps=20, codec='libx264', quality=7,
                                output_params=['-movflags', '+faststart'])
    video.send(None)
    try:
        for frame in range(min(frames), ends[6] + 1):
            if frame in frames:
                source = frame
            phase, path = frames[source]
            with Image.open(path) as shot:
                screen = Image.new('RGB', (1280, 800), ink)
                screen.paste(shot.convert('RGB').crop((0, 1, 1280, 721)))
            caption = {3: '固定核心   ·   左侧为可迁移工坊', 4: '受损   ·   林冠枯黄',
                       5: '致命打击', 6: '核心被毁   ·   议席合拢，信标熄灭'}[phase]
            draw = ImageDraw.Draw(screen)
            draw.text((32, 739), 'EMR_B01   古树议厅', font=title, fill=gold)
            draw.text((342, 742), caption, font=label, fill=paper)
            draw.text((1248, 755), f'白鹭湾   /   {source / 20:.2f} 秒', anchor='rm', font=label, fill='#abd6ca')
            video.send(screen.tobytes())
    finally:
        video.close()
    decoded = ffmpeg.read_frames(dest)
    info = next(decoded)
    count = sum(1 for _ in decoded)
    if count != ends[6] - min(frames) + 1 or info['size'] != (1280, 800):
        raise ValueError('Incomplete reel')
    print('Council reel', len(frames), 'captures', count, 'frames', count / 20, 'seconds')


if __name__ == '__main__':
    encode(*map(Path, sys.argv[1:]))
