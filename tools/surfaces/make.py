#!/usr/bin/env python3
"""Turns photographs of real surfaces into the layers of the game's material array.

    python3 make.py SCANS OUT [layer ...]

SCANS is a folder that holds the sets of maps the layers ask for by name, wherever they were unpacked (README.md
says where they come from; all of them are CC0). OUT gets two pictures for each layer:

    <layer>-color.jpg   what color it is: the square root of the albedo
    <layer>-shape.jpg   red and green: which way the surface leans; blue: how rough it is

Rows run upward, as OpenGL wants them. Every layer keeps the average color that the rooms' light was
worked out with (src/lightfield.h), so a new photograph needs no new light.
"""
import glob
import os
import sys

import numpy as np
from PIL import Image

N = 1024
SCANS = sys.argv[1]
OUT = sys.argv[2]


# --- reading ------------------------------------------------------------------------------------------------

def find(name, *endings):
    for folder in glob.glob(os.path.join(SCANS, "**", name + "*"), recursive=True):
        if os.path.isdir(folder):
            for end in endings:
                hit = sorted(f for f in os.listdir(folder) if end in f.lower() and f.lower().endswith((".jpg", ".png")))
                if hit:
                    return os.path.join(folder, hit[0])
    raise SystemExit(f"no {endings} for {name} under {SCANS}")


def picture(path):
    im = Image.open(path)
    if im.mode in ("I;16", "I"):
        im = Image.fromarray((np.asarray(im, np.float32) / 256).astype(np.uint8))
    if im.size != (N, N):
        im = im.resize((N, N), Image.LANCZOS)
    a = np.asarray(im, np.float32) / 255
    return np.flipud(a if a.ndim == 3 else a[..., None]).copy()


def color(name):  # linear
    c = picture(find(name, "_diff", "color", "basecolor"))[..., :3]
    c = np.repeat(c, 3, 2) if c.shape[2] == 1 else c
    return np.where(c <= 0.04045, c / 12.92, ((c + 0.055) / 1.055) ** 2.4).astype(np.float32)


def bend(name):  # the lean along x and y, as steepness
    n = picture(find(name, "normalgl", "nor_gl", "normal", "_nor_"))[..., :3] * 2 - 1
    return n[..., :2] / np.maximum(n[..., 2:], 0.25)


def rough(name):
    try:
        return picture(find(name, "rough"))[..., 0]
    except SystemExit:
        return 1 - picture(find(name, "metallicsmoothness", "_mask"))[..., 3]


# --- noise that repeats ---------------------------------------------------------------------------------------

def cloud(seed, slope=1.7, low=1, high=N):
    """Fractal noise, 0 to 1, that joins itself at every edge."""
    rng = np.random.default_rng(seed)
    f = np.hypot(*np.meshgrid(np.fft.fftfreq(N) * N, np.fft.fftfreq(N) * N))
    amp = np.where((f >= low) & (f <= high), np.maximum(f, 1e-3) ** -slope, 0)
    a = np.fft.ifft2(np.fft.fft2(rng.standard_normal((N, N))) * amp).real
    a = (a - a.mean()) / a.std()
    return np.clip(a * 0.18 + 0.5, 0, 1).astype(np.float32)


def step(lo, hi, x):
    t = np.clip((x - lo) / (hi - lo), 0, 1)
    return t * t * (3 - 2 * t)


# --- mixing ---------------------------------------------------------------------------------------------------

def light(c):
    return c @ np.array([0.2126, 0.7152, 0.0722], np.float32)


def even(x, keep=0.0, size=6):
    """Takes out what is darker or paler over a wide stretch, which would show as a pattern when it repeats."""
    f = np.hypot(*np.meshgrid(np.fft.fftfreq(N) * N, np.fft.fftfreq(N) * N))
    low = np.exp(-(f / size) ** 2)
    wide = np.fft.ifft2(np.fft.fft2(np.log(np.maximum(x, 1e-4))) * low).real
    return x * np.exp((wide.mean() - wide) * (1 - keep))


