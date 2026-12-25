"""The two older photographs: a girl at school in 1956, and everybody in Harken on the last day of it, 1928.

    python album.py [names] [girl] [lastday] [--quick]

The people are made like the ones in make.py, only smaller: nobody in the second picture is more than a few
fingers high. Names are h00 to h17, eighteen people who each stand in it twice, the second time the other way
round, in another coat and another hat. Writes assets/people/girl.jpg, the same as nancy.jpg with her face in it, and assets/people/lastday.jpg.
"""
import math
import os
import sys

import bpy
import numpy as np
from mathutils import Matrix
from PIL import Image, ImageFilter

import barber
import cast
import drape
import figure as F
import hair as H
import head
import human
import look
import make
import mesh as M
import outfit
import skin
import told
from figure import CLOTH, ENAMEL, LEATHER, STRAND, unit
from skin import noise, step
from watch import camera, stage

MEN = [24, 31, 38, 45, 53, 61, 70, 79]
WOMEN = [22, 34, 47, 58, 67, 76]
CHILDREN = [("male", 7), ("female", 9), ("male", 11), ("female", 6)]
PEOPLE = {f"h{k:02}": who for k, who in enumerate([("male", y) for y in MEN] + [("female", y) for y in WOMEN] + CHILDREN)}

# What sets one plain face apart from the next: pairs of shapes, one of each at a time.
APART = [("head/head-oval", "head/head-square", "head/head-round", "head/head-rectangular"), ("nose/nose-hump-incr", "nose/nose-point-up", "nose/nose-point-down"), ("nose/nose-width3-incr", "nose/nose-width1-decr", "nose/nose-volume-incr"),
         ("chin/chin-width-incr", "chin/chin-width-decr", "chin/chin-prominent-incr"), ("cheek/*-cheek-bones-incr", "cheek/*-cheek-volume-decr", "cheek/*-cheek-volume-incr"), ("eyebrows/eyebrows-trans-down", "eyebrows/eyebrows-angle-down", "eyebrows/eyebrows-trans-forward"),
         ("ears/*-ear-wing-incr", "ears/*-ear-scale-incr", "ears/*-ear-scale-decr"), ("mouth/mouth-scale-horiz-incr", "mouth/mouth-upperlip-volume-decr", "mouth/mouth-lowerlip-volume-incr"), ("asym/asym-nose-1-l", "asym/asym-nose-2-r", "asym/asym-brown-1-r"),
         ("asym/asym-jaw-1-l", "asym/asym-mouth-1-r", "asym/asym-eye-1-l"), ("forehead/forehead-scale-vert-incr", "forehead/forehead-scale-vert-decr", "forehead/forehead-temple-decr")]
# The town kept working clothes and one good set. Dark, all of it.
WOOL = [(0.030, 0.030, 0.034), (0.055, 0.050, 0.044), (0.085, 0.078, 0.066), (0.022, 0.022, 0.026), (0.120, 0.108, 0.088), (0.045, 0.047, 0.055)]
WHERE = {}  # the mouth of whoever is being made


def draw(name):
    return np.random.default_rng(1928 + int(name[1:]) * 7 if name[1:].isdigit() else 1950)


def shape(name, sex, years):
    rng = draw(name)
    grown = years >= 16
    out = human.macro(sex, years, muscle=rng.uniform(0.35, 0.62) if sex == "male" else 0.42, weight=rng.uniform(0.32, 0.72), height=rng.uniform(0.35, 0.65))
    for ways in APART:
        out[ways[rng.integers(len(ways))]] = rng.uniform(0.2, 0.6) * (1 if grown else 0.35)
    if grown:
        out |= {"head/head-age-incr": 0.35 * step(25, 60, years), "eyes/*-eye-bag-incr": 0.5 * step(30, 65, years), "mouth/mouth-laugh-lines-in": 0.5 * step(30, 60, years)}
    # Level, all of them. Nobody told them to be.
    return {**out, "mouthFrownLeft": 0.12, "mouthFrownRight": 0.10, "mouthClose": 0.0}


def complexion(name, sex, years):
    """How the skin is, and the hair, and what the barber may do."""
    rng = draw(name)
    old = float(step(25, 78, years))
    gray = float(step(42, 74, years))
    dark = np.array([(0.016, 0.012, 0.010), (0.040, 0.026, 0.017), (0.075, 0.046, 0.026), (0.150, 0.092, 0.045)][rng.integers(4)]) * (1 - gray) + gray * np.array([0.36, 0.35, 0.33])
    kind = "caucasian_" + sex
    shares = {f"young_{kind}": max(0.0, 1 - 2.4 * old), f"middleage_{kind}": max(0.0, 1 - abs(2 * old - 1)), f"old_{kind}": max(0.0, 2 * old - 1)}
    total = sum(shares.values())
    look_ = dict(head.LOOKS["earl" if sex == "male" else "dot"], photo={k: v / total for k, v in shares.items() if v > 0.02}, age=old, skin=tuple(np.array([0.46, 0.30, 0.22]) * rng.uniform(0.85, 1.12)),
                 lip=(0.36, 0.20, 0.17), lipstick=False, blush=0.1, root=tuple(dark * 0.9 + 0.02), brow=tuple(dark * 0.8), stubble_tint=tuple(dark + 0.02), beard=0.35 if sex == "male" else 0, spots=0.8 * old)
    for crease in ("forehead", "frown", "crow", "under", "laugh", "neck", "tired", "pucker"):
        look_[crease] *= 0.15 + 1.1 * old
    if years < 16:
        look_ |= dict(age=0.0, beard=0, freckles=0.9, oily=0.6)
        for crease in ("forehead", "frown", "crow", "under", "laugh", "neck", "tired", "pucker"):
            look_[crease] = 0.04
        look_["lip"] = (0.42, 0.265, 0.215)
    return look_, dark, gray, rng


# ---------------------------------------------------------------- hats

