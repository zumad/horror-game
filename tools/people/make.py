"""Makes the people of the game, one after the other, and writes assets/people/<name>.fig and its pictures.

    python make.py [names] [--look folder] [--quick]

Needs Blender as a Python module (pip install bpy numpy scipy numba pillow) and MakeHuman's free base body,
see README.md in this folder. --look also renders what came out; --quick leaves the skin as it was last time.
"""
import glob
import hashlib
import inspect
import os
import sys

import bpy
import numpy as np
from PIL import Image
from scipy.spatial import cKDTree

import barber
import cast
import drape
import figure as F
import hair
import head
import human
import mesh as M
import outfit
import pose
import skin as skin_mod
import stance

OUT = os.environ.get("PEOPLE_OUT", os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../assets/people"))
CACHE = os.environ.get("PEOPLE_CACHE", "/tmp/people-cache")
MOVES = {"dot": "lr", "earl": "r", "harry": "", "howard": "r"}  # whose arms the game moves
GRIP = {"dot": {"l": stance.HOLD}, "howard": {"r": stance.HOLD}}               # and the other thing a hand can do
FACES = {"dot": 0, "earl": 1, "harry": 2, "howard": 3}


class Body:
    def __init__(self, name, shape=None, stand=None):
        self.name, self.base = name, head.BASE
        self.pos = human.shaped(self.base, shape or {**cast.CAST[name], **cast.REST[name]}) * 0.1
        self.dense = {}
        for bone, pairs in human.weights().items():
            a = np.array(pairs, float).reshape(-1, 2)
            self.dense[bone] = np.bincount(a[:, 0].astype(int), a[:, 1], len(self.pos))
        self.arm = sum(w for b, w in self.dense.items() if b.split("_")[0] in ("upperarm", "lowerarm", "hand", *pose.FINGERS))
        self.sk = (stand or stance.STANCE[name])(self.base, self.pos)
        self.neck_axis = self.sk.by["neck_01"] @ F.unit(self.sk.start("head") - self.sk.start("neck_01"))
        self.posed = pose.bend(self.sk, self.dense, self.pos)
        self.under = drape.Piece(self.base, self.pos, self.base.group_faces("helper-tights"), 1)
        self.cloth_frames = {}

    def weigh(self, rows, used):
        out = {b: rows @ w[used] for b, w in self.dense.items()}
        return {b: w for b, w in out.items() if w.any()}

    def carry(self, piece):
        """piece at t: 0 as MakeHuman stands, 1 as the person does."""
        piece.w = self.weigh(piece.rows, piece.used)
        piece.arm = piece.rows @ self.arm[piece.used]
        return lambda t: pose.bend(self.sk if t >= 1 else drape.part(self.sk, t), piece.w, piece.points)

    def drape(self, name, piece, pins, **how):
        moved = self.carry(piece)
        key = hashlib.sha1(b"".join([piece.points.tobytes(), moved(1.0).tobytes(), pins.tobytes(), repr(sorted(how.items())).encode(), inspect.getsource(drape.drape).encode()])).hexdigest()[:16]
        path = f"{CACHE}/{self.name}-{name}-{key}.npy"
        if not os.path.exists(path):
            out = drape.drape(piece, moved, pins, self.under.faces, self.carry(self.under), quality=5, **how)
            np.save(path, out)
        print(self.name, name, "hangs", flush=True)
        return np.load(path)

    def posed_height(self, y):
        """Where the front of the chest at this height of the rest pose has gone."""
        on = [v for v in np.unique([v for f in self.base.group_faces("helper-tights") for v in self.base.faces[f]]) if abs(self.pos[v][0]) < 0.03 and self.pos[v][2] > 0.02]
        on = sorted(on, key=lambda v: self.pos[v][1])
        return float(np.interp(y, self.pos[on][:, 1], self.posed[on][:, 1]))

    def neckline(self, piece, posed, reach=0.125):
        neck = self.sk.start("neck_01")
        d = piece.points - neck
        near = piece.rim() & (d[:, 1] > -0.09) & (np.hypot(d[:, 0], d[:, 2]) < reach)
        return posed[near]

    def shares(self, w, rest):
        """The same weights over the bones the game knows."""
        out = {}

        def give(bone, share):
            out[bone] = out.get(bone, 0) + share
        low, high = self.sk.start("neck_01")[1], self.sk.start("head")[1]
        turning = w.get("head", 0) + w.get("neck_01", np.zeros(len(rest))) * np.clip((rest[:, 1] - low) / (high - low), 0, 1)
        stations = ("body", "neck_low", "neck_high", "head")
        held = 1.0
        if np.any(turning):
            t = np.clip(turning, 0, 1) * 3
            for k, bone in enumerate(stations):
                if k:
                    give(bone, np.clip(1 - np.abs(t - k), 0, 1))
        for bone, share, *_ in pose.influences(self.sk, w, rest):
            if bone[-2:] in [f"_{s}" for s in MOVES.get(self.name, "")] and bone.split("_")[0] in ("round", "upperarm", "lowerarm", "half", "cuff", "hand", *pose.FINGERS):
                give(bone, share)
        out["body"] = np.clip(held - sum(out.values()), 0, 1) if out else np.ones(len(rest))
        return out

    def rigid(self, points, bone="head", turn_only=False):
        by = self.sk.by[bone]
        return points @ by.T if turn_only else (points - self.sk.start(bone)) @ by.T + self.sk.at[bone]


def skeleton(body, fig):
    sk = body.sk
    face = sk.by["head"]
    low, high = sk.at["neck_01"], sk.at["head"]
    fig.bone("neck_low", "body", low, face)
    fig.bone("neck_high", "neck_low", (low + high) / 2, face)
    fig.bone("head", "neck_high", high, face)
    for s in MOVES.get(body.name, ""):
        t = f"_{s}"
        a, b, c = (sk.at[n + t] for n in ("upperarm", "lowerarm", "hand"))
        out = b - (a + (c - a) * ((b - a) @ (c - a)) / ((c - a) @ (c - a)))
        fig.bone("round" + t, "body", a, pose.frame(b - a, out))
        fig.bone("upperarm" + t, "body", a, pose.frame(b - a, out))
        for n in ("lowerarm", "half", "cuff"):
            fig.bone(n + t, "upperarm" + t, b, pose.frame(c - b, out))
        f, p = body.sk.palm(s)
        fig.bone("hand" + t, "lowerarm" + t, c, sk.by["hand" + t] @ pose.frame(f, p))
        own = sk.held[s]
        other = sk.curl(s, GRIP.get(body.name, {}).get(s)) if s in GRIP.get(body.name, {}) else own
        for finger in pose.FINGERS:
            for k in range(3):
                bone = f"{finger}_0{k + 1}{t}"
                up = sk.by[sk.parent[bone]]
                fig.bone(bone, sk.parent[bone], sk.at[bone], np.eye(3), up @ other[bone] @ own[bone].T @ up.T)


def hands(body, fig):
    """Bare arms and hands, colored by where the blood is."""
    name = body.name
    tone = np.array(head.LOOKS[name]["skin"])
    old = head.LOOKS[name]["age"]
    start = {"dot": 0.30, "earl": 1.72, "harry": 1.72, "howard": 1.72}.get(name, 0.45)
    faces = []
    for f in body.base.group_faces("body"):
        v = body.base.faces[f]
        if body.arm[v].mean() > 0.5 and (outfit.arm_share(body, body.pos[v]).mean() > start):
            faces.append(f)
    piece = drape.Piece(body.base, body.pos, faces, 1)
    points = body.carry(piece)(1.0)
    # Nails, from MakeHuman's own picture of where they are.
    nails = np.asarray(Image.open(f"{human.CORE}/textures/mpfb_fingernails.jpg").convert("L"), np.float32) / 255
    corner = np.zeros((len(body.pos), 2))
    for f in faces:
        corner[body.base.faces[f]] = body.base.uv[body.base.face_uvs[f]]
    uv = piece.rows @ corner[piece.used]
    nail = nails[np.clip(((1 - uv[:, 1]) * nails.shape[0]).astype(int), 0, nails.shape[0] - 1), np.clip((uv[:, 0] * nails.shape[1]).astype(int), 0, nails.shape[1] - 1)]
    red = np.zeros(len(points))
    for s in "lr":
        for finger in pose.FINGERS:
            for k, much in ((1, 0.55), (2, 0.45), (3, 0.35)):
                d = np.linalg.norm(piece.points - body.sk.start(f"{finger}_0{k}_{s}"), axis=1)
                red += much * np.exp(-(d / 0.0105) ** 2)
            tip = body.sk.rest[f"{finger}_03_{s}"][1]
            red += 0.6 * np.exp(-(np.linalg.norm(piece.points - tip, axis=1) / 0.012) ** 2)
    f32 = piece.points.astype(np.float32)
    red = np.clip(red, 0, 1) * (1 + 0.4 * outfit.noise(f32, 90, 701))
    c = tone * (1 + 0.09 * outfit.noise(f32, 45, 702) + 0.05 * outfit.noise(f32, 200, 703))[:, None]
    c = c * (1 - red[:, None] * np.array([0.03, 0.30, 0.30]))
    spots = outfit.step(0.70, 0.86, outfit.noise(f32, 170, 704) * 0.5 + 0.5) * outfit.step(0.4, 0.6, outfit.noise(f32, 40, 705) * 0.5 + 0.5)
    c *= 1 - (0.9 * old * spots)[:, None] * np.array([0.22, 0.36, 0.44])
    paint = {"dot": (0.34, 0.035, 0.035), "earl": (0.50, 0.35, 0.28), "harry": (0.54, 0.41, 0.33), "howard": (0.47, 0.38, 0.35)}.get(name, (0.50, 0.36, 0.28))
    n = outfit.step(0.35, 0.65, nail)[:, None]
    c = c * (1 - n) + n * np.array(paint)
    fig.add("hands", points, piece.faces, F.SKIN, c, body.shares(piece.w, piece.points), wet=0.45 * n[:, 0])


def ring(body, fig):
    """On his left hand, where he keeps finding it."""
    a, b = body.sk.at["ring_01_l"], body.sk.at["ring_02_l"]
    axis = F.unit(b - a)
    at = stance.ring(body.sk)
    side = F.unit(np.cross(axis, [0, 1, 0]))
    up = np.cross(side, axis)
    skin = body.posed[[v for v in range(13380) if body.dense["ring_01_l"][v] > 0.5]]
    near = skin[np.abs((skin - at) @ axis) < 0.006] - at
    wide, tall = np.abs(near @ side).max() + 0.0004, np.abs(near @ up).max() + 0.0004
    t, r = np.meshgrid(np.linspace(0, 2 * np.pi, 48, endpoint=False), np.linspace(0, 2 * np.pi, 12, endpoint=False), indexing="ij")
    out = np.cos(t)[..., None] * side * wide + np.sin(t)[..., None] * up * tall
    points = at + out + F.unit(out) * (0.0011 * np.cos(r))[..., None] + axis * (0.0026 * np.sin(r))[..., None]
    faces = [[i * 12 + j, i * 12 + (j + 1) % 12, (i + 1) % 48 * 12 + (j + 1) % 12, (i + 1) % 48 * 12 + j] for i in range(48) for j in range(12)]
    fig.add("ring", points.reshape(-1, 3), faces, F.LEAD, (1.0, 0.70, 0.26))
    fig.spots["ring"], fig.spots["ringaxis"] = at, axis


def face(body, fig, quick):
    name, sk = body.name, body.sk
    rng = np.random.default_rng(11 + FACES.get(name, sum(name.encode())))
    balls = []
    for s in "lr":
        p = body.pos[np.unique([v for f in body.base.group_faces(f"helper-{s}-eye") for v in body.base.faces[f]])]
        fit = np.linalg.lstsq(np.c_[2 * p, np.ones(len(p))], (p ** 2).sum(1), rcond=None)[0]
        balls.append((fit[:3], float(np.sqrt(fit[3] + fit[:3] @ fit[:3]))))
    eyes = [c for c, _ in balls]
    cache = f"{CACHE}/{name}-bake4-{hashlib.sha1(body.pos.tobytes()).hexdigest()[:12]}.npz"  # another shape, another skin
    if not os.path.exists(cache):
        quick = False
        for old in glob.glob(f"{CACHE}/{name}-bake*.npz"):
            os.remove(old)
    made = head.make(name, body.pos, None, None if os.path.exists(cache) else cache)
    points, faces, rows, used = made["points"], made["faces"], made["matrix"], made["used"]
    scalp = hair.Scalp(points, faces, eyes)
    grows = barber.mask(name, scalp)
    brow = hair.Brow(eyes, **barber.BROWS[name])
    if not quick:
        head.texture(name, made, body.pos, cache, barber.mask(name, scalp, 1.8), brow.mask, CACHE)
        color, relief = (np.asarray(Image.open(f"{CACHE}/{name}-{k}.png")) for k in ("skin", "relief"))
        if name in cast.CAST:
            Image.fromarray(color[..., :3]).save(f"{OUT}/{name}-skin.jpg", quality=90, subsampling=0)
            Image.fromarray(np.dstack([relief[..., :2], color[..., 3]])).save(f"{OUT}/{name}-relief.jpg", quality=88, subsampling=0)

    # What the face does: a blink, an open mouth, and for some another face altogether.
    fields = {}
    other, rest = cast.MOOD.get(name), cast.REST.get(name, {})
    change = {u: other.get(u, 0) - rest.get(u, 0) for u in {**other, **rest}} if other else {}
    for key, units in (("blink", {"eyeBlinkLeft": 1, "eyeBlinkRight": 1}), ("jaw", {"jawOpen": 1}), ("mood", change)):
        d = np.zeros_like(body.pos)
        for u, much in units.items():
            where, by = human.target(u)
            d[where] += by * 0.1 * much
        fields[key] = d @ sk.by["head"].T
    weights = body.weigh(rows, used)
    posed = pose.bend(sk, weights, points)
    normals = M.normals(posed, M.Mesh(faces).triangles())
    # The game gets every fourth face, with the places and normals of the finer ones: the picture holds the rest.
    corner, first, index = np.concatenate(made["coarse_uv"]), {}, []
    for v, uv in zip(np.concatenate([np.asarray(f) for f in made["coarse"]]), np.round(corner, 6)):  # a point for every place it has in the picture
        index.append(first.setdefault((int(v), *uv), len(first)))
    old = np.array([k[0] for k in first])
    split = np.array(index).reshape(-1, 4)
    fig.add("face", posed[old], [list(f) for f in split], F.FACE, (1, 1, 1), {b: np.broadcast_to(w, (len(points),))[old] for b, w in body.shares(weights, points).items()},
            uv=np.array([k[1:] for k in first]), normals=normals[old], blink=(rows @ fields["blink"][used])[old], jaw=(rows @ fields["jaw"][used])[old], mood=(rows @ fields["mood"][used])[old])

    before = len(fig.parts)
    hairs = barber.CUT[name](fig, scalp, grows, rng)
    if name == "harry":
        barber.spectacles(fig, eyes, scalp)
    p, t, uv, n, _ = brow.hairs(scalp, hairs["hairs"], hairs["long"], rng, 0.00026)
    fig.add("brows", p, t, F.SKIN, np.asarray(hairs["brow"]) * 0.9, "head", uv, n, mood=(rows @ fields["mood"][used] @ sk.by["head"])[scalp.tree.query(p)[1]])
    for part in fig.parts[before:]:
        part["points"], part["normals"] = body.rigid(part["points"]), body.rigid(part["normals"], turn_only=True)
        part["mood"] = body.rigid(part["mood"], turn_only=True)

    placed = body.rigid(body.pos)
    count, reach, width = hairs["lashes"]
    for s in "lr":
        for row, share in (("2", 1.0), ("1", 0.45)):
            strip = hair.lash_rows([body.base.faces[f] for f in body.base.group_faces(f"helper-{s}-eyelashes-{row}")])
            lid = placed[:13380][np.linalg.norm(placed[:13380] - body.rigid(eyes["lr".index(s)][None])[0], axis=1) < 0.03]
            gap = [np.min(np.linalg.norm(lid[None] - placed[strip[:, k]][:, None], axis=2), 1).mean() for k in (0, -1)]
            p, t, (b, j, o) = hair.lashes(strip, gap[0] < gap[1], [placed, fields["blink"], fields["jaw"], fields["mood"]], int(count * (0.5 + 0.5 * share)), reach * (0.6 + 0.4 * share), width, rng)
            fig.add("lashes", p, t, F.SKIN, hairs["lash"], "head", blink=b, jaw=j, mood=o)

    for (c, r), s in zip(balls, "lr"):
        at = body.rigid(c[None])[0]
        fig.bone(f"eye_{s}", "head", at, sk.by["head"])
        p, f, tint = hair.eyeball(np.zeros(3), r * 0.995, barber.EYES[name], head.LOOKS[name]["age"], rng)
        # The lids shade it, and so do the lashes: an eye is only bright in the middle.
        skin_ = cKDTree(points[np.linalg.norm(points - c, axis=1) < 0.03])
        tint = tint * (0.34 + 0.66 * skin_mod.step(0.0, 0.0046, skin_.query(p + c)[0]))[:, None]
        fig.add("eye", p @ sk.by["head"].T + at, f, F.EYE, tint, f"eye_{s}")
    for part, tint, material in (("upper-teeth", (0.50, 0.44, 0.33), F.ENAMEL), ("lower-teeth", (0.46, 0.40, 0.30), F.ENAMEL), ("tongue", (0.32, 0.10, 0.09), F.SKIN)):
        quads, u = M.pick([body.base.faces[f] for f in body.base.group_faces(f"helper-{part}")], len(body.pos))
        f, m, _ = M.smooth(quads, len(u), 1)
        fig.add(part, m @ placed[u], f, material, np.array(tint) * 0.8, "head", jaw=m @ fields["jaw"][u], mood=m @ fields["mood"][u], wet=0.6)


def build(name, quick=False):
    os.makedirs(CACHE, exist_ok=True), os.makedirs(OUT, exist_ok=True)
    body, fig = Body(name), F.Figure()
    skeleton(body, fig)
    face(body, fig, quick)
    hands(body, fig)
    outfit.DRESS[name](body, fig)
    if name == "earl":
        ring(body, fig)
    print(name, "points, triangles, bytes:", *fig.save(f"{OUT}/{name}.fig"), flush=True)
    return body, fig


if __name__ == "__main__":
    words = [w for w in sys.argv[1:] if not w.startswith("--")]
    folder = words.pop(words.index(sys.argv[sys.argv.index("--look") + 1])) if "--look" in sys.argv else None
    for who in words or list(cast.CAST):
        bpy.ops.wm.read_factory_settings(use_empty=True)
        made = build(who, "--quick" in sys.argv)
        if folder:
            import look
            look.pictures(who, *made, folder)
