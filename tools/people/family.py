"""Walt Dunning and his daughter, who are only seen in the last minutes of the game.

    python family.py [walt] [cook] [nancy] [husband] [--look folder] [--quick]

walt kneels at the curb of the well and talks. cook is Walt again, in his shirtsleeves with his back to us, and
nancy sits at a kitchen table and drips: nobody ever sees their faces. husband is Earl from the diner, turned away
from the counter with a mug in his hands; he wears the same skin, earl-skin.jpg,
laid on him by the game the way it lies on Earl (DinerPlace::buildPeople). Made like the ones in make.py, and
written to the same place.
"""
import os
import sys

import bpy
import numpy as np

import album
import barber
import cast
import drape
import head
import make
import mesh as M
import outfit
import pose
import skin
import stance
import told
from figure import CLOTH, unit
from human import macro
from skin import noise, step

WALT = {
    **macro("male", 50, muscle=0.52, weight=0.46, height=0.62),
    # He sleeps in his chair. The chin is the one she has.
    "head/head-rectangular": 0.30, "head/head-age-incr": 0.35, "head/head-fat-decr": 0.25, "head/head-scale-depth-incr": 0.15,
    "forehead/forehead-scale-vert-incr": 0.10, "forehead/forehead-temple-decr": 0.25, "eyebrows/eyebrows-trans-down": 0.25, "eyebrows/eyebrows-trans-forward": 0.30, "eyebrows/eyebrows-angle-down": 0.25,
    "eyes/*-eye-bag-incr": 0.60, "eyes/*-eye-corner2-down": 0.35, "eyes/*-eye-eyefold-down": 0.35,
    "nose/nose-scale-vert-incr": 0.20, "nose/nose-hump-incr": 0.35, "nose/nose-width2-incr": 0.15, "nose/nose-point-down": 0.10,
    "cheek/*-cheek-bones-incr": 0.40, "cheek/*-cheek-inner-decr": 0.35, "cheek/*-cheek-volume-decr": 0.25,
    "chin/chin-prominent-incr": 0.35, "chin/chin-cleft-incr": 0.55, "chin/chin-width-incr": 0.15, "chin/chin-height-incr": 0.15,
    "mouth/mouth-upperlip-volume-decr": 0.30, "mouth/mouth-laugh-lines-in": 0.55, "mouth/mouth-scale-horiz-incr": 0.15, "ears/*-ear-scale-incr": 0.20,
    "asym/asym-nose-1-l": 0.40, "asym/asym-brown-1-r": 0.30, "asym/asym-mouth-1-l": 0.30, "asym/asym-jaw-1-r": 0.20,
}
NANCY = {**album.shape("girl", "female", 7), "chin/chin-cleft-incr": 0.35, "chin/chin-prominent-incr": 0.25}
WOOL = np.array([0.052, 0.046, 0.040])


def kneel(base, pos):
    """At the curb of the well, hands on the stone, bent to it like a man at a bedside. The curb is ahead of him, 0.64 high."""
    sk = pose.Skeleton(base, pos)
    stance.torso(sk, [0, 0.490, -0.055], 0.16, (0.24, 0.38, 0.54), 0.58, 0.40, 0.02)
    stance.shoulders(sk, 0.08, 0.14)
    for s, x in (("l", 1), ("r", -1)):
        stance.leg(sk, s, [x * 0.120, 0.105, -0.345], [x * 0.12, -0.25, 1], (x * 0.05, 2.45, 1))
    sk.hand("l", [0.185, 0.690, 0.370], [-0.30, -0.10, 1], [0, -1, -0.08], [0.9, -0.3, -0.5], stance.FLAT)
    sk.hand("r", [-0.150, 0.690, 0.385], [0.42, -0.10, 1], [0, -1, -0.08], [-0.9, -0.3, -0.5], stance.FLAT)
    return sk


def cook(base, pos):
    """At the stove, one hand on the rail of it, the other with something to stir."""
    sk = pose.Skeleton(base, pos)
    floor = pos[:13380, 1].min()
    hips = sk.start("pelvis") - [0, floor, 0]
    stance.torso(sk, [0.012, hips[1] - 0.006, -0.030], 0.03, (0.05, 0.12, 0.20), 0.34, 0.26, 0.03)
    stance.shoulders(sk, 0.10, 0.05)
    for s, x in (("l", 1), ("r", -1)):
        stance.leg(sk, s, [x * 0.105, sk.start("foot_l")[1] - floor, -0.02 + 0.035 * x], [x * 0.1, 0, 1], (x * 0.20, 0, 1))
    sk.hand("l", [0.300, 0.930, 0.260], [-0.25, -0.12, 1], [0, -1, 0.05], [0.9, -0.5, -0.4], stance.FOLDED)
    sk.hand("r", [-0.170, 1.030, 0.300], [0.15, -0.10, 1], [0.9, -0.3, 0], [-0.8, -0.6, -0.3], stance.HOLD)
    return sk