def turned(profile, place, tint, band=None, wide=0.89, long=1.09, sides=64, bend=None):
    """A hat on the wheel: profile as (radius, height), from the rim to the middle of the top. band: which rows are ribbon."""
    a = np.linspace(0, 2 * np.pi, sides, endpoint=False)
    fine = np.linspace(0, len(profile) - 1, len(profile) * 4)
    r, y = (np.interp(fine, np.arange(len(profile)), [p[k] for p in profile]) for k in (0, 1))
    points = np.stack([np.sin(a)[None] * r[:, None] * wide, np.repeat(y[:, None], sides, 1), np.cos(a)[None] * r[:, None] * long], -1)
    if bend:
        points = bend(points, a[None], r[:, None])
    color = np.broadcast_to(np.asarray(tint, float), (*points.shape[:2], 3)).copy()
    if band:
        color[(fine >= band[0]) & (fine <= band[1])] *= 0.35
    turn = Matrix.Rotation(place[1], 3, "X") @ Matrix.Rotation(place[2], 3, "Z")
    return (points.reshape(-1, 3) @ np.array(turn).T) + place[0], F.grid(len(fine), sides, True), color.reshape(-1, 3)


def fedora(at, tint, rng):
    def bend(p, a, r):
        rim = step(0.095, 0.150, r)
        p[..., 1] += rim * (0.020 * np.sin(a) ** 2 - 0.012 * np.cos(a))
        top = step(0.045, 0.085, p[..., 1])
        p[..., 0] *= 1 - 0.30 * top * step(0.2, 1.0, np.cos(a))  # pinched in front
        p[..., 1] -= 0.018 * step(0.050, 0.0, r) * top
        return p
    return turned([(0.150, 0.0), (0.125, 0.002), (0.099, 0.004), (0.094, 0.010), (0.092, 0.034), (0.091, 0.036), (0.087, 0.072), (0.078, 0.098), (0.055, 0.108), (0.0001, 0.108)], (at, rng.uniform(-0.05, 0.08), rng.uniform(-0.08, 0.08)), tint, (3, 4), bend=bend)


def bowler(at, tint, rng):
    def bend(p, a, r):
        p[..., 1] += step(0.095, 0.138, r) * 0.022 * np.sin(a) ** 2
        return p
    return turned([(0.136, 0.004), (0.120, 0.0), (0.098, 0.003), (0.094, 0.010), (0.093, 0.030), (0.092, 0.032), (0.088, 0.062), (0.074, 0.088), (0.045, 0.103), (0.0001, 0.108)], (at, rng.uniform(-0.04, 0.06), 0), tint, (3, 4), bend=bend)


def cap(at, tint, rng):
    def bend(p, a, r):
        front = step(-0.2, 0.9, np.cos(a))
        rim = step(0.088, 0.128, r) * (p[..., 1] < 0.014)
        p[..., 2] -= rim * (1 - front) * (r - 0.092) * -np.cos(a) * -1.0
        p[..., 0] = np.where(rim * (1 - front) > 0, p[..., 0] * (1 - (1 - front) * (1 - 0.092 / r)), p[..., 0])
        p[..., 1] -= rim * front * 0.012
        crown = p[..., 1] > 0.016
        p[..., 2] += crown * 0.012
        p[..., 1] -= crown * 0.020 * step(-0.2, 1, np.cos(a)) * step(0.02, 0.10, r)
        return p
    return turned([(0.128, 0.0), (0.105, 0.004), (0.093, 0.006), (0.094, 0.018), (0.110, 0.034), (0.117, 0.050), (0.105, 0.066), (0.065, 0.076), (0.0001, 0.078)], (at, rng.uniform(-0.02, 0.10), rng.uniform(-0.12, 0.12)), tint, None, bend=bend)


def cloche(at, tint, rng):
    def bend(p, a, r):
        p[..., 1] -= step(0.06, 0.0, p[..., 1]) * (0.040 * step(0.6, -0.8, np.cos(a)) + 0.022 * np.sin(a) ** 2)
        return p
    return turned([(0.118, -0.022), (0.108, -0.014), (0.101, -0.006), (0.100, 0.016), (0.099, 0.018), (0.095, 0.055), (0.080, 0.088), (0.050, 0.106), (0.0001, 0.112)], (at + [0, -0.010, 0], rng.uniform(0.0, 0.10), rng.uniform(-0.05, 0.05)), tint, (2, 3), bend=bend)


def straw(at, tint, rng):
    return turned([(0.155, -0.004), (0.125, 0.004), (0.100, 0.006), (0.096, 0.012), (0.094, 0.032), (0.092, 0.034), (0.084, 0.058), (0.070, 0.066), (0.0001, 0.067)], (at + [0, 0.004, 0], rng.uniform(-0.04, 0.05), rng.uniform(-0.05, 0.05)), tint, (3, 4))


def crown(name, sex, years):
    """The barber, and the hatter: two hats for each head, for the two times it is in the picture."""
    look_, dark, gray, rng = complexion(name, sex, years)

    def on(fig, scalp, m, rng_):
        if sex == "male" and years > 66:
            barber.harry(fig, scalp, m, rng_, snow=dark)
        elif sex == "male":
            barber.short(fig, scalp, m, rng_, dark, np.array([0.34, 0.33, 0.31]), part=0.036 if rng.random() < 0.6 else 9, tall=0.8, grayer=2.2 * gray)
        elif years >= 16:
            barber.waves(fig, scalp, m, rng_, lambda n: dark * rng_.uniform(0.75, 1.3, (n, 1)))
        else:
            bob(fig, scalp, m, rng_, dark, ribbon=False)
        if sex == "male" and 40 < years < 75:
            whiskers(fig, scalp, rng_, dark, full=years in (61, 53))
        at = np.array([0, scalp.eye_y + 0.046, scalp.middle[2] + 0.004])
        size = (1.10 if sex == "male" else 1.15) * (1.0 if years >= 16 else 0.94)
        felt = [np.array(WOOL[rng.integers(len(WOOL))]) * rng.uniform(0.8, 1.6) for _ in range(2)]
        kinds = {"male": [fedora, bowler, cap, fedora, straw] if years >= 16 else [cap, cap], "female": [cloche, cloche, cloche, fedora] if years >= 16 else [cloche, cloche]}[sex]
        for k in range(2):
            if rng.random() < (0.26 if years >= 16 else 0.5):
                continue
            kind = kinds[rng.integers(len(kinds))]
            p, f, c = kind(at * 0, felt[k] if kind is not straw else (0.46, 0.38, 0.22), rng)
            fig.add(f"hat{k}", p * size + at, f, CLOTH, c, "head")
        return dict(brow=tuple(dark * 0.8 + 0.01), lash=(0.02, 0.016, 0.014), lashes=(50, 0.5, 0.00030), hairs=260, long=0.0080)
    return on


