"""The photograph on the diner's wall: New Harken Lanes, 1955. Five men, five shirts.

    python team.py [--quick]

Makes them like the people in make.py, stands them against a wall, and takes the picture with a flash.
Writes assets/people/team.jpg. --quick keeps the skin that was painted last time.
"""
import math
import os
import sys

import bpy
import numpy as np
from PIL import Image, ImageFilter

import barber
import cast
import drape
import figure as F
import head
import look
import make
import mesh as M
import outfit
import stance
import told
from figure import CLOTH, ENAMEL, LEAD, LEATHER, unit
from skin import noise

WIDE, HIGH = 1470, 900
HOLD, REST = told.LOOSE, stance.FLAT
OVER = {"thumb": ((4, 10, 12), 0), "index": ((16, 24, 16), 4), "middle": ((18, 26, 16), 0), "ring": ((20, 28, 18), -4), "pinky": ((22, 30, 20), -8)}
ROUND = {"thumb": ((0, 6, 8), 0), "index": ((8, 14, 10), 8), "middle": ((8, 16, 10), 2), "ring": ((10, 18, 12), -4), "pinky": ((12, 20, 14), -12)}
FIST = stance.HOLD
EARS = {"thumb": ((30, 34, 40), 0), "index": ((2, 4, 3), 13), "middle": ((2, 4, 3), -11), "ring": ((78, 88, 52), 0), "pinky": ((78, 88, 52), 0)}  # behind Lou's head, and he has no idea

# Who, where (x, z), which way they turn (radians), how tall, and what their arms are doing (in shares of their height).
MEN = {
    "carl": dict(at=(-0.73, 0.04), turn=0.22, roll=-0.035, tall=1.73, stand=dict(neck=0.16, head=-0.02, tilt=0.05, twist=-0.06, out=0.16, hands={
        "l": ((0.082, 0.548, 0.185), (-0.55, -0.35, 0.75), (-0.80, 0.35, -0.45), (1.0, -0.2, -0.8), ROUND), "r": ((-0.082, 0.548, 0.185), (0.55, -0.35, 0.75), (0.80, 0.35, -0.45), (-1.0, -0.2, -0.8), ROUND)})),
    "team-earl": dict(at=(-0.37, -0.10), turn=0.06, roll=-0.02, tall=1.78, stand=dict(neck=0.18, head=0.00, tilt=-0.08, twist=-0.02, out=0.20, hands={
        "l": ((0.290, 0.868, 0.012), (0.30, -0.50, 0.80), (-0.10, -0.86, -0.50), (0.1, -0.7, -1), OVER)})),
    "frank": dict(at=(0.0, 0.04), turn=-0.03, roll=0.02, tall=1.80, stand=dict(neck=0.16, head=-0.03, tilt=0.03, twist=0.0, hands={
        "l": ((0.062, 0.590, 0.175), (-0.60, 0.25, 0.70), (-0.70, 0.10, -0.60), (0.9, -0.5, -0.4), ROUND), "r": ((-0.056, 0.560, 0.175), (0.60, 0.30, 0.70), (0.70, 0.10, -0.60), (-0.9, -0.5, -0.4), ROUND)})),
    "lou": dict(at=(0.375, 0.02), turn=-0.10, roll=0.01, tall=1.68, stand=dict(neck=0.18, head=0.0, tilt=-0.08, twist=0.05, out=0.18, hands={
        "l": ((-0.030, 0.640, 0.150), (-0.90, 0.22, -0.25), (0.05, -0.20, -1), (0.9, -0.6, 0.1), OVER), "r": ((0.045, 0.668, 0.186), (0.92, 0.16, -0.30), (-0.05, -0.10, -1), (-0.9, -0.6, 0.1), OVER)})),
    "sonny": dict(at=(0.73, -0.05), turn=-0.16, roll=0.04, tall=1.84, stand=dict(neck=0.14, head=-0.03, tilt=0.12, twist=0.04, out=0.12, hands={
        "l": ((0.055, 0.600, 0.175), (-0.80, 0.25, 0.50), (-0.45, 0.05, -0.85), (0.9, -0.6, -0.4), FIST), "r": ((-0.158, 0.868, -0.036), (-0.10, 1, 0.05), (0.05, 0.05, 1), (-0.4, -1, -0.3), EARS)})),
}
NAMES = {"carl": "Carl", "team-earl": "Earl", "frank": "Frank", "lou": "Lou", "sonny": "Sonny"}
MAROON, CREAM = np.array([0.075, 0.012, 0.014]), np.array([0.56, 0.50, 0.38])

