"""Generate original active ability illustrations for Garden of Realms.

Run python ArtSource/Tools/draw_ability_icons.py [--review DIR] with Pillow.
All outlines and paint are constructed here. No external artwork or fonts
are used in the textures. Coordinates use a 64px working grid, positive Y
points down. The HUD draws cooldowns, key bindings and counters separately.
"""

import argparse
import csv
import hashlib
import math
from pathlib import Path

from PIL import Image, ImageChops, ImageDraw, ImageOps, PngImagePlugin


ROOT = Path(__file__).resolve().parents[2]
ICONS = ROOT / 'ArtSource' / 'Icons'
DATA = ROOT / 'Docs' / 'Data'
S = 8
INK, LIGHT = '#091421', '#fffdf0'
FIRE, HOT, SUN = '#e55635', '#ff9138', '#ffdb71'
ICE, WATER = '#91f7ff', '#419ade'
JADE, HEAL = '#61dcad', '#b7ff88'
# Midtone, facing, warm trim, working light and shadow.
PALETTE = {
    'FED': ('#4b6b83', '#dce5e8', '#ff9739', '#58eeff', '#233e54'),
    'ARC': ('#6651aa', '#b6a3fb', '#efc06f', '#a5f3ff', '#38275e'),
    'TAI': ('#3a897c', '#eee9d7', '#d15c47', '#8bf8cd', '#20494a'),
    'EMR': ('#548a47', '#bce477', '#f3b24b', '#d5ff94', '#754832'),
    'NGT': ('#55537a', '#e4d8b9', '#b78769', '#67d6ff', '#282a40'),
}
# Match the command coverage in AbilitiesTests.cpp, including production orders.
AUTOMATIC = set("""
FED_A01 FED_A05 FED_A06 ARC_A01 ARC_A10 ARC_A16 TAI_A01 EMR_A01
EMR_A05 EMR_A08 EMR_A12 EMR_A16 NGT_A01 NGT_A03 NGT_A08
""".split())


def ellipse(x, y, rx, ry, start=0, end=360, tilt=0):
    angle = math.radians(tilt)
    c, s = math.cos(angle), math.sin(angle)
    result = []
    for i in range(65):
        a = math.radians(start + (end-start)*i/64)
        u, v = rx*math.cos(a), ry*math.sin(a)
        result.append((x + c*u - s*v, y + s*u + c*v))
    return result


def bend(a, b, c):
    return [tuple((1-t)**2*x + 2*t*(1-t)*y + t*t*z for x, y, z in zip(a, b, c))
            for t in (i/24 for i in range(25))]


def local(a, b):
    """Return a pen transform along a segment, with transverse offsets in px."""
    x, y = a
    u, v = b[0]-x, b[1]-y
    length = math.hypot(u, v)
    return lambda t, h=0: (x+t*u-h*v/length, y+t*v+h*u/length)


def pixels(points):
    return [(round((x+12)*S), round((y+12)*S)) for x, y in points]


