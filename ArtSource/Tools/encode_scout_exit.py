"""Encode one validated BAY recording of a Federation vehicle."""
from pathlib import Path
import re
import sys

import imageio_ffmpeg as ffmpeg
from PIL import Image, ImageDraw, ImageFont


def encode(prefix, log, output):
    report = log.read_text(encoding='utf-8', errors='replace')
    tank = 'Rail tank phase' in report
    siege = 'Siege gun phase' in report
    if siege:
        title, label, test = '联邦攻城炮车', 'Siege gun', 'SiegeGunViewport'
        events = ['行军姿态', '四脚展开    ·    架稳后射击', '架稳    /    45 米', '架稳    /    100 米',
                  '架稳    /    180 米', '收炮    ·    恢复移动', '受击    ·    支架回震', '炮管侧落    ·    单位已注销']
    elif tank:
        title, label, test = '联邦磁轨战车', 'Rail tank', 'RailTankViewport'
        events = ['启动电容', '履带行进    ·    停车后重新蓄能', '满蓄能    /    45 米', '满蓄能    /    100 米',
                  '满蓄能    /    180 米', '强化射击    ·    侧裙受击', '履带断开    ·    单位已注销']
    else:
        title, label, test = '联邦侦察车', 'Scout exit', 'ScoutExitViewport'
        events = ['命中前    ·    125 生命', '受击    ·    90 生命', '致命命中后    ·    单位已注销']
    ends = {int(i): int(s) for i, s in re.findall(label + r' phase (\d+) step (\d+)', report)}
    if sorted(ends) != list(range(len(events))) or not re.search(r'Result=\{Success\}.*GardenOfRealms.Art.' + test, report):
        raise ValueError(test + ' result missing')
    frames = {}
    for path in prefix.parent.glob(prefix.name + '?-*.png'):
        phase, step = map(int, path.stem.rsplit('-', 2)[1:])
        if not ends.get(phase - 1, -1) < step <= ends[phase] or step in frames:
            raise ValueError(f'Unexpected frame {path}')
        frames[step] = (phase, path)
    if not all(s in frames for s in ends.values()):
        raise ValueError('Missing phase end')
    if tank or siege:
        for phase, width in enumerate((45, 100, 180), 2):
            # Phase-end requests can render after the next camera change.
            middle = (ends[phase - 1] + ends[phase]) / 2
            step = min((s for s in frames if frames[s][0] == phase), key=lambda s: abs(s - middle))
            with Image.open(frames[step][1]) as shot:
                shot.convert('RGB').save(output.with_name(f'{output.stem}-{width}.png'))
                shot.convert('L').save(output.with_name(f'{output.stem}-{width}-gray.png'))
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
            center = 340
            if tank:
                center = 505 if phase == 0 else 330
                if phase == 1:
                    center += max(0, 175 - (source - ends[0])*6)
            half = 152 if siege else 105
            if siege:
                center = 308
            board.paste(scene.crop((640-half, center-half, 640+half, center+half)).resize((420, 420)), (816, 71))
            draw = ImageDraw.Draw(board)
            draw.rectangle((815, 70, 1236, 491), outline='#e6bc7e', width=2)
            draw.rectangle((816, 492, 1235, 535), fill='#122833')
            draw.text((838, 499), f'车身细节    /    {210/half:.2f} 倍放大', font=small, fill='#dbe8e5')
            event = events[phase]
            draw.text((28, 740), '白鹭湾    /    ' + title, font=font, fill='#e6bc7e')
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
