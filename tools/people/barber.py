"""What grows on each head, and what is worn on it. All of it in MakeHuman's own place, before the pose."""
import numpy as np

import figure as F
import hair as H
from figure import CLOTH, ENAMEL, LEAD, PAPER, STRAND, lerp_curve, unit
from skin import noise, step

# How high the hair starts above the eyes, by the angle around the head (0 in front, pi behind). Meters.
LINES = {
    "dot": [(0, 0.054), (0.35, 0.053), (0.7, 0.040), (0.95, 0.018), (1.12, 0.000), (1.45, -0.016), (1.7, -0.030), (3.2, -0.058)],
    "earl": [(0, 0.070), (0.40, 0.078), (0.80, 0.062), (1.02, 0.022), (1.18, -0.010), (1.38, -0.022), (1.52, 0.022), (1.85, 0.012), (2.1, -0.026), (3.2, -0.050)],
    "harry": [(0, 0.30), (0.95, 0.30), (1.10, 0.010), (1.30, -0.006), (1.48, 0.026), (1.85, 0.018), (2.1, -0.020), (3.2, -0.046)],
    "howard": [(0, 0.082), (0.35, 0.090), (0.62, 0.080), (0.82, 0.060), (1.02, 0.020), (1.18, -0.010), (1.38, -0.024), (1.52, 0.022), (1.85, 0.012), (2.1, -0.026), (3.2, -0.052)],
}
TOPS = {"harry": [(0, 0.0), (1.1, 0.030), (1.6, 0.045), (2.4, 0.052), (3.2, 0.050)]}  # above this his head is bare
BROWS = {
    "dot": dict(shape=[(0.0110, 0.0140), (0.021, 0.0168), (0.032, 0.0182), (0.045, 0.0125)], thick=0.0024, uneven=0.0004, card=1, full=1.45),
    "earl": dict(shape=[(0.0095, 0.0145), (0.020, 0.0175), (0.033, 0.0195), (0.047, 0.0125)], thick=0.0036, uneven=-0.0005, card=4, full=1.7),
    "harry": dict(shape=[(0.0110, 0.0150), (0.021, 0.0180), (0.033, 0.0195), (0.046, 0.0120)], thick=0.0048, uneven=0.0006, card=9, full=0.80),
    "howard": dict(shape=[(0.0105, 0.0150), (0.021, 0.0180), (0.034, 0.0186), (0.048, 0.0118)], thick=0.0046, uneven=0.0009, card=12, full=1.15),
}
EYES = {"dot": (0.050, 0.075, 0.085), "earl": (0.055, 0.033, 0.014), "harry": (0.075, 0.095, 0.105), "howard": (0.070, 0.085, 0.080)}


def mask(name, scalp, soft=1.0):
    """soft: how much slower than the hair itself it fades out toward the face."""
    line = H.hairline(scalp, LINES[name], (0.011 if name == "dot" else 0.007) * soft)
    if name not in TOPS:
        return line
    return lambda p: line(p) * step(0.008, -0.008, p[..., 1] - scalp.eye_y - lerp_curve(scalp.around(p), TOPS[name]))


def adrift(strips, scalp, rng, steps):
    """Where each lock would be if nothing held it down."""
    points, _, uv, _, lock = strips
    paths = points.reshape(lock.max() + 1, steps, 2, 3)
    middle = paths.mean(2)
    link = np.diff(middle, axis=1)
    root = middle[:, 0]
    out = unit(root - scalp.middle)
    stray = rng.normal(0, 0.30, root.shape)
    t = np.linspace(0, 1, steps - 1)[None, :, None]
    way = unit(unit(link) * (1 - t) * 0.9 + t ** 0.7 * (out[:, None] * 0.75 + np.array([0, 0.75, 0]) + stray[:, None] * (0.5 + t)) + 0.25 * out[:, None])
    free = np.concatenate([root[:, None], root[:, None] + np.cumsum(way * np.linalg.norm(link, axis=2, keepdims=True), 1)], 1)
    return np.repeat((free - middle)[:, :, None], 2, 2).reshape(-1, 3)