SKINS = {
    "carl": dict(head.LOOKS["harry"], photo={"old_caucasian_male": 0.7, "middleage_caucasian_male": 0.3}, age=0.70, skin=(0.50, 0.31, 0.235), ruddy=1.0, spots=0.35, forehead=0.7, under=0.8, laugh=0.9, neck=0.9, beard=0.5, stubble_tint=(0.22, 0.20, 0.19), root=(0.16, 0.13, 0.11), brow=(0.12, 0.09, 0.07)),
    "team-earl": dict(head.LOOKS["earl"], tired=0.7),
    "frank": dict(head.LOOKS["earl"], photo={"middleage_caucasian_male": 1.0}, age=0.45, skin=(0.46, 0.295, 0.22), beard=0.55, stubble_tint=(0.10, 0.08, 0.07), root=(0.07, 0.045, 0.03), brow=(0.08, 0.05, 0.035), forehead=0.8, frown=0.4, laugh=0.9),
    "lou": dict(head.LOOKS["earl"], photo={"middleage_caucasian_male": 0.6, "young_caucasian_male": 0.4}, age=0.32, skin=(0.40, 0.24, 0.165), beard=1.0, stubble_tint=(0.03, 0.028, 0.03), root=(0.02, 0.016, 0.015), brow=(0.015, 0.012, 0.012), oily=1.6),
    "sonny": dict(head.LOOKS["earl"], photo={"young_caucasian_male": 1.0}, age=0.05, skin=(0.50, 0.325, 0.25), ruddy=0.6, freckles=1.1, tired=0.3, forehead=0.15, frown=0.1, crow=0.25, under=0.2, laugh=0.35, neck=0.2, beard=0.15,
                  stubble_tint=(0.25, 0.17, 0.10), root=(0.20, 0.12, 0.06), brow=(0.18, 0.11, 0.06)),
}
SKINS = {name: dict(look_, brows=0.36) for name, look_ in SKINS.items()}
EYES = {"carl": (0.13, 0.17, 0.19), "team-earl": barber.EYES["earl"], "frank": (0.10, 0.13, 0.12), "lou": (0.05, 0.028, 0.015), "sonny": (0.10, 0.16, 0.22)}
LINES = {
    "carl": [(0, 0.30), (0.75, 0.30), (0.95, 0.030), (1.18, -0.006), (1.38, -0.018), (1.50, 0.026), (1.85, 0.018), (2.1, -0.024), (3.2, -0.048)],
    "team-earl": barber.LINES["earl"],
    "frank": [(0, 0.074), (0.30, 0.086), (0.62, 0.092), (0.92, 0.040), (1.14, -0.004), (1.38, -0.020), (1.52, 0.024), (1.85, 0.014), (2.1, -0.026), (3.2, -0.050)],
    "lou": [(0, 0.056), (0.45, 0.060), (0.80, 0.046), (1.02, 0.012), (1.18, -0.016), (1.38, -0.030), (1.52, 0.022), (1.85, 0.012), (2.1, -0.030), (3.2, -0.056)],
    "sonny": [(0, 0.062), (0.45, 0.068), (0.80, 0.054), (1.02, 0.018), (1.18, -0.010), (1.38, -0.022), (1.52, 0.024), (1.85, 0.014), (2.1, -0.020), (3.2, -0.044)],
}
BARBERS = {
    "carl": lambda *a: barber.harry(*a, snow=np.array([0.17, 0.14, 0.12])),
    "team-earl": barber.earl,
    "frank": lambda *a: barber.short(*a, (0.075, 0.048, 0.030), tall=0.75, grayer=0.7),
    "lou": lambda *a: barber.short(*a, (0.012, 0.010, 0.010), part=9, tall=1.25, grayer=0.15),
    "sonny": lambda *a: barber.short(*a, (0.200, 0.120, 0.055), tall=1.75, grayer=0.0, oil=0.20),
}


