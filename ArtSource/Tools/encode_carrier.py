"""Export the EMR_U09 deployment sequence from a single passing BAY viewport run."""
from pathlib import Path
import re
import sys

import imageio_ffmpeg as ffmpeg
from PIL import Image, ImageDraw, ImageFont, ImageOps


def encode(prefix, log, output):
    report = log.read_text(encoding='utf-8', errors='replace')
    ends = {int(i): int(s) for i, s in re.findall(r'Carrier phase (\d+) step (\d+)', report)}
    if sorted(ends) != list(range(13)) or not re.search(r'Result=\{Success\}.*GardenOfRealms.Art.CarrierViewport', report):
        raise ValueError('Expected one complete passing CarrierViewport run')
    frames = {}
    for path in prefix.parent.glob(prefix.name + 'clip-*-*.png'):
        phase, step = map(int, path.stem.rsplit('-', 2)[1:])
        if not 3 <= phase <= 9 or not ends[phase - 1] < step <= ends[phase] or step in frames:
            raise ValueError(f'Mixed runs at {path}')
        frames[step] = (phase, path)
    if not all(ends[i] in frames for i in range(3, 10)):
        raise ValueError('Missing phase boundary')
    title = ImageFont.truetype('C:/Windows/Fonts/msyhbd.ttc', 26)
    label = ImageFont.truetype('C:/Windows/Fonts/msyh.ttc', 21)
    ink, gold, paper = '#102925', '#f6c878', '#edf5f4'
    board = Image.new('RGB', (2020, 1030), ink)
    pen = ImageDraw.Draw(board)
    pen.text((28, 17), '白鹭湾    /    驮城巨兽与兽背工坊', font=title, fill=gold)
    pen.text((1990, 23), '俯角 55°    ·    实机原始像素裁切', anchor='ra', font=label, fill=paper)
    for col, state in enumerate(('empty', 'deployed')):
        for row, width in enumerate((45, 100, 180)):
            with Image.open(prefix.parent / f'{prefix.name}{state}-{width}.png') as shot:
                if shot.size != (1280, 722):
                    raise ValueError(shot.size)
                rgb = shot.convert('RGB')
            gray = ImageOps.grayscale(rgb)
            name = f'M06-EMR-U09-{state}-{width}'
            rgb.save(output / (name + '.png'))
            gray.save(output / (name + '-gray.png'))
            x, y = 25 + col * 995, 72 + row * 318
            state_name = '空载' if not col else '展开成功'
            pen.text((x, y), f'{width} 米     {state_name}', font=label, fill=paper)
            pen.text((x + 490, y), '灰度', font=label, fill=paper)
            left = (286 if not col else 514) if width == 45 else (352 if not col else 448)
            for i, src in enumerate((rgb, gray)):
                board.paste(src.crop((left, 182, left + 480, 465)), (x + i * 490, y + 34))
    board.save(output / 'M06-EMR-U09-views.png')
    captions = {3: '空载   ·   工坊在左侧', 4: '装载   ·   收梯卷篷，双索提架',
                5: '装载完成   ·   工坊停产', 6: '首次展开   ·   向右侧放下工坊',
                7: '展开失败   ·   保留背架', 8: '清障重试   ·   放下滑橇，撑开棚架',
                9: '展开成功   ·   原工坊恢复'}
    dest = str(output / 'M06-EMR-U09.mp4')
    video = ffmpeg.write_frames(dest, (1280, 800), fps=20, codec='libx264', quality=7,
                                output_params=['-movflags', '+faststart'])
    video.send(None)
    try:
        for step in range(min(frames), ends[9] + 1):
            if step in frames:
                source = step
            phase, path = frames[source]
            with Image.open(path) as shot:
                frame = Image.new('RGB', (1280, 800), ink)
                frame.paste(shot.convert('RGB').crop((0, 1, 1280, 721)))
            text = '落点被占   ·   收回工坊' if phase == 6 and source - ends[5] > 94 else captions[phase]
            draw = ImageDraw.Draw(frame)
            draw.text((32, 739), 'EMR_U09   驮城巨兽', font=title, fill=gold)
            draw.text((342, 742), text, font=label, fill=paper)
            draw.text((1248, 755), f'白鹭湾   /   实机第 {source} 步', anchor='rm', font=label, fill='#abd6ca')
            video.send(frame.tobytes())
    finally:
        video.close()
    count, _ = ffmpeg.count_frames_and_secs(dest)
    if count != ends[9] - min(frames) + 1:
        raise ValueError('Incomplete reel')
    print('Carrier reel', len(frames), 'captures', count, 'frames', count / 20, 'seconds')


if __name__ == '__main__':
    encode(*map(Path, sys.argv[1:]))
