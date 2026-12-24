"""Hair, brows, lashes and eyes. Hair is strips that lie on the head, each a small lock with its own strands."""
import numpy as np
from PIL import Image
from scipy import ndimage
from scipy.spatial import cKDTree

import figure as F
from figure import lerp_curve, unit
from skin import noise, step


class Scalp:
    """The head as something to grow hair on. Everything here is in MakeHuman's own place, before the pose."""

    def __init__(self, points, faces, eyes):
        self.points = points
        tris = np.array([t for f in faces for t in ((f[0], f[1], f[2]), (f[0], f[2], f[3]))])
        self.tris = tris
        import mesh as M
        self.normals = M.normals(points, tris)
        self.tree = cKDTree(points)
        self.eye_y = (eyes[0][1] + eyes[1][1]) / 2
        self.middle = np.array([0, self.eye_y + 0.028, (eyes[0][2] + eyes[1][2]) / 2 - 0.082])

    def around(self, p):
        """0 straight ahead, pi behind."""
        d = p - self.middle
        return np.abs(np.arctan2(d[..., 0], d[..., 2]))

    def lie(self, p, height=0.0):
        """The point of the surface next to p, that much above it, and the way it faces."""
        d, k = self.tree.query(p, k=4)
        w = 1 / np.maximum(d, 1e-5) ** 2
        w /= w.sum(-1, keepdims=True)
        n = unit((self.normals[k] * w[..., None]).sum(-2))
        q = (self.points[k] * w[..., None]).sum(-2)
        q = p - n * ((p - q) * n).sum(-1, keepdims=True)
        return q + n * np.asarray(height)[..., None], n

    def roots(self, count, mask, rng):
        a, b, c = (self.points[self.tris[:, k]] for k in range(3))
        area = np.linalg.norm(np.cross(b - a, c - a), axis=1) * mask((a + b + c) / 3)
        pick = rng.choice(len(area), count, p=area / area.sum())
        u, v = rng.random((2, count))
        flip = u + v > 1
        u[flip], v[flip] = 1 - u[flip], 1 - v[flip]
        return a[pick] + (b - a)[pick] * u[:, None] + (c - a)[pick] * v[:, None]


def hairline(scalp, line, soft=0.004):
    """line: how high the hair starts above the eyes, by the angle around the head."""
    def mask(p):
        edge = 0.0045 * noise(p.astype(np.float32), 140, 401) + 0.002 * noise(p.astype(np.float32), 420, 402)
        low = lerp_curve(scalp.around(p), line)
        behind = p[..., 2] < scalp.middle[2] + 0.085
        return step(-soft, soft, p[..., 1] - scalp.eye_y - low + edge) * behind
    return mask


def comb(scalp, roots, way, length, lift, rng, steps=8, stray=0.25):
    """Locks that lie on the head. way(p): which way hair is combed at p. lift(s): height above the skin, s = 0..1 from the root."""
    n = len(roots)
    long = length(roots) * rng.uniform(0.8, 1.15, n)
    tilt = rng.normal(0, stray, (n, 3))
    up = rng.uniform(0.35, 1.0, n)
    p, path, normals = roots.copy(), [], []
    for k in range(steps + 1):
        s = k / steps
        at, face = scalp.lie(p, lift(s) * up)
        path.append(at), normals.append(face)
        d = unit(way(p)) + tilt * (0.4 + 0.6 * s)
        d = unit(d - face * (d * face).sum(1, keepdims=True))
        p = p + d * (long / steps)[:, None]
        p, _ = scalp.lie(p)
    return np.stack(path, 1), np.stack(normals, 1)


