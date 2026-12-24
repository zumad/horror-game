"""The Told: lake silt, pondweed and mussel shells in the shape of whoever was given away.

    python told.py [names] [--look folder]

They start as people: a body from MakeHuman, posed and dressed like the ones in make.py. Then everything is
run together into one lump, the years are worn off it, and the lake is hung over what is left.
Writes assets/people/told-<name>.fig, one still mesh each.
"""
import os
import sys

import bpy
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree
from scipy import sparse
from scipy.sparse.csgraph import connected_components
from scipy.spatial import cKDTree

import cast
import drape
import figure as F
import human
import make
import mesh as M
import outfit
import pose
import stance
from figure import unit
from skin import fbm, noise, step

SILT, WEED, SHELL = 8, 9, 10
MUD = np.array([0.40, 0.37, 0.32])
LOOSE = {"thumb": ((6, 10, 10), 0), "index": ((14, 20, 12), 2), "middle": ((18, 24, 14), 0), "ring": ((22, 28, 16), -2), "pinky": ((26, 30, 18), -5)}
STIFF = {"thumb": ((2, 6, 6), 0), "index": ((4, 14, 10), 5), "middle": ((8, 16, 10), 1), "ring": ((10, 20, 12), -3), "pinky": ((6, 18, 12), -9)}
SPREAD = {"thumb": ((-4, 4, 6), 0), "index": ((-4, 6, 6), 7), "middle": ((-4, 6, 6), 1), "ring": ((-10, 2, 4), -5), "pinky": ((-6, 8, 8), -14)}
ASLEEP = {"eyeBlinkLeft": 1.0, "eyeBlinkRight": 1.0}


# ---------------------------------------------------------------- who they were

def standing(lean=0.03, spine=(0.05, 0.10, 0.16), neck=0.30, head=0.22, tilt=0.12, arms=(0.10, 0.06), out=0.05, sag=0.12, hands=None, twist=0.0):
    """Feet in the mud and the head to one side, listening. arms: how far forward each hand hangs, left and right."""
    def put(base, pos):
        sk = pose.Skeleton(base, pos)
        floor = pos[:13380, 1].min()
        hips = sk.start("pelvis") - [0, floor, 0]
        tall = pos[:13380, 1].max() - floor
        stance.torso(sk, [0, hips[1] - 0.004, -0.03 * tall * np.sin(lean + spine[2])], lean, spine, neck, head, 0.0)
        sk.put("head", pose.turn((0, 0, 1), tilt) @ pose.turn((0, 1, 0), twist) @ pose.turn((1, 0, 0), head))
        stance.shoulders(sk, sag, 0.06)
        for s, x in (("l", 1), ("r", -1)):
            stance.leg(sk, s, [x * 0.052 * tall, sk.start("foot_l")[1] - floor, -0.02 * tall + 0.01 * x], [0, 0, 1], (x * 0.18, 0, 1))
        for s, x, ahead in (("l", 1, arms[0]), ("r", -1, arms[1])):
            if hands and s in hands:
                wrist, fingers, palm, pole, grip = hands[s]
                sk.hand(s, np.array(wrist) * tall, fingers, palm, pole, grip)
                continue
            a = sk.at[f"upperarm_{s}"]
            far = sum(np.linalg.norm(sk.start(q) - sk.start(p)) for p, q in ((f"upperarm_{s}", f"lowerarm_{s}"), (f"lowerarm_{s}", f"hand_{s}")))
            way = unit([x * out, -1, ahead])
            sk.hand(s, a + way * far * 0.972, [x * 0.02, -1, 0.16 + ahead], [-x, 0, 0.30], [x * 0.5, 0, -1], STIFF if s == "l" else LOOSE)
        return sk
    return put


def seated(spine=(0.10, 0.22, 0.36), neck=0.46, head=0.24, hands=None, sag=0.12, feet=0.0):
    """In a pew, for a long time. hands: where each wrist lies, which way the fingers go, and the palm. feet: how far off the floor."""
    def put(base, pos):
        sk = pose.Skeleton(base, pos)
        size = np.ptp(pos[:13380, 1]) / 1.75
        hips = 0.44 + 0.105 * size
        stance.torso(sk, [0, hips, -0.07 * size], 0.02, spine, neck, head, 0.0)
        stance.shoulders(sk, sag, 0.12)
        for s, x in (("l", 1), ("r", -1)):
            stance.leg(sk, s, [x * 0.105 * size, 0.085 * size + feet, (0.34 if s == "l" else 0.31) * size], [x * 0.1, 0.4, 1], (x * 0.16, 0, 1))
            wrist, fingers, palm = hands[s]
            sk.hand(s, [wrist[0] * size, hips + wrist[1] * size, wrist[2] * size], fingers, palm, [x * 0.9, -0.5, -0.4], LOOSE)
        return sk
    return put


KNEES = {"l": ((0.115, 0.075, 0.215), (-0.18, -0.18, 1), (0, -1, -0.1)), "r": ((-0.120, 0.075, 0.190), (0.22, -0.18, 1), (0, -1, -0.1))}
LAP = {"l": ((0.105, 0.085, 0.165), (-0.86, -0.12, 0.40), (0, -1, 0.05)), "r": ((-0.095, 0.105, 0.190), (0.88, -0.14, 0.26), (0, -1, 0))}


