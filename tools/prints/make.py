"""Everything in the game that came off a printing press, and the cards people wrote and pinned up.

    python3 tools/prints/make.py FONTS [names]

FONTS is a folder of .ttf files (README.md says which). Writes assets/prints/NAME.jpg. The snapshots found-*.jpg are people, and
come from tools/people/found.py.
"""
import math
import os
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

import ink
import words
from ink import Sheet, cloud, font, rand

OUT = os.path.join(ink.HERE, "..", "..", "assets", "prints")
NEWS, BLACK, RED, BLUE = (190, 181, 156), (32, 29, 26), (128, 30, 22), (32, 44, 92)
MAKE = {}


def printed(f):
    MAKE[f.__name__.replace("_", "-")] = f
    return f


# ---------------------------------------------------------------- newspapers

def masthead(s, name, face, size, left, right, y):
    s.middle(y, name, face, size, fit=s.w * 0.80)
    s.rule(28, y + 14, s.w - 28, thick=2)
    s.write(30, y + 32, left, "text", 14)
    s.write(s.w - 30, y + 32, right, "text", 14, at="r")
    s.rule(28, y + 39, s.w - 28)
    return y + 44


def columns(s, x, y, wide, foot, stories, count, gap=14, size=11.5):
    w = (wide - gap * (count - 1)) / count
    for k in range(count):
        s.column(x + k * (w + gap), y + size, w, foot, stories[k % len(stories)] + " / " + stories[(k + 1) % len(stories)], size)
        if k:
            s.rule(x + k * (w + gap) - gap / 2, y + 2, x + k * (w + gap) - gap / 2 + 1, thick=int(foot - y))


@printed
def courier():
    """The top half of tonight's paper, as it lies folded."""
    s = Sheet(1240, 800, NEWS)
    y = masthead(s, "Boston Evening Courier", "black", 92, "VOL. LXXI   NO. 268", "THURSDAY, NOVEMBER 14, 1957          FIVE CENTS", 92)
    s.middle(y + 92, "RAIN, FOG SHUT ROADS, AIRPORT", "gothic", 118, fit=1170)
    s.middle(y + 126, "Worcester Road Under Water; No End Seen Before Week-End", "italic", 30)
    top = y + 146
    s.photo("road", (440, top, 900, top + 300), 3.4, crop=(0.05, 0.1, 0.95, 1))
    s.column(442, top + 316, 456, top + 340, "NOBODY OUT. A lane near the Sudbury line yesterday afternoon, after its people had been told to leave it.", 12.5, face="bold", indent=False)
    columns(s, 30, top, 396, 780, [words.RAIN, words.FARE], 2)
    s.column(916, top + 28, 296, top + 90, "MOSCOW SILENT ON FATE OF DOG", 33, face="bold", indent=False, lead=1.0)
    columns(s, 916, top + 76, 294, 780, [words.SIGNAL, words.COUNCIL], 2)
    columns(s, 440, top + 350, 460, 780, [words.COUNCIL, words.SIGNAL, words.RAIN], 3)
    return s.old(11, 0.45, 0.15, [("down", 0.5)], 0.7, 0.10)


@printed
def record():
    """Tuesday's, from the ridge. He got half the crossword."""
    s = Sheet(1200, 800, NEWS)
    y = masthead(s, "Harken Valley Record", "fat", 78, "NEW HARKEN, MASS.", "TUESDAY, NOVEMBER 12, 1957          FOUR CENTS", 84)
    s.write(30, y + 60, "LAKE COMES BACK FRIDAY", "gothic", 74, fit=700)
    s.write(32, y + 88, "Gates to Close at Six; Dam Is Found Sound", "italic", 25)
    top = y + 102
    s.photo("valley", (250, top, 730, top + 262), 3.4)
    s.column(252, top + 278, 476, top + 300, "WHAT THE WATER LEFT. The old village on Sunday, from the dam.", 12.5, face="bold", indent=False)
    columns(s, 30, top, 206, 780, [words.LAKE], 1, size=12.5)
    columns(s, 250, top + 296, 480, 780, [words.LAKE.split("/", 2)[2], words.SUPPER, words.FEED], 3, size=12)
    s.write(752, y + 34, "HARVEST SUPPER SATURDAY", "bold", 25, fit=196)
    columns(s, 752, y + 44, 196, 780, [words.SUPPER, words.BOWLING, words.FEED], 1, size=12)
    # The crossword, and how far he went.
    x0, y0, c = 966, y + 50, 21.5
    s.write(x0, y + 34, "TODAY'S PUZZLE", "sansbold", 19)
    rng, n = rand(4), 10
    shut = np.zeros((n, n), bool)
    for a, b in ((0, 4), (1, 4), (2, 7), (3, 3), (4, 0), (4, 5), (3, 9), (5, 8), (0, 8)):
        shut[a, b] = shut[n - 1 - a, n - 1 - b] = True
    known = {(0, 0): "WELL", (0, 5): "SIT", (1, 0): "EDNA", (2, 0): "LISTEN", (5, 1): "HE", (2, 8): "AS"}
    number = 0
    for a in range(n):
        for b in range(n):
            box = (x0 + b * c, y0 + a * c, x0 + (b + 1) * c, y0 + (a + 1) * c)
            s.d.rectangle(box, fill=BLACK if shut[a, b] else None, outline=BLACK)
            if not shut[a, b] and (a == 0 or b == 0 or shut[a - 1, b] or shut[a, b - 1]):
                number += 1
                s.write(box[0] + 2, box[1] + 8, str(number), "sans", 7)
    for (a, b), word in known.items():
        for k, letter in enumerate(word):
            if b + k < n and not shut[a, b + k]:
                s.write(x0 + (b + k + 0.5) * c + rng.uniform(-1, 1), y0 + (a + 0.86) * c, letter, "pencil", 17, (62, 62, 68), at="m")
    clues = "ACROSS 1 Deep subject. 5 Take a chair. 8 Girl's name. 9 Pay heed. 13 Not out. 15 That man. 17 It has a mouth and no teeth. 20 Gone from here (4, 3). 22 What is left. / DOWN 1 Damp. 2 Hearing " \
            "organ. 3 Not found. 6 Still water. 7 One of ten. 11 Say it. 12 Say it again. 16 Name tag. 19 Bell sound. 21 Nobody."
    s.column(x0, y0 + n * c + 18, n * c, 780, clues + " / Yesterday's answer will be found on page six.", 12, indent=False)
    return s.old(12, 0.55, 0.25, [("down", 0.5)], 0.7, 0.12)


def clipping(name, wide, high, head, size, story, seed, photo=None, caption="", sub="", torn=3.0):
    s = Sheet(wide, high, NEWS)
    y, f = 16, font("bold", size)
    for line in head:
        y += size * 0.98
        s.write(16, y, line, "bold", size, fit=wide - 32)
    if sub:
        y += 24
        s.write(17, y, sub, "italic", 19, fit=wide - 34)
    y += 14
    left = 16
    if photo:
        side = min(wide * 0.46, high - y - 40)
        s.photo(photo, (16, y, 16 + side, y + side), 3.0, border=0)
        s.write(16, y + side + 14, caption, "bold", 12, fit=side)
        left = 16 + side + 14
        s.column(left, y + 10, wide - 16 - left, y + side + 14, story, 12.5)
        rest = " ".join(story.split()[int(len(story.split()) * 0.45):])
        columns(s, 16, y + side + 22, wide - 32, high - 12, [rest, words.COUNCIL], 2, size=12.5)
    else:
        columns(s, 16, y, wide - 32, high - 12, [story, words.FARE], max(1, round((wide - 32) / 190)), size=12.5)
    return s.old(seed, 0.95, 0.12, [("across", 0.52)] if seed % 2 else [], 0.5, 0.16)


