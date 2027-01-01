"""Draw the 60 original Garden of Realms research emblems using Pillow.

Run python ArtSource/Tools/draw_research_icons.py to regenerate from source.
Optional --review DIR produces 64 and 32 px proofs, a luminance proof and a
per-file verification log. No fonts, downloaded images or random input.
"""

import argparse
import csv
import hashlib
import math
from pathlib import Path

from PIL import Image, ImageDraw, ImageFilter, ImageOps, PngImagePlugin

ROOT = Path(__file__).resolve().parents[2]
S = 8
# Structure, facing, highlight, trim, energy, deep enamel.
PALETTES = {
    "FED": ("#435e74", "#c9d9df", "#faffff", "#ff983d", "#55eafa", "#193549"),
    "ARC": ("#5e4a98", "#a587e8", "#fff5dd", "#edbd69", "#8bf5ff", "#342759"),
    "TAI": ("#307367", "#86d9c2", "#fff6db", "#f5c66e", "#c3ffef", "#173f40"),
    "EMR": ("#537635", "#a5d76d", "#fff3c9", "#ffc05b", "#c4ff90", "#603c2a"),
    "NGT": ("#494564", "#d4c6a7", "#fff1cf", "#ac765d", "#64d6ff", "#242037"),
}
INK = "#091522"
GOLD = "#ffd16e"
FIRE = "#f86939"
RED = "#c65040"


def coord(points):
    return [(round(x * S), round(y * S)) for x, y in points]


def arc(x, y, rx, ry, start=0, end=360, tilt=0):
    a = math.radians(tilt)
    c, s = math.cos(a), math.sin(a)
    result = []
    for i in range(65):
        t = math.radians(start + (end - start) * i / 64)
        dx, dy = rx * math.cos(t), ry * math.sin(t)
        result.append((x + c * dx - s * dy, y + s * dx + c * dy))
    return result


def curve(a, b, c):
    return [tuple((1-t)**2 * j + 2*t*(1-t)*k + t*t*l for j, k, l in zip(a, b, c))
            for t in (i / 24 for i in range(25))]