WHO = {
    # The one at the well house: a man, and you could nearly say who.
    "well": dict(shape=human.macro("male", 48, muscle=0.50, weight=0.42, height=0.62), tall=1.80, stand=standing(neck=0.36, head=0.30, tilt=0.17, arms=(0.07, 0.02)),
                 worn=0.12, wears=("jacket", "trousers"), shells=60, weeds=190, buttons=True, seed=1),
    "oldman": dict(shape=human.macro("male", 84, muscle=0.40, weight=0.40, height=0.45), tall=1.70, worn=1.0, wears=("jacket", "trousers"), shells=70, weeds=150, seed=3,
                   stand=standing(lean=0.12, spine=(0.26, 0.46, 0.66), neck=0.82, head=0.42, tilt=0.10, arms=(0.20, 0.14), out=0.10)),
    "oldwoman": dict(shape=human.macro("female", 80, muscle=0.36, weight=0.56, height=0.34), tall=1.56, worn=0.85, wears=("bodice", "long skirt"), shells=80, weeds=170, seed=7,
                     stand=standing(lean=0.05, spine=(0.14, 0.26, 0.42), neck=0.56, head=0.34, tilt=-0.14, hands={
                         "l": ((0.042, 0.560, 0.142), (-0.80, -0.30, 0.18), (0, -0.25, -1), (0.9, -0.5, -0.4), LOOSE),
                         "r": ((-0.040, 0.545, 0.168), (0.80, -0.26, 0.10), (0, -0.25, -1), (-0.9, -0.5, -0.4), LOOSE)})),
    "wife": dict(shape=human.macro("female", 36, muscle=0.42, weight=0.42, height=0.52), tall=1.655, worn=0.0, wears=("bodice", "skirt"), shells=50, weeds=230, seed=11, keeps="ring",
                 stand=standing(neck=0.34, head=0.30, tilt=0.16, arms=(0, 0.04), hands={
                     "l": ((0.066, 0.640, 0.118), (-0.86, 0.10, 0.20), (-0.10, 0.10, -1), (0.8, -0.7, -0.3), SPREAD)})),
    "bowler": dict(shape=cast.FRANK, tall=1.80, worn=0.05, wears=("shirt", "trousers"), shells=44, weeds=130, seed=13, keeps="shirt",
                   stand=standing(neck=0.24, head=0.14, tilt=0.13, arms=(0.05, 0.10), out=0.13)),
    "tall": dict(shape=human.macro("male", 66, muscle=0.36, weight=0.28, height=0.95), tall=1.93, worn=0.62, wears=("jacket", "frock", "trousers"), shells=60, weeds=170, buttons=True, seed=17,
                 stand=standing(lean=0.03, spine=(0.08, 0.20, 0.34), neck=0.62, head=0.46, tilt=0.12, arms=(0.06, 0.06))),
    "small": dict(shape=human.macro("male", 7, weight=0.45), tall=1.17, worn=0.15, wears=("shirt", "short trousers"), shells=34, weeds=130, seed=19,
                  stand=standing(neck=0.20, head=0.10, tilt=0.20, arms=(0.05, 0.02), out=0.10)),
    # The last of them, who had come down to look for somebody. The years have not been at him yet.
    "walt": dict(shape=human.macro("male", 50, muscle=0.52, weight=0.46, height=0.62), tall=1.80, worn=0.0, wears=("jacket", "frock", "trousers"), shells=26, weeds=90, seed=41,
                 stand=standing(neck=0.26, head=0.20, tilt=0.13, arms=(0.08, 0.05), out=0.07)),
    # The congregation. These turn their heads, so they have bones, and there are so many that each is made of less.
    "pew-man": dict(shape=human.macro("male", 52, muscle=0.46, weight=0.48, height=0.55), tall=1.76, worn=0.55, wears=("jacket", "trousers"), shells=26, weeds=120, seed=23,
                    fine=(26000, 5600), turns=True, stand=seated(hands=KNEES)),
    "pew-woman": dict(shape=human.macro("female", 44, muscle=0.40, weight=0.48, height=0.50), tall=1.63, worn=0.50, wears=("bodice", "skirt"), shells=24, weeds=150, seed=29,
                      fine=(26000, 5600), turns=True, stand=seated(spine=(0.05, 0.14, 0.26), neck=0.36, head=0.20, hands=LAP)),
    "pew-old": dict(shape=human.macro("male", 82, muscle=0.38, weight=0.40, height=0.42), tall=1.68, worn=0.95, wears=("jacket", "trousers"), shells=34, weeds=110, seed=31,
                    fine=(26000, 5600), turns=True, stand=seated(spine=(0.20, 0.42, 0.62), neck=0.80, head=0.44, hands=KNEES, sag=0.16)),
    "pew-small": dict(shape=human.macro("male", 7, weight=0.45), tall=1.17, worn=0.15, wears=("shirt", "short trousers"), shells=14, weeds=90, seed=37,
                      fine=(26000, 5600), turns=True, stand=seated(spine=(0.04, 0.10, 0.18), neck=0.24, head=0.10, hands=KNEES, feet=0.16)),
}
FINE = (84000, 9000)  # triangles, near and far off
STATIONS = ("body", "waist", "chest", "neck_low", "neck_high", "head")  # each of them turns a little more than the one before


