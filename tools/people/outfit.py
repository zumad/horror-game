"""What each of them has on. Cloth is cut from the helper suit, dropped on the body, and then sewn onto."""
import os

import bpy
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree

import drape
import figure as F
import mesh as M
from figure import CLOTH, ENAMEL, LEAD, LEATHER, PAPER, SKIN, lerp_curve, unit
from skin import noise, step


def f32(p):
    return np.asarray(p, np.float32)


class Surface:
    """Something other things are laid on."""

    def __init__(self, points, faces):
        self.points, self.faces = points, faces
        self.tree = BVHTree.FromPolygons([tuple(p) for p in points], [tuple(int(v) for v in f) for f in faces])

    def front(self, x, y, side=1):
        """The first thing you touch coming from the front."""
        at, n, _, _ = self.tree.ray_cast(Vector((x, y, side * 1.5)), Vector((0, 0, -side)))
        if at is None:
            at, n, _, _ = self.tree.find_nearest(Vector((x, y, side * 0.1)))
        n = np.array(n)
        return np.array(at), n if n[2] * side > 0 else -n

    def clear(self, points, gap):
        out = np.array(points)
        for k, p in enumerate(out):
            at, n, _, d = self.tree.find_nearest(Vector(p))
            if at is None or d > 0.05:
                continue
            at, n = np.array(at), np.array(n)
            depth = (p - at) @ n
            if depth < gap:
                out[k] = p + n * (gap - depth)
        return out


def ordered(faces):
    """The open edges as closed walks, longest first."""
    links, count = {}, {}
    for f in faces:
        for k in range(len(f)):
            e = tuple(sorted((f[k], f[(k + 1) % len(f)])))
            count[e] = count.get(e, 0) + 1
    for (a, b), n in count.items():
        if n == 1:
            links.setdefault(a, []).append(b), links.setdefault(b, []).append(a)
    out, seen = [], set()
    for start in links:
        if start in seen:
            continue
        walk = [start]
        seen.add(start)
        while True:
            nxt = [v for v in links[walk[-1]] if v not in seen]
            if not nxt:
                break
            walk.append(nxt[0])
            seen.add(nxt[0])
        out.append(walk)
    return sorted(out, key=len, reverse=True)


def around_neck(body, points, count, out=0.0, height=0.0):
    """An even ring of points, 0 at the throat, from a ragged one."""
    axis = body.neck_axis
    middle = points.mean(0)
    x = np.array([1.0, 0, 0])
    z = unit(np.cross(x, axis))
    d = points - middle
    a = np.arctan2(d @ x, d @ z)
    order = np.argsort(a)
    a, d = a[order], d[order]
    t = np.linspace(-np.pi, np.pi, count, endpoint=False) + np.pi
    t = (t + np.pi) % (2 * np.pi) - np.pi
    ring = np.stack([np.interp(t, a, d @ v, period=2 * np.pi) for v in (x, axis, z)], 1)
    for _ in range(6):
        ring = ring * 0.5 + 0.25 * (np.roll(ring, 1, 0) + np.roll(ring, -1, 0))
    radial = np.stack([ring[:, 0], ring[:, 2]], 1)
    radial = radial / np.linalg.norm(radial, axis=1, keepdims=True)
    outward = radial[:, :1] * x + radial[:, 1:] * z
    return middle + ring[:, :1] * x + (ring[:, 1:2] + height) * axis + ring[:, 2:] * z + outward * out, outward