@printed
def clip_boy():
    return clipping("boy", 420, 460, ["MISSING BOY, 9,", "ASLEEP IN BOXCAR"], 40, words.BOY, 21, "found-p53", "SAFE. He liked trains.")


@printed
def clip_clerk():
    return clipping("clerk", 400, 330, ["'DEAD' CLERK WAS", "SELLING SHOES"], 38, words.CLERK, 22, sub="Went Out in June for a Newspaper")


@printed
def clip_girl():
    return clipping("girl", 440, 430, ["GIRL HOME AFTER 11 DAYS"], 34, words.GIRL, 23, "found-p57", "HOME. There was an aunt.")


@printed
def clip_finder():
    s = Sheet(560, 330, NEWS)
    s.write(16, 52, "THE MAN WHO FINDS PEOPLE", "gothic", 58, fit=528)
    s.write(18, 78, "'I Just Go On Asking,' Says Det. Dunning", "italic", 22)
    columns(s, 16, 88, 528, 318, [words.FINDER, " ".join(words.FINDER.split()[62:]), " ".join(words.FINDER.split()[118:])], 3, size=12.5)
    return s.old(24, 1.0, 0.2, [("down", 0.48)], 0.8, 0.18)


# ---------------------------------------------------------------- maps and drawings

EDGE = [(-73.26, 42.745), (-72.46, 42.727), (-71.30, 42.70), (-71.25, 42.74), (-71.18, 42.79), (-71.06, 42.81), (-70.93, 42.885), (-70.82, 42.87), (-70.80, 42.72), (-70.76, 42.70), (-70.66, 42.665), (-70.62, 42.69),
        (-70.59, 42.65), (-70.66, 42.585), (-70.77, 42.565), (-70.86, 42.54), (-70.84, 42.50), (-70.90, 42.46), (-70.96, 42.43), (-70.98, 42.37), (-71.04, 42.36), (-71.04, 42.31), (-70.97, 42.275), (-70.89, 42.305),
        (-70.87, 42.26), (-70.78, 42.25), (-70.72, 42.19), (-70.66, 42.09), (-70.67, 42.02), (-70.61, 41.965), (-70.54, 41.92), (-70.53, 41.80), (-70.40, 41.74), (-70.27, 41.725), (-70.13, 41.76), (-70.00, 41.80),
        (-70.01, 41.88), (-70.06, 41.93), (-70.09, 42.02), (-70.16, 42.055), (-70.19, 42.03), (-70.24, 42.06), (-70.19, 42.085), (-70.08, 42.065), (-69.98, 41.92), (-69.94, 41.80), (-69.94, 41.68), (-69.99, 41.56),
        (-70.01, 41.66), (-70.14, 41.65), (-70.28, 41.63), (-70.42, 41.62), (-70.52, 41.555), (-70.66, 41.52), (-70.65, 41.62), (-70.63, 41.73), (-70.72, 41.73), (-70.80, 41.63), (-70.91, 41.62), (-70.95, 41.54),
        (-71.04, 41.49), (-71.12, 41.495), (-71.13, 41.66), (-71.20, 41.68), (-71.27, 41.76), (-71.34, 41.79), (-71.34, 41.885), (-71.38, 41.90), (-71.38, 42.02), (-71.80, 42.023), (-72.14, 42.030), (-72.76, 42.035),
        (-72.77, 42.002), (-72.815, 41.998), (-72.82, 42.037), (-73.05, 42.04), (-73.49, 42.05)]
ISLES = [[(-70.83, 41.35), (-70.75, 41.40), (-70.60, 41.48), (-70.55, 41.42), (-70.45, 41.39), (-70.45, 41.35), (-70.65, 41.34)], [(-70.23, 41.29), (-70.08, 41.32), (-70.05, 41.39), (-69.97, 41.30), (-69.97, 41.25), (-70.10, 41.24)]]
TOWNS = {"Worcester": (-71.80, 42.26, 2), "Springfield": (-72.59, 42.10, 2), "Pittsfield": (-73.25, 42.45, 1), "Fitchburg": (-71.80, 42.583, 1), "Greenfield": (-72.60, 42.587, 1), "Lowell": (-71.31, 42.645, 1), "Lawrence": (-71.16, 42.705, 1),
         "New Bedford": (-70.93, 41.64, 1), "Fall River": (-71.155, 41.70, 1), "Plymouth": (-70.67, 41.955, 0), "Gloucester": (-70.665, 42.615, 0), "Provincetown": (-70.185, 42.052, 0), "Athol": (-72.227, 42.595, 0),
         "Gardner": (-71.99, 42.575, 0), "Barre": (-72.105, 42.42, 0), "Ware": (-72.24, 42.26, 0), "Palmer": (-72.33, 42.158, 0), "Amherst": (-72.52, 42.375, 0), "Northampton": (-72.64, 42.32, 1),
         "Westfield": (-72.75, 42.12, 0), "No. Adams": (-73.11, 42.70, 1), "Lee": (-73.25, 42.30, 0), "Gt. Barrington": (-73.36, 42.195, 0), "Marlboro": (-71.55, 42.345, 0), "Framingham": (-71.42, 42.28, 0),
         "Concord": (-71.35, 42.46, 0), "Salem": (-70.90, 42.52, 1), "Brockton": (-71.02, 42.083, 1), "Taunton": (-71.09, 41.90, 0), "Webster": (-71.88, 42.05, 0), "Southbridge": (-72.03, 42.075, 0), "Newburyport": (-70.89, 42.81, 0),
         "Hyannis": (-70.29, 41.655, 0), "Falmouth": (-70.61, 41.56, 0), "Petersham": (-72.19, 42.49, 0), "Charlemont": (-72.87, 42.63, 0), "Chatham": (-69.965, 41.685, 0), "Milford": (-71.52, 42.14, 0), "Quincy": (-71.00, 42.25, 0)}
ROADS = [([(-71.06, 42.36), (-71.35, 42.46), (-71.80, 42.58), (-71.99, 42.575), (-72.31, 42.59), (-72.60, 42.59), (-72.87, 42.63), (-73.11, 42.70), (-73.26, 42.72)], 3), ([(-71.06, 42.36), (-71.42, 42.31), (-71.80, 42.26), (-72.10, 42.13), (-72.33, 42.158), (-72.59, 42.10), (-72.75, 42.12),
          (-73.25, 42.30), (-73.25, 42.45), (-73.38, 42.52)], 3), ([(-71.42, 42.29), (-71.80, 42.27), (-72.24, 42.26), (-72.52, 42.375), (-72.64, 42.32), (-72.95, 42.45), (-73.25, 42.45)], 2), ([(-72.59, 42.02), (-72.59, 42.10), (-72.64, 42.32), (-72.60, 42.59), (-72.50, 42.73)], 2),
         ([(-73.36, 42.05), (-73.36, 42.195), (-73.25, 42.45), (-73.22, 42.73)], 2), ([(-71.06, 42.36), (-71.02, 42.52), (-70.89, 42.81), (-70.88, 42.87)], 3), ([(-71.06, 42.36), (-71.20, 42.50), (-71.31, 42.645), (-71.44, 42.71)], 2),
         ([(-71.06, 42.36), (-71.02, 42.083), (-70.93, 41.64)], 2), ([(-71.35, 41.80), (-71.155, 41.70), (-70.93, 41.64), (-70.62, 41.75), (-70.29, 41.70), (-70.00, 41.78), (-70.04, 41.95), (-70.185, 42.052)], 2), ([(-71.02, 42.25), (-70.67, 41.955), (-70.56, 41.78)], 2),
         ([(-70.84, 42.55), (-71.10, 42.50), (-71.23, 42.37), (-71.18, 42.21), (-71.02, 42.22)], 2), ([(-72.227, 42.595), (-72.19, 42.49), (-72.105, 42.42), (-72.10, 42.27), (-72.03, 42.075), (-72.04, 42.02)], 1),
         ([(-72.24, 42.26), (-72.33, 42.158)], 1), ([(-71.80, 42.58), (-71.80, 42.26), (-71.88, 42.05), (-71.86, 42.02)], 2)]