# ---------------------------------------------------------------- what they had on

def wear(body, name):
    """One garment, hung: its points and faces, and what it was cut from."""
    base, sk = body.base, body.sk
    hips, neck, waist = sk.start("pelvis")[1], sk.start("neck_01")[1], sk.start("spine_01")[1] + 0.02
    size = body.tall / 1.75
    if name in ("jacket", "shirt", "bodice"):
        sleeve, gap, bottom = {"jacket": (1.93, 0.016, hips - 0.055 * size), "shirt": (0.62, 0.012, hips - 0.045 * size), "bodice": (1.55, 0.008, waist - 0.03)}[name]
        piece = drape.Piece(base, body.pos, outfit.suit(body, bottom=bottom, top=neck + 0.004, sleeve=sleeve), 1)
        piece.points = piece.points + piece.normals * gap * size
        piece.even(6, (np.abs(piece.points[:, 0]) < 0.17 * size) & ~piece.rim())
        rim = piece.rim()
        near = np.hypot(piece.points[:, 0], piece.points[:, 2] - sk.start("neck_01")[2]) < 0.13 * size
        pins = np.where(rim & near & (piece.points[:, 1] > neck - 0.06 * size), 1.0, 0)
        if name == "bodice":
            pins = np.maximum(pins, np.where(rim & (piece.points[:, 1] < waist), 1.0, 0))
        points = body.drape(name, piece, pins, loose=0.05, stiff=7, bend=1.0, mass=0.6)
    elif name in ("skirt", "long skirt", "frock"):
        piece = drape.Piece(base, body.pos, base.group_faces("helper-skirt"), 1)
        middle = np.array([0, 0, piece.points[:, 2].mean()])
        head = piece.points[:, 1].max()
        wide = {"skirt": 0.012, "long skirt": 0.030, "frock": 0.022}[name]
        hem = {"skirt": sk.start("calf_l")[1] - 0.20 * size, "long skirt": -9, "frock": sk.start("calf_l")[1] - 0.02}[name]
        a = np.arctan2(piece.points[:, 0], piece.points[:, 2] - middle[2])
        down = step(head - 0.05, max(hem, sk.start("foot_l")[1]), piece.points[:, 1])
        piece.points += unit((piece.points - middle) * [1, 0, 1]) * (wide * (0.5 + down) + 0.010 * np.sin(a * 13 + 0.7 * np.sin(a * 3)) * down)[:, None]
        piece.keep(piece.points[:, 1] > hem)
        points = body.drape(name, piece, np.where(piece.points[:, 1] > head - 0.012, 1.0, 0), loose=0.02, stiff=8, bend=1.0, mass=0.6)
    else:
        legs = drape.Piece(base, body.pos, [f for f in outfit.suit(body, top=waist) if body.arm[base.faces[f]].mean() < 0.3], 1)
        low, knee, hip = sk.start("foot_l")[1], sk.start("calf_l")[1], sk.start("pelvis")[1]
        legs.keep(legs.points[:, 1] > (knee - 0.03 * size if name == "short trousers" else low - 0.02))
        legs.points = legs.points + legs.normals * (0.004 + 0.010 * step(hip, hip - 0.15, legs.points[:, 1]) + 0.010 * step(knee + 0.1, low, legs.points[:, 1]))[:, None] * size
        points, piece = body.drape("trousers", legs, np.where(legs.rim() & (legs.points[:, 1] > hip), 1.0, 0), loose=0.03, stiff=8, bend=1.2, mass=0.6), legs
    fine, m, _ = M.smooth(piece.faces, len(points), 1)
    return m @ points, fine, piece, points


def filled(points, faces, thick):
    """Cloth with nothing but mud behind it: every hole capped, or a wall as thick as this."""
    if thick:
        return drape.solid(points, faces, thick, deep=99)
    points, faces = list(points), list(faces)
    count = {}
    for f in faces:
        for k in range(len(f)):
            count.setdefault(frozenset((f[k], f[(k + 1) % len(f)])), []).append((f[k], f[(k + 1) % len(f)]))
    rim = [e[0] for e in count.values() if len(e) == 1]
    lone = {}
    for a, b in rim:  # which hole each open edge is on
        lone.setdefault(a, a), lone.setdefault(b, b)

    def root(v):
        while lone[v] != v:
            v = lone[v]
        return v
    for a, b in rim:
        lone[root(a)] = root(b)
    holes = {}
    for a, b in rim:
        holes.setdefault(root(a), []).append((a, b))
    for edges in holes.values():
        points.append(np.mean([points[a] for a, _ in edges], 0))
        faces += [[b, a, len(points) - 1] for a, b in edges]
    return np.array(points), faces


# ---------------------------------------------------------------- one lump

