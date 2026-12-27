"""Encode the five 60-frame workbench checks, with verification captions and no audio."""
from pathlib import Path
import sys
from PIL import Image,ImageDraw,ImageFont
import imageio_ffmpeg as ffmpeg

source = Path(sys.argv[1])/'M06-motion'
out = Path(__file__).resolve().parents[2]/'Docs'/'Verification'/'M06-motion.mp4'
bold = ImageFont.truetype('C:/Windows/Fonts/msyhbd.ttc',26)
normal = ImageFont.truetype('C:/Windows/Fonts/msyh.ttc',23)
chapters = [
    ('采晶车',[(0,'空载过坡'),(19,'装入庭晶'),(26,'满载制动'),(40,'侧靠倾卸'),(51,'交付完成')]),
    ('模块工厂',[(0,'常规线收臂'),(10,'顶舱开启'),(17,'无人机起飞'),(32,'重装线落锁'),(44,'断电失去加速'),(51,'出口堵塞')]),
    ('驮城巨兽',[(0,'收起工坊'),(10,'双索吊装'),(25,'落座背架'),(30,'展开受阻'),(36,'重新选址'),(46,'卸载展开')]),
    ('古树议厅',[(0,'固定议厅与可迁工坊'),(11,'核心受损'),(28,'议席合拢'),(49,'林冠熄灭')]),
    ('九拱桥',[(0,'上层选取'),(26,'下层选取 · 隐去遮挡'),(39,'返回桥面'),(43,'桥面受击 · 下层安全')])]
writer = ffmpeg.write_frames(str(out),(1280,800),fps=12,codec='libx264',quality=8,output_params=['-movflags','+faststart'])
writer.send(None)
try:
    for i,(title,cues) in enumerate(chapters):
        for f in range(60):
            frame = Image.new('RGB',(1280,800),'#12222b')
            frame.paste(Image.open(source/f'{i}_{f:03d}.png'),(0,0))
            draw = ImageDraw.Draw(frame)
            draw.text((34,740),f'0{i+1}   {title}',font=bold,fill='#ffcb78')
            draw.text((304,742),[text for start,text in cues if f>=start][-1],font=normal,fill='#eef8f9')
            draw.text((1248,758),'万象之庭    /    动作试制',anchor='rm',font=normal,fill='#a0c3ca')
            draw.rectangle((0,796,(i*60+f+1)*1280//300,799),fill='#70d4c4')
            writer.send(frame.tobytes())
finally:
    writer.close()
print('GARDEN',ffmpeg.count_frames_and_secs(str(out)))