RIVERS = [([(-72.46, 42.73), (-72.49, 42.66), (-72.57, 42.60), (-72.58, 42.50), (-72.60, 42.42), (-72.56, 42.36), (-72.62, 42.31), (-72.58, 42.22), (-72.60, 42.12), (-72.58, 42.03)], 5), ([(-71.42, 42.71), (-71.34, 42.65), (-71.24, 42.66), (-71.16, 42.70), (-71.08, 42.77), (-70.95, 42.80), (-70.82, 42.815)], 4),
          ([(-71.48, 42.15), (-71.38, 42.17), (-71.30, 42.24), (-71.25, 42.33), (-71.17, 42.365), (-71.07, 42.365)], 2), ([(-72.90, 42.73), (-72.92, 42.65), (-72.78, 42.62), (-72.60, 42.58)], 2), ([(-72.22, 42.57), (-72.40, 42.60), (-72.50, 42.60)], 2), ([(-73.26, 42.40), (-73.30, 42.25), (-73.36, 42.05)], 2),
          ([(-72.18, 42.30), (-72.24, 42.24), (-72.35, 42.17), (-72.58, 42.15)], 2), ([(-71.02, 42.0), (-71.08, 41.88), (-71.13, 41.75)], 3)]


def state(year, title, below, lake, seed, tone):
    s = Sheet(1500, 1000, (206, 197, 166))
    x = lambda lon: 70 + (lon + 73.56) * 368
    y = lambda lat: 96 + (42.93 - lat) * 368 / 0.739
    at = lambda way: [(x(a), y(b)) for a, b in way]

    def bent(way, k):  # nothing runs straight between two towns
        rng, out = rand(k), []
        for (a, b), (c, d) in zip(way, way[1:]):
            n = max(2, int(math.hypot(c - a, d - b) * 34))
            for i in range(n):
                t = i / n
                wob = 0.010 * math.sin(math.pi * t) * math.sin(9.0 * t + k)
                out.append((a + (c - a) * t + wob + rng.normal(0, 0.0012), b + (d - b) * t + wob * 0.8 + rng.normal(0, 0.0012)))
        return out + [way[-1]]

    sea = Image.new("L", (1500, 1000))
    d = ImageDraw.Draw(sea)
    coast = at(bent(EDGE[6:63], 3))
    d.polygon(at([(-70.60, 43.2), (-70.72, 43.07), (-70.80, 42.97)]) + coast + at([(-71.20, 41.47), (-71.36, 41.62), (-71.42, 41.47), (-71.60, 41.37), (-71.86, 41.31), (-72.4, 41.27), (-73.0, 41.24), (-73.7, 41.0)]) + [(1500, 1000), (1500, 0)], fill=255)
    d.polygon(at(EDGE), fill=0)
    d.polygon(at([(-70.05, 41.92), (-70.10, 42.03), (-70.2, 42.0), (-70.5, 41.9), (-70.5, 41.8), (-70.3, 41.75), (-70.02, 41.80)]), fill=255)
    for isle in ISLES:
        d.polygon(at(bent(isle + isle[:1], 5)), fill=0)
    soft = np.asarray(sea.filter(ImageFilter.GaussianBlur(9)), np.float32) / 255
    m = np.asarray(sea, np.float32) / 255
    a = np.asarray(s.im, np.float32)
    wash = m * (0.9 - 0.45 * soft)
    a = a * (1 - wash[..., None]) + np.array((142, 160, 152), np.float32) * wash[..., None]
    home = Image.new("L", (1500, 1000))
    ImageDraw.Draw(home).polygon(at(EDGE), fill=255)
    h = np.asarray(home, np.float32) / 255 * (1 - m)
    hills = cloud(1500, 1000, 46, seed, 5) * np.clip((x(-71.6) - np.mgrid[0:1000, 0:1500][1]) / 500, 0.12, 1)
    lean = np.roll(hills, 3, 0) - hills + np.roll(hills, 3, 1) - hills
    a *= (1 - h * np.clip(0.42 * lean, -0.06, 0.30))[..., None]
    rim = h * (1 - np.asarray(home.filter(ImageFilter.GaussianBlur(12)), np.float32) / 255)
    a = a * (1 - 0.75 * rim[..., None]) + np.array(tone, np.float32) * 0.75 * rim[..., None]
    s.im = Image.fromarray(np.uint8(a.clip(0, 255)))
    s.d = ImageDraw.Draw(s.im)
    for k in range(4, 20):
        lon, lat = -73.6 + 0.25 * k, 41.0 + 0.25 * (k - 4)
        s.d.line([(x(lon), 60), (x(lon), 940)], (150, 148, 126))
        if lat < 43:
            s.d.line([(40, y(lat)), (1460, y(lat))], (150, 148, 126))
    s.d.line(coast, (60, 74, 78), 2)
    for isle in ISLES:
        s.d.line(at(bent(isle + isle[:1], 5)), (60, 74, 78), 2)
    s.d.line(at(EDGE[62:] + EDGE[:7]), (70, 48, 40), 3)
    for way, w in RIVERS:
        s.d.line(at(bent(way, w * 3)), (92, 122, 128), w)
    if lake:
        s.d.polygon(at([(-72.335, 42.52), (-72.30, 42.50), (-72.31, 42.45), (-72.285, 42.40), (-72.315, 42.37), (-72.345, 42.40), (-72.34, 42.45), (-72.36, 42.49)]), fill=(120, 146, 148), outline=(60, 80, 90))
        s.write(x(-72.37), y(42.435), "Harken Res.", "italic", 17, (44, 66, 78), at="r")
    else:
        s.d.line(at(bent([(-72.32, 42.55), (-72.33, 42.46), (-72.29, 42.38), (-72.24, 42.26)], 6)), (92, 122, 128), 2)
        s.d.ellipse((x(-72.32) - 4, y(42.44) - 4, x(-72.32) + 4, y(42.44) + 4), fill=(206, 197, 166), outline=BLACK, width=2)
        s.write(x(-72.35), y(42.43), "Harken", "text", 17, at="r")
    for k, (way, w) in enumerate(ROADS):
        p = at(bent(way, k + 11))
        s.d.line(p, (92, 40, 30), w + 1)
        if w > 1:
            s.d.line(p, (188, 96, 66) if w > 2 else (170, 112, 84), w - 1)
    rng = rand(seed + 9)
    for _ in range(150):  # places too small to have a name
        lon, lat = rng.uniform(-73.4, -70.8), rng.uniform(41.6, 42.72)
        if home.getpixel((int(x(lon)), int(y(lat)))) and not sea.getpixel((int(x(lon)), int(y(lat)))):
            s.d.ellipse((x(lon) - 1.6, y(lat) - 1.6, x(lon) + 1.6, y(lat) + 1.6), fill=BLACK)
    for name, (lon, lat, big) in TOWNS.items():
        r = 3 + 1.6 * big
        s.d.ellipse((x(lon) - r, y(lat) - r, x(lon) + r, y(lat) + r), fill=(214, 202, 168), outline=BLACK, width=2)
        s.write(x(lon) + r + 4, y(lat) + 6, name, "bold" if big else "text", 17 + 4 * big)
    s.d.rectangle((x(-71.06) - 8, y(42.36) - 8, x(-71.06) + 8, y(42.36) + 8), fill=(120, 34, 26), outline=BLACK, width=2)
    s.write(x(-71.06) + 26, y(42.36) + 12, "BOSTON", "bold", 32)
    for words_, lon, lat in (("V E R M O N T", -72.92, 42.80), ("N E W   H A M P S H I R E", -71.75, 42.80), ("C O N N E C T I C U T", -72.6, 41.90), ("R H O D E   I S L A N D", -71.62, 41.80), ("N .   Y .", -73.50, 42.5)):
        s.write(x(lon), y(lat), words_, "text", 20, (96, 84, 70), at="m")
    s.write(x(-70.40), y(42.45), "MASSACHUSETTS BAY", "italic", 26, (62, 84, 90), at="m")
    s.write(x(-70.38), y(41.86), "Cape Cod Bay", "italic", 18, (62, 84, 90), at="m")
    # The panel, down where there is nothing to show.
    s.d.rectangle((90, 720, 560, 920), fill=(210, 200, 168), outline=(70, 48, 40), width=3)
    s.d.rectangle((97, 727, 553, 913), outline=(70, 48, 40))
    s.middle(772, "MASSACHUSETTS", "bold", 46, x=325, fit=430)
    s.middle(806, title, "text", 22, x=325, fit=420)
    s.middle(834, below, "italic", 18, x=325, fit=420)
    for k in range(6):
        s.d.rectangle((165 + k * 54, 862, 165 + (k + 1) * 54, 869), fill=BLACK if k % 2 else (210, 200, 168), outline=BLACK)
        s.write(165 + k * 54, 890, str(k * 5), "text", 14, at="m")
    s.middle(906, "STATUTE MILES", "text", 12, x=325)
    s.write(1446, 72, str(year), "text", 20, at="r")
    s.frame(30, (70, 48, 40), 3)
    s.frame(38, (70, 48, 40), 1)
    return s, x, y