def tone(c, mean, contrast=1.0, hue=1.0, keep=0.5):
    """The photograph's own light and dark, around a color of ours. hue: how much of its own coloring stays."""
    l = even(light(c), keep)
    own = c / np.maximum(light(c), 1e-4)[..., None]
    own = own / own.mean((0, 1))
    l = (l / l.mean()) ** contrast
    out = l[..., None] * (1 + (own - 1) * hue)
    return out * (np.array(mean, np.float32) / out.mean((0, 1)))


def fine(x, twice):
    return np.tile(x[::twice, ::twice], (twice, twice) + (1,) * (x.ndim - 2))


def turned(c):
    return np.swapaxes(c, 0, 1)


def turned_bend(b):
    return np.swapaxes(b, 0, 1)[..., ::-1]


def slope(h, strength):
    dx = np.roll(h, -1, 1) - np.roll(h, 1, 1)
    dy = np.roll(h, -1, 0) - np.roll(h, 1, 0)
    return np.stack([-dx, -dy], -1) * strength


def mix(a, b, t):
    t = t if np.ndim(t) == 0 or np.ndim(a) == np.ndim(t) else t[..., None]
    return a + (np.asarray(b, np.float32) - a) * t


def about(r, mean, spread=1.0):
    return np.clip(mean + (r - r.mean()) * spread, 0.05, 1)


LAYERS = {}


def layer(f):
    LAYERS[f.__name__] = f
    return f


# --- the layers -----------------------------------------------------------------------------------------------

@layer
def stone():  # field stone, with lake growth in the hollows
    a, b = color("rock_05"), color("mossy_rock")
    t = step(0.40, 0.62, cloud(3, 1.6))
    c = mix(tone(a, (0.20, 0.19, 0.165), 1.15, 0.35), tone(b, (0.165, 0.165, 0.135), 0.95, 0.55), t)
    n = mix(bend("rock_05") * 1.3, bend("mossy_rock") * 1.2, t)
    return c, n, mix(about(rough("rock_05"), 0.80), about(rough("mossy_rock"), 0.74), t)


@layer
def mud():  # what thirty years of still water put down, dried a little and cracked
    a, b = color("coast_sand_01"), color("sandstone_cracks")
    t = step(0.42, 0.66, cloud(5, 1.8))
    c = mix(tone(a, (0.106, 0.090, 0.066), 1.35, 0.7, 0.3), tone(b, (0.112, 0.096, 0.070), 2.4, 0.4, 0.3), t)
    return c, mix(bend("coast_sand_01") * 1.4, bend("sandstone_cracks") * 1.5, t), about(rough("coast_sand_01"), 0.76, 1.2)


@layer
def iron():  # rusted through and through
    a = color("rock_05")
    l = even(light(a), 0.4)
    l = l / l.mean()
    t = step(0.75, 1.55, l * (0.75 + 0.5 * cloud(7, 1.5)))
    c = mix(tone(a, (0.050, 0.041, 0.036), 0.9, 0.3), tone(a, (0.150, 0.078, 0.036), 0.55, 0.5), t)
    return c, bend("rock_05") * 0.55, 0.56 + 0.34 * t + 0.1 * (rough("rock_05") - 0.5)


@layer
def wood():  # boards that lay in a lake: gray, the soft grain gone. Along x
    a = color("PaintedWood009C")
    dark = step(0.52, 0.74, cloud(9, 1.8))
    c = tone(a, (0.112, 0.090, 0.066), 2.1, 0.9, 0.35) * (1 - 0.45 * dark[..., None])
    c = mix(c, (0.040, 0.046, 0.028), 0.25 * dark)
    return c, bend("PaintedWood009C") * 1.7, about(rough("PaintedWood009C"), 0.80, 0.8)


@layer
def canvas():
    a, p = color("Fabric031"), color("plaster_grey_04")
    damp = step(0.42, 0.66, cloud(11, 2.0))
    c = tone(a, (0.235, 0.218, 0.170), 2.0, 0, 1) * tone(p, (1, 1, 1), 1.3, 0.4, 0.8)
    c = mix(c, c * np.array([0.58, 0.55, 0.50]), damp)
    return c, bend("Fabric031") * 2.2 + bend("plaster_grey_04") * 0.6, 0.92 - 0.14 * damp