def cut(name):
    def on(fig, scalp, m, rng):
        got = BARBERS[name](fig, scalp, m, rng)
        brow = SKINS[name]["brow"]
        return {**dict(lash=(0.016, 0.012, 0.010), lashes=(80, 0.55, 0.00026), hairs=420, long=0.0088), **(got or {}), "brow": brow}
    return on


def dress(body, fig):
    """A clean undershirt, the team's shirt, and trousers."""
    white = np.array([0.80, 0.79, 0.76])
    neck = body.sk.start("neck_01")[1]
    tee = drape.Piece(body.base, body.pos, outfit.suit(body, bottom=neck - 0.20, top=neck - 0.012, sleeve=0.05), 2)
    tee.points = tee.points + tee.normals * 0.0015
    fig.add("undershirt", body.carry(tee)(1.0), tee.faces, CLOTH, white)
    body.tall = MEN[body.name]["tall"]
    points, faces, piece, raw = told.wear(body, "shirt")
    fine, m, _ = M.smooth(faces, len(points), 1)
    points, faces = m @ points, fine
    edge = M.Mesh(faces).border()
    hem = points[edge][points[edge][:, 1] < body.sk.at["spine_01"][1], 1].max()
    points[:, 1] = np.maximum(points[:, 1], hem)
    outfit.bowling(body, fig, points, faces, piece, raw, NAMES[body.name], MAROON, CREAM, lambda p, dye: (dye * (1 + 0.06 * noise(np.float32(p), 30, 5))[:, None], 0.0))
    points, faces, _, _ = told.wear(body, "trousers")
    fig.add("trousers", points, [f for f in faces if points[f, 1].max() < hem + 0.03], CLOTH, (0.045, 0.045, 0.050))


def ball(at, r, tint):
    points, faces = F.lathe([(r * math.sin(a), -r * math.cos(a)) for a in np.linspace(0.01, math.pi - 0.01, 40)], 72, (0, 1, 0), at)
    return points, faces, ENAMEL, np.array(tint)


def things(name, body):
    """What they hold, in their own place."""
    tall = MEN[name]["tall"]
    if name == "carl":
        yield ball(np.array([0, 0.548, 0.228]) * tall, 0.108, (0.012, 0.012, 0.014))
    if name == "frank":  # second place, most likely
        at = np.array([0, 0.545, 0.215]) * tall
        cup = [(0.001, 0), (0.046, 0), (0.046, 0.030), (0.036, 0.036), (0.012, 0.046), (0.009, 0.075), (0.013, 0.085), (0.035, 0.105), (0.052, 0.140), (0.060, 0.190), (0.063, 0.200), (0.058, 0.200), (0.048, 0.140), (0.001, 0.110)]
        points, faces = F.lathe(cup, 48, (0, 1, 0), at)
        yield points, faces, LEAD, np.array([0.80, 0.72, 0.55])
        for s in (1, -1):
            t = np.linspace(0, 1, 16)
            path = at + np.stack([s * (0.052 + 0.034 * np.sin(np.pi * t)), 0.115 + 0.072 * t, 0 * t], 1)
            points, faces = F.tube(path, 0.0042, 8)
            yield points, faces, LEAD, np.array([0.80, 0.72, 0.55])
    if name == "sonny":  # a pin
        grip = body.sk.at["middle_01_l"] + body.sk.by["hand_l"] @ np.zeros(3)
        f, p = body.sk.palm("l")
        inward = body.sk.by["hand_l"] @ p
        axis = unit(np.array([-0.10, 1, 0.12]))
        shape = [(0.001, 0), (0.026, 0), (0.030, 0.012), (0.057, 0.090), (0.0605, 0.114), (0.055, 0.160), (0.031, 0.225), (0.0235, 0.254), (0.0260, 0.290), (0.0323, 0.343), (0.030, 0.362), (0.018, 0.377), (0.001, 0.381)]
        from scipy.interpolate import PchipInterpolator
        s = np.linspace(0, 1, len(shape))
        fine = np.linspace(0, 1, 70)
        shape = np.stack([PchipInterpolator(s, np.array(shape)[:, k])(fine) for k in (0, 1)], 1)
        points, faces = F.lathe(shape, 40, axis, grip + inward * 0.036 - axis * 0.250)
        color = np.broadcast_to([0.78, 0.76, 0.70], (len(points), 3)).copy()
        up = (points - grip) @ axis + 0.250
        color[((np.abs(up - 0.238) < 0.004) | (np.abs(up - 0.268) < 0.004))] = (0.45, 0.02, 0.02)
        yield points, faces, ENAMEL, color