@printed
def map_1955():
    """On his wall for as long as he has had one. Somebody drew a ring on it once."""
    s, x, y = state(1955, "HIGHWAYS AND TOWNS OF THE COMMONWEALTH", "Department of Public Works, 1955", True, 5, (178, 116, 92))
    ring = [(x(-72.325) + (46 + 2.5 * math.sin(3 * a)) * math.cos(a) * 1.05, y(42.445) + (44 + 3 * math.sin(2 * a + 1)) * math.sin(a)) for a in np.linspace(0.3, 0.3 + 2 * math.pi * 1.12, 90)]
    s.d.line(ring, (104, 98, 92), 2)
    for lon, lat in ((-71.80, 42.26), (-71.09, 41.90), (-70.29, 41.655), (-72.59, 42.10), (-71.35, 42.46)):  # pins, long gone
        s.d.ellipse((x(lon) - 9, y(lat) - 2, x(lon) - 6, y(lat) + 1), fill=(40, 30, 24))
    return s.old(31, 0.75, 0.30, [("down", 0.25), ("down", 0.5), ("down", 0.75), ("across", 0.5)], 0.7, 0.10)


@printed
def map_1921():
    """In the schoolroom, seven years before the lake."""
    s, *_ = state(1921, "FOR USE IN SCHOOLS", "The Commonwealth Map Co., Boston", False, 6, (150, 142, 92))
    return s.old(32, 0.9, 0.35, [("across", 0.33), ("across", 0.68)], 0.5, 0.12)


def blueprint(wide, high):
    s = Sheet(wide, high, (30, 58, 98))
    return s, (178, 198, 212)


def dimension(s, x0, y0, x1, y1, words_, pen):
    s.d.line((x0, y0, x1, y1), pen)
    for px, py in ((x0, y0), (x1, y1)):
        s.d.line((px - 5, py + 5, px + 5, py - 5), pen, 2)
    turn = 90 if abs(y1 - y0) > abs(x1 - x0) else 0
    s.write((x0 + x1) / 2 - (12 if turn else 0), (y0 + y1) / 2 - (0 if turn else 7), words_, "thin", 17, pen, at="m", turn=turn)


@printed
def dam_section():
    s, pen = blueprint(1300, 880)
    foot, crest = 700, 150
    face = [(560, crest), (640, crest), (640, 210), (960, foot), (540, foot), (540, 210)]
    s.d.polygon(face, outline=pen, width=3)
    rng = rand(8)
    for _ in range(2600):
        px, py = rng.uniform(545, 955), rng.uniform(155, 696)
        if py > 210 + (px - 640) * (490 / 320) + 5 or (px < 640 and py > 155 and px > 562):
            s.d.point((px, py), pen)
            if rng.random() < 0.12:
                s.d.ellipse((px - 2, py - 2, px + 3, py + 2), outline=(118, 146, 172))
    s.d.line([(60, foot - 6), (180, foot + 14), (330, foot - 2), (540, foot)], pen, 3)
    s.d.line([(960, foot), (1080, foot + 16), (1240, foot + 6)], pen, 3)
    for k in range(60):
        px = 60 + k * 20
        s.d.line((px, foot + 24, px - 14, foot + 40), (118, 146, 172))
    s.d.line((60, 232, 540, 232), pen, 2)
    for k in range(9):
        s.d.line((90 + 50 * k, 240 + 6 * (k % 3), 126 + 50 * k, 240 + 6 * (k % 3)), (118, 146, 172))
    s.write(70, 224, "FULL POND   EL. 524.0", "thin", 20, pen)
    s.d.rectangle((540, 610, 890, 642), outline=pen, width=2)
    s.d.line((540, 626, 890, 626), (118, 146, 172))
    s.d.rectangle((574, 160, 590, 640), outline=pen, width=2)
    s.d.rectangle((556, 604, 608, 648), outline=pen, width=3)
    s.d.rectangle((548, 96, 652, 150), outline=pen, width=3)
    for words_, a, b, c, d_ in (("GATEHOUSE", 652, 120, 760, 96), ("GATE STEM", 590, 330, 420, 318), ("FOOT STAIR, 200 RISERS", 800, 456, 940, 380), ("SLUICE, TWO GATES 4' x 6'", 890, 626, 1010, 590), ("VALLEY FLOOR   EL. 398.5", 200, foot + 8, 190, 640)):
        s.d.line((a, b, c, d_), pen)
        s.write(c + (4 if c > a else -4), d_ - 4, words_, "thin", 19, pen, at="l" if c > a else "r")
    for k in range(34):  # the stair, down the dry side
        px, py = 648 + k * 9.1, 222 + k * 13.9
        s.d.line([(px, py), (px + 9.1, py), (px + 9.1, py + 13.9)], pen)
    dimension(s, 510, 150, 510, 700, "125' - 6\"", pen)
    dimension(s, 540, 744, 960, 744, "96' - 0\"", pen)
    s.d.rectangle((900, 768, 1266, 846), outline=pen, width=2)
    s.d.line((900, 806, 1266, 806), pen)
    s.write(914, 796, "HARKEN DAM   SECTION AT STA. 4+20", "deco", 18, pen, fit=338)
    s.write(914, 830, "MET. WATER SUPPLY COMMISSION   1926   SHEET 7", "thin", 15, pen, fit=338)
    s.frame(20, pen, 2)
    return s.old(41, 0.25, 0.25, [("down", 0.33), ("down", 0.66), ("across", 0.5)], 0.8, 0.10)