MUG = np.array([0.0, 1.075, 0.350])  # the middle of it


def husband(base, pos):
    """Round on his stool, with her mug in both hands. It says whose it is, and that is no help to him."""
    sk = pose.Skeleton(base, pos)
    stance.torso(sk, [0, 0.715, -0.085], 0.06, (0.16, 0.26, 0.40), 0.56, 0.44)
    stance.shoulders(sk, 0.06, 0.12)
    for s, x in (("l", 1), ("r", -1)):
        stance.leg(sk, s, [x * 0.135, 0.255, 0.235], [x * 0.25, 0.3, 1], (x * 0.25, 0.10, 1))
        sk.hand(s, MUG + [x * 0.092, -0.022, -0.090], [-x * 0.14, 0.16, 1.0], [-x, -0.12, 0.05], [x * 0.9, -0.6, -0.2], stance.ROUND_MUG)
    return sk


def worn(body, fig, tag, garment, tint, thick=0.003, wet=0.0, hem=None):
    """One garment from told.py on somebody who may move: its points, its faces, and what it was cut from. hem: tucked in, so nothing of it below this."""
    points, faces, piece, raw = told.wear(body, garment)
    whole = faces
    if hem is not None:
        faces = [f for f in faces if points[list(f), 1].min() > hem or np.abs(points[list(f), 0]).max() > 0.235 * body.tall / 1.75 or points[list(f), 2].min() > 0.19]
    m = M.smooth(piece.faces, len(raw), 1)[1]
    share = body.shares({b: m @ w for b, w in piece.w.items()}, m @ piece.points)
    solid, walls = drape.solid(points, faces, thick)
    shade = 1 + 0.10 * noise(np.float32(solid), 14, 7) + 0.05 * noise(np.float32(solid), 70, 8)
    fig.add(tag, solid, walls, CLOTH, np.asarray(tint) * shade[:, None], {b: np.r_[w, w] for b, w in share.items()}, wet=wet)
    return points, whole, piece, raw


def dress_walt(body, fig):
    """The suit he has slept in, and the tie he pulled down hours ago."""
    size = body.tall / 1.75
    points, faces, piece, raw = worn(body, fig, "coat", "jacket", WOOL, wet=0.35)
    surface = outfit.Surface(points, faces)
    ring, outward = outfit.around_neck(body, body.neckline(piece, raw), 96)
    throat, deep = ring[0][1], 0.20 * size

    def side(inner, outer, down, rows=22, columns=7):
        across = np.array([[inner(t) + (outer(t) - inner(t)) * c for c in np.linspace(0, 1, columns)] for t in np.linspace(0, 1, rows)])
        return across, np.repeat((throat - 0.004 - down * np.linspace(0, 1, rows))[:, None], columns, 1)
    gape = lambda t: 0.052 * size * (1 - t) ** 0.9
    fig.add("shirt", *outfit.laid(surface, *side(lambda t: -gape(t), gape, deep), 0.003), CLOTH, (0.50, 0.48, 0.44))
    tie = lambda t: min((0.012 + 0.016 * t) * size, gape(t) + 0.002)
    fig.add("tie", *outfit.laid(surface, *side(lambda t: -tie(t), tie, deep * 0.98), 0.007), CLOTH, (0.075, 0.022, 0.020))
    for s in (1, -1):
        broad = lambda t: gape(t) + 0.050 * size * np.interp(t, [0, 0.25, 0.42, 0.44, 1.0], [0.75, 0.95, 1.05, 1.35, 0.05])
        p, f = outfit.laid(surface, *side(lambda t: s * gape(t), lambda t: s * broad(t), deep * 1.02), 0.008)
        solid, walls = drape.solid(p, f if s > 0 else [q[::-1] for q in f], 0.003)
        fig.add("lapel", solid, walls, CLOTH, WOOL * 0.86, wet=0.3)
    p, f = outfit.collar(body, ring - outward * 0.011 + body.neck_axis * 0.006, outward, surface, stand=(0.014, 0.026), fall=(0.040, 0.030), gap=0.009, open=0.022, splay=0.5, point=0.004)
    fig.add("collar", p, f, CLOTH, (0.54, 0.52, 0.47))
    worn(body, fig, "trousers", "trousers", WOOL * 0.95, wet=0.5)
    outfit.shoes(body, fig, (0.20, 0.13, 0.09))