def evaluated(o):
    done = o.evaluated_get(bpy.context.evaluated_depsgraph_get())
    m = done.to_mesh()
    points = np.empty(len(m.vertices) * 3, np.float32)
    m.vertices.foreach_get("co", points)
    m.calc_loop_triangles()
    tris = np.empty(len(m.loop_triangles) * 3, np.int32)
    m.loop_triangles.foreach_get("vertices", tris)
    done.to_mesh_clear()
    bpy.data.objects.remove(o)
    return points.reshape(-1, 3).astype(float), tris.reshape(-1, 3)


def lump(parts, voxel):
    points, faces, count = [], [], 0
    for p, f in parts:
        points.append(p)
        faces += [[int(v) + count for v in g] for g in f]
        count += len(p)
    o = drape.blender("lump", np.concatenate(points), faces)
    r = o.modifiers.new("r", "REMESH")
    r.mode, r.voxel_size, r.adaptivity = "VOXEL", voxel, 0
    points, tris = evaluated(o)
    # The biggest piece is the outside. Whatever is left are bubbles.
    n = len(points)
    g = sparse.csr_matrix((np.ones(len(tris) * 2), (np.r_[tris[:, 0], tris[:, 1]], np.r_[tris[:, 1], tris[:, 2]])), shape=(n, n))
    _, of = connected_components(g, directed=False)
    keep = of == np.bincount(of).argmax()
    to = np.cumsum(keep) - 1
    return points[keep], to[tris[keep[tris[:, 0]]]]


def lighter(points, tris, share, keep=None):
    """Fewer triangles. keep: 0..1 per point, where they matter most."""
    o = drape.blender("fine", points, tris)
    d = o.modifiers.new("d", "DECIMATE")
    d.ratio = share
    if keep is not None:
        group = o.vertex_groups.new(name="keep")
        for level in (0.25, 0.5, 0.75, 1.0):
            group.add([int(v) for v in np.nonzero(np.ceil(keep * 4) / 4 == level)[0]], level, "REPLACE")
        d.vertex_group, d.invert_vertex_group, d.vertex_group_factor = "keep", True, 3.0
    return evaluated(o)


def neighbors(points, tris):
    n = len(points)
    a, b = np.r_[tris[:, 0], tris[:, 1], tris[:, 2]], np.r_[tris[:, 1], tris[:, 2], tris[:, 0]]
    g = sparse.csr_matrix((np.ones(2 * len(a)), (np.r_[a, b], np.r_[b, a])), shape=(n, n))
    g.data[:] = 1
    return sparse.diags(1 / np.asarray(g.sum(1)).ravel()) @ g


def seat(body, seed):
    """What has run down it and dried on the bench."""
    a, r = np.meshgrid(np.linspace(0, 2 * np.pi, 48, endpoint=False), np.linspace(0.05, 1, 8), indexing="ij")
    size, hips = body.tall / 1.75, body.sk.at["pelvis"]
    edge = 1 + 0.18 * noise(np.float32(np.stack([np.sin(a), np.cos(a), a * 0 + seed], -1).reshape(-1, 3)), 1.7, seed).reshape(a.shape)
    top = np.stack([np.sin(a) * r * edge * 0.23 * size, 0.437 + 0.055 * (1 - r ** 3), hips[2] + 0.02 + np.cos(a) * r * edge * 0.17 * size], -1).reshape(-1, 3)
    points = np.concatenate([top, top * [1, 0, 1] + [0, 0.435, 0]])
    side = lambda k: [[k + i * 8 + j, k + i * 8 + j + 1, k + (i + 1) % 48 * 8 + j + 1, k + (i + 1) % 48 * 8 + j] for i in range(48) for j in range(7)]
    rim = [[i * 8 + 7, 384 + i * 8 + 7, 384 + (i + 1) % 48 * 8 + 7, (i + 1) % 48 * 8 + 7] for i in range(48)]
    return points, side(0) + [f[::-1] for f in side(384)] + rim + [[i * 8 for i in range(48)][::-1], [384 + i * 8 for i in range(48)]]


def mound(body, seed, wide):
    """The mud it stands in."""
    rows, sides = 14, 64
    feet = (body.sk.at["foot_l"] + body.sk.at["foot_r"]) / 2
    a = np.linspace(0, 2 * np.pi, sides, endpoint=False)
    points = []
    for k in range(rows):
        t = k / (rows - 1)
        r = wide * (0.36 + 0.64 * (1 - t) ** 3)
        y = -0.05 + (0.04 + 0.16 * body.tall / 1.75) * t ** 1.3
        ring = np.stack([np.sin(a), np.zeros(sides), np.cos(a)], 1)
        bumpy = 1 + 0.20 * noise(np.float32(ring * [1, 0, 1] + [seed, t * 0.7, 0]), 1.9, seed)
        points.append(feet * [1, 0, 1] + ring * (r * bumpy)[:, None] + [0, y, 0.01])
    points = np.concatenate(points)
    faces = [f[::-1] for f in F.grid(rows, sides, True)] + [list(range(sides)), [(rows - 1) * sides + j for j in range(sides)][::-1]]
    return points, faces


