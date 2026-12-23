"""A finished person: everything they are made of, hung on a few bones, in one file the game reads."""
import struct
import zlib

import numpy as np
from scipy.spatial import cKDTree

import mesh as M

MUD, WOOL, KNIT, LEATHER, LEAD, PAPER, ENAMEL, SKIN, CLOTH = 1, 5, 6, 11, 12, 18, 19, 20, 22
FACE, STRAND, EYE = 26, 27, 28  # painted skin, hair in strips, and eyes. The rest are the game's own materials


class Figure:
    def __init__(self):
        self.bones = [("body", -1, np.zeros(3), np.eye(3), np.eye(3))]  # name, parent, place, frame, the other grip
        self.index = {"body": 0}
        self.parts = []
        self.spots = {}  # places the game asks for by name

    def bone(self, name, parent, at, frame=np.eye(3), other=np.eye(3)):
        self.index[name] = len(self.bones)
        self.bones.append((name, self.index[parent], np.asarray(at, float), np.asarray(frame, float), np.asarray(other, float)))

    def add(self, name, points, faces, material, tint, weights="body", uv=None, normals=None, blink=None, jaw=None, mood=None, wet=0.0):
        """tint: one linear color or one per point. weights: a bone's name, or bone -> weight per point.
        mood: where a point goes when the face changes, or for hair when it floats. wet: how wet, or for hair a number of its own for every strip."""
        points = np.asarray(points, float)
        n = len(points)
        tris = np.asarray(faces, np.int32) if isinstance(faces, np.ndarray) and faces.shape[1] == 3 else M.Mesh(faces).triangles()
        w = np.zeros((n, len(self.bones)))
        for bone, share in ({weights: 1.0} if isinstance(weights, str) else weights).items():
            w[:, self.index.get(bone, 0)] += share
        part = dict(
            name=name, points=points, tris=tris, material=material, weights=w / np.maximum(w.sum(1, keepdims=True), 1e-9),
            tint=np.broadcast_to(np.asarray(tint, float), (n, 3)).copy(), wet=np.broadcast_to(np.asarray(wet, float), (n,)).copy(),
            uv=np.zeros((n, 2)) if uv is None else np.asarray(uv, float), normals=M.normals(points, tris) if normals is None else np.asarray(normals, float),
            blink=np.zeros((n, 3)) if blink is None else np.asarray(blink, float), jaw=np.zeros((n, 3)) if jaw is None else np.asarray(jaw, float), mood=np.zeros((n, 3)) if mood is None else np.asarray(mood, float))
        used = np.unique(tris)
        if len(used) < n:  # points nothing hangs on
            to = np.zeros(n, np.int32)
            to[used] = np.arange(len(used))
            part = {k: to[v] if k == "tris" else v[used] if isinstance(v, np.ndarray) else v for k, v in part.items()}
        self.parts.append(part)
        return part

    def nearest(self, points, source, source_weights):
        """Weights for things laid on top of something that has them already."""
        k = cKDTree(source).query(points)[1]
        return {b: np.broadcast_to(w, (len(source),))[k] for b, w in source_weights.items()}

    def save(self, path):
        """Bones, spots, then every column of the points and the triangles as differences from the one before, deflated."""
        out = [struct.pack("<4sII", b"FIG3", len(self.bones), len(self.spots))]
        for name, parent, at, frame, other in self.bones:
            out.append(struct.pack("<16si3f9f9f", name.encode(), parent, *at, *frame.T.ravel(), *other.T.ravel()))
        for name, at in self.spots.items():
            out.append(struct.pack("<16s3f", name.encode(), *at))
        total, tris = 0, []
        for p in self.parts:
            tris.append(p["tris"] + total)
            total += len(p["points"])
        tris = np.concatenate(tris)
        # Points in the order the triangles first ask for them.
        used, first = np.unique(tris, return_index=True)
        order = used[np.argsort(first)]
        to = np.zeros(total, np.int64)
        to[order] = np.arange(len(order))
        tris = to[tris]
        bones = max(4, *(p["weights"].shape[1] for p in self.parts))  # the eyes hang on bones that came last
        column = lambda k: np.concatenate([p[k] for p in self.parts])[order]
        weights = np.concatenate([np.pad(p["weights"], ((0, 0), (0, bones - p["weights"].shape[1]))) for p in self.parts])[order]
        top = np.argsort(-weights, 1)[:, :4]
        share = np.take_along_axis(weights, top, 1)
        share = np.round(255 * share / np.maximum(share.sum(1, keepdims=True), 1e-9)).astype(int)
        share[:, 0] += 255 - share.sum(1)
        top[share == 0] = 0
        points = column("points")
        low = points.min(0)
        size = float((points.max(0) - low).max()) / 65535
        out.append(struct.pack("<II3ff", len(order), tris.size, *low, size))

        def small(a):  # one byte each
            a = np.asarray(a).astype(np.int64)
            out.append((np.diff(a, prepend=0) & 255).astype(np.uint8).tobytes())

        def wide(a, size=2):  # low bytes, then high ones; a difference and its sign folded together
            d = np.diff(np.asarray(a).astype(np.int64), prepend=0)
            if size == 2:
                d = ((d + 32768) & 65535) - 32768
            d = np.where(d < 0, -2 * d - 1, 2 * d)
            for k in range(size):
                out.append(((d >> (8 * k)) & 255).astype(np.uint8).tobytes())
        for k in range(3):
            wide(np.round((points[:, k] - low[k]) / size))
        n = unit(column("normals"))
        n[np.abs(n).sum(1) < 0.5] = (0, 1, 0)  # a point between two faces that lie flat on each other
        n = n / np.abs(n).sum(1, keepdims=True)  # the ball folded flat into a square
        flat = np.where(n[:, 2:] < 0, (1 - np.abs(n[:, 1::-1])) * np.where(n[:, :2] < 0, -1, 1), n[:, :2])
        for k in range(2):
            small(np.round(np.clip(flat[:, k], -1, 1) * 127))
        small(np.concatenate([np.full(len(p["points"]), p["material"]) for p in self.parts])[order])
        uv = np.round(np.clip(column("uv"), 0, 1) * 65535)
        wide(uv[:, 0]), wide(uv[:, 1])
        tint = np.round(np.sqrt(np.clip(column("tint"), 0, 1)) * 255)
        for k in range(3):
            small(tint[:, k])
        small(np.round(np.clip(column("wet"), 0, 1) * 255))
        for k in range(4):
            small(top[:, k])
        for k in range(4):
            small(share[:, k])
        for key in ("blink", "jaw", "mood"):
            moved = np.round(np.clip(column(key) / REACH, -1, 1) * 32767)
            for k in range(3):
                wide(moved[:, k])
        wide(tris.ravel(), 3)
        raw = b"".join(out)
        packed = zlib.compress(raw, 9)
        with open(path, "wb") as f:
            f.write(struct.pack("<I", len(raw)) + packed)
        return len(order), len(tris), len(packed)