class Icon:
    def __init__(self, faction):
        self.mid, self.face, self.trim, self.glow, self.deep = PALETTE[faction]
        self.image = Image.new('RGBA', (88*S, 88*S))
        self.pen = ImageDraw.Draw(self.image)

    def line(self, color, width, points, edge=0):
        xy = pixels(points)
        if edge:
            self.pen.line(xy, INK, round((width+2*edge)*S), joint='curve')
        self.pen.line(xy, color, round(width*S), joint='curve')

    def poly(self, color, points, edge=1.7):
        xy = pixels(points)
        self.pen.polygon(xy, color)
        if edge:
            self.pen.line(xy+[xy[0]], INK, round(edge*S), joint='curve')

    def dot(self, x, y, r, color=None, edge=1.5):
        self.poly(color or self.glow, ellipse(x, y, r, r), edge)
        if r > 3:
            self.poly(LIGHT, ellipse(x-r*.28, y-r*.33, r*.37, r*.2, tilt=-38), 0)

    def ring(self, x, y, rx, ry, color=None, start=0, end=360, tilt=0, width=2.8):
        self.line(color or self.trim, width, ellipse(x, y, rx, ry, start, end, tilt), 1)

    def shine(self, x, y, r, color=None):
        p = [(0,-1),(.23,-.26),(.8,0),(.23,.23),(0,1),(-.23,.23),(-.8,0),(-.23,-.26)]
        self.poly(color or LIGHT, [(x+r*u, y+r*v) for u, v in p], 1.1)
        self.poly(LIGHT, ellipse(x, y, r*.18, r*.18), 0)

    def crystal(self, x, y, w, h, color=None):
        self.poly(color or self.mid, [(x,y-h),(x+w,y),(x,y+h),(x-w,y)])
        self.poly(self.face, [(x,y-h+1.5),(x,y+1),(x-w+1.2,y)], 0)
        self.poly(self.glow, [(x,y-h+1.5),(x+w-1.2,y),(x,y+1)], 0)

    def arrow(self, a, b, color=None, w=4):
        t = local(a, b)
        self.poly(color or self.glow, [t(0,-w*.53),t(.60,-w*.53),t(.50,-w*1.28),
                                      b,t(.50,w*1.28),t(.60,w*.53),t(0,w*.53)])
        self.line(LIGHT, 1.1, [t(.08,-.3*w),t(.66,-.3*w),t(.89)], 0)

    def chev(self, a, b, w, color=None):
        t = local(a, b)
        self.poly(color or self.trim, [t(0,-w),b,t(0,w),t(.35,0)], 1.5)

    def leaf(self, a, b, w, color=None):
        t = local(a, b)
        self.poly(color or self.mid, bend(a, t(.34,-1.7*w), b)+bend(b, t(.62,1.9*w), a))
        self.poly(self.face, bend(t(.1), t(.41,-1.25*w), t(.88))+[t(.41,-.2)], 0)
        self.line(self.deep, 1.5, [a,t(.69)], 0)

    def sword(self, a, b, w=5, color=None):
        t = local(a, b)
        self.line(self.trim, w*.78, [a,t(.28)], 1)
        self.poly(color or self.face, [t(.22,-w*.87),t(.73,-w*.77),b,
                                       t(.73,w*.77),t(.22,w*.87)])
        self.poly(self.mid, [t(.26),t(.91),t(.72,w*.55),t(.26,w*.57)], 0)
        self.line(SUN, w*.65, [t(.19,-w*1.7),t(.25),t(.19,w*1.7)], 1)
        self.dot(*a, w*.58, self.trim, 1.1)

    def wing(self, a, b, w=13, color=None):
        t = local(a, b)
        self.poly(color or self.face, [t(0),t(.32,-w*.48),t(.76,-w*.28),b,t(.65,w*.27),
                  t(.89,w*.34),t(.48,w*.7),t(.66,w*.8),t(.29,w*1.03),t(0,w*.86)])
        self.line(self.mid, abs(w)*.20, [t(.05,w*.33),t(.35,w*.08),t(.68,w*.03)])

    def flame(self, a, b, w, cold=False):
        t = local(a, b)
        self.poly(WATER if cold else FIRE, [a,t(.37,-w*.74),t(.23,-w),t(.67,-w*.75),
                  t(.5,-w*1.3),t(.91,-w*.73),b,t(.89,w*.57),t(.55,w*1.2),
                  t(.64,w*.54),t(.29,w*.65)])
        self.poly(ICE if cold else SUN, [t(.31),t(.72,-w*.29),t(.61,-w*.65),t(.96),
                  t(.69,w*.51),t(.76,w*.16)], 0)
        self.line(LIGHT, 1.5, [t(.59),t(.9)])

    def bolt(self, a, b, w=7, color=None):
        t = local(a, b)
        self.poly(color or self.glow, [t(0,-w),t(0,w*.5),t(.40,w*1.13),t(.44,-w*.16),
                                      b,t(.56,-w*1.23),t(.57,w*.04)])
        self.line(LIGHT, 1.4, [t(.05),t(.46,w*.54),t(.5,-w*.64),t(.84)])

    def eye(self, x, y, w, color=None):
        self.poly(self.face, bend((x-w,y), (x,y-1.27*w), (x+w,y))
                  + bend((x+w,y), (x,y+1.26*w), (x-w,y)), 2)
        self.dot(x, y, .49*w, color or self.glow, 2)
        self.poly(INK, ellipse(x+.05*w, y, .16*w, .32*w), 0)
        self.dot(x-.16*w, y-.21*w, .12*w, LIGHT, 0)

    def plus(self, x, y, r, color=LIGHT):
        points = [(-.34,-1),(.34,-1),(.34,-.34),(1,-.34),(1,.34),(.34,.34),
                  (.34,1),(-.34,1),(-.34,.34),(-1,.34),(-1,-.34),(-.34,-.34)]
        self.poly(color, [(x+r*u,y+r*v) for u,v in points], 1.7)

    def shield(self, x, y, r):
        points = [(0,-1),(.89,-.66),(.78,.29),(.46,.81),(0,1.14),(-.46,.81),(-.78,.29),(-.89,-.66)]
        self.poly(self.face, [(x+r*u,y+r*v) for u,v in points], 2)
        self.poly(self.mid, [(x+r*u*.76,y+r*v*.78) for u,v in points], 1.1)
        self.poly(self.deep, [(x,y-r*.68),(x+.61*r,y-.44*r),(x+.53*r,y+.22*r),(x,y+.78*r)], 0)

    def impact(self, x=32, y=49, r=23, color=None):
        self.ring(x, y, r, r*.30, color or self.mid)
        self.ring(x, y, r*.60, r*.16, self.glow, width=1.6)
        for side in (-1, 1):
            self.poly(self.face, [(x+side*r*.74,y-2),(x+side*r*1.12,y-13),
                                  (x+side*r*1.04,y-5)], 1)

    def finish(self):
        # Normalize the painted silhouette before filtering. Reserve three full
        # transparent pixels on every edge, including the Lanczos footprint.
        bbox = self.image.getbbox()
        if not bbox or min(bbox) <= 0 or max(bbox) >= self.image.width:
            raise ValueError('Empty or clipped drawing')
        shape = self.image.crop(bbox)
        shape.thumbnail((54*S,54*S), Image.Resampling.LANCZOS)
        canvas = Image.new('RGBA', (64*S,64*S))
        canvas.paste(shape, ((64*S-shape.width)//2,(64*S-shape.height)//2))
        rgb = canvas.convert('RGB')
        light = Image.linear_gradient('L').resize(canvas.size)
        light = light.point(lambda a: round(255-41*(a/255)**1.4))
        rgb = ImageChops.multiply(rgb, light.convert('RGB'))
        rgb.putalpha(canvas.getchannel('A'))
        out = rgb.resize((64,64), Image.Resampling.LANCZOS)
        out.putalpha(out.getchannel('A').point(lambda a: 0 if a <= 5 else a))
        return out


def federation(i, n):
    m, f, t, g, d = i.mid, i.face, i.trim, i.glow, i.deep
    if n == 2:  # Split optical lens and rotating sweep
        i.ring(31,32,23,23,m,13,352,width=4)
        i.poly('#268fa5', [(31,32)] + ellipse(31,32,26,26,282,355))
        i.line(g, 3, [(31,32),(57,29)])
        i.eye(28,35,19)
        i.shine(49,15,7)
    elif n == 3:  # Three short bursts
        for x,y in [(7,32),(12,45),(18,57)]:
            i.line(t,3,[(x,y),(x+12,y-8)],.9)
            p = local((x+13,y-9),(x+35,y-24))
            i.poly(f,[p(0,-4),p(.66,-4),p(1),p(.66,4),p(0,4)])
            i.line(t,3,[p(.21,-3.6),p(.21,3.6)])
        i.shine(56,20,7,SUN)
    elif n == 4:  # Nested sights and a penetrating round
        i.ring(37,26,18,18,f,width=3.6)
        for a,b in [((37,3),(37,14)),((37,38),(37,49)),((14,26),(25,26)),((49,26),(60,26))]:
            i.line(t,4,[a,b],1)
        i.arrow((7,56),(43,20),g,7)
        i.line(f,2,[(5,46),(19,32)],1)
    elif n == 7:
        i.dot(23,35,18,d,2)
        i.ring(23,35,13,13,f,width=5)
        i.dot(23,35,6,t)
        for x in (32,43):
            i.chev((x,30),(x+16,30),19,g if x==43 else t)
        i.line(f,3,[(3,56),(26,56)],1)
    elif n == 8:  # Stabilized siege gun
        i.poly(m,[(18,30),(45,30),(47,42),(57,50),(57,55),(43,55),(33,43),
                  (25,43),(17,55),(5,55),(5,49),(16,40)])
        i.line(t,3,[(10,51),(21,39),(38,39),(51,51)])
        i.line(f,9,[(26,30),(53,10)],1.8)
        i.line(t,13,[(45,16),(54,10)],1.8)
        i.dot(25,30,11,f)
        i.dot(25,30,5,d)
    elif n == 9:
        i.poly(f,[(6,50),(30,27),(29,17),(36,8),(47,6),(38,17),(45,24),
                  (56,14),(55,26),(46,34),(36,34),(15,58),(7,57)])
        i.dot(13,51,3,d)
        i.line(m,2,[(19,45),(33,31)])
        i.plus(46,47,11,g)
        i.shine(13,19,9,SUN)
    elif n == 10:  # Afterburners
        for x,y in [(8,43),(20,56)]:
            i.line(g,4,[(x,y),(x+14,y-14)],1)
        i.poly(f,[(7,24),(28,22),(46,7),(58,5),(54,18),(42,34),(40,57),
                  (30,45),(28,37),(16,35)])
        i.poly(m,[(22,30),(51,12),(33,39)],0)
        i.chev((33,29),(48,15),7,t)
        i.chev((5,57),(18,44),9,g)
    elif n == 11:
        for x,y in [(13,40),(32,33),(51,26)]:
            i.ring(x,y+15,8,3,t,width=2)
            i.poly(m,[(x-6,y-20),(x+6,y-20),(x+4,y-14),(x+6,y-8),
                      (x+4,y+1),(x,y+6),(x-5,y+1),(x-6,y-8),(x-4,y-14)])
            i.line(f,3,[(x-2,y-12),(x-2,y)])
            i.line(t,3,[(x-5,y-5),(x+5,y-5)])
    elif n == 12:
        i.poly(m,[(6,32),(20,14),(36,14),(46,26),(56,29),(47,44),(25,48)])
        i.line(f,4,[(9,32),(23,17),(34,17)])
        for a in (5,35,65,95,125):
            i.ring(32,31,25,20,g,a,a+16,width=2)
        i.eye(30,31,15)
        i.line(t,5,[(9,54),(54,9)],1.5)
    elif n == 13:
        for r in (13,23):
            for a in (-76,15,104,195):
                i.ring(32,32,r,r,f if r==23 else g,a,a+54,width=3.6)
        i.bolt((42,5),(22,58),9,t)
    elif n == 14:
        for x,y in ((13,15),(51,15),(32,11)):
            i.poly(g,ellipse(x,y,9,9)[::11])
        i.shield(32,35,21)
        i.plus(32,34,10,g)
    elif n == 15:
        i.ring(32,39,25,11,g,25,337,-14,2.5)
        for x,y,k in [(32,7,1.2),(13,25,.78),(51,25,.78)]:
            i.poly(f,[(x+k*u,y+k*v) for u,v in [(0,0),(4,10),(11,17),(10,21),(3,18),
                                                   (3,24),(-3,24),(-3,18),(-10,21),(-11,17),(-4,10)]])
            i.line(t,3,[(x,y+10*k),(x,y+18*k)])
    elif n == 16:
        i.line(f,5,[(12,49),(12,23),(24,10),(51,10),(51,40),(40,52)],1.6)
        i.dot(12,49,7,g)
        i.dot(40,52,7,t)
        i.bolt((37,8),(23,54),10,SUN)
    elif n == 17:
        i.impact(color=t)
        i.ring(32,11,19,6,m,width=4)
        i.poly(t,[(23,6),(41,6),(36,38),(41,49),(22,49),(29,38)])
        i.line(LIGHT,5,[(32,7),(32,48)])
        i.shine(32,46,12)
    elif n == 18:
        for y in (15,49):
            i.line(f,7,[(7,y),(57,y)],1.6)
            for x in (12,23,41,52):
                i.line(m,3,[(x,y-3),(x,y+3)])
        i.arrow((21,14),(21,45),t,7)
        i.arrow((43,50),(43,19),g,7)
    else:
        raise KeyError(n)


def arcane(i, n):
    m, f, t, g, d = i.mid, i.face, i.trim, i.glow, i.deep
    if n == 2:
        i.ring(32,32,21,21,t,10,340)
        i.poly(t,[(32,2),(38,21),(53,9),(46,26),(60,32),(43,39),(46,51),
                  (37,43),(32,62),(26,42),(11,54),(18,38),(4,32),(22,25),(15,13)])
        i.eye(32,32,19)
        i.shine(50,12,7)
    elif n == 3:
        i.ring(31,48,25,8,t,width=3)
        i.ring(31,48,16,4,g,width=2)
        for x,y,w in [(13,21,6),(50,28,6),(31,31,11)]:
            i.poly(WATER,[(x+3,y-2*w)] + ellipse(x,y,w,w,325,565))
            i.line(g,3,[(x+1,y-1.1*w),(x-w*.55,y),(x-w*.3,y+w*.54)])
    elif n == 4:
        i.ring(32,32,19,19,m,width=4)
        for j in range(6):
            a = math.radians(60*j-90)
            p = local((32,32),(32+27*math.cos(a),32+27*math.sin(a)))
            i.line(g,3.2,[p(.18),p(1)],1)
            i.line(LIGHT,2.6,[p(.83,-6),p(.58),p(.83,6)],.9)
        i.crystal(32,32,9,11)
    elif n == 5:
        i.ring(32,42,22,9,m)
        for x,y in [(9,31),(55,31),(28,54)]:
            i.line(g,3,[(33,33),((x+31)/2,y-4),(x,y)],1)
            i.dot(x,y,5,t)
        i.bolt((42,6),(29,39),9,SUN)
        i.shine(29,37,8)
    elif n == 6:
        i.ring(31,32,24,24,t)
        for s in (-1,1):
            i.poly(m,[(31+s*x,y) for x,y in [(3,8),(24,19),(20,40),(3,56)]])
            i.line(f,4,[(31+19*s,20),(31+16*s,36),(31+6*s,47)])
        i.crystal(31,27,12,17)
        i.chev((31,36),(31,49),11,t)
    elif n == 7:
        i.ring(44,48,14,6,t)
        i.poly(m,[(26,9),(48,13),(41,31),(58,38),(55,45),(23,45),(22,34),(29,26)])
        i.line(f,4,[(30,12),(42,16),(38,24)])
        i.line(t,3,[(26,42),(54,42)])
        i.bolt((5,29),(47,36),8,SUN)
        i.line(g,3,[(8,16),(22,18)],1)
    elif n == 8:
        i.ring(30,48,23,8,t)
        i.flame((52,5),(21,44),13)
        i.dot(23,40,11,'#9c3536')
        i.shine(24,38,11,SUN)
    elif n == 9:
        i.line(t,5,[(10,54),(23,24)],1.5)
        i.ring(24,21,12,13,m,-25,252,width=4)
        i.crystal(24,18,8,12,JADE)
        i.line(g,4,bend((27,13),(51,4),(47,30)),1)
        i.plus(44,40,13,HEAL)
    elif n == 11:
        i.poly(m,[(5,4),(18,12),(29,12),(38,23),(30,30),(22,24),(23,34),(11,32)])
        i.line(t,3,[(10,14),(16,21),(28,20)])
        i.dot(23,17,2.6,g)
        i.poly(FIRE,[(22,27)]+ellipse(22,27,36,32,-12,90))
        for a,b in [((25,28),(54,27)),((25,29),(45,47)),((25,30),(27,55))]:
            i.flame(a,b,6)
    elif n == 12:
        for x,y in ((15,41),(49,23)):
            i.ring(x,y,9,17,t,tilt=16,width=4)
        i.poly(m,[(13,45),(24,16),(38,32),(49,17),(39,45),(25,34)])
        i.poly(f,[(14,42),(24,19),(25,32)],0)
        i.arrow((16,39),(50,19),g,5)
        i.shine(49,17,8)
    elif n == 13:
        i.ring(32,39,24,13,t)
        i.crystal(32,23,13,18)
        for s in (-1,1):
            i.poly(f,[(32+s*x,y) for x,y in [(25,15),(25,41),(10,53),(2,42),(14,33)]])
            i.line(m,3,[(32+20*s,31),(32+20*s,38),(32+9*s,46)])
        i.dot(32,40,7,t)
    elif n == 14:
        i.ring(32,42,26,10,m,width=4)
        i.ring(32,38,22,28,t,184,356,width=3)
        for x,y,k in [(15,38,10),(49,38,10),(32,26,14)]:
            i.shield(x,y,k)
            i.chev((x,y-5),(x,y+5),k*.66,g)
            i.line(LIGHT,2,[(x-k*.76,y-k*.56),(x,y-k*.90),(x+k*.76,y-k*.56)])
    elif n == 15:
        i.poly(d,[(5,42),(27,13),(58,28),(42,56)])
        for j in range(4):
            i.line(f,2,bend((5+j*7,42-j*9),(31,33),(42+j*5,56-j*9)))
            i.line(t,2,bend((5+j*12,42+j*4),(31,36),(26+j*10,14+j*4)))
        i.chev((31,10),(31,26),13,g)
        i.chev((31,23),(31,39),13,g)
    elif n == 17:
        i.ring(31,49,24,7,t)
        for x,y,r in [(12,24,5),(33,17,5),(50,35,5),(31,40,10),(13,46,4)]:
            i.poly(m,[(x-r,y-2),(x+r*1.5,y-r*2.8),(x+r,y+1)])
            i.line(g,2,[(x+1,y-3),(x+r*1.27,y-r*2.25)])
            i.dot(x,y,r,t)
        i.shine(31,40,8)
    else:
        raise KeyError(n)


def taixu(i, n):
    m, f, t, g, d = i.mid, i.face, i.trim, i.glow, i.deep
    if n == 2:
        i.ring(31,32,22,21,m,80,307,width=4)
        i.ring(41,20,11,9,g,-245,30,width=3)
        i.ring(23,43,10,9,f,-85,202,width=3.5)
        i.eye(32,31,21)
        i.dot(43,18,4,t)
    elif n == 3:
        i.line(g,4,[(11,41),(46,6)],1)
        i.line(m,4,[(25,54),(57,22)],1)
        i.sword((10,55),(55,8),6)
        for x in (28,38,48):
            i.line(t,2,[(x-3,64-x-4),(x+3,64-x+3)],.6)
    elif n == 4:
        i.shield(32,30,23)
        i.poly(INK,[(31,5),(42,6),(32,25),(41,24),(23,52),(30,31),(20,33)])
        i.line(SUN,3,[(37,9),(27,28),(36,27),(25,48)])
        i.poly(t,[(45,34),(58,39),(49,48)])
        i.poly(f,[(8,24),(3,13),(13,17)])
    elif n == 5:
        i.wing((32,25),(5,10),-15)
        i.wing((32,25),(59,10),15)
        i.ring(32,33,20,7,t,tilt=-22,width=4)
        i.ring(32,33,20,7,t,tilt=22,width=4)
        i.bolt((35,15),(29,56),7,SUN)
    elif n == 6:
        i.shield(32,31,22)
        i.ring(32,31,28,10,SUN,tilt=-33,width=3.5)
        i.dot(17,49,7,HOT)
        i.plus(32,30,10,SUN)
    elif n == 7:
        for x in (6,18):
            i.chev((x,32),(x+15,32),19,g)
        i.sword((24,32),(56,32),5.5)
        i.shine(53,32,10,SUN)
    elif n == 8:
        i.ring(32,49,24,8,m,width=4)
        for x,y in ((13,15),(50,14),(32,7)):
            i.sword((x,y),(x,47 if x!=32 else 54),4.3)
    elif n == 9:
        i.poly(t,[(18,6),(32,6),(29,19),(21,19)])
        i.poly(m,[(15,16),(34,16),(30,25),(39,37),(34,52),(15,52),(9,37),(19,25)])
        i.line(SUN,3,[(15,18),(34,18)])
        i.dot(24,37,9,SUN)
        i.line(f,3,bend((30,31),(36,14),(50,20)),.8)
        i.plus(48,23,11,HEAL)
    elif n == 10:
        i.wing((18,30),(54,7),18)
        i.ring(27,34,22,14,g,10,299,-36,4)
        i.ring(15,42,10,7,f,5,322,width=3)
        i.shield(44,42,12)
        i.chev((44,37),(44,46),7,SUN)
    elif n == 11:
        i.poly(m,[(4,20),(13,25),(23,23),(31,19),(26,34),(31,48),(20,44),(6,45)])
        i.line(f,5,[(8,17),(11,30),(10,45)],1)
        for y in (22,33,44):
            i.line(SUN,3,[(23,y),(48,y)],1)
            i.dot(23,y,5,t)
        i.chev((42,33),(60,33),17,g)
    elif n == 12:
        i.poly(d,[(9,47),(23,23),(39,23),(32,44),(49,51),(29,56)])
        i.poly(m,[(5,24),(21,16),(29,7),(55,25),(34,29)])
        i.line(f,3,[(6,24),(33,29),(54,25)])
        i.line(t,3,bend((23,26),(10,42),(4,34)))
        i.line(g,4,[(17,50),(52,15)],1)
        for y in (32,40,48):
            i.line(f,2.4,[(48,y),(57,y)],.9)
    elif n == 13:
        i.ring(32,32,21,21,m)
        for a in ((32,6),(56,22),(47,53),(17,53),(8,22)):
            i.sword(a,(32,32),3.6)
        i.shine(32,32,10,SUN)
    elif n == 14:
        for s in (-1,1):
            i.sword((32+s*5,46),(32+s*27,18),4)
            i.sword((32+s*3,37),(32+s*17,6),4)
        i.crystal(32,36,10,20,t)
        i.shine(32,29,9,SUN)
    elif n == 15:
        i.poly(m,[(10,7),(23,13),(35,8),(31,19),(41,25),(32,31),(18,25),(15,36),(8,32)])
        i.dot(23,17,3,SUN)
        i.poly(g,[(22,26)]+ellipse(22,26,36,33,-8,98))
        for x,y,r in ((49,31,8),(40,44,10),(22,51,7)):
            i.ring(x,y,r,r,m,-100,200,width=3.5)
            i.dot(x,y,3,LIGHT)
        i.chev((38,35),(38,48),9,t)
    elif n == 16:
        i.ring(32,32,23,23,m,-66,246,width=4)
        i.poly(d,[(32,9),(11,45),(53,45)])
        i.line(g,3,[(32,9),(11,45),(53,45),(32,9)])
        for x,y in ((32,9),(11,45),(53,45)):
            i.dot(x,y,7,f)
            i.dot(x,y,3,t)
        i.crystal(32,34,7,11)
    elif n == 17:
        i.impact(color=t)
        for x,y,r in [(16,16,9),(31,13,12),(47,17,9)]:
            i.dot(x,y,r,m)
        i.line(g,4,[(9,21),(55,21)])
        i.bolt((35,14),(25,51),9,SUN)
        i.bolt((51,22),(42,47),4,f)
        i.shine(26,49,8)
    else:
        raise KeyError(n)


def emerald(i, n):
    m, f, t, g, d = i.mid, i.face, i.trim, i.glow, i.deep
    if n == 2:
        i.ring(31,35,21,18,t,3,172)
        i.wing((27,24),(5,7),-15)
        i.wing((35,24),(59,7),15)
        i.eye(32,33,21,t)
        i.poly(t,[(25,40),(39,40),(30,59),(30,49)])
    elif n == 3:
        i.leaf((9,50),(5,20),7)
        i.leaf((12,51),(43,58),7)
        for a,b in [((13,46),(40,6)),((16,49),(57,23))]:
            i.line(d,4,[a,b],1)
            i.line(t,2,[a,b])
            p = local(a,b)
            i.poly(f,[p(0),p(.06,-5),p(.29,-5),p(.20),p(.29,5),p(.06,5)])
            i.chev(p(.61),b,7,LIGHT)
    elif n == 4:
        for x in (6,22,42,58):
            i.line(t,4,[(32,25),(32,39),((x+32)/2,48),(x,54)],1.5)
        i.shield(32,23,18)
        i.leaf((30,34),(38,10),8)
    elif n == 6:
        for s in (-1,1):
            i.ring(32,32,25,23,t,-43 if s==1 else 137,43 if s==1 else 223,width=3.5)
            i.ring(32,32,19,18,f,-32 if s==1 else 148,32 if s==1 else 212)
        i.poly(d,[(16,43),(25,29),(38,29),(47,43),(44,50),(32,47),(20,50)])
        i.line(t,3,[(20,43),(28,34),(36,34),(42,43)])
        for x,y in ((17,21),(27,14),(38,14),(47,21)):
            i.poly(t,ellipse(x,y,4,6,tilt=(x-32)*1.1))
    elif n == 7:
        i.line(d,6,[(7,48),(52,16)],1.5)
        i.line(t,3,[(7,48),(52,16)])
        i.poly(f,[(30,22),(58,7),(42,33),(35,31)])
        i.shine(50,14,9,SUN)
        for x in (13,29):
            i.chev((x,45),(x+18,35),12,t)
    elif n == 9:
        i.poly(d,[(9,35),(9,26),(26,10),(43,27),(43,39),(35,43),(35,32),(21,32),(21,43)])
        i.poly(m,[(4,28),(24,6),(47,28),(35,26),(24,30),(15,26)])
        i.line(f,3,[(7,25),(24,10),(44,26)])
        i.line(t,5,[(13,29),(35,29)],1)
        i.dot(34,29,4,f)
        i.line(t,4,[(7,45),(35,45),(44,40)],1)
        i.dot(14,49,6,t)
        i.dot(33,49,6,t)
        i.arrow((52,51),(52,13),g,7)
    elif n == 10:
        i.ring(30,32,24,17,t,18,306,-30,4)
        i.wing((22,23),(49,5),14)
        i.shield(36,34,16)
        i.plus(36,34,7,g)
        i.chev((52,31),(47,46),7,t)
    elif n == 11:
        i.impact(color=t)
        i.wing((29,23),(5,5),-18)
        i.wing((35,23),(59,5),18)
        i.bolt((34,13),(29,51),9,SUN)
    elif n == 13:
        i.poly(d,[(25,7),(42,7),(39,32),(52,41),(49,51),(22,51)])
        i.line(t,4,[(24,10),(42,10)])
        i.ring(31,37,22,7,m,0,360,-14,5)
        i.ring(31,26,19,6,f,10,346,14,4)
        i.leaf((15,24),(7,6),6)
        i.leaf((45,33),(58,15),7)
        i.line(g,3,[(10,32),(17,40),(30,42)])
    elif n == 14:
        i.impact(color=t)
        i.poly(d,[(15,13),(40,9),(42,28),(51,38),(45,46),(18,46),(13,38),(19,29)])
        i.line(t,5,[(17,27),(41,22)])
        for x in (19,30,41):
            i.poly(f,[(x-4,44),(x-3,36),(x,33),(x+4,37),(x+5,44)])
        i.ring(28,9,18,5,SUN,width=2)
        i.shine(45,9,6)
    elif n == 15:
        i.line(t,6,[(11,54),(27,44),(32,26),(39,44),(53,54)],1)
        for x,y,r in [(17,25,12),(46,25,12),(32,17,15)]:
            i.dot(x,y,r,m)
        i.plus(32,28,12,HEAL)
        i.ring(32,44,26,9,f,3,177)
    elif n == 17:
        for a in ((6,21),(19,7),(45,7),(58,21),(7,46),(57,46)):
            i.leaf((32,48),a,9)
        i.shield(32,35,18)
        i.plus(32,32,10,HEAL)
        i.chev((32,44),(32,56),11,t)
    else:
        raise KeyError(n)


def night(i, n):
    m, f, t, g, d = i.mid, i.face, i.trim, i.glow, i.deep
    if n == 2:
        i.poly(d,[(9,49),(12,23),(32,5),(53,23),(56,49)])
        for x in (10,23,41,54):
            i.line(f,3,[(x,45),(x,25),(32,6)],1)
        i.eye(32,32,20)
        i.flame((32,39),(32,59),6,True)
    elif n == 4:
        i.shield(29,33,21)
        i.poly(INK,[(33,12),(38,24),(28,31),(33,42),(24,55),(26,37),(19,27)])
        i.line(g,3,[(31,14),(23,28),(31,36),(24,50)])
        i.arrow((7,52),(56,8),f,7)
        i.shine(43,20,8,ICE)
    elif n == 5:
        for sign in (-1,1):
            i.poly(m,[(32+sign*x,y) for x,y in [(0,28),(9,14),(27,8),(20,23),(23,34),(9,32),(6,42)]])
            i.line(f,3,[(32,30),(32+sign*10,18),(32+sign*26,10)])
            i.line(g,4,[(32+sign*12,18),(32+sign*18,35)],1)
        i.ring(32,34,8,10,t,width=4)
        i.chev((32,40),(32,56),16,g)
    elif n == 6:
        i.shield(32,30,23)
        for side in (-1,1):
            for y in (15,24,33):
                i.line(f,3,[(32+side*21,y),(32+side*17,y+7),(32+side*10,y+9)],1)
        i.plus(32,27,8,g)
        i.flame((32,36),(32,57),5,True)
    elif n == 7:
        i.poly(m,[(4,39),(15,24),(10,22),(31,15),(37,8),(42,18),(52,33),
                  (45,39),(34,29),(28,44),(36,53),(10,52),(21,34)])
        i.line(f,4,[(24,23),(37,19),(48,33)])
        i.dot(37,24,3,g)
        i.line(g,3,[(4,45),(23,45)],1)
        i.line(f,2,[(9,34),(21,22),(18,19),(31,13)])
        i.line(g,2.5,[(5,52),(31,52)],1)
        i.shine(53,35,10,SUN)
    elif n == 9:
        i.line(t,4,[(42,54),(42,13)],1.4)
        i.ring(43,16,10,11,f,160,437,width=3)
        i.flame((43,9),(43,24),5,True)
        i.poly(m,[(8,36),(16,28),(25,36),(23,51),(10,51)])
        i.line(f,3,[(7,35),(26,35)],1)
        i.flame((16,38),(16,50),5,True)
        i.arrow((21,27),(34,15),g,5)
    elif n == 10:
        for side in (-1,1):
            i.poly(m,[(32+side*x,y) for x,y in [(0,28),(12,14),(27,10),(19,26),(25,37),(11,33),(6,44)]])
            i.line(f,3,[(32,31),(32+side*13,18),(32+side*23,13)])
            i.line(g,3,[(32+side*15,33),(32+side*12,48)],1)
        for y in (4,21):
            i.chev((32,y+18),(32,y),12,g)
    elif n == 11:
        i.ring(32,44,24,9,g)
        i.poly(d,[(5,40),(18,25),(32,10),(46,25),(59,40),(32,49)])
        for x in (15,32,49):
            i.line(m,3,[(x,11),(x,24)])
        i.line(f,5,bend((11,25),(32,45),(53,25)),1.2)
        for x,y in ((19,31),(32,35),(45,31)):
            i.line(f,3,[(x,y),(x+(x-32)*.28,y+8)],1)
    elif n == 12:
        i.poly(m,[(6,52),(15,35),(19,13),(32,4),(45,13),(50,33),(58,53),(42,49),
                  (32,57),(24,47)])
        i.poly(d,[(18,26),(32,11),(46,26),(32,41)])
        i.line(g,2.8,[(23,23),(29,26)])
        i.line(g,2.8,[(41,23),(35,26)])
        for x in (9,20,31,42):
            i.line(f,3,[(x,53-x*.53),(x+7,49-x*.53)],1)
        i.line(g,3,[(16,48),(47,15)],1)
    elif n == 13:
        i.ring(31,45,24,10,m,width=4)
        i.sword((10,43),(32,17),6)
        i.poly(f,[(27,20),(34,10),(58,31),(40,29)])
        i.line(g,2,[(32,18),(43,23)])
        i.chev((44,35),(44,52),11,g)
    elif n == 14:
        i.impact(color=g)
        for x,sign in ((24,-1),(40,1)):
            i.line(f,8,[(x,38),(x+sign*9,20)],1.5)
            for dx in (-4,4):
                i.dot(x+sign*9+dx,20,5,f)
            i.poly(f,[(x-5,35),(x+5,36),(x+sign*4,46)])
        i.ring(31,10,19,6,SUN,width=2.5)
        i.shine(48,9,7)
    elif n == 15:
        i.poly(f,[(8,4),(18,11),(30,10),(41,24),(34,30),(23,24),(22,32),(10,25)])
        i.poly(d,[(16,13),(27,15),(25,22),(17,20)])
        i.dot(22,17,2.8,g)
        i.poly(m,[(22,26)]+ellipse(22,26,36,32,-12,100))
        for a,b in [((28,27),(56,26)),((24,29),(44,46)),((24,31),(24,55))]:
            i.flame(a,b,6,True)
        i.ring(22,26,35,31,f,-5,90,width=2)
    elif n == 16:
        i.poly(m,[(6,30),(21,27),(32,33),(46,27),(58,30),(56,52),(42,49),(32,54),(20,49),(8,52)])
        i.line(f,3,[(9,32),(20,31),(32,37),(45,31),(55,32)])
        i.line(f,3,[(32,37),(32,51)])
        i.poly(d,[(20,15),(32,5),(44,15),(41,34),(23,34)])
        i.line(f,3,[(19,15),(45,15)],1)
        i.flame((32,15),(32,34),7,True)
        i.chev((44,35),(54,40),6,g)
    elif n == 17:
        for j in range(5):
            x,y = 8+j*12,24-4*j
            i.poly(m,[(x-5,y+17),(x-5,y+4),(x,y-1),(x+5,y+4),(x+5,y+17)])
            i.line(f,2,[(x-5,y+5),(x,y),(x+5,y+5)])
            i.flame((x,y+5),(x,y+14),3,True)
        for x in (15,31):
            i.chev((x,44),(x+19,44),14,g if x==31 else f)
    else:
        raise KeyError(n)


PAINTERS = {'FED': federation, 'ARC': arcane, 'TAI': taixu, 'EMR': emerald, 'NGT': night}


def read_table(name):
    with (DATA / (name+'.csv')).open(encoding='utf-8-sig', newline='') as stream:
        rows = list(csv.DictReader(stream))
    keyed = {row['AbilityId']: row for row in rows}
    if len(keyed) != len(rows):
        raise ValueError(f'Duplicate ability in {name}')
    return keyed


def proof(items, size, gray, directory):
    cols, step, row = 8, size+22, size+22
    sheet = Image.new('RGB', (cols*step, 10*row), '#162434')
    draw = ImageDraw.Draw(sheet)
    for j, faction in enumerate(PAINTERS):
        keys = [key for key in items if key.startswith(faction)]
        for index, key in enumerate(keys):
            img = items[key].resize((size, size), Image.Resampling.LANCZOS)
            x, y = index%cols*step, (2*j+index//cols)*row
            sheet.paste(img, (x+11, y+2), img)
            draw.text((x+step/2, y+size+8), key, '#c1cad6', anchor='mm', font_size=10)
    if gray:
        sheet = ImageOps.grayscale(sheet)
    sheet.save(directory / f'AbilityIcons{size}{"Gray" if gray else ""}.png')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--review', type=Path, help='Directory for optional review sheets and audit')
    args = parser.parse_args()
    abilities, effects = read_table('Abilities'), read_table('EffectBriefs')
    if abilities.keys() != effects.keys() or not AUTOMATIC.issubset(abilities):
        raise ValueError('Ability tables and passive list disagree')
    items, hashes, check = {}, set(), []
    for key, row in abilities.items():
        if key in AUTOMATIC:
            continue
        if any(row[field] != effects[key][field] for field in ('OwnerId','NameZh','CivilizationId')):
            raise ValueError(f'Conflicting brief for {key}')
        faction = row['CivilizationId']
        number = int(key.removeprefix(faction+'_A'))
        if key != f'{faction}_A{number:02d}':
            raise ValueError(f'Invalid ID {key}')
        icon = Icon(faction)
        PAINTERS[faction](icon, number)
        image = icon.finish()
        x1,y1,x2,y2 = image.getbbox()
        margin = min(x1,y1,64-x2,64-y2)
        digest = hashlib.sha256(image.tobytes()).hexdigest()
        if margin < 3 or digest in hashes or image.getchannel('A').getextrema() != (0,255):
            raise ValueError(f'Invalid silhouette or duplicate {key}')
        hashes.add(digest)
        items[key] = image
        check.append((key,row['NameZh'],effects[key]['LowFxCueZh'],margin,digest))
    if len(items) != 71:
        raise ValueError('Reconcile expected roster with command coverage')
    info = PngImagePlugin.PngInfo()
    info.add(b'sRGB', bytes([0]))
    for key, image in items.items():
        path = ICONS / key[:3] / (key+'_Icon.png')
        path.parent.mkdir(parents=True, exist_ok=True)
        image.save(path, pnginfo=info, compress_level=9)
        with Image.open(path) as saved:
            if (saved.size != (64,64) or saved.mode != 'RGBA' or saved.info.get('srgb') != 0
                    or saved.tobytes() != image.tobytes()):
                raise ValueError(f'Bad PNG export {path}')
    if args.review:
        args.review.mkdir(exist_ok=True, parents=True)
        for size, gray in [(64,False),(32,False),(32,True)]:
            proof(items, size, gray, args.review)
        with (args.review / 'AbilityIconAudit.csv').open('w', newline='', encoding='utf-8-sig') as log:
            writer = csv.writer(log)
            writer.writerow(['AbilityId','NameZh','LowFxCueZh','MinMarginPx','RgbaSha256'])
            writer.writerows(check)
    print(f'Validated {len(items)} unique 64x64 sRGB RGBA textures, margin >= {min(q[3] for q in check)}px')


if __name__ == '__main__':
    main()
