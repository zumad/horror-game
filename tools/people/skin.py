"""A face's skin, painted in the space of its own texture: color, roughness and a normal map.

Blender unwraps the head and says which point of the head each texel is; everything else is noise,
distance and a list of where faces crease.
"""
import math

import bpy
import numba
import numpy as np
from scipy import ndimage
from scipy.spatial import cKDTree

import human

SIZE = 2048


# ---------------------------------------------------------------- noise over points in space

@numba.njit(inline="always")
def _hash(x, y, z, seed):
    h = (x * 374761393 + y * 668265263 + z * 2147483647 + seed * 1274126177) & 0xFFFFFFFF
    h = ((h ^ (h >> 13)) * 1274126177) & 0xFFFFFFFF
    return ((h ^ (h >> 16)) & 0xFFFFFF) / 16777215.0


@numba.njit(parallel=True, fastmath=True)
def _noise(p, sx, sy, sz, seed, out):
    for k in numba.prange(p.shape[0]):
        x, y, z = p[k, 0] * sx + 100.0, p[k, 1] * sy + 100.0, p[k, 2] * sz + 100.0
        ix, iy, iz = int(np.floor(x)), int(np.floor(y)), int(np.floor(z))
        fx, fy, fz = x - ix, y - iy, z - iz
        fx, fy, fz = fx * fx * (3 - 2 * fx), fy * fy * (3 - 2 * fy), fz * fz * (3 - 2 * fz)
        total = 0.0
        for d in range(8):
            dx, dy, dz = d & 1, (d >> 1) & 1, d >> 2
            total += (fx if dx else 1 - fx) * (fy if dy else 1 - fy) * (fz if dz else 1 - fz) * _hash(ix + dx, iy + dy, iz + dz, seed)
        out[k] = total * 2 - 1


def noise(p, scale, seed=0):
    """Smooth value noise, -1..1. scale: cells per meter (or three of them)."""
    s = np.broadcast_to(np.asarray(scale, dtype=np.float64), (3,))
    flat = np.ascontiguousarray(p, dtype=np.float32).reshape(-1, 3)
    out = np.empty(len(flat), np.float32)
    _noise(flat, s[0], s[1], s[2], seed, out)
    return out.reshape(p.shape[:-1])


def fbm(p, scale, octaves=4, seed=0):
    out, a, total = 0, 1.0, 0
    for k in range(octaves):
        out = out + a * noise(p, np.asarray(scale) * 2.03 ** k, seed + 17 * k)
        total += a
        a *= 0.5
    return out / total