def rolls(centers, axes, outs, radius, per, rng, width=0.022, steps=11, turns=0.9):
    """Curls as they come off a roller: strips wound about an axis, side by side along it."""
    paths, normals = [], []
    for c, a, o, r in zip(centers, axes, outs, radius):
        a, o = unit(a), unit(o)
        o = unit(o - a * (o @ a))
        side = np.cross(a, o)
        for _ in range(per):
            along = rng.normal(0, width * 0.42)
            size, start = r * rng.uniform(0.55, 1.04) * (1 - 0.25 * min(1, abs(along) / width) ** 2), rng.uniform(0, 2 * np.pi)
            t = start + np.linspace(0, 2 * np.pi * turns * rng.uniform(0.6, 1.1), steps + 1)
            ring = np.cos(t)[:, None] * o + np.sin(t)[:, None] * side
            shrink = np.linspace(1, 0.86, steps + 1)[:, None]
            wander = rng.normal(0, 0.0060) * np.linspace(0, 1, steps + 1)[:, None]
            paths.append(c + a * (along + wander) + ring * size * shrink)
            normals.append(ring)
    return np.array(paths), np.array(normals)


def strips(paths, normals, width, taper=(0.75, 1.0, 0.9, 0.35)):
    """Turns paths (locks, points, 3) into bent strips. Returns points, triangles, texture places, normals and each lock's number."""
    n, k, _ = paths.shape
    along = unit(np.gradient(paths, axis=1))
    side = unit(np.cross(along, normals))
    face = unit(np.cross(side, along))
    s = np.linspace(0, 1, k)
    w = np.broadcast_to(np.asarray(width, float), (n,))[:, None] * np.interp(s, np.linspace(0, 1, len(taper)), taper)
    points = np.stack([paths - side * w[..., None] / 2, paths + side * w[..., None] / 2], 2).reshape(-1, 3)
    bend = np.stack([unit(face - 0.55 * side), unit(face + 0.55 * side)], 2).reshape(-1, 3)  # as if it were round
    uv = np.stack(np.broadcast_arrays(np.array([0.0, 1.0]), s[:, None]), -1)
    uv = np.broadcast_to(uv, (n, k, 2, 2)).reshape(-1, 2)
    quads = []
    for r in range(k - 1):
        quads += [(2 * r, 2 * r + 1, 2 * r + 3), (2 * r, 2 * r + 3, 2 * r + 2)]
    tris = (np.array(quads)[None] + np.arange(n)[:, None, None] * 2 * k).reshape(-1, 3).astype(np.int32)
    return points, tris, uv, bend, np.repeat(np.arange(n), 2 * k)


# ---------------------------------------------------------------- brows and lashes

class Card:
    """A picture of a pair of brows, pulled straight: how much hair there is along one and across it."""

    def __init__(self, which):
        import human
        picture = np.asarray(Image.open(f"{human.PHOTO}/eyebrows_eyebrow{which:03d}.png").convert("RGBA"), np.float32)[..., 3] / 255
        half = picture.shape[0] // 2
        self.rows = []
        for k, row in enumerate((picture[:half], picture[half:, ::-1])):  # both with the inner end on the left
            on = np.nonzero(row.sum(0) > 1.0)[0]
            row = row[:, on[0]:on[-1] + 1]
            weight = ndimage.gaussian_filter1d(row.sum(0), 9) + 1e-3
            down = np.arange(half)[:, None]
            middle = ndimage.gaussian_filter1d((row * down).sum(0), 9) / weight
            self.rows.append((row, middle))

    def at(self, side, t, up):
        """t: 0..1 from the inner end. up: above the middle of the brow, in shares of its length."""
        row, middle = self.rows[0 if side > 0 else 1]
        x = t * (row.shape[1] - 1)
        y = np.interp(x, np.arange(row.shape[1]), middle) - up * row.shape[1]
        return ndimage.map_coordinates(row, [y, x], order=1, cval=0) * (t > -0.02) * (t < 1.02)