REACH = 0.06  # the farthest a blink, a jaw or a mood moves anything, meters


# ---------------------------------------------------------------- small shapes

def unit(v):
    v = np.asarray(v, float)
    return v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-12)


def tube(path, radius, sides=8):
    """A rod along a path. radius: one, or one per point."""
    path = np.asarray(path, float)
    r = np.broadcast_to(np.asarray(radius, float), (len(path),))
    along = unit(np.gradient(path, axis=0))
    side = unit(np.cross(along[0], [0.31, 0.9, 0.2]))
    points, faces = [], []
    for k, (p, t) in enumerate(zip(path, along)):
        side = unit(side - t * (side @ t))
        up = np.cross(t, side)
        for j in range(sides):
            a = 2 * np.pi * j / sides
            points.append(p + r[k] * (np.cos(a) * side + np.sin(a) * up))
        if k:
            for j in range(sides):
                i = (j + 1) % sides
                faces.append([sides * (k - 1) + j, sides * (k - 1) + i, sides * k + i, sides * k + j])
    faces.append(list(range(sides))[::-1])
    faces.append([sides * (len(path) - 1) + j for j in range(sides)])
    return np.array(points), faces


def grid(rows, columns, closed=False):
    """Faces over points laid out row by row."""
    out = []
    for r in range(rows - 1):
        for c in range(columns if closed else columns - 1):
            d = (c + 1) % columns
            out.append([r * columns + c, r * columns + d, (r + 1) * columns + d, (r + 1) * columns + c])
    return out


def lathe(profile, sides, axis=(0, 1, 0), at=(0, 0, 0)):
    """profile: (radius, height) from bottom to top, around an axis."""
    y = unit(axis)
    x = unit(np.cross(y, [0.1, 0.2, 1.0]))
    z = np.cross(x, y)
    a = np.arange(sides) * 2 * np.pi / sides
    ring = np.cos(a)[:, None] * x + np.sin(a)[:, None] * z
    points = np.concatenate([np.asarray(at) + r * ring + h * y for r, h in profile])
    return points, [f[::-1] for f in grid(len(profile), sides, True)]


def lerp_curve(x, points):
    xs, ys = zip(*points)
    return np.interp(x, xs, ys)