@layer
def knit():  # a child's sweater, blue, that has been in a lake
    a, p = color("Fabric019"), color("plaster_grey_04")
    dim = step(0.44, 0.70, cloud(12, 1.9))
    c = tone(a, (0.062, 0.112, 0.200), 1.9, 0, 1) * tone(p, (1, 1, 1), 1.2, 0, 0.8)
    c = mix(c, c * np.array([1.25, 0.95, 0.62]), 0.55 * dim)
    return c, bend("Fabric019") * 1.1, 0.95


@layer
def concrete():  # poured between boards, and rained on for thirty years
    a, b = color("Concrete028"), color("plaster_grey_04")
    boards = tone(turned(a), (1, 1, 1), 0.75, 0.3, 0.6)
    y = np.linspace(0, 8, N, endpoint=False)[:, None] + 0.02 * (cloud(13, 1.4) - 0.5)
    seam = np.minimum(y % 1, 1 - y % 1)
    line = np.exp(-(seam / 0.016) ** 2) * (0.25 + 0.75 * step(0.4, 0.6, cloud(14, 1.5)))
    c = tone(b, (0.222, 0.216, 0.199), 1.5, 0.7, 0.8) * boards * (1 - 0.45 * line[..., None])
    n = turned_bend(bend("Concrete028")) * 1.0 + fine(bend("Concrete034"), 2) * 1.2 + slope(-line, 0.9)
    return c, n, about(rough("Concrete028").T, 0.85, 0.5)


@layer
def silt():  # dried on whatever it settled on
    a, b = color("sandstone_cracks"), color("coast_sand_01")
    c = tone(a, (0.156, 0.138, 0.106), 1.9, 0.6, 0.4) * tone(b, (1, 1, 1), 0.7, 0.4, 0.4)
    return c, bend("sandstone_cracks") * 1.5 + bend("coast_sand_01") * 0.5, about(rough("sandstone_cracks"), 0.87, 0.6)


@layer
def lead():
    a = color("Concrete034")
    c = tone(a, (0.251, 0.256, 0.268), 1.7, 0, 0.8)
    return c, bend("Concrete034") * 0.40 + slope(cloud(17, 2.2), 1.5), about(rough("Concrete034"), 0.56, 0.9)


@layer
def paint():  # on steel, and worn off it. Pale: the mesh tints it
    a, b = color("PaintedPlaster004"), color("rock_05")
    worn = 1 - (a[..., 0] - a[..., 2]) / np.maximum(a[..., 0], 1e-3)  # what is not yellow any more is not paint any more
    worn = (worn - np.percentile(worn, 1)) / (np.percentile(worn, 99.7) - np.percentile(worn, 1))
    where = cloud(19, 1.9)
    bare = step(0.60, 0.74, worn + 0.55 * (where - 0.5))
    rim = step(0.42, 0.62, worn + 0.55 * (where - 0.5)) - bare
    dirt = tone(color("plaster_grey_04"), (1, 1, 1), 1.4, 0.6, 0.7)
    c = np.array([0.66, 0.65, 0.63]) * dirt * (1 - 0.22 * np.maximum(rim, 0))[..., None]
    c = mix(c, tone(b, (0.135, 0.078, 0.045), 0.9, 0.8), bare)
    r = about(rough("PaintedPlaster004"), 0.46, 1.0)
    return c, bend("PaintedPlaster004") * 0.8 + slope(-bare, 0.55) + bend("rock_05") * 0.4 * bare[..., None], mix(r, 0.88, bare)


@layer
def plaster():  # painted twice, and smoked in for years
    a, b, m = color("plaster_grey_04"), color("Concrete034"), light(color("Wallpaper002C"))
    c = tone(a, (0.455, 0.434, 0.372), 0.85, 0.9, 0.75) * tone(fine(b, 2), (1, 1, 1), 0.6, 0, 0.5)
    mould = step(0.50, 0.12, m) * step(0.50, 0.72, cloud(23, 1.9))
    c = mix(c, c * np.array([0.60, 0.56, 0.47]), 0.75 * mould)
    return c, bend("plaster_grey_04") * 1.0 + fine(bend("Concrete034"), 2) * 0.9, about(rough("plaster_grey_04"), 0.78, 0.6)