@printed
def valley_chart():
    """The lake as Pask knows it: so many feet of water over each doorstep."""
    s = Sheet(1000, 1300, (204, 198, 170))
    w, h = 1000, 1300
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    mid = 500 + 70 * np.sin(yy / 210 + 0.6) + 30 * np.sin(yy / 83)
    half = 210 + 90 * np.sin(yy / 260 + 2.2) + 120 * (yy / h)
    deep = 1 - np.abs(xx - mid) / half + 0.16 * cloud(w, h, 130, 7, 4) - 0.9 * np.clip((230 - yy) / 230, 0, 1) - 3 * np.clip((yy - 1130) / 60, 0, 1) * (np.abs(yy - 1140) > 0)
    deep = np.clip(deep, -1, 1.2)
    a = np.asarray(s.im, np.float32)
    for k in range(8):
        a = np.where((deep > 0.13 * k)[..., None], a * np.array((0.945, 0.965, 0.985)), a)
    for k in range(-5, 9):
        line = np.abs(deep - 0.13 * k)
        g = np.hypot(*np.gradient(deep)) + 1e-4
        on = np.clip(1.5 - line / g, 0, 1) * (1.0 if k == 0 else 0.45)
        a = a * (1 - on[..., None]) + np.array((44, 66, 82) if k >= 0 else (122, 96, 66), np.float32) * on[..., None]
    s.im = Image.fromarray(np.uint8(a.clip(0, 255)))
    s.d = ImageDraw.Draw(s.im)
    pen = (40, 44, 52)
    s.d.rectangle((250, 1132, 760, 1150), fill=(150, 146, 130), outline=pen, width=2)
    s.write(505, 1178, "HARKEN DAM", "deco", 20, pen, at="m")
    way = [(500, 1130), (520, 1010), (505, 900), (520, 760), (505, 610), (520, 470), (508, 330), (470, 220)]
    s.d.line(way, (120, 74, 50), 5), s.d.line(way, (204, 198, 170), 2)
    for name, px, py, fathoms, side in (("Well house", 545, 1040, 121, 1), ("Store", 462, 905, 104, -1), ("Post Office", 470, 850, 101, -1), ("J. Metcalf", 560, 868, 99, 1), ("H. Metcalf", 556, 780, 92, 1), ("Forge", 466, 745, 90, -1),
                                        ("Parsonage", 464, 640, 77, -1), ("School", 552, 566, 66, 1), ("Meeting House", 556, 430, 41, 1), ("Hale", 470, 262, 14, -1)):
        s.d.rectangle((px - 9, py - 7, px + 9, py + 7), fill=(92, 50, 38), outline=pen)
        s.write(px + 16 * side, py + 1, name, "italic", 23, pen, at="l" if side > 0 else "r")
        s.write(px + 16 * side, py + 21, f"{fathoms} ft.", "text", 17, (44, 66, 82), at="l" if side > 0 else "r")
    s.write(640, 1064, "121", "scrawl", 40, (120, 34, 30))  # his own pen
    s.d.line((632, 1074, 700, 1070), (120, 34, 30), 3)
    s.d.ellipse((520, 1014, 660, 1072), outline=(120, 34, 30), width=3)
    s.write(700, 1012, "still sounds", "scrawl", 34, (120, 34, 30)), s.write(700, 1040, "hollow?", "scrawl", 34, (120, 34, 30))
    s.d.rectangle((40, 40, 420, 170), fill=(204, 198, 170), outline=pen, width=2)
    s.write(58, 82, "HARKEN RESERVOIR", "deco", 32, pen, fit=345), s.write(58, 112, "DEPTHS AT FULL POND, IN FEET", "thin", 19, pen), s.write(58, 138, "from the survey of 1926", "italic", 20, pen), s.write(58, 160, "Corrected  H.P.  1956", "pen", 17, BLUE)
    s.d.line((890, 150, 890, 60), pen, 3), s.d.polygon([(890, 46), (878, 84), (902, 84)], fill=pen), s.write(890, 180, "N", "deco", 26, pen, at="m")
    s.frame(22, pen, 2)
    return s.old(42, 0.6, 0.35, [("across", 0.25), ("across", 0.5), ("across", 0.75), ("down", 0.5)], 0.6, 0.08)


@printed
def level_chart():
    """Off the drum of the recorder: the lake going down, day by day. It stops on Tuesday."""
    s = Sheet(1300, 420, (208, 206, 186))
    for k in range(66):
        s.d.line((20 * k, 30, 20 * k, 372), (150, 172, 150) if k % 6 else (96, 128, 104), 1 if k % 6 else 2)
    for k in range(18):
        s.d.line((0, 30 + 20 * k, 1300, 30 + 20 * k), (150, 172, 150) if k % 5 else (96, 128, 104), 1 if k % 5 else 2)
    for k, day in enumerate(["MON 4", "TUE 5", "WED 6", "THU 7", "FRI 8", "SAT 9", "SUN 10", "MON 11", "TUE 12", "WED 13"]):
        s.write(26 + 120 * k, 396, day, "type", 18, (54, 64, 58))
    rng, y, way = rand(3), 56.0, []
    for px in range(8, 1065):
        t = px / 1300
        y += max(0, 0.42 * math.sin(min(1, max(0, (t - 0.10) / 0.5)) * math.pi)) + rng.normal(0, 0.25)
        way.append((px, y + (3 if 700 < px < 712 else 0)))
    s.d.line(way, (62, 40, 96), 3)
    s.d.line([way[-1], (1072, y - 40), (1076, y + 26), (1081, y - 14), (1088, y + 2)], (62, 40, 96), 3)
    s.write(1094, 300, "clock not wound", "pen", 24, BLUE)
    s.write(20, 22, "MET. DIST. COMM.   HARKEN   FORM 40   POND LEVEL, FEET", "sans", 14, (70, 92, 78))
    return s.old(43, 0.4, 0.2, [], 0.4, 0.05)


# ---------------------------------------------------------------- notices

def notice(wide, high, lines, paper, seed, border=0, **years):
    s = Sheet(wide, high, paper)
    if border:
        s.frame(border, BLACK, 3), s.frame(border + 7, BLACK, 1)
    y = 0
    for face, size, words_, gap, *color in lines:
        y += gap
        if words_ == "-":
            s.rule(wide * 0.36, y, wide * 0.64, thick=2)
        else:
            s.middle(y, words_, face, size, color[0] if color else BLACK, fit=wide - 2 * (border + 30))
    return s.old(seed, **years)


@printed
def drawdown():
    return notice(620, 800, [("bold", 23, "METROPOLITAN DISTRICT COMMISSION", 62), ("text", 20, "WATER DIVISION", 28), ("text", 0, "-", 18), ("gothic", 88, "LOW WATER", 104), ("bold", 30, "HARKEN DAM", 42), ("text", 24, "The pond will be drawn down for", 62), ("text", 24, "inspection of the upstream face.", 30),
                             ("bold", 30, "Monday, Nov. 4", 58), ("italic", 23, "gates open", 28), ("bold", 30, "Friday, Nov. 15, 6.00 A.M.", 52), ("italic", 23, "gates close and will not be opened again", 28), ("gothic", 46, "KEEP OFF THE VALLEY FLOOR", 74, RED), ("text", 21, "Any person found below the foot stair", 38),
                             ("text", 21, "will be asked to leave.", 26), ("pen", 34, "H. Pask", 58, BLUE), ("text", 17, "Resident Engineer", 20)], (204, 198, 176), 51, 20, yellow=0.4, stains=0.35, folds=[("across", 0.5)], drips=0.4)


@printed
def careful():
    s = Sheet(600, 860, (196, 178, 128))
    s.d.rectangle((0, 0, 600, 560), fill=(46, 62, 66))
    s.d.polygon([(0, 560), (0, 330), (210, 380), (600, 300), (600, 560)], fill=(66, 84, 82))
    for k in range(9):  # a stair, and somebody who did not look
        s.d.polygon([(110 + 44 * k, 250 + 34 * k), (600, 250 + 34 * k), (600, 286 + 34 * k), (110 + 44 * k, 286 + 34 * k)], fill=(168 - 12 * k, 148 - 11 * k, 100 - 7 * k))
        s.d.line((110 + 44 * k, 250 + 34 * k, 600, 250 + 34 * k), (206, 186, 136), 3)
    s.d.ellipse((196, 88, 250, 146), fill=(22, 24, 26)), s.d.polygon([(180, 98), (264, 88), (262, 78), (238, 74), (232, 52), (206, 56), (202, 82), (180, 88)], fill=(22, 24, 26))
    s.d.polygon([(190, 146), (258, 144), (290, 232), (250, 262), (214, 258)], fill=(22, 24, 26))
    for limb in ([(200, 156), (142, 176), (108, 132)], [(256, 156), (322, 134), (346, 82)], [(222, 252), (208, 330), (140, 352)], [(252, 252), (318, 300), (352, 250)]):
        s.d.line(limb, (22, 24, 26), 26, joint="curve")
    s.middle(658, "LOOK", "poster", 104, (150, 34, 24)), s.middle(716, "BEFORE YOU STEP", "poster", 46, (34, 38, 40))
    s.middle(764, "Nobody will be along until morning.", "italic", 26, (34, 38, 40)), s.middle(822, "SAFETY COUNCIL   No. 14   1949", "sans", 14, (70, 62, 46))
    return s.old(52, 0.8, 0.4, [("across", 0.5), ("down", 0.5)], 0.9, 0.22, 0.3)