def put(fig, name, strips, colors, rng, varied=0.16, wet=None, mood=None):
    points, tris, uv, normals, lock = strips
    count = lock.max() + 1
    colors = np.broadcast_to(np.asarray(colors, float), (count, 3)) if np.ndim(colors) == 1 else colors
    shade = 1 + rng.uniform(-varied, varied, count)
    fig.add(name, points, tris, STRAND, colors[lock] * shade[lock][:, None], "head", uv, normals, wet=rng.random(count)[lock], mood=mood)


# Curls round the back of a head: how far below the crown, how many, how big, and how far from the face the row starts.
ROWS = [(0.026, 11, 0.0185, 1.05), (-0.004, 13, 0.0180, 1.13), (-0.032, 14, 0.0175, 1.42), (-0.056, 12, 0.0165, 1.85), (-0.076, 13, 0.0200, 1.62), (-0.094, 12, 0.0205, 1.75)]


def waves(fig, scalp, m, rng, shades, low=0, fine=1):
    """A woman's set: combed back off the face, and curled. low: how many rows further it comes down the neck.
    fine: how many strands for each lock the game would draw, when the picture is made here."""
    c = scalp.middle

    def way(p):
        d = p - c
        front = step(-0.01, 0.06, d[:, 2])
        up = step(0.02, 0.08, d[:, 1])
        side = np.tanh(d[:, 0] / 0.022)  # straight back in the middle, so it does not part there
        swept = np.stack([side * (0.30 + 0.5 * (1 - up)), 0.15 * front - 0.9 * (1 - up), -1.0 * np.maximum(front, up) - 0.2], 1)
        return swept
    roots = scalp.roots(int(4200 * fine), m, rng)
    thin = fine ** -0.8
    fore = step(0.02, 0.085, (roots - c)[:, 2])

    def lift(s):
        return 0.0035 + (0.011 + 0.018 * fore) * np.sin(min(1.0, s * 1.9) * np.pi / 2) * (1 - 0.35 * s)
    paths, normals = H.comb(scalp, roots, way, lambda r: np.full(len(r), 0.105), lift, rng, 11, 0.07)
    # Fingers put waves in it while it was wet. They run round the head, so each lock bends where its neighbor does.
    d = paths - c
    over = np.arctan2(d[..., 2], d[..., 1]) * 0.095 + 0.35 * np.abs(d[..., 0])
    phase = 2 * np.pi * over / 0.040 + 0.9 * noise(paths.reshape(-1, 3).astype(np.float32), 22, 437).reshape(over.shape)
    grown = np.linspace(0, 1, paths.shape[1])[None] ** 0.7
    aside = unit(np.cross(np.gradient(paths, axis=1), normals))
    paths = paths + aside * (0.0052 * np.sin(phase) * grown)[..., None] + normals * (0.0030 * np.cos(phase) * grown)[..., None]
    put(fig, "hair", H.strips(paths, normals, 0.0030 * thin * rng.uniform(0.5, 1.4, len(roots))), shades(len(roots)), rng)
    # Set on Saturday and slept on carefully since.
    centers, axes, outs, radius = [], [], [], []
    for row, (below, count, r, span) in enumerate(ROWS[:4 + low]):
        for k in range(count):
            a = span + (2 * np.pi - 2 * span) * (k + 0.5 * (row % 2) * 0.6 + 0.2) / (count - 0.6)
            d = np.array([np.sin(a), 0, np.cos(a)])
            a_ = a + rng.normal(0, 0.055)
            d = np.array([np.sin(a_), 0, np.cos(a_)])
            p = c + d * 0.09 + np.array([0, below - 0.028 + rng.normal(0, 0.007), 0])
            at, n = scalp.lie(p[None], np.array([0.011]))
            out = unit(n[0] * [1, 0.4, 1])
            centers.append(at[0]), outs.append(out), radius.append(r * rng.uniform(0.62, 1.15))
            axes.append(unit(np.cross(out, [0, 1, 0]) * (0.65 if (k + row) % 3 else 1.0) + np.array([0, rng.uniform(-0.2, 1.1), 0]) + rng.normal(0, 0.22, 3)))
    paths, normals = H.rolls(centers, axes, outs, radius, int(190 * fine), rng, width=0.028, steps=11)
    f32 = lambda q: q.reshape(-1, 3).astype(np.float32)
    frizz = np.stack([0.0048 * noise(f32(paths), 95, 440 + k) + 0.0022 * noise(f32(paths), 260, 443 + k) for k in range(3)], -1).reshape(paths.shape)  # brushed out, and a long day since
    paths = paths + frizz + rng.normal(0, 0.0007, paths.shape)
    put(fig, "curls", H.strips(paths, normals, 0.0019 * thin * rng.uniform(0.4, 1.5, len(paths)), (0.6, 1, 1, 0.3)), shades(len(paths)), rng)
    # Wisps that got away.
    loose = scalp.roots(420, m, rng)
    paths, normals = H.comb(scalp, loose, way, lambda r: np.full(len(r), 0.07), lambda s: np.full(420, 0.016 + 0.028 * s), rng, 8, 0.8)
    put(fig, "wisps", H.strips(paths, normals, 0.0009, (1, 1, 0.8, 0.2)), shades(420), rng)