@layer
def varnish():  # along x
    a, s = color("Wood027"), color("Concrete034")
    l = even(light(s), 0)
    scuff = step(1.06, 1.28, l / l.mean())
    c = tone(a, (0.120, 0.066, 0.036), 1.45, 0.9, 0.6)
    worn = step(0.60, 0.80, cloud(29, 1.8))
    c = mix(c, c * 1.35 + 0.008, 0.6 * worn) + 0.018 * scuff[..., None]
    return c, bend("Wood027") * 1.0, np.clip(0.30 + 0.9 * (rough("Wood027") - rough("Wood027").mean()) + 0.22 * worn + 0.28 * scuff + 0.12 * (cloud(30, 1.3) - 0.5), 0.12, 1)


@layer
def cloth():  # cotton twill. Pale: the mesh tints it
    a, p = color("Fabric031"), color("plaster_grey_04")
    c = tone(a, (0.857, 0.857, 0.857), 1.6, 0, 1) * tone(p, (1, 1, 1), 0.5, 0, 0.8)
    return np.minimum(c, 1), bend("Fabric031") * 1.8, about(rough("Fabric031"), 0.94, 0.4)


@layer
def check():  # linoleum, four squares to a repeat
    m, s = color("Marble012"), light(color("Concrete034"))
    half = N // 2
    x, y = np.meshgrid(np.arange(N), np.arange(N))
    dark = ((x // half + y // half) % 2).astype(np.float32)
    edge = np.minimum(np.minimum(x % half, half - 1 - x % half), np.minimum(y % half, half - 1 - y % half)) + 3 * (cloud(31, 1.2) - 0.5)
    gap = 1 - step(0.5, 3.0, edge)
    marble = mix(tone(m, (0.51, 0.49, 0.415), 1.0, 0.3, 0.3), tone(np.roll(turned(m), 300, 0), (0.030, 0.034, 0.032), 1.3, 0.3, 0.3), dark)
    s = even(s, 0) / s.mean()
    scuff, dirt = step(1.05, 1.3, s), step(0.45, 0.75, cloud(33, 1.7))
    c = mix(marble, (0.19, 0.16, 0.12), 0.26 * dirt + 0.16 * scuff) * (1 - 0.65 * gap)[..., None]
    n = bend("Concrete034") * 0.35 + slope(cloud(35, 2.0), 1.6) + slope(-gap, 0.3)
    return c, n, np.clip(0.20 + 0.28 * dirt + 0.30 * scuff + 0.10 * (cloud(36, 1.2) - 0.5), 0.1, 1)


@layer
def laminate():  # a counter top: knife marks, and where every cup was too full
    s, m = light(color("Concrete034")), color("Marble012")
    s = even(s, 0) / s.mean()
    rng = np.random.default_rng(41)
    x, y = np.meshgrid(np.arange(N) / N, np.arange(N) / N)
    ring = np.zeros((N, N), np.float32)
    ragged, broken = cloud(42, 1.3), cloud(43, 1.6)
    for _ in range(7):
        cx, cy = rng.random(2)
        dx, dy = (x - cx + 0.5) % 1 - 0.5, (y - cy + 0.5) % 1 - 0.5
        r = np.hypot(dx, dy * rng.uniform(0.97, 1.03)) + 0.006 * (ragged - 0.5)
        band = np.exp(-((r - rng.uniform(0.031, 0.037)) / 0.0016) ** 2) + 0.35 * np.exp(-((r - 0.030) / 0.006) ** 2) * (r < 0.034)
        ring = np.maximum(ring, band * step(0.42, 0.66, np.roll(broken, rng.integers(N), 0)) * rng.uniform(0.3, 0.9))
    scratch = step(1.10, 1.40, s)
    broad = cloud(45, 1.8)
    c = tone(m, (0.655, 0.640, 0.577), 0.35, 0.2, 0.5) * (0.82 + 0.36 * broad)[..., None]
    c = mix(c, (0.30, 0.215, 0.125), 0.45 * ring + 0.25 * scratch)
    return c, bend("Concrete034") * 0.25, np.clip(0.18 + 0.25 * step(0.45, 0.72, cloud(46, 1.5)) + 0.35 * scratch + 0.15 * ring, 0.1, 1)


@layer
def steel():  # brushed along x, wiped with a greasy rag
    a = color("Metal009")
    smear = cloud(51, 1.7)
    c = tone(a, (0.44, 0.442, 0.434), 2.2, 0, 0.3) * (0.80 + 0.40 * smear)[..., None]
    c = mix(c, (0.26, 0.21, 0.14), 0.30 * step(0.58, 0.82, cloud(52, 1.8)))
    s = light(color("Concrete034"))
    mark = step(1.08, 1.35, even(s, 0) / s.mean())
    return c, bend("Metal009") * 0.7 + slope(cloud(53, 2.4), 6), np.clip(0.32 + 0.9 * (rough("Metal009") - rough("Metal009").mean()) + 0.24 * (smear - 0.4) + 0.15 * mark, 0.1, 1)


@layer
def vinyl():  # thirty thousand people have sat on it. Pale: the mesh tints it
    g, w = bend("Rubber004"), color("PaintedPlaster004")
    worn = 1 - (w[..., 0] - w[..., 2]) / np.maximum(w[..., 0], 1e-3)
    worn = (worn - worn.min()) / (np.percentile(worn, 99.7) - worn.min())
    where = cloud(61, 1.9)
    split = step(0.80, 0.90, worn + 0.7 * (where - 0.5))
    tired = step(0.35, 0.75, worn + 0.7 * (where - 0.5))
    c = 0.36 * tone(color("plaster_grey_04"), (1, 1, 1), 0.9, 0, 0.8)
    c = mix(c, c * 1.25 + 0.02, tired)
    c = mix(c, (0.42, 0.37, 0.29), 0.8 * split)
    return c, g * 0.45 + slope(cloud(62, 1.9, 2), 5) + slope(-split, 0.5), np.clip(0.34 + 0.2 * tired + 0.4 * split + 0.12 * (cloud(63, 1.4) - 0.5), 0.1, 1)


@layer
def litter():  # pondweed, twigs and leaves, where the water let go of them
    a = color("forrest_ground_01")
    green = step(0.02, 0.35, (a[..., 1] - a[..., 0]) / np.maximum(a[..., 1], 1e-3))
    c = tone(a, (0.088, 0.077, 0.053), 1.9, 0.25, 0.3)
    c = mix(c, c * np.array([0.62, 0.66, 0.55]), green)
    return c, bend("forrest_ground_01") * 1.5, about(rough("forrest_ground_01"), 0.80, 0.8)


@layer
def gravel():  # where the current kept the stones clean
    a = color("rocky_trail")
    return tone(a, (0.118, 0.106, 0.086), 1.5, 0.35, 0.3), bend("rocky_trail") * 1.6, about(rough("rocky_trail"), 0.80, 0.8)


@layer
def bark():  # up the trunk. Dead since the lake came
    a = color("bark_brown_02")
    return tone(a, (0.090, 0.079, 0.064), 1.35, 0.35, 0.2), bend("bark_brown_02") * 1.5, about(rough("bark_brown_02"), 0.86, 0.6)


# --------------------------------------------------------------------------------------------------------------

def save(name, c, n, r):
    os.makedirs(OUT, exist_ok=True)
    c = np.sqrt(np.clip(c, 0, 1))
    if np.ndim(r) == 0:
        r = np.full((N, N), r, np.float32)
    unit = 1 / np.sqrt((n ** 2).sum(-1) + 1)
    shape = np.stack([n[..., 0] * unit * 0.5 + 0.5, n[..., 1] * unit * 0.5 + 0.5, np.broadcast_to(r, (N, N))], -1)
    for part, a in (("color", c), ("shape", shape)):
        im = Image.fromarray((np.clip(a, 0, 1) * 255 + 0.5).astype(np.uint8))
        im.save(os.path.join(OUT, f"{name}-{part}.jpg"), quality=88, subsampling=0 if part == "shape" else 2)
    print(name, "color", np.round((c ** 2).mean((0, 1)), 3), "rough", round(float(np.mean(r)), 2))


for name in sys.argv[3:] or LAYERS:
    save(name, *LAYERS[name]())