class Lump:
    def __init__(self, name):
        who = WHO[name]
        self.name, self.who = name, who
        shape = {**who["shape"], **ASLEEP, "jawOpen": who.get("jaw", 0.06)}
        body = make.Body.__new__(make.Body)
        tall = np.ptp((human.shaped(make.head.BASE, shape) * 0.1)[:13380, 1])
        body.tall = who["tall"]

        def sized(base, shapes, scale=who["tall"] / tall, was=human.shaped):
            return was(base, shapes) * scale
        human.shaped, was = sized, human.shaped
        try:
            body.__init__("told-" + name, shape, who["stand"])
        finally:
            human.shaped = was
        self.body = body
        self.rng = np.random.default_rng(1928 + who["seed"])
        base = body.base
        skin = [base.faces[f] for f in base.group_faces("body", "helper-l-eye", "helper-r-eye")]
        self.worn = {g: wear(body, g) for g in who["wears"]}
        parts = [(body.posed, skin), seat(body, who["seed"]) if who.get("turns") else mound(body, who["seed"], 0.38 * (body.tall / 1.75) ** 0.6)]
        for g, (p, f, *_) in self.worn.items():
            if g != who.get("keeps"):
                parts.append(filled(p, f, 0 if "skirt" in g else 0.030))
        points, tris = lump(parts, 0.0034 if body.tall > 1.4 else 0.0028)
        self.weather(points, tris)

    def weather(self, points, tris):
        """What the lake did to it."""
        body, worn, seed = self.body, self.who["worn"], self.who["seed"]
        size = body.tall / 1.75
        g = neighbors(points, tris)
        middle = body.sk.at["head"] + body.sk.by["head"] @ np.array([0, 0.09, 0.02]) * size
        face = step(0.185 * size, 0.125 * size, np.linalg.norm(points - middle, axis=1))
        hands = np.zeros(len(points))
        for s in "lr":
            hands = np.maximum(hands, step(0.17 * size, 0.09 * size, np.linalg.norm(points - body.sk.at[f"middle_01_{s}"], axis=1)))
        for _ in range(4):
            points = points + (0.5 - 0.3 * face)[:, None] * (g @ points - points)
        soft = np.maximum(face, 0.45 * hands)[:, None] * np.minimum(worn * 1.4, 1)
        for _ in range(int(20 + 400 * worn)):
            points = points + 0.5 * soft * (g @ points - points)
        n = M.normals(points, tris)
        f = np.float32(points + seed * 1.73)
        calm = 1 - (1 - 0.55 * worn) * np.maximum(face, 0.8 * hands)  # the newer ones still have a face
        runs = 0.0075 * fbm(f, (11, 2.6, 11), 3, seed) + 0.0035 * noise(f, (34, 7, 34), seed + 40)
        lumps = 0.0110 * fbm(f, (5, 3.5, 5), 2, seed + 80)
        scabs = 0.0045 * step(0.18, 0.42, fbm(f, 13, 3, seed + 120))
        grain = 0.0012 * noise(f, 70, seed + 160)
        points = points + n * ((runs + lumps + scabs) * calm + grain * (1 - 0.6 * hands) + 0.0022 * (1 - 0.7 * hands))[:, None] * size ** 0.5
        # Where it has run off an edge it hangs in drips.
        under = step(-0.35, -0.8, n[:, 1]) * step(0.05, 0.30, points[:, 1])
        points[:, 1] -= under * 0.012 * step(0.1, 0.6, noise(f * [1, 0, 1], 42, seed + 200))
        for _ in range(2):
            points = points + 0.35 * (g @ points - points)
        n = M.normals(points, tris)
        hollow = ((g @ points - points) * n).sum(1)  # over nothing in a crease
        for _ in range(10):
            hollow = g @ hollow
        hollow /= np.percentile(np.abs(hollow), 95)
        self.fine = points
        points, tris = lighter(points, tris, self.who.get("fine", FINE)[0] * size ** 1.5 / len(tris), None if self.who.get("turns") else np.maximum(hands, 0.8 * face))
        k = cKDTree(self.fine).query(points)[1]
        self.points, self.tris, self.normals, self.hollow = points, tris, n[k], hollow[k]
        self.face, self.hands, self.near_points = face[k], hands[k], points
        if self.who.get("keeps") == "shirt":  # still cloth, laid over the rest
            self.shirt = self.fitted(*self.worn["shirt"][:2])
            faces = M.Mesh(self.shirt[1]).triangles()
            points, tris = np.concatenate([points, self.shirt[0]]), np.concatenate([tris, faces + len(points)])
        self.tree = BVHTree.FromPolygons([tuple(p) for p in points], [tuple(int(v) for v in t) for t in tris])

    def bones(self, fig):
        """Up the back and through the neck, for the ones who turn round."""
        if not self.who.get("turns"):
            return
        sk = self.body.sk
        low, high = sk.at["neck_01"], sk.at["head"]
        for name, parent, at in zip(STATIONS[1:], STATIONS, (sk.at["spine_01"], sk.at["spine_03"], low, (low + high) / 2, high)):
            fig.bone(name, parent, at, sk.by["head"] if name == "head" else np.eye(3))

    def shares(self, points):
        if not self.who.get("turns"):
            return "body"
        body = self.body
        w, rest = body.dense, body.pos
        low, high = body.sk.start("neck_01")[1], body.sk.start("head")[1]
        far = {"spine_01": 0.7, "spine_02": 1.4, "spine_03": 2.0, "clavicle": 2.0, "upperarm": 1.9, "lowerarm": 0.9, "hand": 0.3, "head": 5.0}
        t = np.zeros(len(rest))
        for bone, share in w.items():
            t += share * far.get(bone, far.get(bone.split("_")[0], 0.3 if bone.split("_")[0] in pose.FINGERS else 0.0))
        t += w["neck_01"] * (2.0 + 3.0 * np.clip((rest[:, 1] - low) / (high - low), 0, 1))
        near, k = cKDTree(body.posed[:13380]).query(points, k=6)
        near = 1 / (near + 0.01)
        t = (t[:13380][k] * near).sum(1) / near.sum(1)
        return {name: np.clip(1 - np.abs(t - i), 0, 1) for i, name in enumerate(STATIONS)}

    def fitted(self, points, faces):
        under = outfit.Surface(self.points, self.tris)
        for _ in range(4):
            points = under.clear(points, 0.0045)
            g = neighbors(points, M.Mesh(faces).triangles())
            points = points + 0.25 * (g @ points - points)
        return under.clear(points, 0.0035), faces

    def paint(self, fig):
        p, n, seed = self.points, self.normals, self.who["seed"]
        f = np.float32(p + seed * 2.1)
        tint = MUD * (1 + 0.22 * fbm(f, 6, 3, seed + 300))[:, None]
        tint = tint * (1 - 0.55 * step(0.1, 0.9, self.hollow))[:, None]
        tint = tint * (1 + 0.35 * step(-0.2, -1.2, self.hollow))[:, None]
        cloth = np.zeros(len(p))
        for g, (points, *_) in self.worn.items():  # the clothes were darker than the people
            cloth = np.maximum(cloth, step(0.028, 0.014, cKDTree(points).query(p)[0]))
        cloth *= 1 - np.maximum(self.face, self.hands)
        tint = tint * (1 - 0.34 * cloth[:, None]) * np.where(cloth[:, None] > 0.5, [0.94, 1.0, 1.02], [1.06, 1.0, 0.95])
        slime = step(0.05, 0.45, fbm(f, (7, 2.2, 7), 3, seed + 330) + 0.25 * n[:, 1])
        tint = tint * (1 - 0.6 * slime[:, None]) + 0.6 * slime[:, None] * np.array([0.19, 0.22, 0.10])
        low = step(0.55, 0.05, p[:, 1] + 0.12 * noise(f, 7, seed + 360))
        tint = tint * (1 - 0.35 * low)[:, None]
        wet = np.clip(0.80 - 0.28 * p[:, 1] + 0.35 * fbm(f, 6, 2, seed + 390) + 0.2 * slime, 0, 1)
        tint = np.clip(tint, 0.01, 1)
        fig.add("silt", p, self.tris, SILT, tint, self.shares(p), normals=n, wet=wet)

    # ---- what the newer ones still have on

    def bowling(self, fig, plain=False):
        """Two colors, with the lake in it, and his name over the pocket."""
        points, faces = self.shirt
        body, seed = self.body, self.who["seed"]
        chest = body.sk.at["spine_03"]
        red, cream, lake = np.array([0.098, 0.016, 0.015]), np.array([0.200, 0.172, 0.118]), np.array([0.040, 0.034, 0.022])

        def soiled(p, dye):
            f = np.float32(p)
            low = step(chest[1] + 0.16, chest[1] - 0.30, p[:, 1] + 0.20 * noise(f, 6, seed))
            blots = step(-0.10, 0.12, fbm(f, (9, 4, 9), 4, seed + 1))
            runs = step(0.05, 0.4, noise(f, (38, 3, 38), seed + 2))
            mud = np.clip(0.10 + 0.55 * low + 0.50 * blots + 0.25 * runs, 0, 0.94)[:, None]
            return dye * (1 - mud) + mud * lake * (1 + 0.3 * noise(f, 60, seed + 3))[:, None], 0.45 + 0.4 * mud[:, 0]
        outfit.bowling(body, fig, points, faces, *self.worn["shirt"][2:], "Frank", red, cream, soiled, buttons=(0, 1, 3, 4), plain=plain)

    def ring(self, fig):
        sk = self.body.sk
        a, b = sk.at["ring_01_l"], sk.at["ring_02_l"]
        axis = unit(b - a)
        at = a + 0.62 * (b - a)
        side = unit(np.cross(axis, [0, 1, 0]))
        up = np.cross(side, axis)
        t = np.linspace(0, 2 * np.pi, 48, endpoint=False)
        way = np.cos(t)[:, None] * side - np.sin(t)[:, None] * up  # this way round its outside is out
        for _ in range(6):  # around the finger as it has become
            hits = [self.tree.ray_cast(Vector(at), Vector(d), 0.03)[0] for d in way]
            reach = np.array([np.linalg.norm(np.array(h) - at) if h else 0.012 for h in hits])
            at = at + 1.2 * (way * reach[:, None]).mean(0)
        r = np.clip(np.percentile(reach, 90), 0.0070, 0.0150) + 0.0012
        s = np.linspace(0, 2 * np.pi, 12, endpoint=False)
        points = at + way[:, None] * (r + 0.0014 * np.cos(s))[None, :, None] + axis * (0.0032 * np.sin(s))[None, :, None]
        fig.add("ring", points.reshape(-1, 3), F.grid(48, 12, True) + [[47 * 12 + j, 47 * 12 + (j + 1) % 12, (j + 1) % 12, j] for j in range(12)], F.LEAD, (1.0, 0.72, 0.24), wet=0.3)
        fig.spots["ring"], fig.spots["ringaxis"] = at + unit(np.array([0, 0.3, 1.0])) * r, axis

    # ---- what grew on them

    def near(self, p):
        at, n, k, d = self.tree.find_nearest(Vector(p))
        at, n = np.array(at), np.array(n)
        return at, n, (p - at) @ n

    def weeds(self, fig, share=1.0):
        rng, sk = np.random.default_rng(400 + self.who["seed"]), self.body.sk
        size = self.body.tall / 1.75
        crown = sk.at["head"] + sk.by["head"] @ np.array([0, 0.19, 0.0]) * size
        points, faces, tint, count = [], [], [], 0
        ring = (sk.at["ring_01_l"] + sk.at["ring_02_l"]) / 2 if self.who.get("keeps") == "ring" else None  # it is meant to be seen
        total = self.who["weeds"]
        for k in range(total):
            kind = "hair" if k < 0.62 * total else "shoulder" if k < 0.86 * total else "anywhere"
            if kind == "hair":  # it starts on the crown and comes down on every side, thinner over the face
                a = rng.uniform(-np.pi, np.pi)
                veil = rng.random() < 0.10
                if abs(a) < 0.9 and not veil:
                    a = np.sign(a) * rng.uniform(0.9, np.pi)
                out = sk.by["head"] @ np.array([np.sin(a), 0, np.cos(a)])
                p = crown + out * rng.uniform(0.01, 0.075) * size
                long, width = rng.uniform(0.22, 0.95) * size, rng.uniform(0.003, 0.012)
                part = sk.by["head"][:, 0] * np.sign(a) * (0 if veil or abs(a) > 1.9 else 0.55)  # it hangs to either side of the face
            elif kind == "shoulder":
                s = rng.choice(["l", "r"])
                p = sk.at[f"clavicle_{s}"] + (sk.at[f"lowerarm_{s}"] - sk.at[f"clavicle_{s}"]) * rng.uniform(0.2, 1.0) + [0, 0.12 * size, rng.uniform(-0.05, 0.05)]
                out = np.array([0, 0, rng.uniform(-1, 1)])
                long, width = rng.uniform(0.18, 0.70) * size, rng.uniform(0.006, 0.022)
            else:
                v = rng.integers(len(self.points))
                p, out = self.points[v], self.normals[v]
                long, width = rng.uniform(0.10, 0.45) * size, rng.uniform(0.006, 0.020)
            at, n, _ = self.near(p)
            p = at + n * 0.004
            step_, way, over = 0.022, [p], [n]
            drift = rng.uniform(0, 100)
            for s in range(int(long / step_)):
                wander = noise(np.float32([[drift, s * step_, 0], [0, s * step_, drift]]), 5.0, 9) * 0.35
                go = np.array([wander[0], -1.0, wander[1]]) + (0.9 * out * np.exp(-s / 3) + part * np.exp(-s / 6) if kind == "hair" else 0)
                at, n, d = self.near(p)
                if d < 0.012 and go @ n < 0.25:
                    go = go - n * (go @ n) * 0.95
                p = p + unit(go) * step_
                at, n, d = self.near(p)
                gap = 0.0030 + 0.0025 * (k % 4)
                if d < gap:
                    p = at + n * gap
                elif d < 0.03 and n[1] > -0.3:
                    p = p - n * (d - gap) * 0.6
                if p[1] < 0.01 or (ring is not None and np.linalg.norm(p - ring) < 0.075):
                    break
                way.append(p)
                over.append(n if d < 0.03 else over[-1])
            if len(way) < 4 or rng.random() > share:
                continue
            way, over = np.array(way), np.array(over)
            way[1:-1] = (way[:-2] + 2 * way[1:-1] + way[2:]) / 4
            if share < 1:
                way, over, width = way[::3], over[::3], width * 1.5
            t = np.linspace(0, 1, len(way))
            along = unit(np.gradient(way, axis=0))
            side = unit(np.cross(over, along))
            spin = noise(np.float32(np.stack([t * 3, np.full(len(t), drift), t * 0], 1)), 1.0, 5) * 1.1
            side = side * np.cos(spin)[:, None] + np.cross(along, side) * np.sin(spin)[:, None]
            w = width * (0.30 + 1.7 * t ** 0.6 * (1 - t) ** 0.7 + 0.15 * noise(np.float32(np.stack([t * 9, np.full(len(t), drift), t * 0], 1)), 1.0, 6)) / 2
            rows = np.stack([way - side * w[:, None], way + side * w[:, None]], 1)
            points.append(rows.reshape(-1, 3))
            faces += [[count + v for v in f] for f in F.grid(len(way), 2)]
            shade = rng.choice([0.10, 0.18, 0.30, 0.48]) * rng.uniform(0.8, 1.2) * np.array([rng.uniform(0.9, 1.25), 1.0, rng.uniform(0.6, 1.0)])
            tint.append(np.repeat(shade[None], 2 * len(way), 0))
            count += 2 * len(way)
        points = np.concatenate(points)
        fig.add("weed", points, faces, WEED, np.clip(np.concatenate(tint), 0, 1), self.shares(points), wet=0.7)

    def shells(self, fig):
        """Mussels, in families, low down and in the folds. Some of them down the front, like buttons."""
        rng, size = self.rng, self.body.tall / 1.75
        points, faces, tint, count = [], [], [], 0
        u, v = np.meshgrid(np.linspace(0, 1, 11), np.linspace(0, 1, 7), indexing="ij")
        a = (v - 0.5) * np.pi
        w = np.maximum(0, np.sin(np.pi * u ** 0.62)) ** 0.8 * 0.24 + 0.002
        ridge = 1 + 0.03 * np.sin(u * 60)
        one = np.stack([np.sin(a) * w * ridge, np.cos(a) * w * 0.75 * ridge, u], -1).reshape(-1, 3)
        quads = [f[::-1] for f in F.grid(11, 7)]

        def stick(p, n, length, spin, lift=0.0, tone=None):
            nonlocal count
            x = unit(np.cross(n, [0, 1, 0.01]))
            y = np.cross(x, n)
            z = unit(x * np.sin(spin) - y * np.cos(spin) + n * lift)
            up = unit(n - z * (n @ z))
            turn = np.stack([np.cross(up, z), up, z], 1)
            points.append((one * [1, 1, 1] - [0, 0, 0.5]) * length @ turn.T + p - n * 0.003)
            faces.extend([[count + i for i in f] for f in quads])
            tone = rng.uniform(0.45, 1.0) if tone is None else tone
            tint.append(np.full((len(one), 3), tone))
            count += len(one)
        if self.who.get("buttons"):
            surface = outfit.Surface(self.points, self.tris)
            top = self.body.sk.at["neck_01"][1] - 0.10 * size
            for k in range(7):
                at, n = surface.front(0.008 * np.sin(k * 5.0), top - 0.085 * size * k)
                stick(at, n, rng.uniform(0.040, 0.050), rng.uniform(-0.4, 0.4), tone=0.9)
        left = self.who["shells"]
        while left > 0:
            v = rng.integers(len(self.points))
            p, n = self.points[v], self.normals[v]
            if rng.random() > 1.15 - 0.75 * p[1] / self.body.tall or self.face[v] > 0.1 or self.hands[v] > 0.1 or (self.who.get("keeps") == "shirt" and p[1] > 0.55 * self.body.tall):
                continue
            family = min(left, int(rng.choice([1, 1, 2, 4, 7])))
            for _ in range(family):
                near = p + rng.normal(0, 0.020 * family ** 0.5, 3) * (family > 1)
                at, n2, _ = self.near(near)
                stick(at, n2, rng.uniform(0.030, 0.062) * size ** 0.5, rng.uniform(0, 6.28), lift=rng.uniform(0, 0.7) if family > 2 else 0.0)
            left -= family
        points = np.concatenate(points)
        fig.add("shells", points, faces, SHELL, np.concatenate(tint), self.shares(points), wet=0.35)