@printed
def vacate():
    """1928. The last thing the town was sent."""
    return notice(620, 860, [("bold", 22, "THE COMMONWEALTH OF MASSACHUSETTS", 66), ("text", 19, "METROPOLITAN DISTRICT WATER SUPPLY COMMISSION", 28), ("text", 0, "-", 20), ("fat", 86, "NOTICE", 100), ("bold", 28, "to the Inhabitants of", 44), ("fat", 62, "HARKEN", 62),
                             ("text", 22, "Take notice that all lands and buildings below", 58), ("text", 22, "the 530 foot line, being the property of the", 27), ("text", 22, "Commonwealth, are to be vacated on or before", 27), ("gothic", 58, "SUNDAY, OCTOBER 7, 1928", 74),
                             ("text", 22, "Trucks will be at the Meeting House from noon.", 46), ("text", 22, "Each person may bring what he can lift.", 27), ("bold", 24, "Every person must be signed for.", 44), ("text", 22, "The graves have been attended to.", 40), ("italic", 24, "By order of the Commission", 62)],
                  (206, 196, 160), 53, 20, yellow=0.6, stains=0.2, folds=[("across", 0.33), ("across", 0.66)], drips=0.2)


@printed
def postage():
    s = Sheet(520, 700, (208, 200, 172))
    s.middle(58, "UNITED STATES POST OFFICE", "bold", 27, fit=460), s.middle(98, "RATES OF POSTAGE", "fat", 42, fit=460), s.rule(40, 116, 480, thick=2)
    for k, (what, cost) in enumerate([("Letters, each ounce", "2c"), ("Drop letters", "1c"), ("Postal cards", "1c"), ("Air mail, half ounce", "5c"), ("Newspapers, 2 oz.", "1c"), ("Books, by the pound", "8c"), ("Parcels, 1st zone", "7c"), ("each added pound", "1c"), ("Registry fee", "15c"), ("Special delivery", "10c"), ("Money order to $5", "7c")]):
        y = 158 + 40 * k
        s.write(44, y, what, "text", 25), s.write(476, y, cost, "bold", 26, at="r")
        x0 = 54 + s.width(what, "text", 25)
        for px in np.arange(x0, 470 - s.width(cost, "bold", 26), 9):
            s.d.ellipse((px, y - 3, px + 2, y - 1), fill=BLACK)
    s.rule(40, 610, 480, thick=2), s.middle(644, "Letters for persons who have left", "italic", 23), s.middle(670, "are returned to the sender.", "italic", 23)
    return s.old(54, 0.8, 0.3, [("across", 0.5)], 0.6, 0.12)


@printed
def wanted():
    s = Sheet(480, 640, (204, 194, 160))
    s.middle(76, "WANTED", "slab", 72), s.middle(108, "FOR USING THE MAILS TO DEFRAUD", "bold", 23, fit=430)
    s.photo("found-p52", (120, 126, 360, 366), 2.6, border=2)
    s.middle(400, "ELIAS T. CROWE", "bold", 34)
    s.column(40, 432, 400, 560, "Age about 45. Dark hair, thin on top. Well spoken. Sells shares in a cemetery that is under water. Has gone by Crowell, Crow and Reverend Cross. / May be travelling with a sample case.", 21, lead=1.15)
    s.middle(588, "Notify the nearest POSTMASTER", "bold", 22), s.middle(614, "March 1927", "italic", 19)
    return s.old(55, 0.95, 0.3, [("across", 0.5), ("down", 0.5)], 0.7, 0.16)


# ---------------------------------------------------------------- what is pinned up in the diner

def card(wide, high, lines, seed, paper=(210, 204, 184), ruled=True, face="hand", size=30, color=BLUE, title=""):
    s = Sheet(wide, high, paper)
    if ruled:
        for k in range(int(high / 34)):
            s.rule(0, 58 + 34 * k, wide, (150, 164, 178))
        s.rule(0, 40, wide, (180, 110, 104), 2)
    rng = rand(seed)
    if title:
        s.middle(34 if ruled else 52, title, "type", 32, RED, fit=wide - 30)
    for k, line in enumerate(lines):
        s.write(22 + rng.uniform(-3, 5), (82 if ruled else 92) + k * (34 if ruled else size * 1.25) + rng.uniform(-2, 2), line, face, size, color, fit=wide - 40)
    return s.old(seed, 0.45, 0.25, [], 0.4, 0.08)


@printed
def found_coat():
    return card(500, 300, ["Man's brown overcoat, size 42.", "Been on the hook since spring.", "Nobody seems to have lost it.", "", "                      Ask Dot."], 61, title="FOUND")


@printed
def found_bicycle():
    return card(460, 280, ["Boys bicycle, red.", "By the lake road.", "No name on it.", "Will keep till Xmas."], 62, face="pencil", size=27, color=(54, 54, 60), title="FOUND")


@printed
def room_to_let():
    return card(480, 340, ["ROOM TO LET.", "Clean, quiet, lake side.", "Some gentleman's things still", "in it. You can have those.", "$6 a week.   Mrs. Coyle"], 63, paper=(204, 190, 146), ruled=False, face="pen", size=34, color=(40, 34, 32))


@printed
def supper():
    s = Sheet(560, 780, (196, 158, 84))
    s.middle(94, "NEW HARKEN GRANGE", "deco", 40, fit=500), s.middle(212, "Harvest", "script", 132, (96, 34, 20)), s.middle(312, "SUPPER", "slab", 96, (96, 34, 20)), s.rule(60, 338, 500, thick=4)
    s.middle(400, "SAT. NOV. 16   5.30 P.M.", "gothic", 56, fit=480), s.middle(452, "BEANS   BROWN BREAD   HAM", "deco", 30, fit=480), s.middle(490, "FOUR KINDS OF PIE", "deco", 30)
    s.middle(562, "Everybody comes.", "script", 52, (96, 34, 20)), s.middle(626, "Adults 75c      Children 35c", "bold", 32), s.middle(690, "Please bring a chair if you have one.", "italic", 27), s.middle(742, "There are more plates than people again.", "italic", 22)
    return s.old(64, 0.35, 0.3, [("across", 0.5)], 0.7, 0.2)


@printed
def league():
    s = Sheet(520, 660, (208, 204, 186))
    s.middle(48, "NEW HARKEN LANES", "type", 38), s.middle(80, "MEN'S LEAGUE   FRIDAYS AT 8   1957", "type", 21)
    names = ["E. DODD", "", "L. BOYCE", "F.", "", "SUB."]
    for k in range(7):
        s.rule(30, 104 + 66 * k, 490, thick=2)
    for px in (30, 210, 266, 322, 378, 434, 488):
        s.rule(px, 104, px + 2, thick=398)
    rng = rand(12)
    for r, name in enumerate(names):
        s.write(40, 148 + 66 * r, name, "type", 27)
        if r in (0, 2, 5):
            for c in range(5):
                if not (r == 5 and c > 1):
                    s.write(238 + 56 * c + rng.uniform(-3, 3), 148 + 66 * r + rng.uniform(-2, 2), str(rng.integers(88, 122)), "pencil", 26, (56, 56, 62), at="m")
    s.write(40, 540, "only us two again.", "pencil", 28, (56, 56, 62)), s.write(40, 576, "five shirts, though.", "pencil", 28, (56, 56, 62)), s.write(330, 620, "- Earl", "pencil", 28, (56, 56, 62))
    return s.old(65, 0.4, 0.35, [], 0.4, 0.08)


