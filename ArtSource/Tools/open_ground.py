"""Bake the shared 1,200 m OPEN grassland albedo using only Pillow and Python."""

import argparse
import math
import random
from pathlib import Path

from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageStat


SIZE = 4096
METRE = SIZE / 1200.0
SEED = 178491


def ramp(channel, stops):
    """Convert a height field into a channel or an RGB palette."""
    scalar = isinstance(stops[0][1], int)
    values = [(key, (color,) if scalar else color) for key, color in stops]
    table = []
    for (x, a), (y, b) in zip(values, values[1:]):
        for value in range(x, y):
            table.extend(round(lo + (hi - lo) * (value - x) / (y - x)) for lo, hi in zip(a, b))
    table.extend(values[-1][1])
    if scalar:
        return channel.point(table)
    indexed = channel.copy()
    indexed.putpalette(table)
    return indexed.convert("RGB")


def stretch(channel, deviation):
    stat = ImageStat.Stat(channel)
    mean = stat.mean[0]
    scale = deviation / max(1.0, stat.stddev[0])
    return channel.point(lambda x: 128 + (x - mean) * scale)


def field(rng, periods, deviation=40):
    """Independent bicubic value-noise octaves. Each period is in metres."""
    result = None
    total = 0
    for wavelength, weight in periods:
        side = min(SIZE, max(2, round(1200 / wavelength)))
        noise = Image.frombytes("L", (side, side), rng.randbytes(side * side))
        if side < SIZE:
            noise = noise.resize((SIZE, SIZE), Image.Resampling.BICUBIC)
        total += weight
        result = noise if result is None else Image.blend(result, noise, weight / total)
    return stretch(result, deviation)


def distort(rng, channel, metres):
    """Displace broad patches along a continuous mesh before adding fine texture."""
    step = 32
    count = SIZE // step + 1

    def shifts():
        def grid(side):
            image = Image.frombytes("L", (side, side), rng.randbytes(side * side))
            return image.resize((count, count), Image.Resampling.BICUBIC)

        return Image.blend(grid(13), grid(51), .26)

    dx, dy = shifts(), shifts()

    def point(i, j):
        # Fade displacement near the perimeter so the inverse map stays on the texture.
        x, y = i * step, j * step
        span = min(metres * METRE, x, y, SIZE - x, SIZE - y) / 128.
        return x + (dx.getpixel((i, j)) - 128) * span, y + (dy.getpixel((i, j)) - 128) * span

    mesh = []
    for i in range(count - 1):
        for j in range(count - 1):
            rect = (i * step, j * step, (i + 1) * step, (j + 1) * step)
            quad = point(i, j) + point(i, j + 1) + point(i + 1, j + 1) + point(i + 1, j)
            mesh.append((rect, quad))
    return channel.transform(channel.size, Image.Transform.MESH, mesh, Image.Resampling.BILINEAR)


def spline(points):
    """Interpolate soft bends and sample at approximately one-metre spacing."""
    stops = [points[0], *points, points[-1]]
    result = []
    for a, b, c, d in zip(stops, stops[1:], stops[2:], stops[3:]):
        length = max(1, int(math.dist(b, c)))
        for i in range(length):
            t = i / length
            result.append(tuple(
                q + 0.5 * t * (r - p + t * (2*p - 5*q + 4*r - s + t * (3*(q-r) + s-p)))
                for p, q, r, s in zip(a, b, c, d)
            ))
    return result


