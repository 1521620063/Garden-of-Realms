"""Make a silent M06 reel from one HaulerViewport capture and its automation log."""
from pathlib import Path
import re
import sys

from PIL import Image, ImageDraw, ImageFont
import imageio_ffmpeg as ffmpeg


def frames(prefix, name):
    images = sorted(prefix.parent.glob(prefix.name + name + '-*.png'))
    if len(images) < 30:
        raise ValueError(f'Incomplete capture for {name}')
    return {int(p.stem.split('-')[-1]): p for p in images}


def encode(prefix, log, output):
    report = log.read_text(encoding='utf-8', errors='replace')
    if not re.search(r'Result=\{Success\}.*GardenOfRealms.Art.HaulerViewport', report):
        raise ValueError('HaulerViewport did not pass')
    full, brake, tip = [int(re.search(rf'Hauler {event} step (\d+)', report)[1])
                        for event in ('full', 'brake', 'tip')]
    bridge = frames(prefix, 'bridge')
    haul = frames(prefix, 'haul')
    if not max(bridge) < min(haul) < full < brake < tip < max(haul):
        raise ValueError('Use a fresh prefix for each capture')
    title = ImageFont.truetype('C:/Windows/Fonts/msyhbd.ttc', 26)
    label = ImageFont.truetype('C:/Windows/Fonts/msyh.ttc', 23)
    video = ffmpeg.write_frames(str(output), (1280, 800), fps=20, codec='libx264',
                                quality=8, output_params=['-movflags', '+faststart'])
    video.send(None)
    try:
        for images, cues in [
            (bridge, [(0, '空载过桥   /   六轮随坡面起伏')]),
            (haul, [(0, '靠矿装载'), (full, '满载返程'), (brake, '急停   /   保留 100 庭晶'),
                    (brake + 20, '恢复运输'), (tip - 12, '靠站侧卸'), (max(haul), '交付完成   /   入账 100 庭晶')])
        ]:
            # Omit the initial fog redraw after moving the second truck into position.
            start = min(images) + (10 if images is bridge else 0)
            path = images[min(images)]
            for step in range(min(images), max(images) + 1):
                path = images.get(step, path)
                if step < start:
                    continue
                with Image.open(path) as shot:
                    frame = Image.new('RGB', (1280, 800), '#12222b')
                    frame.paste(shot.convert('RGB').resize((1280, 720)))
                draw = ImageDraw.Draw(frame)
                draw.text((32, 738), 'FED_U01   采晶车', font=title, fill='#ffcb78')
                draw.text((330, 740), [s for t, s in cues if t <= step][-1], font=label, fill='#eef8f9')
                draw.text((1248, 756), f'白鹭湾   /   PIE    第 {step} 步', anchor='rm', font=label, fill='#a0c3ca')
                video.send(frame.tobytes())
        for _ in range(20):
            video.send(frame.tobytes())
    finally:
        video.close()
    print(len(bridge), len(haul), ffmpeg.count_frames_and_secs(str(output)))


if __name__ == '__main__':
    encode(*map(Path, sys.argv[1:]))
