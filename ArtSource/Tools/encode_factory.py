"""Build the M06 FED_B07 comparison and silent reel from one FactoryViewport run."""
from pathlib import Path
import re
import sys

import imageio_ffmpeg as ffmpeg
from PIL import Image, ImageDraw, ImageFont, ImageOps


def encode(prefix, log, output):
    report = log.read_text(encoding='utf-8', errors='replace')
    if not re.search(r'Result=\{Success\}.*GardenOfRealms.Art.FactoryViewport', report):
        raise ValueError('Missing passing FactoryViewport result')
    ends = {int(i): int(s) for i, s in re.findall(r'Factory phase (\d+) step (\d+)', report)}
    if sorted(ends) != list(range(17)):
        raise ValueError('Incomplete factory sequence')
    frames = {}
    for path in prefix.parent.glob(prefix.name + 'clip-*-*.png'):
        phase, step = map(int, path.stem.rsplit('-', 2)[1:])
        if step in frames or not ends[phase - 1] < step <= ends[phase]:
            raise ValueError(f'Mixed runs at {path}. Use a fresh prefix.')
        frames[step] = path
    phases = [3, 4, 5, 6, 7, 8, 9, 10, 11, 15, 16]
    if not all(ends[i] in frames for i in phases):
        raise ValueError('Missing last frame of a phase')
    title = ImageFont.truetype('C:/Windows/Fonts/msyhbd.ttc', 26)
    label = ImageFont.truetype('C:/Windows/Fonts/msyh.ttc', 21)
    ink, gold, paper = '#14232b', '#ffca72', '#edf5f4'
    board = Image.new('RGB', (1990, 1190), ink)
    draw = ImageDraw.Draw(board)
    draw.text((28, 17), '白鹭湾    /    模块工厂与采晶车', font=title, fill=gold)
    draw.text((1960, 23), '固定俯角 55°    ·    原始像素裁切    ·    无供电加速', anchor='ra', font=label, fill=paper)
    for col, line in enumerate(('standard', 'heavy')):
        for row, width in enumerate((45, 100, 180)):
            src = prefix.parent / f'{prefix.name}{line}-{width}.png'
            with Image.open(src) as shot:
                if shot.size != (1280, 722):
                    raise ValueError(f'Expected a 1280 × 722 capture at {src}')
                rgb = shot.convert('RGB')
                rgb.save(output / f'M06-FED-B07-{line}-{width}.png')
                crop = rgb.crop((200, 162, 796, 483))
                gray = ImageOps.grayscale(rgb)
                gray.save(output / f'M06-FED-B07-{line}-{width}-gray.png')
                x, y = 26 + col * 978, 74 + row * 370
                name = '常规线   /   窄夹' if col == 0 else '重装线   /   宽钩'
                draw.text((x, y), f'{width} 米     {name}', font=label, fill=paper)
                board.paste(crop, (x, y + 35))
                # A 1:1 grayscale window over the factory, beside the color crop.
                board.paste(gray.crop((460, 162, 818, 483)), (x + 604, y + 35))
                draw.text((x + 604, y), '灰度', font=label, fill=paper)
    board.save(output / 'M06-FED-B07-views.png')
    captions = {3: '常规线   ·   窄夹待机', 4: '供电加速   ·   开始生产工程无人机',
                5: '换线停产   ·   收臂、移轨、落锁', 6: '重装线   ·   恢复生产',
                7: '供能站撤除   ·   生产继续', 8: '顶舱开启', 9: '无人机升起',
                10: '出口被占   ·   拦杆出现，舱口等待', 11: '出口清空   ·   放行一架无人机',
                15: '重装线   ·   宽钩待机', 16: '无供电加速   ·   切回常规线'}
    video = ffmpeg.write_frames(str(output / 'M06-FED-B07.mp4'), (1280, 800), fps=20,
                                codec='libx264', quality=7, output_params=['-movflags', '+faststart'])
    video.send(None)
    count = 0
    try:
        for phase in phases:
            # Trim only the long production wait and the two still-image passes.
            start = ends[phase - 1] + 1
            if phase == 8:
                start = max(start, ends[phase] - 18)
            source = min(s for s in frames if start <= s <= ends[phase])
            for step in range(source, ends[phase] + 1):
                if step in frames:
                    source = step
                with Image.open(frames[source]) as shot:
                    frame = Image.new('RGB', (1280, 800), ink)
                    frame.paste(shot.convert('RGB').crop((0, 1, 1280, 721)))
                pen = ImageDraw.Draw(frame)
                pen.text((32, 739), 'FED_B07   模块工厂', font=title, fill=gold)
                text = '常规线   ·   落锁完成' if phase == 16 and step >= start + 100 else captions[phase]
                pen.text((342, 742), text, font=label, fill=paper)
                pen.text((1248, 755), f'白鹭湾   /   实机第 {source} 步', anchor='rm', font=label, fill='#abd6ca')
                video.send(frame.tobytes())
                count += 1
    finally:
        video.close()
    actual, seconds = ffmpeg.count_frames_and_secs(str(output / 'M06-FED-B07.mp4'))
    if actual != count:
        raise ValueError(f'Encoded {actual} of {count} frames')
    print('Factory reel', len(frames), 'captures', actual, 'frames', seconds, 'seconds')


if __name__ == '__main__':
    encode(*map(Path, sys.argv[1:]))