class Emblem:
    def __init__(self, faction):
        self.shade, self.face, self.hi, self.trim, self.glow, self.deep = PALETTES[faction]
        self.image = Image.new("RGBA", (64*S, 64*S))
        self.pen = ImageDraw.Draw(self.image)

    def line(self, color, width, points, rim=0):
        xy = coord(points)
        if rim:
            self.pen.line(xy, INK, round((width + rim * 2) * S), joint="curve")
        self.pen.line(xy, color, round(width * S), joint="curve")

    def poly(self, color, points, edge=1.6, outline=INK):
        xy = coord(points)
        self.pen.polygon(xy, color)
        if edge:
            self.pen.line(xy + xy[:1], outline, round(edge * S), joint="curve")

    def orb(self, x, y, r, col=None, edge=1.5):
        self.poly(col or self.glow, arc(x, y, r, r), edge)
        if r >= 4:
            self.poly(self.hi, arc(x-r*.29, y-r*.34, r*.36, r*.26, tilt=-32), 0)

    def cut(self, x, y, w, h, col, bevel=3):
        d = min(w*.32, h*.32, bevel)
        self.poly(col, [(x+d,y),(x+w-d,y),(x+w,y+d),(x+w,y+h-d),(x+w-d,y+h),
                        (x+d,y+h),(x,y+h-d),(x,y+d)])
        self.line(self.hi, 1.25, [(x+1,y+d),(x+d,y+1),(x+w-d,y+1)])

    def crystal(self, x, y, r, color=None):
        # A split, sloping crown shared across the five economic lines.
        fill = color or self.glow
        self.poly(self.shade, [(x,y-r),(x+r*.65,y-r*.3),(x+r*.52,y+r*.5),
                               (x,y+r),(x-r*.68,y+r*.28),(x-r*.6,y-r*.5)], 2)
        self.poly(fill, [(x,y-r),(x+r*.65,y-r*.3),(x,y-r*.12),(x-r*.6,y-r*.5)], 0)
        self.poly(fill, [(x,y-r*.12),(x,y+r),(x-r*.68,y+r*.28),(x-r*.6,y-r*.5)], 0)
        self.poly(self.hi, [(x,y-r),(x,y-r*.12),(x-r*.6,y-r*.5)], 0)
        self.line(self.hi, 1.2, [(x+r*.54,y-r*.25),(x+r*.45,y+r*.46),(x,y+r*.91)])

    def flare(self, x, y, r, col=None):
        points = []
        for i in range(8):
            angle = i * math.pi / 4
            length = r if i % 2 == 0 else r*.31
            points.append((x+math.cos(angle)*length*.81, y+math.sin(angle)*length))
        self.poly(col or self.hi, points, 1)
        if r > 7:
            self.orb(x, y, r*.19, self.hi, 0)

    def shield(self, x=30, y=29, r=22, color=None):
        def shape(k):
            return [(x+dx*k*r,y+dy*k*r) for dx,dy in [
                (0,-1),(.86,-.65),(.73,.26),(.48,.67),(0,1.04),(-.48,.67),(-.73,.26),(-.86,-.65)]]
        self.poly(color or self.face, shape(1), 2.1)
        self.poly(self.deep, shape(.8), 0)
        self.poly(self.shade, shape(.76)[:5], 0)
        self.line(self.hi, 1.8, [shape(.94)[-1],shape(.94)[0],shape(.94)[1]])

    def bolt(self, x, y, r, col=None):
        self.poly(col or self.glow, [(x+r*dx,y+r*dy) for dx,dy in
                  [(.13,-1),(-.64,.15),(-.08,.15),(-.38,1),(.65,-.19),(.11,-.19),(.55,-1)]])
        self.line(self.hi, 1.2, [(x+.18*r,y-.91*r),(x-.44*r,y+.05*r),(x-.03*r,y+.05*r)])

    def drop(self, x, y, r, col=None):
        pts = curve((x,y-r),(x-r*1.36,y+.44*r),(x-.44*r,y+.87*r))
        pts += curve(pts[-1],(x,y+1.14*r),(x+.44*r,y+.87*r))
        pts += curve(pts[-1],(x+1.36*r,y+.44*r),(x,y-r))
        self.poly(col or self.glow, pts)
        self.line(self.hi, 1.9, curve((x-.16*r,y-.34*r),(x-.85*r,y+.52*r),(x-.25*r,y+.58*r)))

    def blade(self, start, tip, w, col=None, guard=True):
        x, y = start
        dx, dy = tip[0]-x, tip[1]-y
        length = math.hypot(dx,dy)
        def at(k, off):
            return (x + dx*k - dy/length*w*off, y + dy*k + dx/length*w*off)
        self.poly(col or self.face, [at(0,-.91),at(.72,-1),tip,at(.72,1),at(0,.91)], 2)
        self.poly(self.hi, [at(.02,-.74),at(.74,-.8),tip,at(0,0)], 0)
        if guard:
            self.line(self.trim, w*.82, [at(-.25,0),at(0,0)], 1.3)
            self.poly(self.trim, [at(.11,-2),at(0,-1.45),at(0,1.45),at(.11,2),
                                  at(.09,.44),at(.14,0),at(.09,-.44)], 1.4)
            self.orb(x,y,w*.61,self.deep,1)

    def wing(self, sign, curve_y=0):
        self.poly(self.face, [(30+sign*dx,y+curve_y) for dx,y in
                 [(5,21),(15,15),(26,6),(24,19),(19,24),(23,22),(18,34),(7,40)]], 2)
        self.line(self.hi, 2, [(30+sign*10,27+curve_y),(30+sign*19,19+curve_y),(30+sign*24,10+curve_y)])

    def federation(self, n):
        p, l, box, orb = self.poly, self.line, self.cut, self.orb
        s, f, h, a, g, d = self.shade, self.face, self.hi, self.trim, self.glow, self.deep
        if n <= 3:
            # Port cranes, segmented storage, extraction jaws.
            if n == 1:
                l(s, 9, [(10,48),(13,23),(29,9),(48,12),(48,19)], 1.8)
                l(f, 5, [(9,45),(12,22),(28,8),(46,11)], .7)
                box(5,43,25,10,s)
                orb(13,23,6,a)
                l(a, 3.5, [(39,27),(39,20),(44,17),(52,17),(56,21),(56,27)], 1.5)
                self.crystal(47,33,10)
                for y in (34,41):
                    l(h, 2.8, [(22,y),(33,y)], 1)
            if n == 2:
                for x, y in ((15,23),(30,16),(45,22)):
                    self.crystal(x,y,11)
                box(6,22,49,26,d,5)
                for x in (9,25,41):
                    box(x,25,11,20,f)
                    l(s, 3, [(x+5,30),(x+5,41)])
                box(6,34,49,7,a)
            if n == 3:
                self.crystal(30,18,13)
                for k in (-1,1):
                    p(f, [(30+k*x,y) for x,y in [(12,12),(22,12),(24,29),(11,40),(4,39),(4,32),(13,25)]])
                    l(a, 4, [(30+18*k,18),(30+18*k,27),(30+7*k,35)], .8)
                box(21,31,18,8,s)
                self.drop(30,47,7)
        elif n <= 6:
            # Straight parallel rails and a hot muzzle.
            if n == 4:
                box(6,20,21,24,s)
                for y in (18,33):
                    box(13,y,28,10,f)
                    box(30,y,9,10,a)
                l(g, 3, [(7,32),(17,32),(22,23),(26,38),(31,30),(43,30)],1)
                self.flare(49,29,12,a)
            if n == 5:
                for dx in (-5,5):
                    self.blade((18+dx,44+dx),(45+dx,17+dx),4,f,False)
                p(a, [(7,38),(15,30),(30,45),(22,53)], 2)
                l(g, 3, [(21,38),(43,16)],.8)
                for t in (0,90,180,270):
                    l(a, 3.1, arc(43,17,11,11,t+12,t+77),1)
                orb(43,17,3,g)
            if n == 6:
                for k in (0,90,180,270):
                    l(f, 4.6, arc(30,29,20,20,k+13,k+76),1.5)
                    ang = math.radians(k)
                    l(a, 3.6, [(30+r*math.cos(ang),29+r*math.sin(ang)) for r in (12,25)],1)
                l(g, 2.3, arc(30,29,11,11),1)
                orb(30,29,5,a)
        elif n <= 9:
            self.shield(color=a)
            if n == 7:
                for x, y in ((21,21),(37,21),(29,35)):
                    p(f, arc(x,y,8,8)[::11],1.4)
                    l(h, 2, [(x-5,y-3),(x-2,y-6),(x+3,y-6)])
            if n == 8:
                box(8,23,44,19,f)
                box(16,15,28,15,s)
                box(19,19,22,6,g)
                box(23,33,14,12,d)
                for x in (12,42):
                    l(a, 4, [(x,31),(x+6,31)],1)
            if n == 9:
                l(g, 2.3, [(12,24),(30,12),(49,24),(30,40),(12,24),(49,24)], .8)
                l(g, 2.3, [(30,12),(30,40)], .8)
                for x,y in ((12,24),(30,12),(49,24),(30,40)):
                    orb(x,y,4.6,f)
                self.flare(30,24,10,h)
        else:
            # Orange contacts, vertical power trace.
            if n == 10:
                for x in (7,39):
                    box(x,11,14,36,s)
                    for y in (16,25,34):
                        box(x-2,y,18,6,f)
                self.bolt(30,29,23,a)
            if n == 11:
                for y in (10,30):
                    box(6,y,40,15,s)
                    for x in (14,25,36):
                        orb(x,y+8,4.2,f)
                    p(a, [(41,y-2),(55,y+8),(41,y+18),(43,y+8)])
                l(g, 3.2, [(8,27),(35,27)], .9)
            if n == 12:
                l(a, 3.5, arc(30,28,27,10,0,360,-35),1.4)
                orb(30,28,18,s,2)
                l(f, 3.2, arc(30,28,16,16))
                l(g, 3.3, [(30,15),(30,28),(40,34)],.8)
                orb(30,28,4,a)
                box(43,7,12,8,f)
                l(a, 3, arc(30,28,28,10,0,174,-35),.8)

    def arcane(self, n):
        p, l, orb = self.poly, self.line, self.orb
        s, f, h, a, g, d = self.shade, self.face, self.hi, self.trim, self.glow, self.deep
        def ring(rx, ry, tilt):
            l(a, 3, arc(30,28,rx,ry,0,360,tilt),1.2)
        if n == 1:
            ring(26,11,-25)
            self.crystal(30,27,18,f)
            l(a, 3, arc(30,28,26,11,9,162,-25),1.1)
            self.flare(47,11,7,g)
        elif n == 2:
            for k in (-1,1):
                self.wing(k)
            p(s, [(11,27),(30,20),(49,27),(46,42),(30,49),(14,42)],2,a)
            p(f, [(12,27),(30,34),(49,27),(30,20)],1.2)
            self.crystal(30,19,13)
            l(a, 2, [(30,34),(30,47)])
            l(g, 2, [(18,52),(37,52)],1)
        elif n == 3:
            ring(24,15,-36)
            p(d, [(22,11),(38,11),(36,23),(50,39),(43,48),(16,48),(10,39),(24,23)],2,a)
            p(f, [(19,32),(40,30),(48,39),(42,46),(18,46),(12,39)],0)
            self.crystal(29,36,9)
            l(a,4,[(20,12),(40,12)],1)
            self.flare(46,14,10)
        elif n <= 6:
            # Brass casting sigil, marked by a crystal at its apex.
            l(a,3.5,arc(30,29,21,21,18,344),1.2)
            self.crystal(30,11,6,f)
            if n == 4:
                for x,y,r in ((14,33,9),(30,29,13),(46,33,9)):
                    self.drop(x,y,r)
                l(f,3,arc(30,22,24,8,196,342),1.1)
            if n == 5:
                p(s, [(8,16),(21,13),(30,21),(39,13),(52,16),(47,29),(41,31),(37,46),
                      (23,46),(19,31),(13,29)],2,a)
                l(f,4,[(13,21),(30,33),(47,21)],1)
                self.crystal(30,29,11)
                l(a,2,[(22,38),(30,44),(38,38)])
            if n == 6:
                for k in (-1,1):
                    l(f,4,[(30+8*k,17),(30+19*k,22),(30+19*k,37),(30+8*k,43)],1.2)
                p(s, [(30,14),(43,29),(30,46),(17,29)],2,a)
                l(g,3,[(27,40),(27,24),(33,19),(33,34),(27,34)],1)
                self.flare(47,23,6)
        elif n <= 9:
            self.shield(color=a)
            if n == 7:
                for k in (-1,1):
                    l(f,3,arc(30,26,24,18,110 if k<0 else -70,250 if k<0 else 70),1.2)
                self.flare(30,26,14,g)
            if n == 8:
                for x,y in ((13,18),(25,11),(37,18)):
                    self.cut(x,y,10,23,f)
                    self.crystal(x+5,y+10,6)
                l(a, 4, [(10,40),(50,40)],1.4)
            if n == 9:
                p(s,arc(30,33,24,20,180,360),2,a)
                l(g,2,arc(30,33,12,20,180,360))
                l(a,3,[(6,34),(54,34)],1)
                self.flare(30,19,12,h)
                self.flare(45,9,6,g)
        else:
            # Diagonal meridian shared by tides, lightning and the meteor.
            ring(21,14,41)
            if n == 10:
                self.drop(30,23,17)
                for k in range(2):
                    y = 34 + k*8
                    l(f if k else h, 3.6, [(7,y),(16,y+4),(29,y-1),(42,y+3),(53,y)],1.1)
            if n == 11:
                for k in (-1,1):
                    for r in (15,22):
                        l(f,2.8,arc(30,29,r,r,139 if k<0 else -41,221 if k<0 else 41),1)
                self.bolt(30,28,21)
            if n == 12:
                p(f, [(11,28),(37,7),(32,18),(53,6),(44,27),(52,23),(31,45)],2)
                l(h,3,[(21,35),(43,15)])
                orb(21,37,13,s,2)
                self.flare(21,36,10,a)
                self.flare(49,35,6,g)

    def taixu(self, n):
        p, l, orb = self.poly, self.line, self.orb
        s, f, h, a, g, d = self.shade, self.face, self.hi, self.trim, self.glow, self.deep
        def jade(r):
            l(s, 6, arc(30,28,r,r,-42,222),1.3)
            l(f, 2.6, arc(30,28,r+1.2,r+1.2,-42,222))
            for sign in (-1,1):
                orb(30+sign*r*.74,28-r*.67,3.2,a)
        def cloud(x,y,k):
            l(h,3.5,[(x-11*k,y+4),(x+k*4,y+4)] + arc(x+4*k,y,5*k,4,90,-184),1)
        if n <= 3:
            if n == 1:
                jade(20)
                self.crystal(30,19,13)
                l(a, 2.6, [(31,26),(29,42)], .7)
                cloud(15,31,-1)
                cloud(42,36,1)
            if n == 2:
                p(f, [(21,7),(30,11),(42,7),(37,19),(48,31),(49,40),(40,48),
                      (19,49),(11,41),(12,31),(23,19)],2)
                p(s,[(37,19),(48,31),(49,40),(40,48),(19,49),(37,40)],0)
                l(RED,4,[(19,18),(41,18)],1)
                l(a,2,[(24,21),(17,34),(15,42)],1)
                self.orb(31,33,11,d,1.2)
                self.crystal(31,32,9,a)
                l(h,2,[(13,34),(16,28),(20,25)])
            if n == 3:
                for x in (17,40):
                    l(a,4,[(x,40),(x-2,51)],1)
                jade(22)
                p(s,[(12,20),(48,20),(43,39),(35,45),(23,45),(16,39)],2)
                p(f,[(10,21),(23,14),(37,14),(50,21)],1.4)
                l(a,3,[(12,22),(48,22)],1)
                self.crystal(30,12,7)
                self.drop(30,33,9,a)
        elif n <= 6:
            if n == 4:
                l(a,2.6,arc(28,31,21,13,10,302,-33),1)
                self.blade((18,42),(49,7),6)
                l(RED,3.4,[(12,47),(8,54),(18,51)],1)
            if n == 5:
                for k in (-1,1):
                    p(s,[(30+k*x,y) for x,y in [(4,12),(22,18),(18,36),(4,46),
                                                (10,32),(4,28),(10,23)]],2,a)
                self.blade((30,17),(30,50),5.6,h)
                for k in (-1,1):
                    l(g, 2.5, [(30+14*k,27),(30+25*k,23)], .8)
            if n == 6:
                for k in (-1,1):
                    self.blade((30+4*k,42),(30+24*k,14),3.8)
                self.blade((30,42),(30,5),4.4,h)
                orb(30,39,5,RED)
        elif n <= 9:
            jade(21)
            if n == 7:
                p(a, [(16,27),(24,21),(36,21),(45,27),(50,39),(40,36),(36,43),(23,43),(20,36),(11,39)],2)
                l(h, 3, [(17,28),(29,37),(43,26)],1)
                orb(30,15,8,GOLD)
                l(RED, 2, [(27,36),(30,32),(35,35)])
            if n == 8:
                p(s, [(5,42),(17,21),(23,30),(34,8),(54,42)],2)
                p(h,[(21,33),(34,9),(45,29),(37,25),(33,31),(30,24)],0)
                p(RED,[(21,18),(33,19),(28,48),(23,44),(16,46)],1.7)
                l(a,2.5,[(23,24),(29,25),(22,35),(26,35)])
            if n == 9:
                self.bolt(30,22,17,h)
                cloud(16,32,-1)
                cloud(41,35,1)
                l(a,3,[(14,26),(45,26)],.9)
                l(f,2.3,[(16,17),(16,26),(23,26)],.8)
                l(f,2.3,[(44,17),(44,26),(37,26)],.8)
        else:
            # The three cultivation arts share the suspended jade pivot.
            if n == 10:
                for k in (-1,1):
                    p(s,[(30+k*x,y) for x,y in [(0,45),(15,19),(19,29),(26,27),(20,40),(10,45)]],1.6)
                    l(f,2.4,[(30+k*23,30),(30,45)])
                p(f,[(30,10),(40,30),(30,45),(20,30)],1.6)
                orb(30,29,6,a)
                l(a,2,[(16,49),(37,49)],1)
            if n == 11:
                l(a,2.3,[(30,9),(8,39),(52,39),(30,9)],1)
                jade(15)
                for x,y in ((30,9),(10,39),(50,39)):
                    orb(x,y,5.4,f)
                orb(30,28,6,a)
            if n == 12:
                jade(20)
                for k in (-1,1):
                    l(a,2.7,arc(30,27,13,13,125 if k<0 else -55,235 if k<0 else 55),1)
                self.blade((30,34),(30,5),4,h)
                orb(30,34,5,a)

    def leaf(self, start, tip, width, col=None):
        dx, dy = tip[0]-start[0], tip[1]-start[1]
        r = math.hypot(dx,dy)
        cx, cy = start[0]+dx*.35, start[1]+dy*.35
        sides = [curve(start,(cx-k*dy*width/r,cy+k*dx*width/r),tip) for k in (-1,1)]
        self.poly(col or self.face, sides[0]+sides[1][::-1],1.9)
        self.poly(self.shade, sides[1],0)
        self.line(self.hi,1.5,[start,(start[0]+dx*.85,start[1]+dy*.85)])

    def emerald(self, n):
        p, l, orb = self.poly, self.line, self.orb
        s, f, h, a, g, d = self.shade, self.face, self.hi, self.trim, self.glow, self.deep
        if n <= 3:
            if n == 1:
                self.leaf((30,33),(7,11),16)
                self.leaf((29,28),(50,7),14)
                l(a,3.5,[(11,49),(29,33),(31,21)],1)
                self.crystal(35,34,13,a)
                self.leaf((19,40),(8,28),9)
            if n == 2:
                self.crystal(20,22,12,a)
                self.crystal(37,19,13,a)
                p(d, [(8,24),(51,24),(47,43),(37,45),(30,36),(22,45),(12,43)],2)
                for x in (17,35):
                    l(a,3.8,[(x,24),(x+3,41)],1)
                l(h,3.3,[(7,24),(53,24)],1)
                self.leaf((33,25),(54,12),10)
            if n == 3:
                for k in (-1,1):
                    l(a,4,[(30,19),(30+9*k,25),(30+15*k,39),(30+23*k,44)],1.3)
                    l(f,3,[(30+10*k,27),(30+23*k,30)],1)
                    self.leaf((30,23),(30+19*k,6),13)
                self.crystal(30,35,13,a)
        elif n <= 6:
            # Forward slash with paired feather barbs.
            if n == 4:
                l(a,4.5,[(9,50),(45,15)],1.4)
                for i in (0,7):
                    p(f,[(8+i,48-i),(7+i,36-i),(15+i,28-i),(16+i,41-i),(28+i,42-i),(19+i,50-i)],1.5)
                p(h,[(30,16),(53,6),(46,29),(41,19)],2)
                l(g,2.6,curve((6,22),(18,12),(27,16)),1)
            if n == 5:
                self.leaf((19,41),(7,16),10)
                for x,y in ((21,15),(33,8),(46,11)):
                    p(h,curve((x+5,y),(x+8,33),(x-13,46))+
                      curve((x-13,46),(x,31),(x-5,y)),1.9)
                    l(a,3,[(x-4,y+4),(x+5,y+4)],1)
            if n == 6:
                self.leaf((24,37),(13,10),13)
                p(a,curve((8,19),(20,46),(42,12))+[(54,34)]+curve((54,34),(16,59),(8,19)),2)
                p(d,arc(47,23,6,15,tilt=-28),2,h)
                l(f,4,[(28,26),(35,39)],1)
                l(h,2.6,arc(26,29,19,20,48,144),.9)
        elif n <= 9:
            self.shield(color=a)
            if n == 7:
                for y in (15,25):
                    self.leaf((32,y+16),(10,y-2),11)
                    self.leaf((30,y+16),(50,y-2),11)
                l(a, 2.5, [(30,22),(30,42)], .7)
            if n == 8:
                for x,y in ((11,20),(23,11),(35,17)):
                    p(d,[(x,y+6),(x+7,y),(x+13,y+5),(x+13,39),(x,41)],1.6,a)
                    l(a,2,[(x+4,y+9),(x+7,y+14),(x+4,37)])
                self.leaf((26,36),(51,27),11)
            if n == 9:
                for k in (-1,1):
                    self.leaf((30,24),(30+24*k,12),11)
                p(h,[(8,28),(20,20),(34,20),(51,28),(36,38),(22,37)],2)
                orb(30,28,9,f)
                orb(30,28,4,d,0)
        else:
            self.leaf((30,45),(6,28),13)
            self.leaf((30,45),(54,28),13)
            if n == 10:
                self.drop(30,23,17,"#57dce1")
                l(h,3.8,[(30,18),(30,31)],.6)
                l(h,3.8,[(23,24),(37,24)])
            if n == 11:
                p(a, [(7,34),(30,10),(53,34),(40,38),(18,38)],2)
                p(d, [(19,37),(30,19),(41,37)],1)
                l(h,3,[(26,7),(48,36)],1)
                l(h,3,[(34,7),(12,36)],1)
                self.leaf((30,13),(48,8),8)
            if n == 12:
                for i in range(7):
                    t = i*math.tau/7
                    p(h if i%2 == 0 else a,arc(30+12*math.sin(t),25-12*math.cos(t),6,10,tilt=math.degrees(t)),1.5)
                orb(30,25,8,a)
                self.flare(30,25,6,h)

    def flame(self, x, y, r):
        shape = [(0,-1),(.62,-.53),(.45,-.11),(.82,-.24),(.7,.53),(.05,1),
                 (-.54,.72),(-.8,.19),(-.58,-.56),(-.27,-.19)]
        self.poly(self.glow,[(x+a*r,y+b*r) for a,b in shape],1.6)
        self.poly("#e5fdff",[(x,y),(x+r*.34,y+r*.49),(x,y+r*.86),(x-r*.38,y+r*.4)],0)

    def night(self, n):
        p, l, orb = self.poly, self.line, self.orb
        s, f, h, a, g, d = self.shade, self.face, self.hi, self.trim, self.glow, self.deep
        def arch(x,y,w,bottom):
            p(s,[(x-w,bottom),(x-w,y+w),(x,y),(x+w,y+w),(x+w,bottom)],2,f)
            p(d,[(x-w*.61,bottom),(x-w*.61,y+w*1.3),(x,y+w*.6),(x+w*.61,y+w*1.3),(x+w*.61,bottom)],0)
        if n <= 3:
            if n == 1:
                self.flame(30,21,16)
                for k in (-1,1):
                    self.crystal(30+16*k,36,10,f)
                self.crystal(30,39,13)
            if n == 2:
                p(s,[(7,18),(15,11),(46,11),(53,18),(49,43),(30,49),(11,43)],2,f)
                p(d,[(11,19),(49,19),(42,37),(30,44),(18,37)],0)
                for x in (18,42):
                    l(f,3.8,[(x,18),(x,40)],1)
                self.crystal(30,25,13)
                l(g,2.8,[(23,38),(30,43),(37,38)],.7)
                l(h,2,[(8,20),(15,13),(24,13)],.8)
            if n == 3:
                arch(30,7,16,42)
                self.flame(30,26,11)
                l(f,3,arc(30,26,23,18,-50,203),1)
                p(h,[(6,24),(17,32),(6,37)],1)
                self.crystal(30,42,10)
        elif n <= 6:
            # Bone spearheads and a blue iron binding.
            if n == 4:
                for x,y in ((13,16),(29,5),(45,16)):
                    self.blade((x,42),(x,y),5,h,False)
                    l(g,3,[(x-5,37),(x+5,37)],1)
                    orb(x,46,4,f)
            if n == 5:
                p(s, [(30,7),(47,17),(42,39),(30,49),(18,39),(13,17)],2,f)
                p(d,[(30,13),(41,20),(36,36),(30,42),(24,36),(19,20)],1)
                self.flame(30,22,11)
                self.blade((30,41),(30,22),4,h)
                for k in (-1,1):
                    l(g,2.6,[(30+15*k,20),(30+12*k,34),(30+8*k,40)],1.1)
            if n == 6:
                for sign in (-1,1):
                    self.blade((30+sign*14,39),(30-sign*22,10),4,h)
                p(s,[(14,15),(30,21),(46,15),(44,34),(31,47),(17,36)],2,f)
                self.flame(30,29,10)
                l(g,2.5,[(22,38),(30,42),(39,38)],.8)
        elif n <= 9:
            self.shield()
            if n == 7:
                l(h,4,[(30,14),(30,43)],1)
                for y in (14,22,30):
                    for k in (-1,1):
                        l(f,3.6,curve((30+2*k,y+7),(30+16*k,y+5),(30+16*k,y)),1)
                self.orb(30,20,4,g)
            if n == 8:
                for x,y in ((10,14),(38,14),(23,6)):
                    arch(x+7,y,7,40)
                    l(g,2.8,[(x+7,y+8),(x+7,32)],.5)
                l(f,3,[(10,41),(50,41)],1.2)
            if n == 9:
                for k in (-1,1):
                    p(s,[(30+k*x,y) for x,y in [(1,24),(11,14),(26,9),(21,20),(23,32),(15,28),(11,37),(3,33)]],2,f)
                    l(h,2,[(30+4*k,28),(30+19*k,17)])
                self.flame(30,22,12)
        else:
            if n == 10:
                l(f,3.2,arc(30,13,7,7),1)
                arch(30,11,15,44)
                self.flame(30,30,11)
                self.cut(13,42,34,6,f)
                p(g,[(23,48),(37,48),(30,55)],1.4)
            if n == 11:
                arch(30,7,11,31)
                self.flame(30,21,7)
                for k in (-1,1):
                    l(f,3,[(30+5*k,30),(30+23*k,46)],1)
                    orb(30+21*k,34,4,g)
                for i in range(3):
                    w = 6 + i*4
                    l(g,2.6,[(30-w,33+i*6),(30+w,33+i*6)],.8)
            if n == 12:
                p(s,[(6,16),(19,16),(30,21),(42,16),(54,17),(52,43),(38,43),(30,49),(20,43),(8,43)],2,f)
                l(f,2,[(30,21),(30,47)])
                for y in (24,30,36):
                    l(f,2.4,[(11,y),(19,y),(26,y+3)],.5)
                self.flame(40,29,9)
                self.blade((29,23),(50,5),3.8,h,False)

    def finish(self, tier):
        # Keep the entire motif inside the safe area before attaching the numeral.
        left, top, right, bottom = self.image.getchannel("A").getbbox()
        assert 0 < left < right < 64*S and 0 < top < bottom < 64*S
        dx = max(4*S-left, min(0, 60*S-right))
        dy = max(4*S-top, min(0, 60*S-bottom))
        if dx or dy:
            shifted = Image.new("RGBA", self.image.size)
            shifted.paste(self.image, (dx,dy))
            self.image = shifted
        # Isolate the numeral with the same dark keyline as the main motif.
        marks = Image.new("RGBA", self.image.size)
        pen = ImageDraw.Draw(marks)
        for i in range(tier):
            x = 56.5 - 6.2*i
            xy = [(x-2.6,45),(x+2.6,45),(x+2.6,46.7),(x+1.55,47.3),
                  (x+1.55,56.7),(x+2.6,57.3),(x+2.6,59),(x-2.6,59),
                  (x-2.6,57.3),(x-1.55,56.7),(x-1.55,47.3),(x-2.6,46.7)]
            pen.polygon(coord(xy), GOLD)
            pen.line(coord([(x-.8,46),(x-.8,58)]), "#fff7cd", S)
        region = (40*S,43*S,61*S,61*S)
        rim = marks.getchannel("A").crop(region).filter(ImageFilter.MaxFilter(23))
        self.image.paste(INK, region, rim)
        self.image.alpha_composite(marks)
        # Check the opaque silhouette before clipping any Lanczos ringing.
        box = self.image.getchannel("A").getbbox()
        assert min(box[:2]) >= 3*S and max(box[2:]) <= 61*S+1, box
        # Downsample in premultiplied alpha to retain the bright edge colours.
        result = self.image.resize((64,64), Image.Resampling.LANCZOS)
        safe = Image.new("RGBA", (64,64))
        safe.paste(result.crop((3,3,61,61)), (3,3))
        return safe