class Brow:
    """One arch over each eye. shape: (from the middle of the face, above the eye) in meters, inner end to outer.
    card: which picture of a brow lies on the skin there; full: how much taller than the picture it is."""

    def __init__(self, eyes, shape, thick, uneven=0.0, card=1, full=1.0):
        self.eyes, self.shape, self.thick, self.uneven, self.card, self.full = eyes, np.array(shape), thick, uneven, Card(card), full

    def middle(self, t, side):
        x = np.interp(t, np.linspace(0, 1, len(self.shape)), self.shape[:, 0])
        y = np.interp(t, np.linspace(0, 1, len(self.shape)), self.shape[:, 1])
        k = 0 if side > 0 else 1
        return x * side, y + self.eyes[k][1] + side * self.uneven

    def mask(self, p):
        """The hairs of it, seen from in front."""
        x, out = np.abs(p[..., 0]), 0
        inner, outer = self.shape[0, 0] - 0.0015, self.shape[-1, 0] + 0.0015
        for k, side in enumerate((1, -1)):
            t = (x - inner) / (outer - inner)
            _, y = self.middle(np.clip((x - self.shape[0, 0]) / (self.shape[-1, 0] - self.shape[0, 0]), 0, 1), side)
            here = (p[..., 0] * side > 0) & (p[..., 2] > self.eyes[k][2] - 0.02)
            out = out + self.card.at(side, t, (p[..., 1] - y) / ((outer - inner) * self.full)) * here
        return out

    def hairs(self, scalp, count, length, rng, width=0.00036):
        front = scalp.points[scalp.points[:, 2] > self.eyes[0][2] - 0.01]
        flat = cKDTree(front[:, :2])
        paths, normals = [], []
        for side in (1, -1):
            t = rng.random(count) ** 0.85
            x, y = self.middle(t, side)
            v = np.clip(rng.normal(0, 0.45, count), -1, 1)
            y = y + v * self.thick * np.interp(t, [0, 0.15, 0.55, 1], [0.7, 1.0, 0.85, 0.30])
            z = front[flat.query(np.stack([x, y], 1))[1], 2]
            p = np.stack([x, y, z], 1)
            up = np.interp(t, [0, 0.12, 0.45, 1], [1.5, 0.75, 0.28, -0.30]) - 0.55 * v * np.interp(t, [0, 0.3], [0.2, 1]) + rng.normal(0, 0.12, count)
            way = np.stack([side * np.ones(count), up, np.zeros(count)], 1)
            long = length * rng.uniform(0.7, 1.2, count) * np.interp(t, [0, 0.2, 1], [0.8, 1.0, 0.75])
            path, face = [], []
            q = p
            for k in range(4):
                s = k / 3
                at, n = scalp.lie(q, np.full(count, 0.0003 + 0.0014 * np.sin(s * 2.4)))
                path.append(at), face.append(n)
                d = unit(way - n * (way * n).sum(1, keepdims=True))
                q = q + d * (long / 3)[:, None]
            paths.append(np.stack(path, 1)), normals.append(np.stack(face, 1))
        return strips(np.concatenate(paths), np.concatenate(normals), width * rng.uniform(0.7, 1.3, 2 * count), (1, 0.9, 0.7, 0.15))


def lash_rows(faces):
    """MakeHuman's lashes are a strip four faces deep. Returns its points as rows, one per column along the lid."""
    edges = {}
    for f in faces:
        for k in range(4):
            e = tuple(sorted((f[k], f[(k + 1) % 4])))
            edges[e] = edges.get(e, 0) + 1
    links = {}
    for a, b in edges:
        links.setdefault(a, []).append(b), links.setdefault(b, []).append(a)
    corners = [v for v, l in links.items() if len(l) == 2]
    rim = {}
    for (a, b), n in edges.items():
        if n == 1:
            rim.setdefault(a, []).append(b), rim.setdefault(b, []).append(a)

    def walk(start, first):
        out = [start, first]
        while out[-1] not in corners:
            out.append(next(v for v in rim[out[-1]] if v != out[-2]))
        return out
    a = corners[0]
    one, two = (walk(a, v) for v in rim[a])
    short, long = (one, two) if len(one) < len(two) else (two, one)
    rows, seen = [short], set(short)
    for _ in range(len(long) - 1):
        nxt = step_row(rows[-1], links, seen)
        rows.append(nxt)
        seen |= set(nxt)
    return np.array(rows)


def step_row(row, links, seen):
    out = []
    for k, u in enumerate(row):
        choices = [v for v in links[u] if v not in seen and v not in out]
        if k:
            choices = [v for v in choices if out[-1] in links[v]] or choices
        out.append(choices[0])
    return out