def bob(fig, scalp, m, rng, dark, ribbon=True, fine=1):
    """A child's hair: cut straight all round by somebody's mother, with a fringe."""
    c = scalp.middle
    count = 5200 * fine
    roots = scalp.roots(count, m, rng)
    a = scalp.around(roots)

    def way(p):
        d = p - c
        front = step(1.1, 0.5, scalp.around(p))
        side = np.sign(d[:, 0]) * np.minimum(1, np.abs(d[:, 0]) / 0.02)
        up = step(0.055, 0.090, d[:, 1])
        return np.stack([side * (0.75 * up + 0.05) * (1 - 0.8 * front), -0.25 - 0.9 * (1 - up), 0.85 * front * up - 0.35 * (1 - front) * up], 1)
    fringe = step(0.95, 0.70, a)
    # Longer toward the temples, where it runs into the rest, and no two cut quite level.
    brow = scalp.eye_y + 0.030 - 0.085 * step(0.30, 0.80, a) ** 1.5 + rng.normal(0, 0.0022 + 0.010 * step(0.30, 0.70, a), count)
    low = np.where(rng.random(count) < fringe, brow + 0.006 * noise(np.float32(roots), 40, 3), scalp.eye_y - 0.072 + 0.010 * noise(np.float32(roots), 30, 4) + rng.normal(0, 0.0025, count))
    long = np.clip((roots[:, 1] - low) * 1.25 + 0.030 * step(0.05, 0.09, roots[:, 1] - c[1]), 0.012, 0.24)
    full = 0.004 + 0.015 * step(0.0, 0.05, roots[:, 1] - c[1])
    paths, normals = H.comb(scalp, roots, way, lambda p: long, lambda s: full * np.sin(min(1.0, 0.25 + 1.2 * s) * np.pi / 2) + 0.0015, rng, 12, 0.07)
    paths[..., 1] = np.maximum(paths[..., 1], (low - 0.010)[:, None])
    barber.put(fig, "hair", H.strips(paths, normals, 0.0030 * fine ** -0.8 * rng.uniform(0.5, 1.4, count)), dark * rng.uniform(0.7, 1.35, (count, 1)), rng)
    if ribbon:  # on the left, where somebody tied it that morning
        at, n = scalp.lie(np.array([[0.052, scalp.eye_y + 0.088, c[2] + 0.030]]), np.array([0.019]))
        at, n = at[0], n[0]
        across = unit(np.cross(n, [0, 0.4, 1]))
        for s in (1, -1):
            t, w = np.meshgrid(np.linspace(0, 1, 24), np.linspace(-1, 1, 9), indexing="ij")
            lift = 0.011 * np.sin(t * np.pi) + 0.002 * np.cos(w * 5)
            p = at + across * s * (t * 0.030)[..., None] + unit(np.cross(across, n)) * (w * (0.003 + 0.012 * np.sin(t * 1.9)))[..., None] + n * lift[..., None]
            fig.add("ribbon", p.reshape(-1, 3), F.grid(24, 9), CLOTH, (0.72, 0.70, 0.66), "head")
        p, f = F.lathe([(0.0001, -0.005), (0.005, -0.003), (0.006, 0), (0.005, 0.003), (0.0001, 0.005)], 16, across, at + n * 0.003)
        fig.add("ribbon", p, f, CLOTH, (0.70, 0.68, 0.64), "head")


def whiskers(fig, scalp, rng, dark, full):
    mouth = WHERE["mouth"]
    lip = lambda p: (np.abs(p[..., 0]) < 0.030) * step(0.004, 0.008, p[..., 1] - mouth[1] - 0.10 * np.abs(p[..., 0]) * 0) * step(0.022, 0.017, p[..., 1] - mouth[1]) * (p[..., 2] > mouth[2] - 0.022)
    chin = lambda p: np.maximum(lip(p), step(0.016, 0.004, p[..., 1] - mouth[1] - 0.45 * np.clip(np.abs(p[..., 0]) - 0.028, 0, 1)) * step(-0.062, -0.050, p[..., 1] - mouth[1]) * (np.hypot(p[..., 0], (p[..., 1] - mouth[1]) * 2.2) > 0.028) * (p[..., 2] > scalp.middle[2] + 0.020))
    count = 5200 if full else 900
    roots = scalp.roots(count, chin if full else lip, rng)

    def way(p):
        return np.stack([np.sign(p[:, 0]) * (0.25 if full else 0.8), -np.ones(len(p)), 0.25 * np.ones(len(p))], 1)
    paths, normals = H.comb(scalp, roots, way, lambda p: (0.034 if full else 0.013) * rng.uniform(0.5, 1.2, len(p)), lambda s: 0.002 + (0.014 if full else 0.004) * s, rng, 6, 0.35)
    barber.put(fig, "beard", H.strips(paths, normals, np.full(count, 0.0014)), dark, rng)


# ---------------------------------------------------------------- the good clothes