def step(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def bump(x, width):
    return np.exp(-(x / width) ** 2)


def blob(p, at, r):
    return np.exp(-(((p - np.asarray(at)) / np.asarray(r)) ** 2).sum(-1))


# ---------------------------------------------------------------- which point of the head a texel is

def unwrap(obj, seams):
    """A new set of coordinates with as little stretch as Blender can manage."""
    mesh = obj.data
    layer = mesh.uv_layers.new(name="skin")
    mesh.uv_layers.active = layer
    for e in mesh.edges:
        e.use_seam = tuple(sorted(e.vertices)) in seams
    bpy.context.view_layer.objects.active = obj
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.unwrap(method="ANGLE_BASED", margin=0.004)
    bpy.ops.uv.average_islands_scale()
    bpy.ops.uv.pack_islands(margin=0.004, rotate=True)
    bpy.ops.object.mode_set(mode="OBJECT")


def favor(uv, dear, much=3.4):
    """Gives more of the picture to one part of it. uv: every corner's place; dear: which corners belong to that part.
    Each direction is stretched by itself, so nothing that lay beside something else can come to lie on it."""
    out = np.empty_like(uv)
    t = np.linspace(0, 1, 2049)
    for k in (0, 1):
        low, high = np.quantile(uv[dear, k], (0.02, 0.98))
        middle, half = (low + high) / 2, (high - low) / 2 * 1.15
        dense = 1 + much * np.exp(-((t - middle) / half) ** 4)
        total = np.concatenate([[0], np.cumsum((dense[1:] + dense[:-1]) / 2)])
        out[:, k] = np.interp(uv[:, k], t, total / total[-1])
    return out


def bake(obj, kind, samples=1, margin=24):
    size = SIZE
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.samples = samples
    image = bpy.data.images.new(kind, size, size, float_buffer=True, alpha=True)
    image.colorspace_settings.name = "Non-Color"
    for slot in obj.material_slots:
        tree = slot.material.node_tree
        node = tree.nodes.new("ShaderNodeTexImage")
        node.image = image
        tree.nodes.active = node
    bpy.ops.object.select_all(action="DESELECT")
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    options = {"type": kind, "margin": margin, "margin_type": "EXTEND", "use_clear": True}
    if kind == "NORMAL":
        options["normal_space"] = "OBJECT"
    bpy.ops.object.bake(**options)
    out = np.empty(size * size * 4, dtype=np.float32)
    image.pixels.foreach_get(out)
    return out.reshape(size, size, 4)


# ---------------------------------------------------------------- the skin

class Marks:
    """Where the parts of a face are. All in meters, in the head's own place."""

    def __init__(self, pos, base):
        j = lambda n: human.joint(pos, base, n)
        self.eye = [j("l-eye"), j("r-eye")]
        self.mouth = j("mouth")
        self.jaw = j("jaw")
        lids = human.weights("default")
        lips = sorted({v for n in ("oris01", "oris05", "oris03.L", "oris03.R", "oris07.L", "oris07.R") for v, w in lids[n] if w > 0.5})
        near = np.array([v for v in range(13380) if abs(pos[v][1] - self.eye[0][1]) < 0.06 and pos[v][2] > self.eye[0][2] - 0.02])
        front = pos[near]
        mid = near[np.abs(front[:, 0]) < 0.004]
        low = pos[[v for v in range(13380) if abs(pos[v][0]) < 0.006 and self.mouth[1] < pos[v][1] < self.eye[0][1]]]
        self.nose = low[np.argmax(low[:, 2])]
        self.corner = []  # the outer ends of the eyes
        for k, s in enumerate((1, -1)):
            self.corner.append(self.eye[k] + np.array([s * 0.0175, -0.0015, -0.004]))
        chin = pos[[v for v in range(13380) if abs(pos[v][0]) < 0.006 and self.mouth[1] - 0.07 < pos[v][1] < self.mouth[1] - 0.012 and pos[v][2] > self.mouth[2] - 0.03]]
        self.chin = chin[np.argmin(chin[:, 1] - 0.4 * chin[:, 2])]
        self.brow = float((self.eye[0][1] + self.eye[1][1]) / 2 + 0.021)


def lines(across, along, places, depth, width, wobble):
    """Creases: valleys at each of the places, with a little rise on both sides."""
    out = 0
    for at, d in places:
        x = across - at + wobble
        out = out - depth * d * (1 / (1 + (x / width) ** 2) ** 1.5 - 0.40 * bump(x, width * 3.4))
    return out * along


def paint(p, n, ao, masks, m, who):
    """p, n: the point and the way it faces, for every texel. who: what sort of skin."""
    age, x, y, z = who["age"], p[..., 0], p[..., 1], p[..., 2]
    side = [x > 0, x <= 0]
    eye_y = (m.eye[0][1] + m.eye[1][1]) / 2
    down = m.mouth[1]
    front = step(-0.1, 0.55, n[..., 2])
    lips = masks["lips"]
    face = masks["face"]

    # ---- relief, in meters
    warp = 0.0013 * noise(p, 42, 3) + 0.00022 * noise(p, 210, 4)
    h = np.zeros(x.shape, np.float32)
    rough_skin = np.clip(0.55 + 0.6 * blob(p, m.nose, (0.026, 0.026, 0.05)) + 0.35 * fbm(p, 60, 2, 9), 0.2, 1.2)
    cells = cKDTree(who["pores"])
    d1, _ = cells.query(p.reshape(-1, 3), k=1, workers=2)
    pores = bump(d1.reshape(x.shape), 0.00030)
    h -= 0.000060 * pores * rough_skin * (1 - 0.9 * lips)
    h += 0.000022 * noise(p, 1500, 5) + 0.000030 * noise(p, 800, 6)
    h += 0.00010 * age * fbm(p, (160, 420, 160), 3, 21) * (0.4 + 0.6 * front)  # skin that has been out in all weathers

    # The forehead.
    rise = y - m.brow
    over = step(0.004, 0.016, rise) * step(0.060, 0.040, rise) * step(0.056, 0.030, np.abs(x)) * front
    bow = 0.0045 * (np.abs(x) / 0.03) ** 2 * step(0.0, 0.03, np.abs(x))
    h += lines(rise + bow, over * (0.75 + 0.5 * noise(p, 45, 31)), [(0.0125, 0.8), (0.0205, 1.0), (0.0290, 0.9), (0.0375, 0.6)], 0.00060 * who["forehead"], 0.0011, warp * 1.6)
    between = bump(x, 0.012) * step(-0.012, 0.0, rise) * step(0.020, 0.008, rise) * front
    h += lines(np.abs(x), between, [(0.0052 + 0.0012 * who["frown"], 1.0)], 0.00055 * who["frown"], 0.0010, warp)

    for k, s in enumerate((1, -1)):
        here = side[k]
        # Crow's feet.
        dx, dy = (x - m.corner[k][0]) * s, y - m.corner[k][1]
        r, a = np.hypot(dx, dy), np.arctan2(dy, dx)
        reach = step(0.0025, 0.008, r) * step(0.030, 0.013, r) * (dx > -0.002) * here
        fan = lines(a * r, reach, [], 0, 1, 0)
        for at, d in ((0.62, 0.7), (0.34, 1.0), (0.08, 0.9), (-0.20, 1.0), (-0.50, 0.9), (-0.82, 0.6)):
            fan = fan - 0.00034 * d * bump((a - at + 9.0 * r * (at - 0.1) * 0.5) * np.maximum(r, 0.004) + warp * 0.5, 0.00090) * reach
        h += fan * who["crow"]
        # Under the eye, lines that follow the lid.
        ex, ey = x - m.eye[k][0], y - m.eye[k][1]
        ring = np.hypot(ex, ey * 1.35)
        under = step(-0.004, -0.009, ey) * step(0.021, 0.013, np.abs(ex)) * here * front
        h += lines(ring, under, [(0.0165, 0.8), (0.0195, 0.9), (0.0228, 0.8), (0.0262, 0.55)], 0.00026 * who["under"], 0.0007, warp * 0.8)
        # The lid's own fold.
        fold = step(0.004, 0.008, ey) * here * front * step(0.020, 0.014, np.abs(ex))
        h += lines(ey + 14.0 * ex * ex, fold, [(0.0125, 1.0)], 0.00035, 0.0008, warp * 0.4)
        # From the nose to the mouth, and from the mouth down.
        nx, ny = (x * s) - 0.0165, y - m.nose[1]
        path = nx - 0.0135 * np.clip(-ny / 0.035, 0, 1.3) ** 0.8
        fade = step(0.012, 0.0, ny) * step(-0.044, -0.030, ny) * here * front
        h += lines(path, fade, [(0.0, 1.0)], 0.00055 * who["laugh"], 0.0014, warp * 1.2)
        my = y - down
        drop = step(-0.004, -0.010, my) * step(-0.032, -0.020, my) * here * front
        h += lines((x * s) - 0.0262 - 0.10 * np.clip(-my, 0, 0.03), drop, [(0.0, 1.0)], 0.00040 * who["laugh"] * age, 0.0011, warp)
        # Cheeks that have been smiling for years.
        cx = (x * s) - 0.047
        cheek = blob(p, (s * 0.050, down + 0.018, m.eye[0][2] - 0.012), (0.017, 0.026, 0.05)) * here
        for j in range(4):
            h -= 0.00030 * age * who["laugh"] * cheek * np.exp(-np.abs(cx - 0.0065 * j + 0.012 + 0.10 * np.abs(my) + warp * 1.8) / 0.0008)
    # Round the mouth, small upright lines; on the lips, finer ones.
    around = blob(p, m.mouth, (0.026, 0.013, 0.05)) * (1 - lips) * front
    h -= 0.00022 * who["pucker"] * around * step(0.45, 0.95, noise(p + warp[..., None], (640, 60, 60), 41) * 0.5 + 0.5)
    h -= 0.00013 * lips * step(0.35, 0.95, noise(p, (1250, 110, 110), 42) * 0.5 + 0.5)
    h += 0.00006 * lips * noise(p, 700, 43)
    # The neck.
    below = step(m.chin[1] - 0.004, m.chin[1] - 0.026, y)
    h += lines(y - (m.chin[1] - 0.048) + 0.010 * (np.abs(x) / 0.05) ** 2, below, [(0.0, 1.0), (-0.021, 0.9), (0.016, 0.5), (-0.043, 0.6)], 0.00055 * who["neck"], 0.0014, warp * 2.6)
    h += 0.00016 * age * below * fbm(p, (90, 260, 90), 3, 51)

    # ---- color, linear
    base = np.array(who["skin"], np.float32)
    # A photograph says how a face is never one color; what this one is like on the whole is ours.
    shot = masks["photo"]
    if who.get("bald"):  # the man in the photograph only shaves his; on this one nothing has grown for years
        dome = (step(m.brow + 0.026, m.brow + 0.046, y) * (1 - masks["scalp"]))[..., None]
        brow_ = (np.abs(x) < 0.035) & (np.abs(y - m.brow - 0.018) < 0.008) & (n[..., 2] > 0.4)
        shot = shot * (1 - dome) + dome * np.median(shot[brow_], axis=0) * (1.02 + 0.10 * fbm(p, 55, 4, 68))[..., None]
        masks["detail"] = masks["detail"] * (1 - dome[..., 0])
    cheeks = (np.abs(np.abs(x) - 0.045) < 0.02) & (np.abs(y - m.nose[1]) < 0.02) & (n[..., 2] > 0.3)
    c = base * np.clip(shot / np.median(shot[cheeks], axis=0), 0.05, 1.8) ** 1.30
    c *= (1 + 0.13 * fbm(p, 28, 3, 61) + 0.07 * fbm(p, 240, 3, 62) + 0.05 * noise(p, 900, 66))[..., None]
    # Blood does not come up evenly, and what does not get any goes yellow.
    mottled = fbm(p, 110, 4, 67)
    c *= 1 + (0.5 + 0.5 * age) * np.clip(mottled, -0.6, 0.6)[..., None] * np.array([0.04, 0.17, 0.20])
    c *= (1 + 0.9 * np.clip(masks["detail"], -0.3, 0.2) * (1 - masks["scalp"]))[..., None]
    h += 0.00042 * np.clip(masks["detail"], -0.25, 0.25) * (1 - masks["scalp"])
    red = np.zeros(x.shape, np.float32)
    red += 0.55 * blob(p, m.nose + np.array([0, -0.002, -0.004]), (0.017, 0.015, 0.02)) * who["ruddy"]
    red += 0.18 * blob(p, m.chin + np.array([0, 0.008, 0]), (0.018, 0.012, 0.03))
    ears = masks["ears"]
    red += 0.40 * ears
    for k, s in enumerate((1, -1)):
        red += 0.42 * who["ruddy"] * blob(p, (s * 0.041, m.nose[1] + 0.004, m.eye[0][2] - 0.004), (0.022, 0.018, 0.04))
        red += who["blush"] * blob(p, (s * 0.046, m.nose[1] + 0.012, m.eye[0][2] - 0.010), (0.021, 0.014, 0.04))
        lid = blob(p, m.eye[k], (0.021, 0.013, 0.02))
        red += 0.30 * lid
        shade = blob(p, m.eye[k] + np.array([s * -0.003, -0.0165, 0]), (0.017, 0.0075, 0.03)) * who["tired"]
        c *= 1 - shade[..., None] * np.array([0.20, 0.26, 0.20])
        c *= 1 - who["shadow"] * step(0.002, 0.006, y - m.eye[k][1])[..., None] * blob(p, m.eye[k] + np.array([0, 0.0095, 0]), (0.018, 0.0085, 0.03))[..., None] * np.array([0.42, 0.24, 0.16])
    red *= 0.55 * (1 + 0.5 * fbm(p, 75, 3, 63))
    veins = bump(noise(p + 0.004 * noise(p, 140, 64)[..., None], 330, 65), 0.05) * step(0.15, 0.6, red)
    red += 0.30 * who["ruddy"] * age * veins
    red = np.clip(red, 0, 1.4)[..., None]
    c = c * (1 - red * np.array([0.02, 0.34, 0.36]))
    c *= (1 - 0.22 * pores * rough_skin)[..., None]
    # Freckles, and the spots that come later.
    dots = step(0.58, 0.80, noise(p, 260, 71) * 0.5 + 0.5) * step(0.40, 0.75, noise(p, 60, 72) * 0.5 + 0.5)
    c *= 1 - (0.20 * who["freckles"] * dots)[..., None] * np.array([0.6, 1.0, 1.25])
    high = step(eye_y + 0.004, eye_y + 0.050, y) + 0.7 * step(0.045, 0.062, np.abs(x)) * step(down, eye_y, y)
    edge = fbm(p, 260, 3, 73) * 0.16
    spots = step(0.60, 0.92, noise(p, 150, 74) * 0.5 + 0.5 + edge) * step(0.42, 0.72, noise(p, 34, 75) * 0.5 + 0.5)
    c *= 1 - (who["spots"] * np.clip(high, 0, 1) * spots)[..., None] * np.array([0.20, 0.32, 0.38])
    # A chin that was shaved this morning.
    bx = np.abs(x)
    jaw = step(m.nose[1] - 0.004, m.nose[1] - 0.014, y + 0.30 * np.clip(0.055 - bx, 0, 1) * (bx > 0.022) - 0.35 * np.clip(bx - 0.040, 0, 1))
    beard = jaw * step(m.chin[1] - 0.075, m.chin[1] - 0.045, y) * step(-0.045, -0.015, z - m.eye[0][2] + 0.045) * (1 - lips) * (1 - 0.65 * blob(p, m.mouth + np.array([0, 0.014, 0]), (0.005, 0.007, 0.05)))
    stubble = np.clip(who["beard"] * beard * (0.75 + 0.25 * noise(p, 70, 81)), 0, 1)
    d2, _ = cKDTree(who["stubble"]).query(p.reshape(-1, 3), k=1, workers=-1) if who["beard"] > 0 else (np.full(x.size, 1.0), 0)
    hairs = bump(d2.reshape(x.shape), 0.00026) * stubble
    grey = np.array(who["stubble_tint"], np.float32)
    c = c * (1 - 0.34 * stubble[..., None]) + 0.34 * stubble[..., None] * (c * 0.45 + 0.55 * grey * 0.55)
    c = c * (1 - 0.75 * hairs[..., None]) + 0.75 * hairs[..., None] * grey
    h += 0.00007 * hairs
    # The scalp under the hair.
    # At its edge it is single hairs, and skin between them.
    scalp = masks["scalp"]
    root = noise(p, (1500, 700, 1500), 89) * 0.5 + 0.5
    scalp = np.where(scalp > 0.97, scalp, scalp * step(1.0 - scalp, 1.25 - scalp, root + 0.25))[..., None]
    c = c * (1 - scalp * who["scalp"]) + scalp * who["scalp"] * np.array(who["root"], np.float32)
    brow = (who.get("brows", 0.90) * masks["brow"])[..., None]
    h += 0.00012 * masks["brow"]
    c = c * (1 - brow) + brow * np.array(who["brow"], np.float32)
    # Lips.
    lip = np.array(who["lip"], np.float32) * (1 + 0.16 * fbm(p, (700, 120, 200), 2, 91) - 0.25 * bump(y - down + 0.0005, 0.0022))[..., None]
    edge = step(0.30, 0.62, lips + 0.10 * noise(p, 900, 92)) if who["lipstick"] else step(0.15, 0.95, lips + 0.12 * noise(p, 500, 92))
    c = c * (1 - edge[..., None]) + edge[..., None] * lip
    # Creases hold shade.
    c *= (0.60 + 0.40 * step(0.25, 0.95, ao))[..., None] * np.array([1.0, 0.985, 0.98])

    # ---- shine
    oil = 0.10 * blob(p, m.nose, (0.020, 0.030, 0.04)) + 0.08 * bump(x, 0.035) * step(m.brow, m.brow + 0.015, y) * front
    rough = 0.50 - who["oily"] * oil + 0.09 * fbm(p, 190, 3, 95) + 0.05 * noise(p, 1100, 97) + 0.12 * hairs + 0.14 * pores
    rough = rough * (1 - edge) + edge * ((0.30 if who["lipstick"] else 0.42) + 0.05 * noise(p, 500, 96))
    return np.clip(c, 0, 1), np.clip(rough, 0.2, 0.9), h


def paint_covered(p, n, ao, masks, m, who):
    on = np.abs(p).sum(-1) > 1e-6
    pick = lambda a: a[on][None]
    c, r, h = paint(pick(p).astype(np.float32), pick(n), pick(ao), {k: pick(v) for k, v in masks.items()}, m, who)
    out = np.zeros(p.shape, np.float32), np.full(p.shape[:2], 0.5, np.float32), np.zeros(p.shape[:2], np.float32)
    for full, some in zip(out, (c, r, h)):
        full[on] = some[0]
    low = out[2] - ndimage.gaussian_filter(out[2], 7)
    out[0][:] = np.clip(out[0] * np.clip(1 + low * 700, 0.80, 1.07)[..., None], 0, 1)
    return out


def normals(p, n, h):
    """The relief as a normal map, in the frame a shader can rebuild from the texture's own directions."""
    def slope(f, axis):
        return (np.roll(f, -1, axis) - np.roll(f, 1, axis)) * 0.5
    pu, pv = slope(p, 1), slope(p, 0)
    hu, hv = slope(h, 1), slope(h, 0)
    n = n / np.maximum(np.linalg.norm(n, axis=-1, keepdims=True), 1e-6)
    t = pu - n * (pu * n).sum(-1, keepdims=True)
    long = np.linalg.norm(t, axis=-1, keepdims=True)
    t = t / np.maximum(long, 1e-9)
    b = np.cross(n, t)
    # the gradient of h over the surface: solve for its two parts along t and b
    a11, a12 = (pu * t).sum(-1), (pu * b).sum(-1)
    a21, a22 = (pv * t).sum(-1), (pv * b).sum(-1)
    det = a11 * a22 - a12 * a21
    good = np.abs(det) > 1e-12
    det = np.where(good, det, 1)
    gt = np.where(good, (hu * a22 - hv * a12) / det, 0)
    gb = np.where(good, (hv * a11 - hu * a21) / det, 0)
    steep = np.hypot(gt, gb)
    limit = np.minimum(1, 1.2 / np.maximum(steep, 1e-6))
    m = np.stack([-gt * limit, -gb * limit, np.ones_like(gt)], -1)
    hand = np.sign(np.where(good, a11 * a22 - a12 * a21, 1))
    m[..., 1] *= hand  # the shader's second direction follows v
    return m / np.linalg.norm(m, axis=-1, keepdims=True)