def wear(rng, texture, flecks):
    """Fragmented field paths with grassy centre strips and occasional twin ruts."""
    paths = [
        [(-660, -173), (-498, -149), (-414, -116), (-330, -106), (-228, -85),
         (-159, -106), (-108, -137), (-33, -147), (61, -138), (157, -73),
         (259, -56), (378, -94), (468, -97), (640, -83)],
        [(-586, 342), (-467, 242), (-356, 229), (-260, 196), (-153, 142),
         (-82, 117), (13, 118), (93, 153), (166, 170), (287, 197),
         (393, 254), (477, 293), (579, 354)],
        [(-156, -570), (-114, -425), (-104, -356), (-145, -249), (-148, -175),
         (-159, -106), (-132, 34), (-153, 142), (-143, 260), (-174, 356),
         (-250, 452), (-265, 604)],
        [(384, -554), (340, -432), (273, -330), (251, -258), (201, -163),
         (157, -73), (148, -4), (114, 85), (93, 153), (67, 260),
         (89, 320), (98, 439), (151, 612)],
        [(-498, -336), (-394, -261), (-281, -235), (-153, -270),
         (-68, -330), (25, -335), (140, -285), (251, -258), (365, -246),
         (439, -183), (468, -97), (471, -7), (437, 66), (406, 199), (393, 254)],
        [(-414, -116), (-377, -18), (-369, 57), (-394, 159), (-356, 229),
         (-327, 288), (-276, 324), (-174, 356), (-23, 361), (89, 320),
         (176, 307), (259, 345), (334, 407)],
        [(-260, 196), (-193, 94), (-132, 34), (-60, 12), (4, -17), (61, -138),
         (69, -233), (25, -335), (16, -449)],
        [(-228, -85), (-143, -53), (-74, -63), (4, -17), (48, 57),
         (114, 85), (216, 64), (311, 41), (437, 66), (550, 90)],
        [(-230, 548), (-144, 430), (-23, 361), (42, 352), (89, 320)],
        [(-552, 96), (-467, 65), (-369, 57), (-267, 24), (-132, 34)],
        [(259, -56), (261, 16), (279, 104), (287, 197), (259, 345)],
    ]
    bed = Image.new("L", (SIZE, SIZE))
    tracks = bed.copy()
    brush = ImageDraw.Draw(bed)
    wheels = ImageDraw.Draw(tracks)
    for index, path in enumerate(paths):
        points = spline(path)
        phase = rng.uniform(0, math.tau)
        width = rng.uniform(4.0, 6.4) if index < 4 else rng.uniform(2.8, 4.8)
        prev = None
        for i, ((x, y), (xx, yy)) in enumerate(zip(points, points[1:])):
            angle = math.atan2(yy - y, xx - x)
            vx, vy = -math.sin(angle), math.cos(angle)
            wander = 1.1 * math.sin(i * .081 + phase) + .28 * math.sin(i * .19 + phase)
            px = (600 + x + vx * wander) * METRE
            py = (600 + y + vy * wander) * METRE
            pressure = 0.74 + .21 * math.sin(i * .021 + phase) + .08 * math.sin(i * .063)
            pressure *= min(1, i / 65, (len(points) - i) / 65)
            radius = width * METRE * (.36 + .22 * pressure)
            alpha = round(pressure * (239 if index < 4 else 175))
            brush.ellipse((px - radius, py - radius, px + radius, py + radius), alpha)
            if index < 5 or index == 7:
                axle = METRE * (1.02 + .09 * math.sin(i * .22))
                pair = [(px + k * vx * axle, py + k * vy * axle) for k in (-1, 1)]
                if prev and math.sin(i * .027 + phase) + .4 * math.cos(i * .093) > -.42:
                    for a, b in zip(prev, pair):
                        wheels.line((a, b), round(pressure * 220), 2)
                prev = pair
    softness = Image.blend(bed.filter(ImageFilter.GaussianBlur(8.5)),
                           bed.filter(ImageFilter.GaussianBlur(2)), .48)
    varied = ImageChops.multiply(softness, texture.point(lambda x: x * 1.4 + 35))
    rut_mask = ImageChops.multiply(tracks.filter(ImageFilter.GaussianBlur(.72)),
                                   flecks.point(lambda x: x + 64))
    return varied, rut_mask


def add_grain(color, values):
    return ImageChops.add(color, Image.merge("RGB", (values, values, values)), offset=-128)