def lashes(rows, root_first, fields, count, reach, width, rng):
    """fields: arrays over the base mesh to carry along (places, blink, jaw). Three points a hair, thinning to nothing."""
    if not root_first:
        rows = rows[:, ::-1]
    n, m = rows.shape
    u = np.sort(rng.random(count)) * (n - 1)
    lean = rng.normal(0, 0.35, count)
    long = reach * rng.uniform(0.75, 1.1, count) * np.interp(u / (n - 1), [0, 0.15, 0.85, 1], [0.55, 1, 1, 0.55])

    def at(field, u, v):
        u, v = np.clip(u, 0, n - 1.001), np.clip(v, 0, m - 1.001)
        a, b = u.astype(int), v.astype(int)
        s, t = (u - a)[:, None], (v - b)[:, None]
        return (field[rows[a, b]] * (1 - s) + field[rows[a + 1, b]] * s) * (1 - t) + (field[rows[a, b + 1]] * (1 - s) + field[rows[a + 1, b + 1]] * s) * t
    out = []
    for field in fields:
        path = np.stack([at(field, u + lean * s * s, long * s * (m - 1)) for s in (0, 0.5, 1.0)], 1)
        out.append(path)
    place = out[0]
    side = unit(at(fields[0], u + 0.3, long * 0) - at(fields[0], u - 0.3, long * 0))
    w = width * np.array([1.0, 0.75, 0.12])
    points = np.stack([place - side[:, None] * w[None, :, None], place + side[:, None] * w[None, :, None]], 2).reshape(-1, 3)
    others = [np.repeat(f[:, :, None], 2, 2).reshape(-1, 3) for f in out[1:]]
    one = np.array([(0, 1, 3), (0, 3, 2), (2, 3, 5), (2, 5, 4)])
    tris = (one[None] + np.arange(count)[:, None, None] * 6).reshape(-1, 3).astype(np.int32)
    return points, tris, others


def eyeball(center, radius, iris, old, rng):
    """White, iris and pupil around +z, with the bulge the light catches on."""
    rings = np.radians([0, 5, 10, 13, 14.5, 16, 18, 20, 22, 24, 26, 27.5, 29, 31, 34, 40, 48, 58, 70, 85, 105, 135, 180])
    sides = 56
    bulge = 0.055 * radius * step(np.radians(33), np.radians(10), rings)
    points, faces = F.lathe([((radius + b) * np.sin(a), (radius + b) * np.cos(a)) for a, b in zip(rings, bulge)], sides, (0, 0, 1), center)
    faces = [f[::-1] for f in faces]
    deg = np.repeat(np.degrees(rings), sides)
    ang = np.tile(np.arange(sides) * 2 * np.pi / sides, len(rings))
    q = np.stack([np.cos(ang), np.sin(ang), np.zeros_like(ang)], 1).astype(np.float32)
    ray = noise(q * 1.0 + np.array([0, 0, 1], np.float32) * (deg * 0.012)[:, None].astype(np.float32), 14, 501) * 0.5 + 0.5
    vein = noise(q + np.array([0, 0, 1], np.float32) * (deg * 0.004)[:, None].astype(np.float32), 9, 502)
    white = np.array([0.60, 0.545, 0.48]) * (1 - 0.14 * old)
    c = np.broadcast_to(white, (len(deg), 3)).copy()
    red = np.clip(0.55 * step(38, 72, deg) + (0.10 + 0.35 * old) * np.clip(vein, 0, 1), 0, 1)[:, None]
    c = c * (1 - red) + red * np.array([0.50, 0.25, 0.20])
    iris = np.asarray(iris)
    colored = iris * (0.62 + 0.75 * ray + 0.8 * np.exp(-((deg - 16.5) / 3.2) ** 2))[:, None]
    warm = np.exp(-((deg - 15) / 3.0) ** 2)[:, None] * 0.35
    colored = colored * (1 - warm) + warm * np.array([0.20, 0.13, 0.05])
    c = np.where((deg < 29.5)[:, None], colored, c)
    ring = (step(23, 28, deg) * step(34, 29.5, deg) * 0.85)[:, None]
    c = c * (1 - ring) + ring * np.array([0.02, 0.02, 0.022])
    c = np.where((deg < 13.7)[:, None], np.array([0.0035] * 3), c)
    return points, faces, c