def dress(body, fig, name, sex, years):
    look_, dark, gray, rng = complexion(name, sex, years)
    wool = np.array(WOOL[rng.integers(len(WOOL))]) * rng.uniform(0.8, 1.3)
    body.tall = np.ptp(body.pos[:13380, 1])
    size = body.tall / 1.75

    def worn(tag, garment, tint, thick=0.003):
        points, faces, piece, raw = told.wear(body, garment)
        solid, walls = drape.solid(points, faces, thick)
        fig.add(tag, solid, walls, CLOTH, np.asarray(tint) * (1 + 0.10 * noise(np.float32(solid), 14, 7) + 0.05 * noise(np.float32(solid), 70, 8))[:, None])
        return points, faces, piece, raw
    coat = sex == "male" or rng.random() < 0.55
    points, faces, piece, raw = worn("coat", "jacket" if coat else "bodice", wool)
    surface = outfit.Surface(points, faces)
    ring, outward = outfit.around_neck(body, body.neckline(piece, raw), 96)
    throat = ring[0][1]
    side = lambda inner, outer, deep, rows=22, columns=7: (np.array([[inner(t) + (outer(t) - inner(t)) * c for c in np.linspace(0, 1, columns)] for t in np.linspace(0, 1, rows)]), np.repeat((throat - 0.004 - deep * np.linspace(0, 1, rows))[:, None], columns, 1))
    if sex == "male" and years >= 16:
        deep = 0.21 * size
        gape = lambda t: 0.052 * size * (1 - t) ** 0.9
        fig.add("shirt", *outfit.laid(surface, *side(lambda t: -gape(t), gape, deep), 0.003), CLOTH, (0.62, 0.60, 0.55))
        tie = lambda t: min((0.011 + 0.017 * t) * size, gape(t) + 0.002)
        fig.add("tie", *outfit.laid(surface, *side(lambda t: -tie(t), tie, deep * 0.98), 0.007), CLOTH, np.array(WOOL[rng.integers(4)]) * 0.8)
        for s in (1, -1):
            broad = lambda t: gape(t) + 0.050 * size * np.interp(t, [0, 0.25, 0.42, 0.44, 1.0], [0.75, 0.95, 1.05, 1.35, 0.05])
            p, f = outfit.laid(surface, *side(lambda t: s * gape(t), lambda t: s * broad(t), deep * 1.02), 0.008)
            solid, walls = drape.solid(p, f if s > 0 else [q[::-1] for q in f], 0.003)
            fig.add("lapel", solid, walls, CLOTH, wool * 0.86)
        p, f = outfit.collar(body, ring - outward * 0.011 + body.neck_axis * 0.006, outward, surface, stand=(0.014, 0.026), fall=(0.040, 0.030), gap=0.009, open=0.016, splay=0.35, point=0.002)
        fig.add("collar", p, f, CLOTH, (0.66, 0.64, 0.59))
        for k in range(3):
            fig.add("button", *outfit.button(surface, 0.0, throat - deep - 0.03 - 0.085 * k, 0.0085, 0.003), ENAMEL, wool * 0.5)
    else:
        white = rng.random() < 0.6 or not coat
        p, f = outfit.collar(body, ring, outward, surface, stand=(0.004, 0.014), fall=(0.070, 0.055) if white else (0.095, 0.075), gap=0.006, open=0.012, splay=0.55 if white else 0.8, point=0.006, thick=0.002 if white else 0.008)
        fig.add("collar", p, f, CLOTH, (0.66, 0.64, 0.58) if white else wool * 0.45)
        for k in range(4):
            fig.add("button", *outfit.button(surface, 0.0, throat - 0.09 - 0.085 * k * size, 0.0085, 0.003), ENAMEL, wool * 0.5)
    if sex == "male":
        worn("trousers", "trousers" if years >= 16 else "short trousers", wool * 0.9 if rng.random() < 0.5 else np.array(WOOL[rng.integers(4)]))
    else:
        worn("skirt", "long skirt" if years > 40 else "skirt", np.array(WOOL[rng.integers(4)]))


def build(name, sex, years, quick=False, dressed=None, expression=None, stand=None):
    look_, *_ = complexion(name, sex, years)
    rng = draw(name)
    head.LOOKS[name], barber.EYES[name] = look_, [(0.055, 0.033, 0.014), (0.10, 0.13, 0.12), (0.085, 0.115, 0.130)][rng.integers(3)]
    like = "harry" if sex == "male" and years > 66 else "earl" if sex == "male" else "dot"
    barber.LINES[name] = barber.LINES[like]
    if like in barber.TOPS:
        barber.TOPS[name] = barber.TOPS[like]
    barber.BROWS[name] = dict(barber.BROWS[like], thick=0.0042 if sex == "male" else 0.0030) if years >= 16 else dict(barber.BROWS["dot"], thick=0.0024)
    if name == "girl":  # nobody has plucked these
        barber.BROWS[name] = dict(shape=[(0.0100, 0.0128), (0.0190, 0.0146), (0.0290, 0.0150), (0.0400, 0.0112)], thick=0.0044, uneven=0.0003)
    barber.CUT.setdefault(name, crown(name, sex, years))
    skin.SIZE, make.MOVES[name] = skin.SIZE if name == "girl" else 512, ""
    form = {**shape(name, sex, years), **(expression or {})}
    WHERE["mouth"] = human.joint(human.shaped(head.BASE, form) * 0.1, head.BASE, "mouth")
    body = make.Body(name, form, stand or told.standing(neck=rng.uniform(0.10, 0.20), head=rng.uniform(-0.04, 0.03), tilt=rng.uniform(-0.05, 0.05), twist=rng.uniform(-0.08, 0.08), arms=(rng.uniform(0.02, 0.12), rng.uniform(0.02, 0.12)), out=rng.uniform(0.06, 0.12)))
    fig = F.Figure()
    make.skeleton(body, fig)
    make.face(body, fig, quick)
    if name != "girl":
        make.hands(body, fig)
    (dressed or dress)(body, fig, name, sex, years)
    eyes = (fig.bones[fig.index["eye_l"]][2] + fig.bones[fig.index["eye_r"]][2]) / 2
    parts = [{k: v.astype(np.float32) if isinstance(v, np.ndarray) and v.dtype == float else v for k, v in p.items() if k not in ("weights", "blink", "jaw", "mood", "wet")} for p in fig.parts]
    np.savez(f"{make.CACHE}/{name}.npz", eyes=eyes, tall=np.ptp(body.posed[:13380, 1]), parts=np.array(parts, dtype=object), allow_pickle=True)
    print(name, sex, years, "is ready", flush=True)


# ---------------------------------------------------------------- the last day