def bake():
    rng = random.Random(SEED)
    # Each layer spans the full level. Physical distances stay consistent for every seat count.
    moisture = field(rng, [(225, 1), (126, .86), (55, .64), (27, .46), (11, .32), (5, .25)])
    moisture = distort(rng, moisture, 24)
    soil = field(rng, [(88, 1), (46, .82), (23, .61), (12, .52), (6, .4), (3, .34)])
    soil = distort(rng, soil, 19)
    flecks = field(rng, [(3.2, .72), (1.7, .85), (.71, .91), (.29, 1)], 47)
    rock = field(rng, [(34, .84), (19, 1), (9, .76), (4, .64), (1.8, .51), (.76, .41)])
    # Pocketed tufts and dry fringes interrupt the boundaries of the larger meadows.
    cover = stretch(Image.blend(Image.blend(moisture, rock, .22), flecks, .14), 40)
    grass = ramp(cover, [
        (0, (42, 72, 53)), (66, (55, 86, 59)), (112, (72, 104, 63)),
        (152, (94, 117, 68)), (189, (120, 125, 75)), (255, (151, 133, 83)),
    ])
    earth = ramp(soil, [
        (0, (104, 79, 56)), (72, (130, 98, 69)), (145, (148, 119, 83)),
        (212, (154, 129, 95)), (255, (166, 145, 108)),
    ])
    shale = ramp(rock, [
        (0, (67, 68, 60)), (134, (87, 85, 71)), (202, (106, 102, 85)),
        (231, (119, 113, 97)), (255, (138, 131, 112)),
    ])
    wear_mask, ruts = wear(rng, soil, flecks)
    mud = stretch(Image.blend(Image.blend(soil, cover, .25), flecks, .15), 41)
    exposed = ramp(mud, [(0, 0), (138, 1), (158, 14), (179, 78), (196, 175), (220, 209), (255, 224)])
    exposed = ImageChops.screen(exposed, wear_mask)
    result = Image.composite(earth, grass, exposed)
    del grass, earth, mud, moisture
    outcrops = stretch(Image.blend(Image.blend(rock, soil, .24), flecks, .18), 42)
    stones = ramp(outcrops, [(0, 0), (161, 0), (180, 18), (199, 85), (215, 153), (233, 205), (255, 223)])
    stones = ImageChops.multiply(stones, ImageChops.invert(wear_mask))
    result = Image.composite(shale, result, stones)
    del shale, outcrops, wear_mask, rock, soil
    relief = ImageChops.subtract(flecks, ImageChops.offset(flecks, 1, 2), scale=3.3, offset=128)
    gravel = ImageChops.add(stretch(flecks, 10), relief, offset=-128)
    grain = Image.composite(gravel, stretch(flecks, 6.5), stones)
    result = add_grain(result, grain)
    del grain, relief, gravel

    # Sparse, wind-combed grass clusters. Reserve wheel tracks and stony ground.
    draw = ImageDraw.Draw(result, "RGBA")
    for _ in range(24500):
        x, y = rng.randrange(SIZE), rng.randrange(SIZE)
        if exposed.getpixel((x, y)) > 64 or stones.getpixel((x, y)) > 60:
            continue
        tone = rng.choice([(185, 170, 100, 71), (40, 65, 41, 79), (139, 153, 79, 84)])
        lean = (cover.getpixel((x, y)) - 100) * .022
        for _ in range(rng.randint(5, 16)):
            a, b = x + rng.gauss(0, 4), y + rng.gauss(0, 2.4)
            draw.line((a, b, a + lean + rng.uniform(-.8, .8), b - rng.uniform(1, 2.6)), tone, 1)
    del draw
    result = Image.composite(Image.new("RGB", result.size, (78, 58, 38)), result,
                             ruts.point(lambda x: x * .62))
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path, help="Path to the baked 4096 px RGB PNG")
    args = parser.parse_args()
    baked = bake()
    baked.save(args.output, format="PNG", compress_level=4)


if __name__ == "__main__":
    main()