@printed
def pies():
    s = Sheet(420, 560, (44, 50, 46))
    chalk = np.random.default_rng(5)
    for k, (line, cost) in enumerate([("PIE", ""), ("apple", "20"), ("mince", "20"), ("squash", "20"), ("peach", "25"), ("w/ cheese", "5"), ("coffee", "10"), ("2nd cup", "-")]):
        ink_ = (200, 198, 186) if k else (206, 178, 120)
        s.write(36, 80 + 62 * k, line, "pencil", 46 if k else 60, ink_), s.write(384, 80 + 62 * k, cost, "pencil", 44, ink_, at="r")
    a = np.asarray(s.im, np.float32)
    dust = np.clip(cloud(420, 560, 70, 9) + 0.4, 0, 1) * 20 + chalk.normal(0, 5, (560, 420))
    s.im = Image.fromarray(np.uint8(np.clip(a * (0.80 + 0.2 * np.clip(cloud(420, 560, 5, 4, 2) + 0.6, 0, 1))[..., None] + dust[..., None], 0, 255)))
    return s


@printed
def greetings():
    s = Sheet(640, 420, (200, 190, 160))
    s.photo("valley", (0, 0, 640, 420), 0, crop=(0.0, 0.0, 1.0, 0.62), lift=1.5)
    a = np.asarray(s.im, np.float32) / 255
    y = np.mgrid[0:420, 0:640][0] / 420
    sky, sea = np.array((0.92, 0.72, 0.50)), np.array((0.36, 0.56, 0.60))
    k = np.clip((y - 0.45) * 7, 0, 1)[..., None]
    a = 0.30 * a + 0.70 * (sky * (1 - k) + sea * k) * (0.45 + 0.75 * a)
    s.im = Image.fromarray(np.uint8(np.clip(a, 0, 1) * 255))
    s.d = ImageDraw.Draw(s.im)
    for off, col in ((4, (90, 30, 24)), (0, (226, 206, 140))):
        s.write(40 + off, 110 + off, "Greetings from", "script", 60, col), s.write(38 + off, 370 + off, "HARKEN LAKE", "slab", 78, col, fit=570)
    return s.old(66, 0.4, 0.2, [], 0.3, 0.12)


# ---------------------------------------------------------------- tin

def tin(wide, high, ground, seed, much, dirt=0.30):
    s = Sheet(wide, high, ground)
    return s, lambda: s.rusted(seed, much, dirt)


def root_beer(seed, much):
    s, done = tin(900, 600, (126, 38, 22), seed, much)
    s.d.rounded_rectangle((18, 18, 882, 582), 30, outline=(206, 188, 136), width=9)
    s.middle(120, "DRINK", "deco", 66, (206, 188, 136), track=14), s.write(456, 322, "Birchmere", "script", 206, (60, 16, 10), at="m", turn=6), s.write(450, 314, "Birchmere", "script", 206, (214, 198, 150), at="m", turn=6)
    s.middle(462, "ROOT BEER", "slab", 84, (206, 188, 136)), s.middle(536, "It's the Water", "script", 54, (206, 188, 136))
    return done()


@printed
def tin_root_beer():
    return root_beer(71, 0.34)


@printed
def tin_oil():
    s, done = tin(620, 820, (196, 184, 146), 72, 0.44)
    s.d.polygon([(70, 110), (560, 250), (70, 390)], fill=(140, 34, 24), outline=(40, 34, 30)), s.write(220, 290, "PENNANT", "poster", 78, (208, 196, 156), at="m", fit=280)
    s.middle(520, "MOTOR OIL", "poster", 104, (32, 40, 60), fit=540), s.middle(600, "AT THE SIGN OF THE RED FLAG", "deco", 32, (32, 40, 60), fit=540), s.middle(720, "25c A QUART", "slab", 60, (140, 34, 24), fit=540)
    s.frame(16, (32, 40, 60), 6)
    return done()


@printed
def tin_tea():
    """1920s enamel: it was on a store when the water came."""
    s, done = tin(900, 420, (28, 52, 88), 73, 0.66, 0.5)
    s.frame(18, (198, 190, 160), 7), s.middle(180, "CEYLON STAR", "fat", 112, (204, 196, 164), fit=820), s.middle(330, "T E A", "slab", 120, (206, 172, 78))
    return done()


@printed
def tin_soap():
    s, done = tin(560, 700, (190, 180, 146), 74, 0.70, 0.5)
    s.middle(120, "WHITE", "fat", 118, (30, 60, 50)), s.middle(250, "HEN", "fat", 140, (30, 60, 50))
    s.d.ellipse((170, 300, 400, 470), fill=(210, 204, 186), outline=(30, 60, 50), width=6), s.d.ellipse((350, 266, 430, 346), fill=(210, 204, 186), outline=(30, 60, 50), width=6), s.d.polygon([(428, 300), (458, 312), (426, 322)], fill=(150, 60, 30))
    s.middle(580, "SOAP", "slab", 110, (30, 60, 50)), s.middle(650, "GETS IT OUT", "deco", 44, (130, 44, 30))
    s.frame(14, (30, 60, 50), 5)
    return done()


@printed
def tin_condemned():
    s, done = tin(620, 460, (190, 184, 160), 75, 0.52, 0.5)
    s.middle(74, "MET. WATER SUPPLY COMM.", "bold", 38, fit=560), s.middle(196, "CONDEMNED", "poster", 116, (126, 28, 20), fit=560), s.middle(274, "NO ENTRY AFTER", "deco", 46, fit=540), s.middle(354, "OCT. 7, 1928", "poster", 78, fit=520), s.middle(418, "TAKE WHAT YOU CAN LIFT", "deco", 32, fit=540)
    s.frame(12, BLACK, 5)
    return done()


@printed
def tin_no_bathing():
    s, done = tin(640, 620, (198, 190, 160), 76, 0.36)
    s.middle(74, "METROPOLITAN DISTRICT COMMISSION", "deco", 28, (26, 56, 46), fit=570), s.middle(176, "PUBLIC", "poster", 92, (26, 56, 46)), s.middle(278, "WATER SUPPLY", "poster", 92, (26, 56, 46), fit=570)
    s.rule(60, 304, 580, (26, 56, 46), 4)
    for k, line in enumerate(("NO BATHING", "NO BOATS", "NO FISHING", "NO SWIMMING AFTER DARK")):
        s.middle(362 + 58 * k, line, "deco", 48 if k < 3 else 36, (130, 34, 24) if k == 3 else (26, 56, 46), fit=570)
    s.frame(14, (26, 56, 46), 5)
    return done()


@printed
def tin_tobacco():
    s, done = tin(820, 460, (34, 44, 36), 77, 0.40)
    s.middle(130, "SMOKE", "deco", 62, (204, 180, 110), track=18), s.middle(280, "Old Dover", "script", 190, (208, 196, 158), fit=690), s.middle(400, "CIGARETTES   SO MILD YOU FORGET", "deco", 40, (204, 180, 110), fit=740)
    s.frame(16, (204, 180, 110), 6)
    return done()


# ---------------------------------------------------------------- the office