def enlist(name):
    """Tells the rest of the workshop about him."""
    shape, face = cast.TEAM[name]
    how = dict(MEN[name]["stand"])
    pos = make.human.shaped(head.BASE, shape) * 0.1
    grown = MEN[name]["tall"] / np.ptp(pos[:13380, 1])
    head.LOOKS[name], barber.LINES[name], barber.EYES[name] = SKINS[name], LINES[name], EYES[name]
    barber.BROWS[name] = barber.BROWS["earl"] if name != "sonny" else dict(barber.BROWS["earl"], thick=0.0034)
    barber.CUT[name] = cut(name)
    if name == "carl":
        barber.TOPS[name] = barber.TOPS["harry"]
    outfit.DRESS[name] = dress
    return {**shape, **face}, told.standing(**how), grown


def build(name, quick):
    os.makedirs(make.CACHE, exist_ok=True)
    shape, stand, grown = enlist(name)
    shaped = make.human.shaped
    make.human.shaped = lambda base, shapes: shaped(base, shapes) * grown
    try:
        body = make.Body(name, shape, stand)
    finally:
        make.human.shaped = shaped
    fig = F.Figure()
    make.skeleton(body, fig)
    make.face(body, fig, quick)
    make.hands(body, fig)
    dress(body, fig)
    for points, faces, material, tint in things(name, body):
        fig.add("thing", points, faces, material, tint)
    np.savez(f"{make.CACHE}/team-{name}.npz", eyes=body.rigid(np.array([body.pos[:13380].mean(0)])), parts=np.array(fig.parts, dtype=object), allow_pickle=True)
    print(name, "is ready", flush=True)


# ---------------------------------------------------------------- the picture

def wall():
    """Behind the shoe counter: varnished boards, a rail, and half a sign."""
    fig = F.Figure()

    def box(lo, hi, tint, material=CLOTH):
        lo, hi = np.array(lo, float), np.array(hi, float)
        points = np.array([[(lo, hi)[(k >> a) & 1][a] for a in range(3)] for k in range(8)])
        faces = [[0, 2, 3, 1], [4, 5, 7, 6], [0, 1, 5, 4], [2, 6, 7, 3], [0, 4, 6, 2], [1, 3, 7, 5]]
        flat = np.concatenate([points[f] for f in faces])
        fig.add("box", flat, [[4 * k + j for j in range(4)] for k in range(6)], material, tint)
    rng = np.random.default_rng(5)
    for k in range(-20, 21):
        box((k * 0.125 + 0.002, 0, -0.62), (k * 0.125 + 0.123, 1.55, -0.60), np.array([0.20, 0.115, 0.060]) * rng.uniform(0.8, 1.2), LEATHER)
    box((-3, 1.55, -0.62), (3, 1.60, -0.57), (0.10, 0.055, 0.03), LEATHER)
    box((-3, 1.60, -0.63), (3, 3.0, -0.605), (0.30, 0.34, 0.30))
    surface = outfit.Surface(np.array([[-3, 1, -0.602], [3, 1, -0.602], [3, 3, -0.602], [-3, 3, -0.602]]), [[0, 1, 2, 3]])
    points, faces = outfit.stitch(surface, "New Harken Lanes", -0.95, 1.875, 0.215, slant=0)
    fig.add("sign", points + [0, 0, 0.012], faces, CLOTH, (0.50, 0.05, 0.04))
    return fig.parts


