"""Bake original seamless BAY masks with Python and Pillow. No external artwork."""
from math import cos, pi, sin
from pathlib import Path
from random import Random

from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageOps

SIZE = 1024
OUT = Path(__file__).resolve().parents[1] / 'Samples' / 'BaySurface'


def field(rng, nx, ny):
    # Pad the small lattice with its opposite edge before bicubic interpolation.
    values = [rng.randrange(256) for _ in range(nx * ny)]
    lattice = Image.new('L', (nx + 4, ny + 4))
    lattice.putdata([values[(y % ny) * nx + x % nx]
                     for y in range(-2, ny + 2) for x in range(-2, nx + 2)])
    return lattice.resize((SIZE, SIZE), Image.Resampling.BICUBIC, box=(2, 2, nx + 2, ny + 2))


def copies(x, y, radius):
    for u in (x, x + SIZE, x - SIZE):
        for v in (y, y + SIZE, y - SIZE):
            if -radius <= u < SIZE + radius and -radius <= v < SIZE + radius:
                yield u, v


def pebbles(draw, rng, count, scale):
    for _ in range(count):
        cx, cy = rng.randrange(SIZE), rng.randrange(SIZE)
        for _ in range(rng.randint(2, 7)):
            x, y = cx + rng.randrange(-20, 21), cy + rng.randrange(-16, 17)
            r = rng.randint(2, scale)
            h = rng.randint(2, r)
            value = rng.randint(100, 220)
            for u, v in copies(x, y, r + 3):
                draw.ellipse((u-r, v-h+1, u+r, v+h+2), 47)
                draw.ellipse((u-r, v-h, u+r, v+h), value)
                draw.arc((u-r, v-h, u+r, v+h), 194, 304, min(255, value+55), width=2)


def meadow(draw, rng):
    for _ in range(5800):
        x, y = rng.randrange(SIZE), rng.randrange(SIZE)
        angle = rng.uniform(-.65, .25)
        height = rng.randint(3, 11)
        for i in range(3):
            dx, dy = round(height * sin(angle + .55*i)), round(height * cos(angle + .55*i))
            shade = rng.randint(56, 120) if i == 0 else rng.randint(144, 215)
            for u, v in copies(x, y, 14):
                draw.polygon(((u-1, v), (u+dx, v-dy), (u+1, v)), shade)
    pebbles(draw, rng, 83, 6)


def ripple(draw, rng):
    for _ in range(570):
        cx, cy = rng.randrange(SIZE), rng.randrange(SIZE)
        radius = rng.randint(9, 65)
        rise = rng.uniform(-4, 4)
        glint = rng.randint(142, 245)
        for x, y in copies(cx, cy, 72):
            wave = [(x + round(radius*i/12), y + round(rise*sin(i*pi/12))) for i in range(-12, 13)]
            draw.line([(u, v+3) for u, v in wave], 51, width=3)
            draw.line(wave, glint, width=2)
            draw.line([(u, v-6) for u, v in wave[8:16]], glint, width=1)


def paving(draw, rng):
    for row in range(16):
        y = row * 64
        # Each row wraps independently so the joints can wander without a seam.
        xs = [i*128 + (row % 2)*64 + rng.randrange(-24, 25) for i in range(8)]
        for x, end in zip(xs, xs[1:] + [xs[0] + SIZE]):
            shade = rng.randrange(100, 156)
            for u, v in copies(x, y, 200):
                e = u + end - x - 1
                draw.rounded_rectangle((u, v, e, v+63), radius=4, fill=shade, outline=40, width=2)
                draw.line((u+2, v+56, u+2, v+4, u+5, v+2, e-5, v+2), fill=210, width=2)
                draw.line((e-2, v+13, e-2, v+58, e-6, v+61, u+4, v+61), fill=83, width=2)
    pebbles(draw, rng, 42, 3)


def bake(name, seed, stroke, stretch):
    rng = Random(seed)
    pattern = Image.new('L', (SIZE, SIZE), 128)
    stroke(ImageDraw.Draw(pattern), rng)
    # Wrapped blur softens strokes without producing a line at the tile boundary.
    pad = ImageOps.expand(pattern, 4)
    for x in (-SIZE, 0, SIZE):
        for y in (-SIZE, 0, SIZE):
            pad.paste(pattern, (x+4, y+4))
    detail = pad.filter(ImageFilter.GaussianBlur(.85)).crop((4, 4, SIZE+4, SIZE+4))
    mottling = Image.blend(field(rng, 8, 8*stretch), field(rng, 29, 29*stretch), .38)
    grain = Image.blend(field(rng, 100, 100*stretch), field(rng, 435, 435), .48)
    fine = ImageChops.add(detail, Image.blend(mottling, grain, .35), 1.18, -89)
    broad = Image.blend(field(rng, 4, 4*stretch), field(rng, 9, 9*stretch), .25)
    # R stores relief and G stores a second, independent scale of color variation.
    Image.merge('RGB', (fine, broad, Image.new('L', fine.size))).save(OUT / f'T_Bay_{name}.png')


if __name__ == '__main__':
    OUT.mkdir(parents=True, exist_ok=True)
    bake('Meadow', 2177, meadow, 1)
    bake('Ripple', 2184, ripple, 8)
    bake('Paving', 9184, paving, 1)
    bake('Shingle', 7177, lambda draw, rng: pebbles(draw, rng, 2100, 13), 1)