def dot(fig, scalp, m, rng):
    brown, gray = np.array([0.050, 0.034, 0.025]), np.array([0.25, 0.235, 0.21])

    def shades(n):
        g = np.clip(rng.normal(0.07, 0.08, (n, 1)), 0.0, 0.6)
        return brown * (1 - g) + gray * g
    waves(fig, scalp, m, rng, shades, fine=1.5)
    c = scalp.middle

    # Short new hair along the edge, and what has come loose since six this evening.
    edge = lambda p: 4 * m(p) * (1 - m(p)) * step(1.5, 1.2, scalp.around(p))

    def back(p):
        d = p - c
        return np.stack([np.sign(d[:, 0]) * 0.5, np.full(len(p), 0.35), np.full(len(p), -0.9)], 1)
    roots = scalp.roots(900, edge, rng)
    paths, normals = H.comb(scalp, roots, back, lambda p: 0.022 * rng.uniform(0.4, 1.3, len(p)), lambda s: 0.0010 + 0.0040 * s, rng, steps=6, stray=0.55)
    put(fig, "edge", H.strips(paths, normals, np.full(len(paths), 0.00075)), shades(len(paths)), rng)
    roots = scalp.roots(16, edge, rng)
    paths, normals = H.comb(scalp, roots, lambda p: np.stack([np.sign(p[:, 0]) * 0.9, np.full(len(p), -0.75), np.full(len(p), 0.05)], 1), lambda p: 0.055 * rng.uniform(0.5, 1.3, len(p)),
                            lambda s: 0.0016 + 0.011 * s ** 1.5, rng, steps=9, stray=0.35)
    put(fig, "loose", H.strips(paths, normals, np.full(len(paths), 0.0008)), shades(len(paths)), rng)

    # A pencil she has forgotten about.
    ear = np.array([-0.0905, scalp.eye_y + 0.006, c[2] - 0.030])
    p, f = F.tube([ear, ear + [-0.004, 0.012, 0.105]], 0.0036, 6)
    fig.add("pencil", p, f, ENAMEL, (0.52, 0.29, 0.03), "head")
    p, f = F.tube([ear + [-0.004, 0.012, 0.105], ear + [-0.0045, 0.0135, 0.118]], [0.0036, 0.0004], 6)
    fig.add("lead", p, f, PAPER, (0.5, 0.36, 0.22), "head")
    return dict(brow=(0.075, 0.055, 0.042), lash=(0.012, 0.009, 0.008), lashes=(110, 0.75, 0.00026), hairs=26, long=0.0060)