def picture():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.samples, scene.cycles.use_denoising = int(os.environ.get("SAMPLES", 48)), True
    share = float(os.environ.get("SHARE", 1))
    scene.render.resolution_x, scene.render.resolution_y = int(WIDE * share), int(HIGH * share)
    scene.view_settings.view_transform = "Standard"
    world = bpy.data.worlds.new("w")
    scene.world = world
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs[0].default_value = (1.0, 0.85, 0.65, 1)
    world.node_tree.nodes["Background"].inputs[1].default_value = 0.10
    for name in MEN:
        x, z = MEN[name]["at"]
        a = MEN[name]["turn"]
        b = MEN[name]["roll"]
        turn = np.array([[math.cos(b), -math.sin(b), 0], [math.sin(b), math.cos(b), 0], [0, 0, 1]]) @ np.array([[math.cos(a), 0, math.sin(a)], [0, 1, 0], [-math.sin(a), 0, math.cos(a)]])
        parts = list(np.load(f"{make.CACHE}/team-{name}.npz", allow_pickle=True)["parts"])
        for p in parts:
            p["points"], p["normals"] = p["points"] @ turn.T + [x, 0, z], p["normals"] @ turn.T
        look.show(name, parts)
    look.show(None, wall())
    lens = np.array([0.04, 1.42, 4.10])
    look.lamp(lens + [-0.24, 0.26, -0.1], [0, 1.35, 0], 118, 0.07, (1, 1, 1))
    look.lamp([0.5, 2.7, 1.6], [0, 1.2, 0], 26, 1.2, (1, 0.9, 0.75))
    cam = bpy.data.cameras.new("c")
    eye = bpy.data.objects.new("c", cam)
    bpy.context.collection.objects.link(eye)
    scene.camera = eye
    cam.angle = 2 * math.atan(1.02 / np.linalg.norm(lens - [0, 1.42, 0]))
    look.aim(eye, lens, (0.0, 1.415, 0))
    if "CROP" in os.environ:  # a closer look at a part of it
        r = scene.render
        r.use_border = r.use_crop_to_border = True
        r.border_min_x, r.border_max_x, r.border_min_y, r.border_max_y = map(float, os.environ["CROP"].split())
    raw = f"{make.CACHE}/team.png"
    scene.render.filepath = raw
    bpy.ops.render.render(write_still=True)
    develop(raw)


def develop(raw):
    """Black and white, a drugstore print."""
    im = Image.open(raw).convert("RGB")
    a = np.asarray(im, np.float32) / 255
    light = a @ np.array([0.24, 0.62, 0.14], np.float32)
    soft = np.asarray(Image.fromarray((light * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(9)), np.float32) / 255
    blur = lambda g, r: np.asarray(Image.fromarray(np.uint8(np.clip(g, 0, 1) * 255)).filter(ImageFilter.GaussianBlur(r)), np.float32) / 255
    y, x = np.mgrid[-1:1:light.shape[0] * 1j, -1:1:light.shape[1] * 1j]
    sharp = np.clip(1.25 - 0.75 * np.hypot(x, 0.8 * y), 0, 1)
    light = (blur(light, 1.25) * sharp + blur(light, 2.6) * (1 - sharp)) * 1.22  # a box camera: sharp in the middle, and not very
    light = 1 - (1 - light) * (1 - 0.26 * soft ** 2)  # the lens glows a little round anything white
    light = np.where(light > 0.72, 0.72 + 0.25 * np.tanh((light - 0.72) / 0.25), light)
    rng = np.random.default_rng(1955)
    grain = Image.fromarray(np.uint8(np.clip(rng.normal(128, 46, light.shape), 0, 255))).filter(ImageFilter.GaussianBlur(1.0))
    light = light + (np.asarray(grain, np.float32) / 255 - 0.5) * 0.42 * (0.35 + light * (1 - light) * 2.6)
    light = light * (1 - 0.40 * (x ** 2 + 0.7 * y ** 2))
    row, column = np.mgrid[0:light.shape[0], 0:light.shape[1]] / (light.shape[1] / 980)
    crease = np.clip(1.4 - np.abs(column - 926 - 0.06 * row - 1.2 * np.sin(row * 0.11) - 0.8 * np.sin(row * 0.31)), 0, 1) * np.clip((row - 470) / 50, 0, 1)  # a corner that was folded once
    light = light + (0.86 - light) * 0.8 * crease
    light = np.clip(light, 0, 1)
    light = 0.055 + 0.86 * (0.45 * light + 0.55 * light * light * (3 - 2 * light))
    Image.fromarray(np.uint8(np.clip(light, 0, 1) * 255)).save(f"{make.OUT}/team.jpg", quality=86)


if __name__ == "__main__":
    names = [w for w in sys.argv[1:] if not w.startswith("--")]
    for who in names or list(MEN):
        if who == "picture":
            continue
        bpy.ops.wm.read_factory_settings(use_empty=True)
        build(who, "--quick" in sys.argv)
    if not names or "picture" in names:
        picture()