def build(row):
    faction = row["CivilizationId"]
    index = int(row["TechnologyId"].split("_T")[1])
    tier = int(row["Tier"])
    assert row["IconKey"] == f"{faction}_T{index:02d}_Icon"
    assert 1 <= index <= 12 and tier == (index-1)%3 + 1
    artist = Emblem(faction)
    draw = {"FED": artist.federation, "ARC": artist.arcane, "TAI": artist.taixu,
            "EMR": artist.emerald, "NGT": artist.night}
    draw[faction](index)
    return artist.finish(tier)


def proof(icons, size):
    step = size + 8
    board = Image.new("RGB", (step*12+24,step*5), "#111e2a")
    for i, image in enumerate(icons):
        x = (i%12)*step + 4 + 8*(i%12//3)
        y = (i//12)*step + 4
        reduced = image.resize((size,size), Image.Resampling.LANCZOS)
        board.paste(reduced,(x,y),reduced)
    return board


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--review", type=Path)
    args = parser.parse_args()
    metadata = PngImagePlugin.PngInfo()
    metadata.add(b"sRGB", b"\x00")
    with (ROOT/"Docs/Data/Technologies.csv").open(encoding="utf-8-sig", newline="") as stream:
        rows = sorted(csv.DictReader(stream), key=lambda r: (list(PALETTES).index(r["CivilizationId"]),r["TechnologyId"]))
    assert len(rows) == len({row["IconKey"] for row in rows}) == 60
    icons, hashes, checks = [], set(), []
    for row in rows:
        image = build(row)
        if args.review:
            assert image.tobytes() == build(row).tobytes(), row["TechnologyId"]
        path = ROOT/"ArtSource/Icons"/row["CivilizationId"]/(row["IconKey"] + ".png")
        path.parent.mkdir(parents=True, exist_ok=True)
        image.save(path, pnginfo=metadata, compress_level=9)
        with Image.open(path) as verified:
            assert verified.size == (64,64) and verified.mode == "RGBA" and verified.info["srgb"] == 0
            assert verified.tobytes() == image.tobytes()
        bounds = image.getchannel("A").getbbox()
        assert bounds and min(bounds[:2]) >= 3 and max(bounds[2:]) <= 61
        digest = hashlib.sha256(path.read_bytes()).hexdigest()
        assert digest not in hashes
        hashes.add(digest)
        icons.append(image)
        checks.append(f'{row["TechnologyId"]}  {row["NameZh"]}  {row["Branch"]}  {row["Tier"]}  {bounds}  {digest}')
    print(f"{len(icons)} unique 64x64 RGBA sRGB images verified, minimum transparent margin 3 px.")
    if args.review:
        args.review.mkdir(parents=True,exist_ok=True)
        for size in (64,32):
            board = proof(icons,size)
            board.save(args.review/f"ResearchIcon{size}.png")
        ImageOps.grayscale(board).save(args.review/"ResearchIconGray32.png")
        notes = "Research icons 60/60 verified. Pillow " + Image.__version__ + ", 8x supersampling, Lanczos.\n"
        notes += "64x64 RGBA, sRGB intent 0, transparent margin >= 3px, 60 unique SHA256. Byte-identical repeated drawing verified.\n"
        notes += "Rows FED ARC TAI EMR NGT. Columns T01-T12.\nID  Name  Branch  Tier  Alpha bounds  SHA256\n"
        (args.review/"ResearchIconCheck.txt").write_text(notes + "\n".join(checks) + "\n",encoding="utf-8")


if __name__ == "__main__":
    main()
