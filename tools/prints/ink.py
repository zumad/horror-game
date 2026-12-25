"""What every printed thing in the game is made with: letters, columns, photographs in dots, and years."""
import os

import numpy as np
from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont, ImageOps

HERE = os.path.dirname(os.path.abspath(__file__))
OURS = os.path.join(HERE, "..", "..", "assets", "fonts")
FONTS = ""  # make.py says where
PHOTOS = [os.path.join(HERE, "photos"), os.path.join(HERE, "..", "..", "assets", "people"), os.path.join(HERE, "..", "..", "assets", "prints")]
FACES = {"text": "old-standard-tt-400-normal", "italic": "old-standard-tt-400-italic", "bold": "old-standard-tt-700-normal", "gothic": "league-gothic-400-normal", "narrow": "oswald-400-normal",
         "black": "unifrakturcook-700-normal", "slab": "alfa-slab-one-400-normal", "script": "lobster-two-700-italic", "sans": "libre-franklin-400-normal", "sansbold": "libre-franklin-700-normal",
         "heavy": "libre-franklin-900-normal", "deco": "josefin-sans-700-normal", "thin": "josefin-sans-400-normal", "fat": "abril-fatface-400-normal", "poster": "anton-400-normal",
         "type": "SpecialElite", "hand": "HomemadeApple", "pen": "LaBelleAurore", "scrawl": "ReenieBeanie", "pencil": "NothingYouCouldDo"}
_seen = {}


def font(face, size):
    key = (face, round(size))
    if key not in _seen:
        name = FACES[face]
        path = os.path.join(FONTS, name + ".ttf")
        _seen[key] = ImageFont.truetype(path if os.path.exists(path) else os.path.join(OURS, name + ".ttf"), round(size))
    return _seen[key]


def rand(seed):
    return np.random.default_rng(seed)


def cloud(wide, high, cell, seed, octaves=4):
    """Soft noise, about -1 to 1. A cell is that many pixels wide."""
    rng, out, total = rand(seed), np.zeros((high, wide), np.float32), 0.0
    for k in range(octaves):
        size = max(1.0, cell / 2 ** k)
        small = rng.standard_normal((max(2, int(high / size) + 2), max(2, int(wide / size) + 2))).astype(np.float32)
        out += np.asarray(Image.fromarray(small).resize((wide, high), Image.BICUBIC)) * 0.6 ** k
        total += 0.6 ** (2 * k)
    return out / np.sqrt(total) / 1.5