def build(name):
    os.makedirs(make.CACHE, exist_ok=True)
    it, fig = Lump(name), F.Figure()
    it.bones(fig)
    it.paint(fig)
    if it.who.get("keeps") == "ring":
        it.ring(fig)
    if it.who.get("keeps") == "shirt":
        it.bowling(fig)
    it.weeds(fig)
    it.shells(fig)
    print(name, "points, triangles, bytes:", *fig.save(f"{make.OUT}/told-{name}.fig"), flush=True)
    if name not in ("well", "walt"):  # the same one, for when it stands far off
        fig = F.Figure()
        it.bones(fig)
        it.points, it.tris = lighter(it.points, it.tris, it.who.get("fine", FINE)[1] / len(it.tris))
        k = cKDTree(it.near_points).query(it.points)[1]
        it.normals, it.hollow, it.face, it.hands = (a[k] for a in (it.normals, it.hollow, it.face, it.hands))
        it.paint(fig)
        if it.who.get("keeps") == "shirt":
            points, tris = lighter(it.shirt[0], M.Mesh(it.shirt[1]).triangles(), 0.10)
            it.shirt = points, tris
            it.bowling(fig, plain=True)
        it.weeds(fig, 0.45)
        print(name, "far off:", *fig.save(f"{make.OUT}/told-{name}-far.fig"), flush=True)
    return it, fig


if __name__ == "__main__":
    for who in [w for w in sys.argv[1:] if not w.startswith("--")] or list(WHO):
        bpy.ops.wm.read_factory_settings(use_empty=True)
        build(who)