@printed
def final_notice():
    s = Sheet(420, 560, (206, 190, 176))
    s.write(28, 50, "SUFFOLK LIGHT & POWER CO.", "sansbold", 24, fit=360), s.write(28, 76, "Boston 11, Mass.", "sans", 16), s.rule(28, 90, 392, thick=2)
    s.write(28, 134, "W. Dunning", "type", 24), s.write(28, 160, "Rm. 312, 40 Beach St.", "type", 21)
    for k, (a, b) in enumerate([("August", "4.10"), ("September", "4.35"), ("October", "5.02")]):
        s.write(40, 214 + 32 * k, a, "type", 23), s.write(380, 214 + 32 * k, b, "type", 23, at="r")
    s.rule(270, 292, 392), s.write(40, 322, "NOW DUE", "sansbold", 23), s.write(380, 322, "$13.47", "type", 26, at="r")
    s.write(210, 440, "FINAL NOTICE", "poster", 66, (150, 36, 26), at="m", turn=9)
    s.write(28, 530, "Service will be discontinued without further word.", "italic", 17, fit=364)
    return s.old(81, 0.3, 0.2, [("across", 0.34), ("across", 0.67)], 0.6, 0.06)


@printed
def terms():
    s = Sheet(560, 380, (204, 196, 168))
    s.middle(78, "TERMS", "bold", 50, track=12), s.rule(200, 98, 360, thick=2), s.middle(158, "$25 a day and expenses.", "type", 36), s.middle(206, "Three days in advance.", "type", 36), s.middle(272, "No divorce work.", "type", 32), s.middle(332, "I will need a photograph.", "type", 32)
    s.frame(14, BLACK, 2)
    return s.old(82, 0.9, 0.3, [], 0.4, 0.12)


@printed
def boxing():
    s = Sheet(520, 820, (200, 170, 88))
    s.middle(80, "MECHANICS HALL", "poster", 62, (130, 28, 20), fit=460), s.middle(124, "HUNTINGTON AVE.", "deco", 30), s.middle(222, "BOXING", "slab", 100, fit=470), s.middle(276, "FRI. SEPT. 20   8.30 P.M.", "gothic", 50, fit=460)
    s.photo("found-p56", (40, 300, 250, 530), 3.2, border=3), s.photo("found-p52", (270, 300, 480, 530), 3.2, border=3)
    s.middle(580, "T. RILEY", "poster", 46, x=145, fit=210), s.middle(580, "KID MORAN", "poster", 46, x=375, fit=210), s.middle(612, "South Boston", "italic", 24, x=145), s.middle(612, "Lowell", "italic", 24, x=375), s.middle(676, "10 ROUNDS", "slab", 58, (130, 28, 20)), s.middle(730, "AND FOUR OTHER BOUTS", "deco", 34, fit=460), s.middle(784, "$1.50   $2.50   RINGSIDE $4", "gothic", 40, fit=450)
    return s.old(83, 0.6, 0.35, [("across", 0.5)], 0.7, 0.25)


@printed
def index_card():
    s = Sheet(420, 250, (212, 206, 186))
    for k in range(6):
        s.rule(0, 68 + 32 * k, 420, (150, 164, 178))
    for k, line in enumerate(("DELANEY, Ruth", "went out Mar. 2 1951, blue coat", "sister in Fall River - no", "Greyhound - yes", "Bangor!  Apr. 19.  FOUND")):
        s.write(20, 62 + 34 * k, line, "type" if k == 0 else "hand", 26 if k == 0 else 21, BLACK if k == 0 else BLUE, fit=380)
    return s.old(84, 0.7, 0.2, [], 0.3, 0.1)


# ---------------------------------------------------------------- 1928, when it was dry

@printed
def alphabet():
    s = Sheet(2400, 190, (30, 46, 38))
    for k in range(26):
        x0 = 2400 * k / 26
        s.d.line((x0, 0, x0, 190), (70, 84, 70), 2)
        s.write(x0 + 46, 132, chr(65 + k) + chr(97 + k), "script", 76, (204, 200, 176), at="m", fit=86)
    for y0, y1, y2 in ((44, 88, 132),):
        s.rule(0, y0, 2400, (90, 104, 86)), s.rule(0, y2, 2400, (90, 104, 86))
        for px in range(0, 2400, 16):
            s.rule(px, y1, px + 8, (90, 104, 86))
    return s.old(91, 0.5, 0.25, [], 0.3, 0.15)


@printed
def october():
    """The seedsman's calendar in the Hale kitchen. Somebody has crossed the days off."""
    s = Sheet(520, 760, (208, 198, 166))
    s.photo("road", (30, 30, 490, 300), 0, crop=(0.1, 0.0, 0.9, 0.8), lift=1.6)
    s.middle(340, "AMOS PEASE, SEEDS & GRAIN, WARE", "bold", 25, fit=450), s.middle(396, "OCTOBER 1928", "fat", 46, (120, 40, 26))
    for k, d in enumerate("SMTWTFS"):
        s.write(62 + 66 * k, 436, d, "bold", 24, at="m")
    day, rng = 1, rand(7)
    for r in range(5):
        for c in range(7):
            if (r, c) >= (0, 1) and day <= 31:  # the 1st was a Monday
                px, py = 62 + 66 * c, 480 + 62 * r
                s.write(px, py, str(day), "text", 34, (120, 40, 26) if c == 0 else BLACK, at="m")
                if day < 7:
                    s.d.line((px - 18 + rng.uniform(-3, 3), py + 4, px + 18, py - 28 + rng.uniform(-3, 3)), (60, 60, 66), 3), s.d.line((px - 16, py - 28 + rng.uniform(-3, 3), px + 18, py + 4), (60, 60, 66), 3)
                if day == 7:
                    s.d.ellipse((px - 25, py - 36, px + 25, py + 12), outline=(60, 60, 66), width=3)
                day += 1
    return s.old(92, 0.9, 0.3, [], 0.4, 0.14)


@printed
def flag():
    """Forty-eight stars, as it was from 1912 to 1959."""
    s = Sheet(1140, 600, (196, 188, 164))
    for k in range(0, 13, 2):
        s.d.rectangle((0, k * 600 / 13, 1140, (k + 1) * 600 / 13), fill=(112, 26, 28))
    s.d.rectangle((0, 0, 456, 7 * 600 / 13), fill=(28, 34, 62))
    for r in range(6):
        for c in range(8):
            px, py = 456 * (c + 0.5) / 8, 323 * (r + 0.5) / 6
            s.d.polygon([(px + (19 if j % 2 == 0 else 7.6) * math.sin(j * math.pi / 5), py - (19 if j % 2 == 0 else 7.6) * math.cos(j * math.pi / 5)) for j in range(10)], fill=(206, 200, 180))
    return s.old(94, 0.7, 0.35, [(0, 0.33), (0, 0.67), (1, 0.5)], 0.35, 0.16)


@printed
def seeds():
    s = Sheet(420, 600, (202, 190, 150))
    s.d.rectangle((24, 24, 396, 576), outline=(60, 76, 44), width=5)
    s.middle(84, "PEASE'S", "fat", 58, (60, 76, 44)), s.middle(128, "TESTED SEEDS", "bold", 34, fit=340)
    rng = rand(6)
    for k in range(7):  # beans
        a, cx, cy = rng.uniform(0, 3), 210 + rng.uniform(-90, 90), 300 + rng.uniform(-110, 110)
        for j in range(8):
            px, py = cx + (j - 3.5) * 15 * math.cos(a), cy + (j - 3.5) * 15 * math.sin(a) + 4 * math.sin(j)
            s.d.ellipse((px - 12, py - 10, px + 12, py + 11), fill=(92 + 5 * j, 116 + 4 * j, 52), outline=(52, 66, 34))
    s.middle(492, "HARKEN WONDER", "fat", 38, (120, 40, 26), fit=340), s.middle(534, "POLE BEANS   1928", "bold", 28)
    return s.old(93, 0.9, 0.35, [], 0.4, 0.2)


if __name__ == "__main__":
    ink.FONTS = os.path.expanduser(sys.argv[1])
    os.makedirs(OUT, exist_ok=True)
    for name in sys.argv[2:] or MAKE:
        s = MAKE[name]()
        s.im.save(f"{OUT}/{name}.jpg", quality=86)
        print(name, s.im.size, os.path.getsize(f"{OUT}/{name}.jpg") // 1024, "KB", flush=True)
