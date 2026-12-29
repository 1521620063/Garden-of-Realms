"""Encode single-player FED_U02 hits from one validated ScoutExitViewport recording."""
from pathlib import Path
import re
import sys

import imageio_ffmpeg as ffmpeg
from PIL import Image, ImageDraw, ImageFont


def encode(prefix, log, output):
    report = log.read_text(encoding='utf-8', errors='replace')
    ends = {int(i): int(s) for i, s in re.findall(r'Scout exit phase (\d+) step (\d+)', report)}
    if sorted(ends) != [0, 1, 2] or not re.search(r'Result=\{Success\}.*GardenOfRealms.Art.ScoutExitViewport', report):
        raise ValueError('ScoutExitViewport result missing')
    frames = {}
    for path in prefix.parent.glob(prefix.name + '?-*.png'):
        phase, step = map(int, path.stem.rsplit('-', 2)[1:])
        if not ends.get(phase - 1, -1) < step <= ends[phase] or step in frames:
            raise ValueError(f'Unexpected frame {path}')
        frames[step] = (phase, path)
    if not all(s in frames for s in ends.values()):
        raise ValueError('Missing phase end')
    font = ImageFont.truetype('C:/Windows/Fonts/msyhbd.ttc', 24)
    small = ImageFont.truetype('C:/Windows/Fonts/msyh.ttc', 20)
    video = ffmpeg.write_frames(str(output), (1280, 800), fps=20, codec='libx264', quality=8,
                                output_params=['-movflags', '+faststart'])
    video.send(None)
    try:
        for step in range(min(frames), max(frames) + 1):
            if step in frames:
                source = step
            phase, path = frames[source]
            with Image.open(path) as shot:
                if shot.size != (1280, 722):
                    raise ValueError(shot.size)
                scene = shot.convert('RGB')
            board = Image.new('RGB', (1280, 800), '#122833')
            board.paste(scene.crop((0, 1, 1280, 721)))
            # Keep an unscaled view and show a separate inspection detail.
            board.paste(scene.crop((535, 235, 745, 445)).resize((420, 420)), (816, 71))
            draw = ImageDraw.Draw(board)
            draw.rectangle((815, 70, 1236, 491), outline='#e6bc7e', width=2)
            draw.rectangle((816, 492, 1235, 535), fill='#122833')
            draw.text((838, 499), '车身细节    /    2 倍放大', font=small, fill='#dbe8e5')
            event = ['命中前    ·    125 生命', '受击    ·    90 生命', '致命命中后    ·    单位已注销'][phase]
            draw.text((28, 740), '白鹭湾    /    联邦侦察车', font=font, fill='#e6bc7e')
            draw.text((402, 745), event, font=small, fill='#e2eeef')
            draw.text((1248, 757), f'模拟步 {source}', font=small, fill='#b5d8d7', anchor='rm')
            video.send(board.tobytes())
    finally:
        video.close()
    stream = ffmpeg.read_frames(str(output))
    info = next(stream)
    count = sum(1 for _ in stream)
    if info['size'] != (1280, 800) or count != max(frames) - min(frames) + 1:
        raise ValueError('Incomplete video')
    print(ends, len(frames), 'captures', count, 'decoded', count/20, 'seconds')


if __name__ == '__main__':
    encode(*map(Path, sys.argv[1:]))