def earl(fig, scalp, m, rng):
    short(fig, scalp, m, rng, (0.030, 0.021, 0.016))
    return dict(brow=(0.036, 0.026, 0.020), lash=(0.016, 0.012, 0.010), lashes=(80, 0.55, 0.00026), hairs=60, long=0.0080)


def howard(fig, scalp, m, rng):
    """Combed straight back with a wet comb, or by the river."""
    short(fig, scalp, m, rng, (0.052, 0.042, 0.035), (0.24, 0.225, 0.21), part=9, tall=0.55, grayer=2.0, oil=0.20, long=1.35, floats=True)
    return dict(brow=(0.060, 0.043, 0.032), lash=(0.022, 0.018, 0.016), lashes=(80, 0.55, 0.00026), hairs=90, long=0.0095)


def short(fig, scalp, m, rng, dark, gray=(0.20, 0.185, 0.17), part=0.036, tall=1.0, grayer=1.0, oil=0.13, long=1.0, floats=False):
    """Short at the sides, combed over from a part on his left (or straight back, with the part out of the way)."""
    dark, gray = np.array(dark), np.array(gray)
    c = scalp.middle

    def shades(roots):
        a = scalp.around(roots)
        chance = 0.05 + 0.40 * np.exp(-((a - 1.4) / 0.35) ** 2) * (roots[:, 1] < scalp.eye_y + 0.045)
        g = np.clip(chance * grayer * rng.uniform(0.35, 1.5, len(roots)), 0, 0.85)[:, None]
        return dark * (1 - g) + gray * g

    def way(p):
        d = p - c
        top = step(0.045, 0.080, d[:, 1])
        over = np.where(d[:, 0] < part, -1.0, 0.8) if abs(part) < 0.1 else 0 * d[:, 0]
        combed = np.stack([over * 0.85, 0.10 * step(0.02, 0.07, d[:, 2]), -0.75 - 0.3 * step(0.0, 0.07, d[:, 2])], 1)
        sides = np.stack([0 * over, -0.80 * np.ones(len(p)), -0.75 * np.ones(len(p))], 1)
        return combed * top[:, None] + sides * (1 - top[:, None])

    def size(p):
        d = p - c
        top = step(0.030, 0.080, d[:, 1])
        low = step(-0.05, 0.03, d[:, 1])
        return 0.016 + 0.014 * low + long * 0.050 * top * step(0.0, 0.012, np.abs(d[:, 0] - part) + 0.004)
    for count, width, high in ((9500, 0.0025, tall), (3200, 0.0010, 1.30 * tall)):
        roots = scalp.roots(count, m, rng)
        d = roots - c
        full = high * (0.0035 + 0.0105 * step(0.020, 0.085, d[:, 1]) * step(0.0, 0.03, np.abs(d[:, 0] - part)) + 0.004 * step(0.05, 0.085, d[:, 2]))

        def lift(s):
            return 0.0012 + full * np.sin(min(1.0, 0.15 + s * 1.5) * np.pi / 2) * (1 - 0.45 * s)
        paths, normals = H.comb(scalp, roots, way, size, lift, rng, 6, oil)
        strips = H.strips(paths, normals, width * rng.uniform(0.6, 1.3, count) * np.interp(d[:, 1], [-0.05, 0.05], [0.55, 1.0]))
        put(fig, "hair", strips, shades(roots), rng, mood=adrift(strips, scalp, rng, paths.shape[1]) if floats else None)