def dress_cook(body, fig):
    """Shirtsleeves and suspenders."""
    size = body.tall / 1.75
    points, faces, piece, raw = worn(body, fig, "shirt", "jacket", (0.62, 0.61, 0.57), thick=0.0018, hem=body.sk.at["pelvis"][1] + 0.085 * size)
    surface = outfit.Surface(points, faces)
    ring, outward = outfit.around_neck(body, body.neckline(piece, raw), 96)
    p, f = outfit.collar(body, ring, outward, surface, stand=(0.012, 0.030), fall=(0.044, 0.036), gap=0.005, open=0.03, splay=0.5, point=0.008)
    fig.add("collar", p, f, CLOTH, (0.66, 0.65, 0.61))
    low, high = body.sk.at["pelvis"][1] + 0.10 * size, ring[:, 1].min() - 0.015
    t = np.linspace(0, 1, 40)[:, None]
    for s in (1, -1):  # crossed on his back
        middle = s * (0.075 * (1 - t) ** 0.8 - 0.050 * t ** 1.3) * size
        p, f = outfit.laid(surface, middle + np.linspace(-0.017, 0.017, 5)[None], np.broadcast_to(high + (low - high) * t, (40, 5)), 0.003 + 0.0015 * (s > 0), side=-1)
        fig.add("suspenders", p, f, CLOTH, (0.075, 0.050, 0.040))
    waist = worn(body, fig, "trousers", "trousers", (0.060, 0.055, 0.050))[0]
    outfit.shoes(body, fig, (0.20, 0.13, 0.09))


def dress_nancy(body, fig):
    """The blue one. It has been in the water, and so has she."""
    points, faces, piece, raw = told.wear(body, "jacket")
    fine, m, _ = M.smooth(faces, len(points), 1)
    points = m @ points
    n = M.normals(points, M.Mesh(fine).triangles())
    turns = np.arctan2(points[:, 0], points[:, 2] + 0.02) * 0.11
    rib = np.cos(2 * np.pi * turns / 0.0060) * np.abs(np.cos(np.pi * points[:, 1] / 0.0070))
    solid, walls = drape.solid(points + n * (0.0009 * rib)[:, None], fine, 0.003)
    shade = 1 + 0.10 * np.r_[rib, rib] + 0.16 * noise(np.float32(solid), 16, 3)
    fig.add("sweater", solid, walls, CLOTH, np.array([0.050, 0.095, 0.175]) * shade[:, None], wet=0.95)
    worn(body, fig, "skirt", "skirt", (0.060, 0.058, 0.060), wet=0.9)
    outfit.shoes(body, fig, (0.10, 0.07, 0.05))


def cut_nancy(fig, scalp, m, rng):
    """Soaked, and combed by nobody: it hangs in strings."""
    c, count, steps = scalp.middle, 7000, 16
    roots = scalp.roots(count, m, rng)

    def way(p):  # from a parting, down, and on down the neck
        d = p - c
        up = step(0.045, 0.095, d[:, 1])
        side = np.sign(d[:, 0] + 1e-5) * np.minimum(1, np.abs(d[:, 0]) / 0.012)
        front = step(1.0, 0.5, scalp.around(p))
        return np.stack([side * (0.95 * up + 0.10 + 0.35 * front), -0.22 - 0.95 * (1 - up), -0.30 * up - 0.25 * front], 1)
    low = scalp.eye_y - 0.185 + 0.024 * noise(np.float32(roots), 22, 5) + rng.normal(0, 0.006, count)
    long = np.clip((roots[:, 1] - low) * 1.12 + 0.045 * step(0.05, 0.09, roots[:, 1] - c[1]), 0.02, 0.40)
    paths, normals = barber.H.comb(scalp, roots, way, lambda p: long, lambda s: np.full(count, 0.0030 + 0.0100 * s), rng, steps, 0.035)
    # Below the ears it has let go of the head, and falls out over her collar.
    for k in range(1, paths.shape[1]):
        gone = paths[:, k - 1, 1] < scalp.eye_y + 0.004
        out = paths[:, k - 1] - c
        fall = unit(unit(out * [1, 0, 1]) * (0.06 + 0.85 * step(scalp.eye_y - 0.085, scalp.eye_y - 0.125, paths[:, k - 1, 1]))[:, None] + [0, -1, 0])
        paths[gone, k] = (paths[:, k - 1] + fall * (long / steps)[:, None])[gone]
        normals[gone, k] = unit(out * [1, 0.2, 1])[gone]
    # Water draws them together: every one leans toward the nearest of a hundred and seventy that got there first.
    lead = rng.choice(count, 170, replace=False)
    near = np.argmin(np.linalg.norm(paths[:, None, 5] - paths[None, lead, 5], axis=2), axis=1)
    t = np.linspace(0, 1, paths.shape[1])[None, :, None]
    paths = paths + (paths[lead][near] - paths) * (0.90 * np.clip(t * 1.5 - 0.12, 0, 1) ** 0.8)
    wander = np.stack([noise(np.float32(paths.reshape(-1, 3) * [1, 0.35, 1]), 60, 7 + k).reshape(paths.shape[:2]) for k in range(3)], -1)
    paths = paths + normals * (0.0016 * rng.uniform(0, 1.6, (count, 1, 1))) + 0.0035 * wander * t
    barber.put(fig, "hair", barber.H.strips(paths, normals, 0.0021 * rng.uniform(0.5, 1.4, count), (0.9, 1.0, 0.8, 0.25)), np.array([0.017, 0.011, 0.008]) * rng.uniform(0.7, 1.3, (count, 1)), rng, wet=0.95)
    return dict(brow=(0.05, 0.03, 0.02), lash=(0.02, 0.014, 0.010), lashes=(60, 0.6, 0.0003), hairs=120, long=0.006)


