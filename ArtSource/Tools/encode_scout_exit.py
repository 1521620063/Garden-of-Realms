"""Encode a validated BAY recording and its three camera widths."""
from pathlib import Path
import re
import sys

import imageio_ffmpeg as ffmpeg
from PIL import Image, ImageDraw, ImageFont


def encode(prefix, log, output):
    report = log.read_text(encoding='utf-8', errors='replace')
    tank = 'Rail tank phase' in report
    siege = 'Siege gun phase' in report
    station = 'Station phase' in report
    mountain = 'MountainGate phase' in report
    court = 'NightCourt phase' in report
    sanctum = 'Sanctum phase' in report or mountain or court
    collector = 'Collector phase' in report
    pack = 'PackTrain phase' in report
    cart = 'SoulCart phase' in report
    puppet = 'Puppet phase' in report
    familiar = 'Familiar phase' in report
    elf = 'ElfScout phase' in report
    corrosion = 'CorrosionCart phase' in report
    knight = 'BlackKnight phase' in report
    wraith = 'WraithScout phase' in report
    bear = 'ArmoredBear phase' in report
    timber = 'TimberBeast phase' in report
    disciple = 'Disciple phase' in report
    swordmaster = 'Swordmaster phase' in report
    cannon = 'SwordCannon phase' in report
    golem = 'Golem phase' in report
    pyromancer = 'Pyromancer phase' in report
    if court:
        title, label, test = '永夜皇庭', 'NightCourt', 'NightCourtViewport'
        events = ['守名人翻阅《明日》', '侧廊开启    ·    幽魂出发', '皇庭与幽魂    /    45 米',
                  '皇庭与幽魂    /    100 米', '皇庭与幽魂    /    180 米', '花窗开裂    ·    剩余 2000 生命',
                  '核心被毁', '三拱依次下沉    ·    熄冠', '残骸清理']
    elif mountain:
        title, label, test = '太虚山门', 'MountainGate', 'MountainGateViewport'
        events = ['待机    ·    檐铃与扫阶弟子', '门扇开启    ·    御风弟子出发', '山门与弟子    /    45 米',
                  '山门与弟子    /    100 米', '山门与弟子    /    180 米', '瓦脊开裂    ·    剩余 2000 生命',
                  '核心被毁', '双檐内塌    ·    熄冠', '残骸清理']
    elif sanctum:
        title, label, test = '律典圣殿', 'Sanctum', 'SanctumViewport'
        events = ['待机    ·    斜星仪与抄写员', '悬阶依次点亮    ·    放行使魔', '圣殿与使魔    /    45 米',
                  '圣殿与使魔    /    100 米', '圣殿与使魔    /    180 米', '穹顶开裂    ·    剩余 2000 生命',
                  '核心被毁', '星仪倾落    ·    熄冠', '残骸清理']
    elif pyromancer:
        title, label, test = '陨火法师', 'Pyromancer', 'PyromancerViewport'
        events = ['待机    ·    浮台托火', '贴地滑行    ·    袍边滞后', '高火核    /    45 米',
                  '高火核    /    100 米', '高火核    /    180 米', '陨火    ·    双手上举后下压',
                  '攻城    ·    火核高抛', '受击    ·    剩余 216 生命', '火核熄灭    ·    石台分离']
    elif golem:
        title, label, test = '符文魔像', 'Golem', 'GolemViewport'
        events = ['待机    ·    石肩错位', '双足交替承重', '胸印点亮    /    45 米', '胸印点亮    /    100 米',
                  '胸印点亮    /    180 米', '首击扣甲    ·    剩余 533 生命', '减伤 20%    ·    合拳发射石楔',
                  '符文熄灭    ·    甲片复位', '石块内落    ·    单位已注销']
    elif cannon:
        title, label, test = '玄天剑炮', 'SwordCannon', 'SwordCannonViewport'
        events = ['待机    ·    三列剑匣', '四轮行进    ·    收低剑匣', '长匣    /    45 米',
                  '长匣    /    100 米', '长匣    /    180 米', '剑雨    ·    三列依次发射',
                  '攻城    ·    三列齐发', '木架震颤    ·    剩余 249 生命', '剑匣归位', '折匣    ·    单位已注销']
    elif swordmaster:
        title, label, test = '金丹剑修', 'Swordmaster', 'SwordmasterViewport'
        events = ['重肩    ·    五剑悬停', '踏地行进', '金丹护体    /    45 米', '金丹护体    /    100 米',
                  '金丹护体    /    180 米', '受击偏转    ·    护盾剩余 100', '掌推飞剑    ·    金丹绕身',
                  '破盾    ·    扣除 40 生命', '剑屏复位', '剑散人落    ·    单位已注销']
    elif timber:
        title, label, test = '巨木投石兽', 'TimberBeast', 'TimberBeastViewport'
        events = ['投臂上弦', '负重慢步    ·    锁住投架', '投架    /    45 米', '投架    /    100 米',
                  '投架    /    180 米', '受击    ·    梁端错位', '裂木弹    ·    建筑受损 393',
                  '普通投石    ·    建筑受损 298', '投臂回扣', '投架侧折    ·    单位已注销']
    elif bear:
        title, label, test = '铁甲巨熊', 'ArmoredBear', 'ArmoredBearViewport'
        events = ['低头嗅闻', '四足错步', '咆哮    /    45 米', '咆哮    /    100 米',
                  '咆哮    /    180 米', '肩铠受击    ·    减伤 15%', '前掌击地    ·    贴地冲波',
                  '咆哮结束    ·    承受 100 伤害', '剩余 466 生命', '屈掌伏地    ·    单位已注销']
    elif corrosion:
        title, label, test = '腐蚀投石车', 'CorrosionCart', 'CorrosionCartViewport'
        events = ['密封罐待发', '抛杆锁定    ·    前进 14 米', '罐筐与长抛杆    /    45 米', '装填    /    100 米',
                  '装填    /    180 米', '受击    ·    轮轴错位', '松扣抛罐    ·    绞盘回卷',
                  '第二次抛射    ·    腐蚀持续 6 秒', '腐蚀结束    ·    目标剩余 2258 生命', '抛杆塌下    ·    落下一盏魂灯']
    elif knight:
        title, label, test = '黑甲骑士', 'BlackKnight', 'BlackKnightViewport'
        events = ['收颈待命', '四蹄错步    ·    前进 14 米', '黑甲守护    /    45 米', '黑甲守护    /    100 米',
                  '黑甲守护    /    180 米', '骑盾吸收 80 伤害', '盾缘射出倒钩骨刺',
                  '破盾    ·    溢出 60 伤害', '剩余 504 生命', '屈腿瓦解    ·    落下一盏魂灯']
    elif wraith:
        title, label, test = '幽魂斥候', 'WraithScout', 'WraithScoutViewport'
        events = ['兜帽缓转', '贴地漂行    ·    袍摆后曳', '幽光    /    45 米', '幽光    /    100 米',
                  '幽光    /    180 米', '提灯巡扫    ·    反隐 12 米', '放灯收光', '掌中幽光弹',
                  '受击    ·    剩余 90 生命', '袍角散开    ·    身影收拢']
    elif elf:
        title, label, test = '精灵斥候', 'ElfScout', 'ElfScoutViewport'
        events = ['侧耳听声', '低身跳步    ·    高羽后掠', '鹰眼    /    45 米',
                  '鹰眼    /    100 米', '鹰眼    /    180 米', '抬眼竖羽    ·    反隐 13 米',
                  '收羽', '拉弦快射', '偏肩受击    ·    剩余 90 生命', '收弓倒下    ·    单位已注销']
    elif disciple:
        title, label, test = '御风弟子', 'Disciple', 'DiscipleViewport'
        events = ['拈叶观风', '疾跑    ·    短披肩翻起', '抬手望气    /    45 米',
                  '抬手望气    /    100 米', '抬手望气    /    180 米', '望气    ·    反隐 13 米',
                  '收手拈叶', '抛叶化刃', '偏肩受击    ·    剩余 90 生命', '落步伏地    ·    单位已注销']
    elif familiar:
        title, label, test = '星辉使魔', 'Familiar', 'FamiliarViewport'
        events = ['待机    ·    星瞳巡视', '四足短跃    ·    长尾平衡', '张耳照明    /    45 米',
                  '张耳照明    /    100 米', '张耳照明    /    180 米', '星辉照明    ·    反隐 12 米',
                  '照明结束', '受击    ·    耳翼折下', '蜷身    ·    星屑散去']
    elif cart:
        title, label, test = '引魂矿车', 'SoulCart', 'SoulCartViewport'
        events = ['车灯微晃    ·    空匣', '双轮行进    ·    开盖收晶', '满载减伤 10%    /    45 米', '满载    /    100 米',
                  '满载    /    180 米', '解锁翻匣', '交付 100 庭晶', '空载受击    ·    轮架偏移', '矿匣落地    ·    熄灯']
    elif pack:
        title, label, test = '运晶驮队', 'PackTrain', 'PackTrainViewport'
        events = ['耳尖轻动    ·    空袋', '四足行进    ·    左右装袋', '满载    /    45 米', '满载    /    100 米',
                  '满载    /    180 米', '靠棚卸货    ·    解扣倾袋', '交付 100 庭晶', '受击    ·    驮袋偏摆', '曲腿伏下    ·    退场']
    elif puppet:
        title, label, test = '采灵傀儡', 'Puppet', 'PuppetViewport'
        events = ['待机    ·    竹臂与篓扣', '交替提膝    ·    双手捧晶', '满载    /    45 米',
                  '满载    /    100 米', '满载    /    180 米', '返程    ·    俯身解扣', '交付 100 庭晶',
                  '受击    ·    背篓偏摆', '榫缝松开    ·    折腿坐落']
    elif collector:
        title, label, test = '浮游采晶仪', 'Collector', 'CollectorViewport'
        events = ['空载    ·    星盘转动', '抬环牵引晶块', '满载    /    45 米', '满载    /    100 米',
                  '满载    /    180 米', '返程    ·    晶匣旋开', '交付 100 庭晶', '受击    ·    外环偏摆', '落地    ·    石环散开']
    elif station:
        title, label, test = '联邦指挥站', 'Station', 'StationViewport'
        events = ['待机    ·    双轨交替亮灯', '生产侦察车    ·    折臂放行', '出车    /    45 米',
                  '出车    /    100 米', '出车    /    180 米', '轨缘断灯    ·    剩余 2000 生命',
                  '核心被毁', '横舱下沉    ·    冠标熄灭', '残骸清理']
    elif siege:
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
    if tank or siege or station or sanctum or collector or familiar or golem or pyromancer or pack or cart or puppet or elf or wraith or knight or corrosion or bear or timber or disciple or swordmaster or cannon:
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
            left, side = 816, 420
            x, detail = 640, '车身细节'
            if pyromancer:
                center, half, detail = 304, 146, '法台与火核'
            if golem:
                center, half, detail = 325, 120, '魔像细节'
            if cannon:
                center, half, detail = 322, 138, '轮架与剑匣'
            if swordmaster:
                center, half, detail = 330, 110, '剑屏与金丹'
            if timber:
                center, half, detail = 316, 152, '配重与投臂'
            if bear:
                center, half, detail = 312, 125, '肩铠与前掌'
            if corrosion:
                center, half, detail = 325, 142, '绞盘与罐筐'
            if knight:
                center, half, detail = 312, 129, '骑盾与马铠'
            if wraith:
                center, half, detail = 329, 98, '兜帽与提灯'
            if elf:
                center, half, detail = 322, 104, '高羽与短弓'
            if disciple:
                center, half, detail = 335, 82, '束发与披肩'
            if familiar:
                center, half, detail = 339, 110, '使魔细节'
            if cart:
                center, half, detail = 334, 108, '车灯与矿匣'
            if pack:
                center, half, detail = 335, 112, '双袋与扣件'
            if puppet:
                center, half, detail = 335, 112, '竹臂与背篓'
            if collector:
                center, half, detail = 339, 107, '采晶仪细节'
            if station:
                left, side = 890, 360
                if phase < 3:
                    x, center, half, detail = 504, 361, 137, '双轨出口'
                else:
                    x, center, half, detail = 685, 330, 92 if phase <= 4 else 148, '指挥横舱'
            draw = ImageDraw.Draw(board)
            if sanctum:
                left, side = 890, 360
                if phase in (1, 2):
                    x, center, half, detail = 513, 338, 151, '侧廊与幽魂' if court else '石阶与弟子' if mountain else '悬阶与使魔'
                else:
                    x, center, half, detail = 684, 317, 101 if phase in (3, 4) else 165, '三拱与花窗' if court else '双檐与空庭' if mountain else '穹顶与星仪'
            if not (station or sanctum) or phase < 8:
                board.paste(scene.crop((x-half, center-half, x+half, center+half)).resize((side, side)), (left, 71))
                draw.rectangle((left-1, 70, left+side, 71+side), outline='#e6bc7e', width=2)
                draw.rectangle((left, 72+side, left+side-1, 115+side), fill='#122833')
                draw.text((left+22, 79+side), f'{detail}    /    {side/(2*half):.2f} 倍放大', font=small, fill='#dbe8e5')
            event = events[phase]
            draw.text((28, 740), '白鹭湾    /    ' + title, font=font, fill='#e6bc7e')
            draw.text((402, 745), event, font=small, fill='#e2eeef')
            stamp = f'{(step-min(frames))/20:.2f} 秒' if station or sanctum else f'模拟步 {source}'
            draw.text((1248, 757), stamp, font=small, fill='#b5d8d7', anchor='rm')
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