def harry(fig, scalp, m, rng, snow=np.array([0.56, 0.54, 0.50])):
    c = scalp.middle

    def way(p):
        d = p - c
        return np.stack([0.25 * np.sign(d[:, 0]), -0.55 * np.ones(len(p)), -0.80 * np.ones(len(p))], 1)
    for count, width, high in ((5200, 0.0021, 1.0), (2000, 0.0008, 1.8)):
        roots = scalp.roots(count, m, rng)
        full = high * 0.0085

        def lift(s):
            return np.full(count, 0.0012 + full * np.sin(min(1.0, 0.2 + s * 1.4) * np.pi / 2))
        paths, normals = H.comb(scalp, roots, way, lambda r: np.full(len(r), 0.030), lift, rng, 7, 0.26)
        put(fig, "hair", H.strips(paths, normals, width * rng.uniform(0.5, 1.3, count), (0.8, 1, 0.7, 0.15)), snow, rng, 0.18)
    # What is left on top.
    over = lambda p: step(0.045, 0.060, p[..., 1] - scalp.eye_y) * (np.abs(p[..., 0]) > 0.022) * (p[..., 2] < c[2] + 0.050) * (p[..., 0] > 0)
    roots = scalp.roots(150, over, rng)
    paths, normals = H.comb(scalp, roots, lambda p: np.stack([-np.ones(len(p)), 0 * p[:, 0], -0.35 * np.ones(len(p))], 1), lambda r: np.full(len(r), 0.105), lambda s: np.full(150, 0.0012 + 0.002 * np.sin(s * 3)), rng, 10, 0.10)
    put(fig, "top", H.strips(paths, normals, 0.0009, (1, 1, 0.8, 0.3)), snow, rng, 0.15)
    return dict(brow=(0.46, 0.44, 0.40), lash=(0.10, 0.085, 0.07), lashes=(60, 0.45, 0.00024), hairs=150, long=0.0118)


def spectacles(fig, eyes, scalp):
    steel = (0.80, 0.77, 0.70)
    face = scalp.points[scalp.points[:, 2] > eyes[0][2]]
    bridge = face[np.abs(face[:, 0]) < 0.004]
    bridge = bridge[np.argmin(np.abs(bridge[:, 1] - scalp.eye_y - 0.001))]
    ahead = max(eyes[0][2], eyes[1][2]) + 0.0215
    for k, s in enumerate((1, -1)):
        mid = np.array([s * 0.0335, scalp.eye_y - 0.0035, ahead])
        a = np.linspace(0, 2 * np.pi, 41)
        ring = mid + np.stack([0.0212 * np.cos(a), 0.0188 * np.sin(a), -0.0045 * s * np.cos(a)], 1)
        ear = scalp.points[np.argmax(scalp.points[:, 0] * s - 3 * np.abs(scalp.points[:, 1] - scalp.eye_y - 0.004) - 1.5 * np.abs(scalp.points[:, 2] - scalp.middle[2] + 0.004))]
        hinge = mid + np.array([s * 0.0212, 0.004, -0.0045])
        temple = [hinge, hinge + [s * 0.006, 0.001, -0.004], [s * 0.0740, scalp.eye_y + 0.004, ahead - 0.045], [s * 0.0785, scalp.eye_y + 0.007, scalp.middle[2] + 0.012],
                  [s * 0.0800, scalp.eye_y + 0.007, scalp.middle[2] - 0.012], [s * 0.0800, scalp.eye_y - 0.006, scalp.middle[2] - 0.030], [s * 0.0790, scalp.eye_y - 0.020, scalp.middle[2] - 0.036]]
        for path, r in ((ring, 0.00085), (temple, 0.0010), ([[0, bridge[1] + 0.0025, bridge[2] + 0.0030], [s * 0.005, bridge[1] + 0.0020, bridge[2] + 0.0024], mid + [-s * 0.0208, 0.0035, 0.0044]], 0.0010)):
            p, f = F.tube(path, r, 7)
            fig.add("spectacles", p, f, LEAD, steel, "head")


CUT = {"dot": dot, "earl": earl, "harry": harry, "howard": howard}