class Sheet:
    """A piece of paper, tin or cloth, and what has been put on it."""

    def __init__(self, wide, high, paper=(196, 186, 160)):
        self.w, self.h = wide, high
        self.im = Image.new("RGB", (wide, high), paper)
        self.d = ImageDraw.Draw(self.im)

    def width(self, words, face, size, track=0):
        return font(face, size).getlength(words) + track * max(0, len(words) - 1)

    def write(self, x, y, words, face, size, ink=(30, 27, 24), at="l", track=0, turn=0, fit=None):
        """y is the foot of the letters. Never wider than fit."""
        if fit:
            while size > 5 and self.width(words, face, size, track) > fit:
                size -= max(1, size * 0.02)
        f, w = font(face, size), self.width(words, face, size, track)
        x -= {"l": 0, "m": w / 2, "r": w}[at]
        if turn:
            pad = int(size * 1.4)
            mask = Image.new("L", (int(w) + 2 * pad, 2 * pad))
            ImageDraw.Draw(mask).text((pad, pad), words, 255, f, "ls")
            mask = mask.rotate(turn, Image.BICUBIC, expand=True)
            self.im.paste(Image.new("RGB", mask.size, ink), (int(x + w / 2 - mask.width / 2), int(y - mask.height / 2)), mask)
            return size
        if track:
            for c in words:
                self.d.text((x, y), c, ink, f, "ls")
                x += f.getlength(c) + track
        else:
            self.d.text((x, y), words, ink, f, "ls")
        return size

    def middle(self, y, words, face, size, ink=(30, 27, 24), **more):
        return self.write(more.pop("x", self.w / 2), y, words, face, size, ink, at="m", **more)

    def rule(self, x0, y, x1, ink=(40, 36, 32), thick=1):
        self.d.rectangle((x0, y, x1, y + thick - 1), ink)

    def frame(self, inset, ink, thick=2):
        for k in range(thick):
            self.d.rectangle((inset + k, inset + k, self.w - 1 - inset - k, self.h - 1 - inset - k), outline=ink)

    def column(self, x, y, wide, foot, story, size=11, ink=(44, 40, 35), face="text", lead=1.16, indent=True):
        """Sets a story, both edges straight, until the column is full. Returns where it stopped."""
        f, words, line, first = font(face, size), story.split(), [], indent
        space = f.getlength(" ")
        for k, word in enumerate(words + [None]):
            new = word == "/"
            room = wide - (size if first else 0)
            if word is None or new or (line and sum(f.getlength(w) for w in line) + space * len(line) + f.getlength(word) > room):
                if line:
                    full = sum(f.getlength(w) for w in line)
                    gap = (room - full) / (len(line) - 1) if len(line) > 1 and not (word is None or new) else space
                    at = x + (size if first else 0)
                    for w in line:
                        self.d.text((at, y), w, ink, f, "ls")
                        at += f.getlength(w) + min(gap, space * 3.2)
                    y += size * lead
                line, first = [], new and indent
                if y > foot or word is None:
                    return y
            if not new:
                line.append(word)
        return y

    def photo(self, name, box, dots=3.0, ink=(26, 24, 22), crop=None, lift=1.0, border=0):
        """A photograph as a newspaper prints one: dots, the darker the bigger. dots 0 is a real print."""
        x0, y0, x1, y1 = [round(v) for v in box]
        for folder in PHOTOS:
            if os.path.exists(os.path.join(folder, name + ".jpg")):
                im = Image.open(os.path.join(folder, name + ".jpg")).convert("L")
                break
        else:
            raise SystemExit(f"no photograph called {name}")
        if crop:
            im = im.crop([round(c * s) for c, s in zip(crop, (im.width, im.height, im.width, im.height))])
        im = ImageOps.autocontrast(ImageOps.fit(im, (x1 - x0, y1 - y0), Image.LANCZOS), cutoff=1)
        g = np.clip(np.asarray(im, np.float32) / 255 * lift, 0, 1)
        if dots:
            y, x = np.mgrid[0:y1 - y0, 0:x1 - x0].astype(np.float32)
            u, v = (x + y) * 0.7071 / dots, (x - y) * 0.7071 / dots
            screen = 0.5 + 0.25 * (np.cos(2 * np.pi * u) + np.cos(2 * np.pi * v))
            dark = np.clip((1 - g - screen) * 2.2 + 0.5, 0, 1) * 0.9 + 0.08
        else:
            dark = 1 - g
        here = np.asarray(self.im.crop((x0, y0, x1, y1)), np.float32)
        out = here * (1 - dark[..., None]) + np.array(ink, np.float32) * dark[..., None]
        self.im.paste(Image.fromarray(np.uint8(np.clip(out, 0, 255))), (x0, y0))
        self.d = ImageDraw.Draw(self.im)
        if border:
            self.d.rectangle((x0, y0, x1 - 1, y1 - 1), outline=ink, width=border)

    def old(self, seed, yellow=0.5, stains=0.3, folds=(), worn=0.4, fade=0.12, drips=0.0):
        """Years: ink gone thin, edges brown, damp, and the creases it was folded along. Folds are (across or down, where 0..1)."""
        a = np.asarray(self.im, np.float32) / 255
        w, h, rng = self.w, self.h, rand(seed)
        y, x = np.mgrid[0:h, 0:w].astype(np.float32)
        big, fine = cloud(w, h, w / 3, seed), cloud(w, h, 9, seed + 1, 3)
        light = a.max(axis=(0, 1)) * 0.96
        a = a + (light - a) * (fade * (1 + 0.8 * fine + 0.6 * big))[..., None].clip(0, 0.8)  # the ink
        edge = np.minimum(np.minimum(x, w - x), np.minimum(y, h - y)) / min(w, h)
        brown = yellow * (0.35 + 0.35 * big + 0.9 * np.exp(-edge * 14 - 0.4 * fine))
        a *= 1 - brown.clip(0, 1)[..., None] * np.array([0.16, 0.30, 0.52])
        for _ in range(int(9 * stains)):  # damp, that dried from the outside in
            cx, cy, r = rng.uniform(-0.1, 1.1) * w, rng.uniform(-0.1, 1.1) * h, rng.uniform(0.08, 0.34) * min(w, h)
            d = np.hypot(x - cx, y - cy) / r + 0.35 * cloud(w, h, r, int(rng.integers(1 << 30)), 4)
            ring = np.exp(-np.square((d - 1) / 0.035)) * 0.34 + (d < 1) * 0.10
            a *= 1 - (ring * rng.uniform(0.4, 1.0))[..., None] * np.array([0.45, 0.62, 0.80])
        for _ in range(int(60 * stains)):  # foxing
            cx, cy, r = rng.uniform(0, w), rng.uniform(0, h), rng.uniform(1.0, 5.0) * w / 900
            x0, x1, y0, y1 = int(max(0, cx - 4 * r)), int(min(w, cx + 4 * r)), int(max(0, cy - 4 * r)), int(min(h, cy + 4 * r))
            spot = np.exp(-np.hypot(x[y0:y1, x0:x1] - cx, y[y0:y1, x0:x1] - cy) / r)
            a[y0:y1, x0:x1] *= 1 - 0.5 * spot[..., None] * np.array([0.35, 0.60, 0.85])
        if drips:
            col = cloud(w, 2, w / 26, seed + 7, 3)[:1]
            a *= 1 - (drips * np.clip(col - 0.35, 0, 1) * np.clip(1.15 - y / h + 0.4 * fine, 0, 1))[..., None] * np.array([0.55, 0.72, 0.88])
        for way, at in folds:
            d = (y - at * h if way == "across" else x - at * w) + 1.5 * fine
            a = a + (light - a) * (np.exp(-np.square(d / 1.3)) * (0.55 + 0.45 * fine).clip(0, 1) * worn * 1.6)[..., None].clip(0, 0.85)
            a *= 1 - 0.16 * np.exp(-np.abs(d - 3) / 5)[..., None]
        a *= 1 + 0.035 * fine[..., None] + 0.05 * big[..., None]
        self.im = Image.fromarray(np.uint8(np.clip(a, 0, 1) * 255))
        self.d = ImageDraw.Draw(self.im)
        return self

    def rusted(self, seed, much=0.5, dirt=0.35):
        """Enamel on iron: chipped at the edges and the nails, and what ran out of the chips."""
        a = np.asarray(self.im, np.float32) / 255
        w, h = self.w, self.h
        y, x = np.mgrid[0:h, 0:w].astype(np.float32)
        big, mid, fine = cloud(w, h, w / 4, seed), cloud(w, h, w / 14, seed + 1), cloud(w, h, 7, seed + 2, 3)
        edge = np.minimum(np.minimum(x, w - x), np.minimum(y, h - y)) / min(w, h)
        near = np.full((h, w), 9.0, np.float32)
        for cx, cy in ((0.03, 0.05), (0.97, 0.05), (0.03, 0.95), (0.97, 0.95)):
            near = np.minimum(near, np.hypot(x - cx * w, y - cy * h) / min(w, h))
        gone = 0.9 * mid + 0.5 * big + 0.35 * fine + 1.5 * np.exp(-edge * 26) + 1.6 * np.exp(-near * 16) - (1.75 - 1.5 * much)
        bare = np.clip(gone * 5, 0, 1)[..., None]
        halo = np.clip((gone + 0.22) * 4, 0, 1)[..., None]
        run = np.maximum.accumulate(bare[..., 0] * (1 + 0.0 * y), axis=0)
        fall = np.zeros_like(run)
        carry = np.zeros(w, np.float32)
        for k in range(h):
            carry = np.maximum(carry * (1 - 3.2 / h), bare[k, :, 0])
            fall[k] = carry
        streak = (fall * np.clip(0.4 + 0.9 * cloud(w, h, 11, seed + 5, 2) * 1.0, 0, 1))[..., None]
        rust = np.array([0.245, 0.140, 0.085]) * (1 + 0.45 * fine[..., None] + 0.3 * mid[..., None])
        a *= 1 - dirt * (0.55 + 0.45 * big[..., None]).clip(0, 1) * np.array([0.6, 0.7, 0.8])
        a *= 1 - 0.62 * streak * np.array([0.35, 0.62, 0.85])
        a = a * (1 - 0.55 * halo) + 0.55 * halo * np.array([0.32, 0.21, 0.13])
        a = a * (1 - bare) + bare * rust
        self.im = Image.fromarray(np.uint8(np.clip(a, 0, 1) * 255))
        self.d = ImageDraw.Draw(self.im)
        return self