def collar(body, ring, outward, under, *, stand, fall, gap, open=0.02, splay=0.5, point=0.02, thick=0.0016, lean=0.10, columns=72):
    """A fold-down collar. stand, fall: heights at the throat and at the nape, in meters. open: how much of the ring is left free in front."""
    n = len(ring)
    axis = body.neck_axis
    u = np.linspace(open, 1 - open, columns)
    pick = lambda a: np.stack([np.interp(u * n, np.arange(n + 1), np.r_[a[:, k], a[0, k]]) for k in range(3)], 1)
    base, out = pick(ring), unit(pick(outward))
    back = np.sin(np.pi * u) ** 0.8
    st = (stand[0] + (stand[1] - stand[0]) * back)[:, None]
    fl = (fall[0] + (fall[1] - fall[0]) * step(0.0, 0.6, back))[:, None]
    side = np.sign(0.5 - u)[:, None] * np.array([1.0, 0, 0]) * (1 - step(0.0, 0.45, back))[:, None]
    rows = [base, base + axis * st * 0.55 - out * lean * st * 0.5, base + axis * st - out * lean * st, base + axis * (st + 0.0025) + out * 0.0020 - out * lean * st]
    down = unit(-axis * 0.80 + out * 0.42 + side * splay)
    turn_ = base + axis * (st + 0.0010) + out * 0.0050 - out * lean * st
    rows.append(turn_)
    steps = 6
    for k in range(1, steps + 1):
        s = k / steps
        extra = side * point * s * s
        rows.append(turn_ + down * fl * s + extra)
    rows = [rows[0], rows[1], rows[2], rows[3], rows[4]] + [under.clear(r, gap) for r in rows[5:]]
    points = np.stack(rows)
    for _ in range(2):  # iron it
        soft = points.copy()
        soft[5:-1] = (points[4:-2] + 2 * points[5:-1] + points[6:]) / 4
        soft[4:, 1:-1] = (soft[4:, :-2] + 2 * soft[4:, 1:-1] + soft[4:, 2:]) / 4
        points = soft
    points[5:] = under.clear(points[5:].reshape(-1, 3), gap).reshape(points[5:].shape)
    faces = [f[::-1] for f in F.grid(len(rows), columns)]
    fine, m, _ = M.smooth(faces, points.size // 3, 1)
    return drape.solid(m @ points.reshape(-1, 3), fine, -thick)


def button(surface, x, y, radius, lift=0.001, side=1):
    at, n = surface.front(x, y, side)
    points, faces = F.lathe([(radius * 0.96, -0.0010), (radius, 0.0010), (radius * 0.90, 0.0020), (radius * 0.70, 0.0016), (0.0004, 0.0014)], 18, n, at + n * lift)
    return points, faces


def laid(surface, across, down, gap, side=1, smooth=4):
    """A flat piece laid against the front. across, down: x and y of a grid of points, both (rows, columns)."""
    rows, columns = across.shape
    points = np.zeros((rows, columns, 3))
    for r in range(rows):
        for c in range(columns):
            points[r, c] = surface.front(across[r, c], down[r, c], side)[0]
    z = points[..., 2]
    for _ in range(smooth):  # it bridges the hollows
        p = np.pad(z, 1, mode="edge")
        mean = (p[:-2, 1:-1] + p[2:, 1:-1] + p[1:-1, :-2] + p[1:-1, 2:]) / 4
        z = np.maximum(z, mean) if side > 0 else np.minimum(z, mean)
    points[..., 2] = z + gap * side
    faces = F.grid(rows, columns)
    return points.reshape(-1, 3), [f[::-1] for f in faces] if side > 0 else faces


# ---------------------------------------------------------------- the three of them

def arm_share(body, points_rest):
    """How far along its arm, shoulder 0 to elbow 1 to wrist 2, a point of the rest pose is."""
    out = np.zeros(len(points_rest))
    for s in "lr":
        a, b, c = (body.sk.start(f"{n}_{s}") for n in ("upperarm", "lowerarm", "hand"))
        here = points_rest[:, 0] * (1 if s == "l" else -1) > 0
        t1 = (points_rest - a) @ (b - a) / ((b - a) @ (b - a))
        t2 = (points_rest - b) @ (c - b) / ((c - b) @ (c - b))
        out = np.where(here, np.where(t2 > 0, 1 + t2, np.minimum(t1, 1)), out)
    return out


def sleeve_part(body, faces, low, high):
    """Suit faces of the arms between two places along them."""
    out = []
    for f in faces:
        v = body.base.faces[f]
        if body.arm[v].mean() > 0.5:
            at = arm_share(body, body.pos[v]).mean()
            if low <= at <= high:
                out.append(f)
    return out


def suit(body, *, top=9.0, bottom=-9.0, sleeve=0.0, legs=False):
    """Faces of the helper suit between two heights of the rest pose, with sleeves this far down (1 the elbow, 2 the wrist)."""
    out = []
    for f in body.base.group_faces("helper-tights"):
        v = body.base.faces[f]
        y = body.pos[v].mean(0)[1]
        if body.arm[v].mean() > 0.5:
            if not legs and arm_share(body, body.pos[v]).mean() < sleeve:
                out.append(f)
        elif bottom < y < top:
            out.append(f)
    return out


def shoes(body, fig, tint, heel=0.012):
    for s in "lr":
        foot = [f for f in body.base.group_faces("body") if body.dense[f"foot_{s}"][body.base.faces[f]].mean() + body.dense[f"ball_{s}"][body.base.faces[f]].mean() > 0.55]
        piece = drape.Piece(body.base, body.pos, foot, 1)
        piece.points = piece.points + piece.normals * 0.004
        piece.even(45, np.ones(len(piece.points), bool))
        piece.points = piece.points + piece.normals * 0.006
        low = body.pos[:13380, 1].min()
        piece.points[:, 1] = np.maximum(piece.points[:, 1], low - 0.004)
        points = body.carry(piece)(1.0)
        fig.add("shoe", points, piece.faces, LEATHER, tint, wet=0.15)


def dress_dot(body, fig):
    green, white = np.array([0.070, 0.105, 0.088]), np.array([0.56, 0.53, 0.45])
    waist = body.sk.start("spine_01")[1] + 0.035
    top = drape.Piece(body.base, body.pos, suit(body, bottom=waist - 0.03, sleeve=0.50), 1)
    top.points = top.points + top.normals * 0.007
    chest = (top.points[:, 1] < body.sk.start("neck_01")[1] - 0.05) & (np.abs(top.points[:, 0]) < 0.17) & (top.points[:, 2] > 0.02) & ~top.rim()
    top.even(14, chest)
    rim = top.rim()
    pins = np.where(rim & (arm_share(body, top.points) < 0.3), 1.0, 0)
    bodice = body.drape("bodice", top, pins, loose=0.035, stiff=10, bend=0.8)
    skirt = drape.Piece(body.base, body.pos, body.base.group_faces("helper-skirt"), 1)
    head = skirt.points[:, 1].max()
    out = skirt.points - np.array([0, 0, skirt.points[:, 2].mean()])
    skirt.points += unit(out * [1, 0, 1]) * 0.012
    hem = body.sk.start("calf_l")[1] - 0.17
    skirt.keep(skirt.points[:, 1] > hem)
    a = np.arctan2(skirt.points[:, 0], skirt.points[:, 2] - skirt.points[:, 2].mean())
    skirt.points += unit((skirt.points - [0, 0, skirt.points[:, 2].mean()]) * [1, 0, 1]) * (0.008 * np.sin(a * 15) * step(head - 0.05, hem, skirt.points[:, 1]))[:, None]
    below = body.drape("skirt", skirt, np.where(skirt.points[:, 1] > head - 0.012, 1.0, 0), loose=0.02, stiff=10, bend=1.0)

    def tinted(points, color):
        return np.asarray(color) * (1 + 0.10 * noise(f32(points), 9, 601) + 0.05 * noise(f32(points), 40, 602))[:, None]
    fine, m, _ = M.smooth(top.faces, len(bodice), 1)
    points = m @ bodice
    weights = body.shares({b: m @ w for b, w in top.w.items()}, m @ top.points)
    solid, faces = drape.solid(points, fine, 0.0022)
    share = arm_share(body, m @ top.points)
    on_arm = m @ top.arm > 0.4
    fig.add("dress", solid, faces, CLOTH, tinted(solid, green), {b: np.r_[w, w] for b, w in weights.items()})
    # White at the end of each sleeve.
    limit = share[on_arm].max() - 0.13
    band = [f for f in fine if all(on_arm[v] and share[v] > limit for v in f)]
    band, used = M.pick(band, len(points))
    n = M.normals(points, M.Mesh(fine).triangles())
    cuff, cuff_faces = drape.solid(points[used] + n[used] * 0.0030, band, 0.0028)
    fig.add("cuffs", cuff, cuff_faces, CLOTH, white, {b: np.r_[w[used], w[used]] for b, w in weights.items()})
    solid, faces = drape.solid(below, skirt.faces, 0.0022)
    fig.add("skirt", solid, faces, CLOTH, tinted(solid, green))

    whole = Surface(np.concatenate([points, below]), fine + [[v + len(points) for v in f] for f in skirt.faces])
    waist_y = body.posed_height(waist)
    chest_y = body.posed_height(body.sk.start("neck_01")[1] - 0.16)
    # The apron: a bib, a band, and the rest of it.
    rows = np.linspace(0, 1, 26)[:, None]
    cols = np.linspace(-1, 1, 25)[None]
    bib = laid(whole, cols * (0.082 + 0.030 * rows), np.broadcast_to(chest_y + (waist_y - chest_y) * rows, (26, 25)), 0.0045, smooth=14)
    lap = laid(whole, cols * (0.115 + 0.035 * rows), np.broadcast_to(waist_y + (waist_y - 0.42 - waist_y) * rows, (26, 25)), 0.0050, smooth=14)
    for p, f in (bib, lap):
        f, m2, _ = M.smooth(f, len(p), 1)
        p, f = drape.solid(m2 @ p, f, 0.0016)
        fig.add("apron", p, f, CLOTH, white * (1 + 0.04 * noise(f32(p), 30, 610))[:, None])
    t = np.linspace(0, 2 * np.pi, 72, endpoint=False)
    band_points = []
    hips = body.sk.at["spine_01"]
    for y in (0.020, 0.012, -0.012, -0.020):
        for a in t:
            d = np.array([np.sin(a), 0, np.cos(a)])
            at = whole.tree.ray_cast(Vector(np.array([hips[0], waist_y + y, hips[2] + 0.01]) + d * 0.6), Vector(-d))[0]
            band_points.append(np.array(at) + d * (0.0075 if abs(y) < 0.015 else 0.0055))
    band_points = np.array(band_points).reshape(4, 72, 3)
    for _ in range(3):
        band_points = band_points * 0.5 + 0.25 * (np.roll(band_points, 1, 1) + np.roll(band_points, -1, 1))
    fig.add("band", band_points.reshape(-1, 3), [f[::-1] for f in F.grid(4, 72, True)], CLOTH, white)
    ring, outward = around_neck(body, body.neckline(top, bodice), 96)
    p, f = collar(body, ring, outward, whole, stand=(0.004, 0.016), fall=(0.052, 0.040), gap=0.004, open=0.012, splay=0.45, point=0.016)
    fig.add("collar", p, f, CLOTH, white)
    throat = ring[0]
    for k in range(4):
        p, f = button(whole, 0.0, throat[1] - 0.030 - 0.030 * k, 0.0055)
        fig.add("button", p, f, ENAMEL, (0.72, 0.70, 0.62))
    # Her name, pinned on.
    at, n = whole.front(0.078, chest_y + 0.012)
    x = unit(np.cross([0, 1, 0], n))
    y = np.cross(n, x)
    corner = [(-1, -1), (1, -1), (1, 1), (-1, 1)]
    tag = np.array([at + n * h + x * a * 0.024 * s + y * b * 0.0095 * s for h, s in ((0.004, 1), (0.0062, 1), (0.0068, 0.95)) for a, b in corner])
    fig.add("tag", tag, F.grid(3, 4, True) + [[8, 9, 10, 11]], ENAMEL, (0.80, 0.78, 0.70))
    middle = at + n * 0.0070
    letters = [(-0.0100, [(0, 0), (0, 1), (0.6, 0.85), (0.85, 0.5), (0.6, 0.15), (0, 0)]), (-0.0012, [(0.4, 0), (0, 0.3), (0, 0.7), (0.4, 1), (0.8, 0.7), (0.8, 0.3), (0.4, 0)]), (0.0068, [(0, 1), (0.8, 1)]), (0.0068, [(0.4, 1), (0.4, 0)])]
    for left, path in letters:
        p, f = F.tube([middle + x * (left + 0.0062 * a) + y * (0.0085 * b - 0.0042) for a, b in path], 0.00065, 5)
        fig.add("letter", p, f, ENAMEL, (0.30, 0.02, 0.02))

    legs = [f for f in body.base.group_faces("body") if body.pos[body.base.faces[f]].mean(0)[1] < hem + 0.12 and body.arm[body.base.faces[f]].mean() < 0.1]
    piece = drape.Piece(body.base, body.pos, legs, 1)
    fig.add("stockings", body.carry(piece)(1.0), piece.faces, SKIN, (0.42, 0.26, 0.17))
    shoes(body, fig, (1, 1, 1))


def open_front(piece, below):
    """Cuts a garment up the middle in front, from the hem or from its last button."""
    middle = (np.abs(piece.points[:, 0]) < 1e-5) & (piece.points[:, 2] > 0.02) & (piece.points[:, 1] > below)
    piece.split(middle, lambda at: at[0] < 0)


def dress_earl(body, fig):
    canvas = np.array([0.070, 0.082, 0.098])
    hips = body.sk.start("pelvis")[1]
    neck = body.sk.start("neck_01")[1]
    shirt = drape.Piece(body.base, body.pos, suit(body, bottom=hips - 0.02, sleeve=0.2), 3)
    shirt.points = shirt.points + shirt.normals * 0.004
    shirt.even(8)
    under = body.carry(shirt)(1.0)
    n = M.normals(under, M.Mesh(shirt.faces).triangles())
    under = under + n * (0.0022 * noise(f32(shirt.points * [1, 0.5, 1]), 26, 620))[:, None]

    def check(x):
        x = np.abs(x - np.floor(x) - 0.5)
        return step(0.30, 0.22, x)
    a = np.arctan2(shirt.points[:, 0], shirt.points[:, 2] + 0.02) * 0.13
    plaid = 0.5 * check(a / 0.050) + 0.5 * check(shirt.points[:, 1] / 0.050)
    thin = np.maximum(step(0.035, 0.015, np.abs((a / 0.050) % 1 - 0.5)), step(0.035, 0.015, np.abs((shirt.points[:, 1] / 0.050) % 1 - 0.5)))
    red = np.array([0.255, 0.024, 0.020])
    tint = red * (1 - plaid[:, None]) + plaid[:, None] * np.array([0.016, 0.013, 0.013])
    tint = tint * (1 - 0.35 * thin[:, None]) + 0.35 * thin[:, None] * np.array([0.30, 0.22, 0.08])
    shown = [f for f in shirt.faces if (abs(shirt.points[f[0]][0]) < 0.12 and shirt.points[f[0]][2] > 0) or shirt.points[f[0]][1] > neck - 0.05]  # the jacket has the rest
    fig.add("shirt", under, shown, CLOTH, tint)
    whole = Surface(under, shirt.faces)
    ring, outward = around_neck(body, body.neckline(shirt, under), 96)
    p, f = collar(body, ring, outward, whole, stand=(0.012, 0.028), fall=(0.066, 0.042), gap=0.004, open=0.045, splay=0.75, point=0.014)
    fig.add("collar", p, f, CLOTH, red * 0.8)
    for k in range(4):
        p, f = button(whole, 0.0, ring[0][1] - 0.055 - 0.075 * k, 0.0055)
        fig.add("button", p, f, ENAMEL, (0.10, 0.08, 0.06))

    coat = drape.Piece(body.base, body.pos, suit(body, bottom=hips - 0.045, top=neck + 0.004, sleeve=1.97), 1)
    coat.points = coat.points + coat.normals * 0.016
    open_front(coat, -9)
    rim = coat.rim()
    pins = np.where(rim & (coat.points[:, 1] > neck - 0.05) & (np.hypot(coat.points[:, 0], coat.points[:, 2]) < 0.13), 1.0, 0)
    draped = body.drape("jacket", coat, pins, loose=0.045, stiff=9, bend=2.0, thick=0.009, mass=0.35)
    fine, m, _ = M.smooth(coat.faces, len(draped), 1)
    points, rest = m @ draped, m @ coat.points
    weights = body.shares({b: m @ w for b, w in coat.w.items()}, rest)
    solid, faces = drape.solid(points, fine, 0.0032)
    worn = 1 + 0.16 * noise(f32(solid), 14, 630) + 0.10 * noise(f32(solid), 60, 631)
    fig.add("jacket", solid, faces, CLOTH, canvas * worn[:, None], {b: np.r_[w, w] for b, w in weights.items()})
    whole = Surface(points, fine)
    ring, outward = around_neck(body, body.neckline(coat, draped, reach=0.16), 96)
    p, f = collar(body, ring, outward, whole, stand=(0.004, 0.030), fall=(0.085, 0.058), gap=0.005, open=0.075, splay=0.9, point=0.010, thick=0.0030)
    fig.add("jacket collar", p, f, CLOTH, canvas * 0.55)
    # Cuffs, stitched on.
    share, on = arm_share(body, rest), m @ coat.arm > 0.4
    n = M.normals(points, M.Mesh(fine).triangles())
    band = [f for f in fine if all(on[v] and share[v] > 1.80 for v in f)]
    band, used = M.pick(band, len(points))
    cuff, cuff_faces = drape.solid(points[used] + n[used] * 0.0026, band, 0.004)
    fig.add("jacket cuffs", cuff, cuff_faces, CLOTH, canvas * 0.80, {b: np.r_[w[used], w[used]] for b, w in weights.items()})
    trousers(body, fig, (0.030, 0.042, 0.070))
    shoes(body, fig, (0.62, 0.52, 0.44))


def trousers(body, fig, tint):
    legs = drape.Piece(body.base, body.pos, [f for f in suit(body, top=body.sk.start("spine_01")[1] + 0.02) if body.arm[body.base.faces[f]].mean() < 0.3], 1)
    low = body.sk.start("foot_l")[1]
    legs.keep(legs.points[:, 1] > low - 0.02)
    legs.points = legs.points + legs.normals * (0.004 + 0.006 * step(body.sk.start("pelvis")[1], body.sk.start("pelvis")[1] - 0.12, legs.points[:, 1]) + 0.012 * step(body.sk.start("calf_l")[1] + 0.1, low, legs.points[:, 1]))[:, None]
    pins = np.where(legs.rim() & (legs.points[:, 1] > low + 0.4), 1.0, 0)
    points = body.drape("trousers", legs, pins, loose=0.03, stiff=12, bend=2.0)
    legs.points = points
    legs.even(3)
    points = legs.points
    solid, faces = drape.solid(points, legs.faces, 0.0025)
    fig.add("trousers", solid, faces, CLOTH, np.asarray(tint) * (1 + 0.15 * noise(f32(solid), 16, 640))[:, None])


def dress_harry(body, fig):
    wool, shirting, silk = np.array([0.185, 0.080, 0.050]), np.array([0.62, 0.61, 0.56]), np.array([0.036, 0.045, 0.085])
    hips, neck = body.sk.start("pelvis")[1], body.sk.start("neck_01")[1]
    shirt = drape.Piece(body.base, body.pos, suit(body, bottom=hips, sleeve=2.05), 2)
    shirt.points = shirt.points + shirt.normals * 0.004
    shirt.even(8)
    under = body.carry(shirt)(1.0)
    n = M.normals(under, M.Mesh(shirt.faces).triangles())
    under = under + n * (0.0025 * noise(f32(shirt.points * [1, 0.5, 1]), 26, 650))[:, None]
    shown = [f for f in shirt.faces if (abs(shirt.points[f[0]][0]) < 0.14 and shirt.points[f[0]][2] > 0) or shirt.points[f[0]][1] > neck - 0.06 or arm_share(body, shirt.points[f[:1]])[0] > 1.7]
    fig.add("shirt", under, shown, CLOTH, shirting)
    whole = Surface(under, shirt.faces)
    ring, outward = around_neck(body, body.neckline(shirt, under), 96, out=0.004)
    p, f = collar(body, ring, outward, whole, stand=(0.022, 0.030), fall=(0.060, 0.040), gap=0.009, open=0.010, splay=0.42, point=0.012)
    fig.add("collar", p, f, CLOTH, shirting * 1.08)
    # The tie, knotted small and a long time ago.
    axis = body.neck_axis
    knot = ring[0] + axis * 0.010 + np.array([0, 0, 0.007])
    points, faces = F.lathe([(0.0062, -0.017), (0.0085, -0.012), (0.0125, 0.004), (0.0135, 0.010), (0.0105, 0.015), (0.0060, 0.016)], 20, unit(axis - np.array([0, 0, 0.25])), knot)
    points = knot + (points - knot) * [1.0, 1.0, 0.72]
    fig.add("knot", points, faces, CLOTH, silk)
    rows, cols = np.linspace(0, 1, 30)[:, None], np.linspace(-1, 1, 9)[None]
    drop = knot[1] - 0.012 - 0.27 * rows
    p, f = laid(whole, cols * (0.011 + 0.026 * rows), np.broadcast_to(drop, (30, 9)), 0.0045, smooth=10)
    p[:, 2] += np.tile(0.0035 * (1 - cols[0] ** 2), 30)
    f, m, _ = M.smooth(f, len(p), 1)
    p, f = drape.solid(m @ p, f, 0.0015)
    stripe = step(0.35, 0.55, np.abs(((p[:, 0] * 0.8 + p[:, 1]) / 0.026) % 1 - 0.5) * 2)
    fig.add("tie", p, f, CLOTH, silk * (1 - stripe[:, None]) + stripe[:, None] * np.array([0.16, 0.05, 0.045]))

    knit = drape.Piece(body.base, body.pos, suit(body, bottom=hips - 0.04, top=neck - 0.012, sleeve=1.90), 1)
    knit.points = knit.points + knit.normals * 0.013
    closed = body.sk.start("spine_03")[1] + 0.02
    open_front(knit, closed)
    # The two halves of the V, pulled apart on the way up.
    y = np.clip((knit.points[:, 1] - closed) / (neck - closed), 0, 1)
    away = np.exp(-np.abs(knit.points[:, 0]) / 0.07) * (knit.points[:, 2] > 0.0) * 0.062 * y ** 0.9
    side = np.sign(knit.points[:, 0])
    rim = knit.rim()
    halves = np.zeros(len(knit.points))
    for f in knit.faces:  # points on the cut belong to the side their faces are on
        s = np.sign(np.mean(knit.points[f, 0]))
        halves[f] += s
    side = np.where(np.abs(knit.points[:, 0]) < 1e-4, np.sign(halves), side)
    knit.points[:, 0] += side * away
    pins = np.where(rim & (knit.points[:, 1] > neck - 0.05) & (np.hypot(knit.points[:, 0], knit.points[:, 2]) < 0.14), 1.0, 0)
    draped = body.drape("cardigan", knit, pins, loose=0.05, stiff=6, bend=2.5, thick=0.007, mass=0.4)
    fine, m, _ = M.smooth(knit.faces, len(draped), 1)
    points = m @ draped
    solid, faces = drape.solid(points, fine, 0.0045)
    fig.add("cardigan", solid, faces, CLOTH, wool * (1 + 0.14 * noise(f32(solid), 12, 660))[:, None])
    # A ribbed edge up both sides and round the back of the neck.
    whole = Surface(points, fine)
    line = [w for w in ordered(knit.faces) if knit.points[w][:, 1].max() > neck - 0.06 and knit.points[w][:, 1].min() > hips]
    if line:
        path = draped[line[0]]
        for _ in range(3):
            path = path * 0.5 + 0.25 * (np.roll(path, 1, 0) + np.roll(path, -1, 0))
        path = np.concatenate([path, path[:1]])
        n = M.normals(draped, M.Mesh(knit.faces).triangles())[np.r_[line[0], line[0][:1]]]
        p, f = F.tube(path + n * 0.001, 0.0062, 8)
        fig.add("edge", p, f, CLOTH, wool * 0.72)
    top = body.posed_height(closed)
    for k in range(3):
        p, f = button(whole, 0.0, top - 0.022 - 0.060 * k, 0.0085)
        fig.add("button", p, f, LEATHER, (0.55, 0.42, 0.32))
    trousers(body, fig, (0.075, 0.068, 0.060))
    shoes(body, fig, (0.30, 0.26, 0.24))


def dress_howard(body, fig):
    """A thick sweater he has been in the river in, and no coat. A key on a string."""
    wool = np.array([0.150, 0.158, 0.140])
    hips, neck = body.sk.start("pelvis")[1], body.sk.start("neck_01")[1]
    knit = drape.Piece(body.base, body.pos, suit(body, bottom=hips - 0.06, top=neck - 0.004, sleeve=1.96), 1)
    knit.points = knit.points + knit.normals * 0.013
    pins = np.where(knit.rim() & (knit.points[:, 1] > neck - 0.06) & (np.hypot(knit.points[:, 0], knit.points[:, 2]) < 0.14), 1.0, 0)
    draped = body.drape("sweater", knit, pins, loose=0.035, stiff=6, bend=2.2, thick=0.008, mass=0.75)
    fine, m, _ = M.smooth(knit.faces, len(draped), 2)
    points, rest = m @ draped, m @ knit.points
    weights = body.shares({b: m @ w for b, w in knit.w.items()}, rest)
    share, on = arm_share(body, rest), m @ knit.arm > 0.45
    n = M.normals(points, M.Mesh(fine).triangles())
    # Knitted in ribs, a finger wide, down the body and down each arm.
    turns = np.where(on, 0, np.arctan2(rest[:, 0], rest[:, 2] + 0.02) * 0.145)
    for s, x in (("l", 1), ("r", -1)):
        a, b = body.sk.start(f"upperarm_{s}"), body.sk.start(f"hand_{s}")
        along = unit(b - a)
        side = unit(np.cross(along, [0, 0, 1]))
        d = rest - a
        here = on & (rest[:, 0] * x > 0)
        turns = np.where(here, np.arctan2(d @ side, d @ np.cross(side, along)) * 0.055, turns)
    rib = np.cos(2 * np.pi * turns / 0.0125)
    band = np.maximum(step(1.80, 1.82, share) * on, step(hips - 0.012, hips - 0.018, rest[:, 1]) * ~on)
    points = points + n * (0.0016 * rib * (1 - band) + 0.0012 * np.cos(2 * np.pi * turns / 0.008) * band - 0.0035 * band)[:, None]
    solid, faces = drape.solid(points, fine, 0.0045)
    shade = 1 + 0.16 * np.r_[rib, rib] + 0.12 * noise(f32(solid), 12, 670) + 0.08 * noise(f32(solid), 70, 671)
    wet = np.clip(0.55 + 0.35 * noise(f32(solid), 7, 672) + 0.25 * step(hips + 0.25, hips, np.r_[rest, rest][:, 1]), 0, 1)
    fig.add("sweater", solid, faces, CLOTH, wool * shade[:, None], {b: np.r_[w, w] for b, w in weights.items()}, wet=wet)
    whole = Surface(points, fine)
    ring, outward = around_neck(body, body.neckline(knit, draped, reach=0.15), 96)
    for k, (r, up) in enumerate(((0.0085, -0.002), (0.0072, 0.007))):  # the ribbed neck, two rolls of it
        path = ring + body.neck_axis * up - outward * 0.003 * k
        p, f = F.tube(np.r_[path, path[:1]], r, 10)
        fig.add("neck", p, f, CLOTH, wool * (0.86 + 0.10 * np.cos(np.arange(len(p)) // 10 * np.pi)[:, None]), wet=0.6)

    # The key: around his neck to begin with, and in his fist when he has pulled it off.
    drop = np.array([0.004, body.posed_height(neck - 0.205)])
    side = ring[0][1] - 0.006
    lay = []
    for s in (1, -1):
        t = np.linspace(0, 1, 26)
        top = ring[int(len(ring) * (0.17 if s > 0 else 0.83))]
        x = top[0] * (1 - t) ** 0.9 + drop[0] * t
        y = top[1] * (1 - t) + (drop[1] + 0.012) * t
        lay.append(np.array([whole.front(a, b)[0] + np.array([0, 0, 0.0030]) for a, b in zip(x, y)]))
    back = ring[np.linspace(len(ring) * 0.17, len(ring) * 0.83, 30).astype(int)] + outward[np.linspace(len(ring) * 0.17, len(ring) * 0.83, 30).astype(int)] * 0.010 + body.neck_axis * 0.004
    loop = np.concatenate([lay[0][::-1], back[1:-1], lay[1]])
    for _ in range(4):
        loop[1:-1] = loop[1:-1] * 0.5 + 0.25 * (loop[2:] + loop[:-2])
    at, face = whole.front(*drop)
    x, y = unit(np.cross([0, 1, 0], face)), np.array([0, 1.0, 0])
    y = unit(y - face * (y @ face))
    fig.bone("worn", "body", at)
    p, f = F.tube(loop, 0.0011, 6)
    fig.add("string", p, f, CLOTH, (0.50, 0.44, 0.33), "worn")
    for p, f in steel_key(at + face * 0.0065, -y, x, face):
        fig.add("key", p, f, LEAD, (0.95, 0.96, 1.0), "worn")
    hand = body.sk.at["hand_r"]
    fingers, palm = (body.sk.by["hand_r"] @ v for v in body.sk.palm("r"))
    thumb = unit(np.cross(palm, fingers))
    if thumb @ (body.sk.at["index_01_r"] - body.sk.at["pinky_01_r"]) < 0:
        thumb = -thumb
    fig.bone("given", "hand_r", hand)
    held = hand + fingers * 0.088 + palm * 0.030 + thumb * 0.018
    for p, f in steel_key(held, fingers, thumb, palm):
        fig.add("key", p, f, LEAD, (0.95, 0.96, 1.0), "given")
    for k, (long, sway) in enumerate(((0.15, 0.010), (0.19, -0.014))):
        t = np.linspace(0, 1, 16)[:, None]
        path = held - thumb * (0.055 + long * t) - fingers * (0.010 + 0.02 * k * t) + palm * sway * np.sin(t * 4)
        p, f = F.tube(path, 0.0011, 6)
        fig.add("string", p, f, CLOTH, (0.50, 0.44, 0.33), "given")
    fig.spots["key"] = at
    trousers(body, fig, (0.060, 0.056, 0.048))
    shoes(body, fig, (0.34, 0.26, 0.20))


def steel_key(at, along, across, out):
    """A small steel key. at: where its shaft leaves the bow. along: toward the teeth."""
    a = np.linspace(0, 2 * np.pi, 25)
    bow = at - along * 0.0095 + (np.cos(a)[:, None] * along + np.sin(a)[:, None] * across) * 0.0095
    parts = [F.tube(bow, 0.0019, 7), F.tube([at, at + along * 0.036], 0.0022, 9), F.tube([at + along * 0.002, at + along * 0.0045], 0.0032, 9)]
    for start, far in ((0.026, 0.0085), (0.0325, 0.0070)):
        p = [at + along * (start + u) + across * v + out * w for w in (-0.0009, 0.0009) for u, v in ((0, 0), (0.0038, 0), (0.0038, far), (0, far))]
        parts.append((np.array(p), [[3, 2, 1, 0], [4, 5, 6, 7], [0, 1, 5, 4], [1, 2, 6, 5], [2, 3, 7, 6], [3, 0, 4, 7]]))
    return parts


def stitch(surface, text, x, y, high, wide=9, slant=0.06):
    """Letters sewn on, the way the lady at the sporting goods store does it. x, y: where they start, on the chest."""
    curve = bpy.data.curves.new(text, "FONT")
    curve.body = text
    curve.font = bpy.data.fonts.load(os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../assets/fonts/LaBelleAurore.ttf"))
    curve.resolution_u, curve.offset = 3, 0.016
    o = bpy.data.objects.new(text, curve)
    bpy.context.collection.objects.link(o)
    bpy.context.view_layer.update()
    m = o.evaluated_get(bpy.context.evaluated_depsgraph_get()).to_mesh()
    flat = np.array([v.co[:2] for v in m.vertices])
    faces = [list(p.vertices) for p in m.polygons]
    bpy.data.objects.remove(o)
    flat = (flat - flat.min(0)) * min(high / np.ptp(flat[:, 1]), wide / np.ptp(flat[:, 0]))
    letter = np.arange(len(flat))  # where two of them cross, one lies on top
    while True:
        was = letter.copy()
        for f in faces:
            letter[f] = letter[f].min()
        if (was == letter).all():
            break
    points = []
    for (a, b), k in zip(flat, np.unique(letter, return_inverse=True)[1]):
        at, n = surface.front(x + a, y + b + slant * a)
        points.append(at + n * (0.0016 + 0.0004 * k))
    return np.array(points), faces


def bowling(body, fig, points, faces, piece, raw, name, main, panel, dyed, buttons=range(5), plain=False):
    """A bowling shirt that already hangs: two colors, an open collar, and whose it is. dyed(points, color): color and wetness."""
    solid, walls = drape.solid(points, faces, 0.0032)
    front = M.normals(points, M.Mesh(faces).triangles())[:, 2]
    middle = step(0.082, 0.079, np.abs(solid[:, 0]))[:, None] * (np.r_[front, front] > 0)[:, None]
    color, wet = dyed(solid, main * (1 - middle) + middle * panel)
    fig.add("shirt", solid, walls, CLOTH, color, wet=wet)
    if plain:
        return
    surface = Surface(points, faces)
    ring, outward = around_neck(body, body.neckline(piece, raw, reach=0.15), 96)
    p, f = collar(body, surface.clear(ring, 0.001), outward, surface, stand=(0.004, 0.020), fall=(0.070, 0.046), gap=0.004, open=0.05, splay=0.9, point=0.014, thick=0.0026)
    color, wet = dyed(p, main)
    fig.add("collar", p, f, CLOTH, color, wet=wet)
    for k in buttons:
        p, f = button(surface, 0.0, ring[0][1] - 0.075 - 0.088 * k, 0.0068, lift=0.0012)
        fig.add("button", p, f, ENAMEL, panel * 1.5, wet=0.4)
    p, f = stitch(surface, name, 0.089, body.sk.at["spine_03"][1] + 0.080, 0.042, 0.076)
    fig.add("thread", p, f, CLOTH, panel * 2, wet=0.1)


DRESS = {"dot": dress_dot, "earl": dress_earl, "harry": dress_harry, "howard": dress_howard}