class Yard:
    """The meetinghouse, two elms and the ground, as few big meshes."""

    def __init__(self):
        self.fig = F.Figure()
        self.rng = np.random.default_rng(28)

    def box(self, lo, hi, tint, material=LEATHER):
        lo, hi = np.array(lo, float), np.array(hi, float)
        points = np.array([[(lo, hi)[(k >> a) & 1][a] for a in range(3)] for k in range(8)])
        faces = [[0, 2, 3, 1], [4, 5, 7, 6], [0, 1, 5, 4], [2, 6, 7, 3], [0, 4, 6, 2], [1, 3, 7, 5]]
        self.fig.add("box", np.concatenate([points[f] for f in faces]), [[4 * k + j for j in range(4)] for k in range(6)], material, tint)

    def boards(self, z, low, high, half, tint):
        """Clapboards. half(y): how far out they go at that height."""
        rows, points, color = np.arange(low, high, 0.105), [], []
        x = np.linspace(-1, 1, 81)
        for y in rows:
            w0, w1 = max(half(y), 0), max(half(y + 0.105), 0)
            if w1 <= 0:
                break
            shade = self.rng.uniform(0.90, 1.05)
            for yy, zz, w, s in ((y, z, w0, 0.35), (y, z + 0.016, w0, 0.9), (y + 0.105, z + 0.002, w1, 1.0)):
                p = np.stack([x * w, 0 * x + yy, 0 * x + zz], 1)
                stain = 1 - 0.38 * step(0.0, 0.6, noise(np.float32(p * [1, 0.18, 1]), 2.4, 3)) - 0.16 * step(-0.1, 0.5, noise(np.float32(p), 9, 4)) - 0.30 * step(1.5, 0.4, yy + 0.3 * noise(np.float32(p), 1.7, 5))
                points.append(p), color.append(np.asarray(tint) * (shade * s * stain)[:, None])
        faces = [[a + k, a + k + 1, a + 81 + k + 1, a + 81 + k] for r in range(len(points) // 3) for a in (r * 243, r * 243 + 81) for k in range(80)]
        self.fig.add("boards", np.concatenate(points), faces, LEATHER, np.concatenate(color))

    def window(self, x, low, wide, tall, z, panes=(4, 6)):
        self.box((x - wide / 2 - 0.10, low - 0.08, z), (x + wide / 2 + 0.10, low + tall + 0.12, z + 0.045), (0.56, 0.55, 0.51))
        self.box((x - wide / 2, low, z), (x + wide / 2, low + tall, z + 0.050), (0.012, 0.013, 0.015), ENAMEL)
        for k in range(panes[0] + 1):
            c = x - wide / 2 + wide * k / panes[0]
            self.box((c - 0.011, low, z), (c + 0.011, low + tall, z + 0.062), (0.60, 0.59, 0.55))
        for k in range(panes[1] + 1):
            c = low + tall * k / panes[1]
            t = 0.022 if k == panes[1] // 2 else 0.011
            self.box((x - wide / 2, c - t, z), (x + wide / 2, c + t, z + 0.064), (0.60, 0.59, 0.55))

    def meetinghouse(self, z):
        wide, eave, peak = 4.15, 4.35, 6.9
        self.boards(z, 0.35, peak, lambda y: wide if y < eave else wide * (peak - y) / (peak - eave), (0.52, 0.51, 0.48))
        self.box((-wide, 0, z - 0.2), (wide, 0.35, z + 0.02), (0.20, 0.19, 0.18))
        for s in (1, -1):
            self.box((s * wide - 0.13, 0.35, z), (s * wide + 0.13, eave, z + 0.05), (0.56, 0.55, 0.51))
            n = 60  # the rake
            t = np.linspace(0, 1, n)
            path = np.stack([s * (wide + 0.35) * (1 - t), eave - 0.18 + (peak + 0.1 - eave + 0.18) * t], 1)
            ribbon = np.concatenate([np.c_[path, np.full(n, z + 0.22)], np.c_[path + [0, 0.22], np.full(n, z + 0.24)], np.c_[path, np.full(n, z)]])
            self.fig.add("rake", ribbon, [[a + k, a + k + 1, b + k + 1, b + k] for a, b in ((0, n), (0, 2 * n)) for k in range(n - 1)], LEATHER, (0.50, 0.49, 0.46))
            self.window(s * 2.85, 1.25, 1.05, 2.45, z)
            # The doors are open, and it is dark in there.
            self.box((s * 0.80 - 0.62, 0.35, z), (s * 0.80 + 0.62, 2.95, z + 0.06), (0.56, 0.55, 0.51))
            self.box((s * 0.80 - 0.48, 0.35, z), (s * 0.80 + 0.48, 2.78, z + 0.068), (0.004, 0.004, 0.005))
        # The tower stands out from the front, and the camera could not get all of it in.
        self.boards(z + 0.18, 3.35, 11, lambda y: 1.35, (0.55, 0.54, 0.51))
        self.box((-1.42, 3.2, z), (1.42, 3.36, z + 0.24), (0.56, 0.55, 0.51))
        for s in (1, -1):
            self.box((s * 1.35 - 0.08, 3.3, z), (s * 1.35 + 0.08, 11, z + 0.23), (0.58, 0.57, 0.53))
        self.box((-0.62, 4.55, z + 0.18), (0.62, 7.0, z + 0.225), (0.56, 0.55, 0.51))
        self.box((-0.50, 4.66, z + 0.18), (0.50, 6.9, z + 0.229), (0.015, 0.015, 0.016))
        for k in range(22):
            y = 4.68 + 0.10 * k
            self.fig.add("louver", np.array([[-0.5, y, z + 0.29], [0.5, y, z + 0.29], [0.5, y + 0.085, z + 0.232], [-0.5, y + 0.085, z + 0.232]]), [[0, 1, 2, 3]], LEATHER, (0.40, 0.39, 0.37))
        self.box((-2.2, 0, z), (2.2, 0.33, z + 1.0), (0.24, 0.23, 0.22), CLOTH)

    def elm(self, x, z, tall, seed):
        rng = np.random.default_rng(seed)
        points, faces, count, twigs = [], [], 0, []

        def limb(at, way, long, r, depth):
            nonlocal count
            n = 7
            path = [np.array(at, float)]
            for _ in range(n):
                way = unit(way + rng.normal(0, 0.10, 3) + np.array([0, 0.05 if depth < 3 else -0.05, 0]))
                path.append(path[-1] + way * long / n)
            p, f = F.tube(np.array(path), list(np.linspace(r, r * 0.66, n + 1)), 7 if depth < 3 else 4)
            points.append(p), faces.extend([[int(v) + count for v in q] for q in f])
            count += len(p)
            if depth > 4:
                twigs.extend(path[2:])
            if depth == 7:
                return
            for k in range(2 if depth else 3):
                spread = rng.uniform(0.25, 0.60)
                turn = unit(np.cross(way, rng.normal(0, 1, 3)))
                limb(path[-1] if k < 2 else path[-3], unit(way * math.cos(spread) + turn * math.sin(spread)), long * rng.uniform(0.66, 0.88), r * (0.66 if k == 0 else 0.54), depth + 1)
        limb((x, -0.2, z), (0, 1, 0), tall, 0.27, 0)
        bark = np.concatenate(points)
        ridges = noise(np.float32(bark * [14, 2.2, 14]), 1.0, 3)
        self.fig.add("elm", bark, faces, CLOTH, np.array([0.085, 0.077, 0.068]) * (1 + 0.8 * ridges)[:, None])
        # The first week of October: turned, and half of them down.
        twigs = np.array(twigs)
        at = twigs[rng.integers(0, len(twigs), 52000)] + rng.normal(0, 0.13, (52000, 3)) - [0, 0.05, 0]
        self.leaves(at, rng, 0.050, np.array([0.40, 0.31, 0.10]))

    def leaves(self, at, rng, size, tint, flat=0.0):
        n = len(at)
        a = rng.normal(0, 1, (n, 3)) * [1, 1 - flat, 1]
        b = np.cross(a, rng.normal(0, 1, (n, 3)) * [1 - flat, 1, 1 - flat])
        a, b = (v / np.linalg.norm(v, axis=1, keepdims=True) * size * rng.uniform(0.6, 1.1, (n, 1)) for v in (a, b))
        points = np.stack([at - a, at - 0.55 * b, at + a, at + 0.55 * b], 1).reshape(-1, 3)
        color = np.repeat(tint * rng.uniform(0.45, 1.35, (n, 1)), 4, 0)
        quads = np.arange(4 * n).reshape(-1, 4)
        self.fig.add("leaves", points, np.concatenate([quads[:, [0, 1, 2]], quads[:, [0, 2, 3]]]), CLOTH, color)

    def meadow(self):
        """What lies and grows in front of them: rough grass, trodden where they came in, and leaves."""
        rng = np.random.default_rng(107)
        n = 90000
        at = np.stack([rng.uniform(-9, 9, n), np.zeros(n), rng.uniform(-6, 9.5, n)], 1)
        f = np.float32(at)
        lush = 0.5 * noise(f, 0.55, 4) + 0.5 * noise(f, 2.4, 5) + 0.10 * (np.abs(at[:, 0]) - 2.6)
        at = at[lush + rng.normal(0, 0.12, n) > 0.02]
        n = len(at)
        way = rng.uniform(0, 2 * math.pi, n)
        side = np.stack([np.cos(way), 0 * way, np.sin(way)], 1) * rng.uniform(0.0030, 0.0055, (n, 1))
        up = np.stack([rng.normal(0, 0.35, n), np.ones(n), rng.normal(0, 0.35, n)], 1) * rng.uniform(0.05, 0.17, (n, 1))
        points = np.stack([at - side, at + side, at + up], 1).reshape(-1, 3)
        color = np.repeat(np.array([0.150, 0.145, 0.075]) * rng.uniform(0.5, 1.5, (n, 1)), 3, 0) * np.tile([[0.45], [0.45], [1.2]], (n, 1))
        self.fig.add("grass", points, np.arange(3 * n).reshape(-1, 3), CLOTH, color)
        m = 7000
        at = np.stack([rng.uniform(-9, 9, m), rng.uniform(0.015, 0.05, m), rng.uniform(-6, 9.5, m)], 1)
        self.leaves(at, rng, 0.042, np.array([0.30, 0.22, 0.09]), 0.8)

    def ridge(self):
        """The far side of the valley, woods from top to bottom, in the haze."""
        n, k = 1100, 150
        x, t = np.meshgrid(np.linspace(-46, 46, n), np.linspace(0, 1, k), indexing="ij")
        f = np.float32(np.stack([x, 0 * x, 0 * x + 7], -1).reshape(-1, 3))
        crest = (7.4 + 2.4 * noise(f, 0.045, 2) + 0.7 * noise(f, 0.20, 3)).reshape(n, k)
        woods = np.float32(np.stack([x, 0.8 * t * crest, 0 * x], -1).reshape(-1, 3))
        lumps = (noise(woods, 2.6, 6) + 0.7 * noise(woods, 6.5, 8)).reshape(n, k)
        p = np.stack([x, t * crest - 0.8 + 0.30 * lumps * t, -33.5 - 14 * t + 0.35 * lumps], -1).reshape(-1, 3)
        shade = 1 + 0.50 * lumps.reshape(-1) + 0.35 * noise(woods, 0.7, 9)
        self.fig.add("ridge", p, F.grid(n, k), CLOTH, np.array([0.105, 0.110, 0.100]) * np.clip(shade, 0.25, 2)[:, None] + 0.085)

    def ground(self):
        n = 260
        x, z = np.meshgrid(np.linspace(-22, 22, n), np.linspace(-34, 11, n), indexing="ij")
        p = np.stack([x, 0 * x, z], -1).reshape(-1, 3)
        f = np.float32(p)
        p[:, 1] = 0.05 * noise(f, 0.4, 1) + 0.018 * noise(f, 2.2, 2) + 0.010 * noise(f, 7.0, 3)
        grass = step(-0.15, 0.25, noise(f, 0.55, 4) + 0.5 * noise(f, 3.0, 5) + 0.10 * (np.abs(p[:, 0]) - 4))
        dirt = np.array([0.20, 0.175, 0.145])
        self.fig.add("ground", p, F.grid(n, n), CLOTH, (dirt * (1 - grass[:, None]) + grass[:, None] * np.array([0.105, 0.100, 0.060])) * (1 + 0.35 * noise(f, 9, 6))[:, None])


def stood():
    """Who stands where: name, second time, x, y, z, turn. Four rows, the children in front."""
    rng = np.random.default_rng(1928)
    grown, small = [n for n, (_, y) in PEOPLE.items() if y >= 16], [n for n, (_, y) in PEOPLE.items() if y < 16]
    first, again = list(rng.permutation(grown)), list(rng.permutation(grown))
    line = [(n, 0) for n in first] + [(n, 1) for n in again] + [(first[0], 1)]
    tall = lambda who: float(np.load(f"{make.CACHE}/{who[0]}.npz", allow_pickle=True)["tall"])
    # Nobody next to himself: the first time round they fill the left of each row, the second time the right.
    rows = [line[0:5] + line[14:19], line[5:10] + line[19:24], line[10:14] + line[24:28]]
    out = []
    for k, (row, y, z, gap) in enumerate(zip(rows, (0.58, 0.30, 0.0), (-1.15, -0.60, 0.0), (0.575, 0.585, 0.60))):
        row = sorted(row[:5], key=lambda w: tall(w) + rng.normal(0, 0.05)) + sorted(row[5:], key=lambda w: -tall(w) + rng.normal(0, 0.05))  # the tall ones in the middle, more or less
        for i, (n, twice) in enumerate(row):
            x = (i - (len(row) - 1) / 2) * gap + rng.normal(0, 0.035)
            out.append((n, twice, x, y, z + rng.normal(0, 0.04), -0.030 * x + rng.normal(0, 0.06)))
    for i, (n, twice) in enumerate([(small[0], 0), (small[1], 0), (small[2], 0), (small[3], 0), (small[0], 1), (small[1], 1), (small[2], 1)]):
        x = (i - 3) * 0.60 + rng.normal(0, 0.05)
        out.append((n, twice, x, 0.0, 0.62 + rng.normal(0, 0.05), -0.03 * x + rng.normal(0, 0.07)))
    return out


def dyed():
    """Lets one mesh stand there twice in different wool: the cloth is multiplied by the color of the object."""
    for m in bpy.data.materials:
        if m.get("dyed") or not m.use_nodes or not any(n.type == "VERTEX_COLOR" for n in m.node_tree.nodes) or not m.name.startswith(str(CLOTH)):
            continue
        t = m.node_tree
        b = t.nodes["Principled BSDF"]
        was = b.inputs["Base Color"].links[0].from_socket
        times, info = t.nodes.new("ShaderNodeVectorMath"), t.nodes.new("ShaderNodeObjectInfo")
        times.operation = "MULTIPLY"
        t.links.new(was, times.inputs[0]), t.links.new(info.outputs["Color"], times.inputs[1]), t.links.new(times.outputs[0], b.inputs["Base Color"])
        m["dyed"] = 1


def lastday():
    WIDE, HIGH = 1470, 900
    scene = stage(56, WIDE, HIGH, (0.95, 0.98, 1.0), 0.95)
    places, rng = stood(), np.random.default_rng(77)
    share = float(os.environ.get("CROWD", 1))
    for name in PEOPLE:
        if rng.random() > share or not os.path.exists(f"{make.CACHE}/{name}.npz"):
            continue
        before = set(bpy.data.objects)
        look.show(name, list(np.load(f"{make.CACHE}/{name}.npz", allow_pickle=True)["parts"]))
        made = [o for o in bpy.data.objects if o not in before]
        for _, twice, x, y, z, turn in [p for p in places if p[0] == name]:
            place = Matrix.Translation((x, y, z)) @ Matrix.Rotation(turn, 4, "Y") @ Matrix.Diagonal((-1 if twice else 1, 1, 1, 1))
            dye = rng.uniform(0.6, 1.9) if twice else 1.0
            for o in made:
                kind = o.name.split(".")[0]
                if kind in ("hat0", "hat1") and kind != f"hat{twice}":
                    continue
                c = o.copy()
                bpy.context.collection.objects.link(c)
                c.matrix_world = place
                c.color = (dye, dye, dye, 1) if kind in ("coat", "lapel") else (1, 1, 1, 1)
        for o in made:
            bpy.data.objects.remove(o)
    dyed()
    yard = Yard()
    yard.ground(), yard.meadow(), yard.ridge(), yard.meetinghouse(-5.4), yard.elm(-6.6, -9.5, 2.9, 4), yard.elm(6.9, -10.5, 3.0, 9)
    yard.box((-3.1, 0, -1.40), (3.1, 0.58, -0.92), (0.10, 0.09, 0.08)), yard.box((-3.1, 0, -0.85), (3.1, 0.30, -0.35), (0.12, 0.10, 0.09))
    look.show(None, yard.fig.parts)
    look.lamp((-9, 14, 12), (0, 1, -1), 900, 9, (1, 0.98, 0.94))  # where the sun would be
    camera(scene, (0.15, 1.72, 12.0), (0.0, 2.02, 0), 2 * math.atan(4.02 / 12.0))
    raw = f"{make.CACHE}/lastday.png"
    scene.render.filepath = raw
    bpy.ops.render.render(write_still=True)
    # A plate that could not see red, a lens older than some of them, and a print that hung in the light for thirty years.
    grey = plate(raw, (0.08, 0.44, 0.48), 1928, soft=0.8, glow=0.20)
    y, x = np.mgrid[-1:1:grey.shape[0] * 1j, -1:1:grey.shape[1] * 1j]
    dark, bright = np.percentile(grey, (1, 99.3))
    grey = np.clip((grey - dark) / (bright - dark), 0, 1) ** 0.92
    grey = 0.09 + 0.80 * (0.35 * grey + 0.65 * grey * grey * (3 - 2 * grey))  # hard paper
    grey = grey + (0.74 - grey) * 0.42 * step(0.75, 1.45, np.hypot(x, y * 0.85))
    marks = np.random.default_rng(6)
    spots = Image.new("L", (grey.shape[1], grey.shape[0]), 0)
    from PIL import ImageDraw
    pen = ImageDraw.Draw(spots)
    for _ in range(70):
        a, b, r = marks.uniform(0, grey.shape[1]), marks.uniform(0, grey.shape[0]), marks.exponential(0.9)
        pen.ellipse((a - r, b - r, a + r, b + r), fill=int(marks.uniform(60, 200)))
    for _ in range(9):
        a, b, d = marks.uniform(0, grey.shape[1]), marks.uniform(0, grey.shape[0]), marks.uniform(-0.12, 0.12)
        pen.line([(a, b), (a + 90 * d, b + 60), (a + 160 * d, b + marks.uniform(80, 200))], fill=70, width=1)
    grey = grey + (0.88 - grey) * np.asarray(spots.filter(ImageFilter.GaussianBlur(0.5)), np.float32) / 255
    Image.fromarray(np.uint8(np.clip(grey, 0, 1) * 255)).save(f"{make.OUT}/lastday.jpg", quality=86)


def plate(raw, sees, seed, soft, glow):
    a = np.asarray(Image.open(raw).convert("RGB"), np.float32) / 255
    light = np.clip(a @ np.array(sees, np.float32), 0, 1)
    blur = lambda g, r: np.asarray(Image.fromarray(np.uint8(np.clip(g, 0, 1) * 255)).filter(ImageFilter.GaussianBlur(r)), np.float32) / 255
    light = blur(light, soft)
    light = 1 - (1 - light) * (1 - glow * blur(light, 14) ** 2)
    grain = blur(np.random.default_rng(seed).normal(0.5, 0.15, light.shape), 0.8) - 0.5
    return np.clip(light + 0.30 * grain, 0, 1)


# ---------------------------------------------------------------- the girl

def sweater(body, fig, *_):
    """Knitted for her, a size too big, over a blouse with a round collar."""
    body.tall = 1.24
    points, faces, piece, raw = told.wear(body, "jacket")
    fine, m, _ = M.smooth(faces, len(points), 2)
    points = m @ points
    n = M.normals(points, M.Mesh(fine).triangles())
    turns = np.arctan2(points[:, 0], points[:, 2] + 0.02) * 0.11
    rib = np.cos(2 * np.pi * turns / 0.0052) * np.abs(np.cos(np.pi * points[:, 1] / 0.0060))
    solid, walls = drape.solid(points + n * (0.0009 * rib)[:, None], fine, 0.003)
    fig.add("sweater", solid, walls, CLOTH, np.array([0.135, 0.030, 0.028]) * (1 + 0.10 * np.r_[rib, rib] + 0.10 * noise(np.float32(solid), 20, 3))[:, None])
    surface = outfit.Surface(points, fine)
    ring, outward = outfit.around_neck(body, body.neckline(piece, raw), 96)
    p, f = outfit.collar(body, ring, outward, surface, stand=(0.004, 0.012), fall=(0.052, 0.042), gap=0.004, open=0.010, splay=0.40, point=-0.012, thick=0.0018)
    fig.add("collar", p, f, CLOTH, (0.80, 0.79, 0.75))


def girl(quick):
    skin.SIZE = 1024
    rng = np.random.default_rng(1950)
    brown = np.array([0.070, 0.040, 0.022])

    def on(fig, scalp, m, rng_):
        bob(fig, scalp, m, rng_, brown, fine=5)
        return dict(brow=(0.19, 0.13, 0.09), lash=(0.03, 0.020, 0.014), lashes=(90, 0.60, 0.00020), hairs=230, long=0.0046)
    barber.CUT["girl"] = on
    build("girl", "female", 7, quick, sweater, {**cast.smile(0.95, open=0.07, teeth=0.95, squint=0.62), "mouthLowerDownLeft": 0.22, "mouthLowerDownRight": 0.18, "browDownLeft": 0.10, "browDownRight": 0.04, "browInnerUp": 0.16, "noseSneerLeft": 0.05, "noseSneerRight": 0.03, "chin/chin-cleft-incr": 0.35, "chin/chin-prominent-incr": 0.15, "neck/neck-scale-vert-incr": 0.45, "neck/neck-scale-horiz-decr": 0.7, "mouth/mouth-lowerlip-volume-decr": 0.3}, told.standing(neck=0.12, head=-0.02, tilt=-0.05, twist=0.05, out=0.05))
    made = np.load(f"{make.CACHE}/girl.npz", allow_pickle=True)
    eyes = made["eyes"]
    WIDE, HIGH = 846, 1152
    scene = stage(48, WIDE, HIGH, (0.9, 0.95, 1.0), 0.20)
    parts = list(made["parts"])
    for part in parts:  # the front tooth she lost that summer
        if part["name"] == "upper-teeth":
            x, z = part["points"][:, 0], part["points"][:, 2]
            part["tint"] = part["tint"] * (1 - 0.94 * step(0.0002, 0.0008, x) * step(0.0082, 0.0076, x) * (z > z.max() - 0.012))[:, None]
    look.show("girl", parts)
    look.show(None, [dict(name="cloth", material=CLOTH, points=np.array([[-2, -1, -0.9], [2, -1, -0.9], [2, 3, -0.9], [-2, 3, -0.9]], float), tris=np.array([[0, 1, 2], [0, 2, 3]]),
                          normals=np.tile([0, 0, 1.0], (4, 1)), uv=np.zeros((4, 2)), tint=np.full((4, 3), 0.20))])
    look.lamp(eyes + [-0.75, 0.65, 1.15], eyes + [0, -0.05, 0], 17, 0.16, (1, 1, 1))  # the sun, in her eyes
    look.lamp(eyes + [0.9, 0.1, 0.9], eyes, 4, 0.8, (1, 1, 1))
    look.lamp(eyes + [0.45, 0.65, -0.6], eyes + [0, 0.05, 0], 8, 0.2, (1, 1, 1))
    look.lamp(eyes + [0, -0.1, -0.35], eyes + [0, 0.1, -1.2], 4, 0.3, (1, 1, 1))
    camera(scene, eyes + [0.03, 0.02, 1.60], eyes + [0.0, -0.040, 0], math.radians(18.5))
    raw = f"{make.CACHE}/girl.png"
    scene.render.filepath = raw
    bpy.ops.render.render(write_still=True)
    grey = plate(raw, (0.22, 0.60, 0.18), 1950, soft=0.6, glow=0.12)
    grey = 0.06 + 0.88 * grey * (0.45 + 0.55 * grey * (3 - 2 * grey) / np.maximum(grey, 1e-3)).clip(0, 1.3)
    # Her face, for the one time he can see it.
    Image.fromarray(np.uint8(np.clip(grey, 0, 1) * 255)).save(f"{make.OUT}/nancy.jpg", quality=88)
    # And for all the others. There is light on it, and that is all: what the game gets is already smeared, and it smears it again.
    y, x = np.mgrid[0:HIGH, 0:WIDE].astype(np.float32)
    middle = (WIDE / 2, HIGH * 0.435)
    d = np.hypot((x - middle[0]) / 128, (y - middle[1]) / 176)
    total, count = 0, 0
    for k in range(-24, 25):
        total, count = total + np.roll(grey, k * 4 + int(6 * math.sin(k)), 1) * math.exp(-(k / 13) ** 2), count + math.exp(-(k / 13) ** 2)
    smeared = np.asarray(Image.fromarray(np.uint8(np.clip(total / count, 0, 1) * 255)).filter(ImageFilter.GaussianBlur(5)), np.float32) / 255
    mask = step(1.05, 0.72, d)
    out = grey * (1 - mask) + mask * smeared
    Image.fromarray(np.uint8(np.clip(out, 0, 1) * 255)).save(f"{make.OUT}/girl.jpg", quality=88)


if __name__ == "__main__":
    os.makedirs(make.CACHE, exist_ok=True), os.makedirs(make.OUT, exist_ok=True)
    words = [w for w in sys.argv[1:] if not w.startswith("--")] or [*PEOPLE, "lastday", "girl"]
    for word in words:
        bpy.ops.wm.read_factory_settings(use_empty=True)
        if word in PEOPLE:
            build(word, *PEOPLE[word], "--quick" in sys.argv)
        elif word == "lastday":
            lastday()
        elif word == "girl":
            girl("--quick" in sys.argv)