def cut_walt(fig, scalp, m, rng):
    barber.short(fig, scalp, m, rng, (0.040, 0.029, 0.022), (0.27, 0.255, 0.24), part=0.034, tall=0.85, grayer=1.6, oil=0.16, long=1.15)
    return dict(brow=(0.045, 0.032, 0.024), lash=(0.018, 0.014, 0.012), lashes=(80, 0.55, 0.00026), hairs=360, long=0.0092)


def known():
    """Puts the three of them where make.py looks for people."""
    look = dict(head.LOOKS["earl"], photo={"middleage_caucasian_male": 0.75, "old_caucasian_male": 0.25}, age=0.50, skin=(0.425, 0.285, 0.215), ruddy=0.45, tired=1.10, beard=1.05, stubble_tint=(0.080, 0.072, 0.068), root=(0.060, 0.046, 0.038), brow=(0.050, 0.036, 0.028))
    small = album.complexion("girl", "female", 7)[0]
    for name, shape, rest, like, stand, dress, cut, moves in (
            ("walt", WALT, {"mouthSmileLeft": 0.22, "mouthSmileRight": 0.30, "browInnerUp": 0.55, "eyeSquintLeft": 0.20, "eyeSquintRight": 0.20}, "earl", kneel, dress_walt, cut_walt, ""),
            ("cook", WALT, {}, "earl", cook, dress_cook, cut_walt, "r"),
            ("nancy", NANCY, {}, "dot", told.seated(spine=(0.02, 0.05, 0.10), neck=0.12, head=0.04, hands=told.LAP, feet=0.14), dress_nancy, cut_nancy, "")):
        cast.CAST[name], cast.REST[name], stance.STANCE[name] = shape, rest, stand
        head.LOOKS[name], barber.EYES[name], barber.CUT[name] = small if name == "nancy" else look, (0.085, 0.115, 0.130), cut
        barber.LINES[name], barber.BROWS[name] = barber.LINES[like], barber.BROWS[like]
        outfit.DRESS[name], make.MOVES[name] = dress, moves


if __name__ == "__main__":
    known()
    words = [w for w in sys.argv[1:] if not w.startswith("--")]
    folder = words.pop(words.index(sys.argv[sys.argv.index("--look") + 1])) if "--look" in sys.argv else None
    grown = make.Body.__init__

    def measured(self, *a, **k):
        grown(self, *a, **k)
        self.tall = np.ptp(self.pos[:13380, 1])
    make.Body.__init__ = measured  # told.py cuts its clothes by it
    for who in words or ["walt", "cook", "nancy", "husband"]:
        bpy.ops.wm.read_factory_settings(use_empty=True)
        if who == "husband":  # Earl in everything but how he sits, so made as Earl, somewhere else
            home, make.OUT = make.OUT, make.OUT + "/husband"
            stance.STANCE["earl"], make.MOVES["earl"] = husband, "lr"
            stance.COUNTER.pop("earl")
            cast.REST["earl"] = {"browInnerUp": 0.45, "browDownLeft": 0.55, "browDownRight": 0.65, "eyeSquintLeft": 0.25, "eyeSquintRight": 0.25, "mouthFrownLeft": 0.25, "mouthFrownRight": 0.15}
            made = make.build("earl", True)
            os.replace(f"{make.OUT}/earl.fig", f"{home}/husband.fig")
            make.OUT = home
            if folder:
                import look
                look.pictures("earl", *made, folder + "/husband")
            continue
        skin.SIZE = 2048 if who == "walt" else 256
        made = make.build(who, "--quick" in sys.argv)
        if folder:
            import look
            look.pictures(who, *made, folder)
