"""Howard's watch, open: the picture he keeps in it, and what is cut in the lid.

    python watch.py [--quick] [helen] [portrait] [picture]

Makes Helen like the people in make.py and has her sit for a portrait in 1938. Then that goes in the
back of a steel watch, and the watch on a wet table under a flashlight. Writes assets/people/watch.jpg.
"""
import math
import os
import sys

import bpy
import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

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
from figure import CLOTH, ENAMEL, LEAD, unit
from skin import noise

WIDE, HIGH = 1470, 900
FONTS = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../assets/fonts")
STEEL = np.array([0.50, 0.50, 0.49])

SKIN = dict(photo={"young_caucasian_female": 0.6, "middleage_caucasian_female": 0.4}, age=0.10, skin=(0.62, 0.42, 0.34), ruddy=0.25, blush=0.35, freckles=0.5, spots=0.0, tired=0.35, shadow=0.25, forehead=0.15, frown=0.12, crow=0.35, under=0.25,
            laugh=0.35, pucker=0.1, neck=0.2, beard=0, stubble_tint=(0.1, 0.1, 0.1), scalp=0.75, root=(0.12, 0.075, 0.045), lip=(0.38, 0.095, 0.085), lipstick=True, oily=0.8, brow=(0.070, 0.042, 0.026))


def hair(fig, scalp, m, rng):
    """Set for the occasion, in waves off the face, and rolled at the neck."""
    brown = np.array([0.120, 0.068, 0.036])
    barber.waves(fig, scalp, m, rng, lambda n: brown * rng.uniform(0.8, 1.35, (n, 1)), low=2, fine=7)
    return dict(brow=SKIN["brow"], lash=(0.016, 0.012, 0.010), lashes=(105, 0.75, 0.00026), hairs=230, long=0.0062)


def dress(body, fig):
    """A dark dress with a white collar, and a small pin."""
    body.tall = 1.66
    points, faces, piece, raw = told.wear(body, "bodice")
    dye = lambda p: np.array([0.030, 0.036, 0.058]) * (1 + 0.10 * noise(np.float32(p), 40, 5))[:, None]
    solid, sides = drape.solid(points, faces, 0.002)
    fig.add("dress", solid, sides, CLOTH, dye(solid))
    whole = outfit.Surface(points, faces)
    ring, outward = outfit.around_neck(body, body.neckline(piece, raw), 96)
    p, f = outfit.collar(body, ring, outward, whole, stand=(0.002, 0.012), fall=(0.060, 0.046), gap=0.004, open=0.012, splay=0.55, point=0.012)
    fig.add("collar", p, f, CLOTH, (0.78, 0.76, 0.70))
    at, n = whole.front(0.0, ring[0][1] - 0.012)
    p, f = F.lathe([(0.0001, 0.0045), (0.004, 0.0040), (0.008, 0.002), (0.0085, 0)], 24, n, at + n * 0.006)
    fig.add("pin", p, f, LEAD, (0.75, 0.62, 0.40))


def helen(quick):
    os.makedirs(make.CACHE, exist_ok=True)
    head.LOOKS["helen"], barber.EYES["helen"], barber.CUT["helen"] = SKIN, (0.085, 0.115, 0.130), hair
    barber.LINES["helen"] = [(0, 0.064), (0.5, 0.066), (0.9, 0.046), (1.15, 0.006), (1.45, -0.014), (1.7, -0.030), (3.2, -0.058)]
    barber.BROWS["helen"] = dict(shape=[(0.0125, 0.0165), (0.021, 0.0205), (0.032, 0.0228), (0.044, 0.0170)], thick=0.0019, uneven=0.0003)
    stand = told.standing(neck=0.12, head=-0.02, tilt=0.09, twist=0.16, out=0.03)
    body = make.Body("helen", {**cast.HELEN, **cast.smile(0.62, squint=0.25)}, stand)
    fig = F.Figure()
    make.skeleton(body, fig)
    make.face(body, fig, quick)
    dress(body, fig)
    eyes = (fig.bones[fig.index["eye_l"]][2] + fig.bones[fig.index["eye_r"]][2]) / 2
    np.savez(f"{make.CACHE}/helen.npz", eyes=eyes, parts=np.array(fig.parts, dtype=object), allow_pickle=True)


def stage(samples, wide, high, sky, much):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.samples, scene.cycles.use_denoising = int(os.environ.get("SAMPLES", samples)), True
    share = float(os.environ.get("SHARE", 1))
    scene.render.resolution_x, scene.render.resolution_y = int(wide * share), int(high * share)
    scene.view_settings.view_transform = "Standard"
    world = bpy.data.worlds.new("w")
    scene.world = world
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs[0].default_value = (*sky, 1)
    world.node_tree.nodes["Background"].inputs[1].default_value = much
    return scene


def camera(scene, at, to, wide):
    cam = bpy.data.cameras.new("c")
    cam.clip_start, cam.angle = 0.005, wide
    eye = bpy.data.objects.new("c", cam)
    bpy.context.collection.objects.link(eye)
    scene.camera = eye
    look.aim(eye, at, to)
    return eye


def portrait():
    """A studio in Worcester: one big soft light, a painted cloth behind her."""
    made = np.load(f"{make.CACHE}/helen.npz", allow_pickle=True)
    eyes = made["eyes"]
    scene = stage(40, 640, 640, (0.9, 0.95, 1.0), 0.16)
    look.show("helen", list(made["parts"]))
    look.show(None, [dict(name="cloth", material=CLOTH, points=np.array([[-2, -1, -1.1], [2, -1, -1.1], [2, 3, -1.1], [-2, 3, -1.1]], float), tris=np.array([[0, 1, 2], [0, 2, 3]]),
                          normals=np.tile([0, 0, 1.0], (4, 1)), uv=np.zeros((4, 2)), tint=np.full((4, 3), 0.17))])
    look.lamp(eyes + [-0.85, 0.75, 1.05], eyes + [0, -0.05, 0], 17, 0.55, (1, 1, 1))
    look.lamp(eyes + [1.1, 0.0, 0.8], eyes, 3.2, 0.8, (1, 1, 1))
    look.lamp(eyes + [0.55, 0.75, -0.75], eyes + [0, 0.05, 0], 14, 0.20, (1, 1, 1))
    look.lamp(eyes + [0.0, -0.5, -0.5], eyes + [0.1, 0.1, -1.5], 5, 0.3, (1, 1, 1))
    camera(scene, eyes + [0.10, 0.03, 1.65], eyes + [0.0, -0.046, 0], math.radians(12.2))
    raw = f"{make.CACHE}/helen.png"
    scene.render.filepath = raw
    bpy.ops.render.render(write_still=True)
    a = np.asarray(Image.open(raw).convert("RGB"), np.float32) / 255
    light = np.clip(a @ np.array([0.20, 0.62, 0.18], np.float32), 0, 1)
    soft = np.asarray(Image.fromarray(np.uint8(light * 255)).filter(ImageFilter.GaussianBlur(7)), np.float32) / 255
    light = np.clip(1.22 * (0.80 * light + 0.20 * soft), 0, 1)  # that was the fashion
    light = 0.07 + 0.86 * light * (0.55 + 0.45 * light * (3 - 2 * light) / np.maximum(light, 1e-3) * 1.0).clip(0, 1.25)
    grain = np.asarray(Image.fromarray(np.uint8(np.clip(np.random.default_rng(1938).normal(128, 36, light.shape), 0, 255))).filter(ImageFilter.GaussianBlur(0.7)), np.float32) / 255 - 0.5
    light = np.clip(light + 0.06 * grain, 0, 1)[..., None]
    paper = light * np.array([1.0, 0.955, 0.86]) + (1 - light) * np.array([0.045, 0.030, 0.020])
    Image.fromarray(np.uint8(np.clip(paper, 0, 1) * 255)).save(f"{make.CACHE}/helen-print.png")


# ---------------------------------------------------------------- the watch

def engraving(size=1400):
    """Two pictures of the inside of the lid: how deep it is cut (white: not at all), and how dark."""
    im = Image.new("L", (size, size), 255)
    draw = ImageDraw.Draw(im)
    c = size / 2
    name = ImageFont.truetype(f"{FONTS}/CrimsonTextItalic.ttf", int(size * 0.215))
    years = ImageFont.truetype(f"{FONTS}/CrimsonText.ttf", int(size * 0.092))
    draw.text((c, c - size * 0.050), "Helen", 0, name, anchor="ms")
    draw.text((c, c + size * 0.135), "1909 to 1953", 0, years, anchor="ms")
    # The flourish under her name, one stroke with a loop in it. Someone paid extra.
    t = np.linspace(0, 1, 500)
    x = c + size * (-0.21 + 0.42 * t + 0.035 * np.sin(2 * np.pi * t * 2))
    y = c + size * (0.005 + 0.011 * np.sin(2 * np.pi * t * 2 + 1.2))
    for k in range(499):
        w = size * (0.0011 + 0.0030 * abs(math.sin(math.pi * t[k] * 2)))
        draw.ellipse((x[k] - w, y[k] - w, x[k] + w, y[k] + w), fill=0)
    for r in (0.435, 0.449):
        draw.ellipse((c - size * r, c - size * r, c + size * r, c + size * r), outline=0, width=int(size * 0.0035))
    for k in range(120):
        a = 2 * math.pi * k / 120
        draw.line((c + size * 0.437 * math.cos(a), c + size * 0.437 * math.sin(a), c + size * 0.447 * math.cos(a + 0.05), c + size * 0.447 * math.sin(a + 0.05)), fill=60, width=3)
    path = f"{make.CACHE}/lid.png"
    im.filter(ImageFilter.GaussianBlur(1.6)).save(path)
    return path


def material(name, tint, rough, metal=0.0, coat=0.0):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    b = m.node_tree.nodes["Principled BSDF"]
    b.inputs["Base Color"].default_value = (*tint, 1)
    b.inputs["Roughness"].default_value, b.inputs["Metallic"].default_value, b.inputs["Coat Weight"].default_value = rough, metal, coat
    return m


def add(name, points, faces, m, flat=False):
    """uv: straight down on it, one unit across the piece."""
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata([tuple(p) for p in points], [], [tuple(int(v) for v in f) for f in faces])
    span = np.ptp(points[:, [0, 2]], axis=0).max()
    mid = (points[:, [0, 2]].max(0) + points[:, [0, 2]].min(0)) / 2
    layer = mesh.uv_layers.new(name="uv")
    for loop in mesh.loops:
        p = points[loop.vertex_index]
        layer.data[loop.index].uv = (0.5 + (p[0] - mid[0]) / span, 0.5 - (p[2] - mid[1]) / span)
    mesh.polygons.foreach_set("use_smooth", [not flat] * len(mesh.polygons))
    mesh.materials.append(m)
    mesh.update()
    o = bpy.data.objects.new(name, mesh)
    bpy.context.collection.objects.link(o)
    return o


def node(m, kind, **values):
    n = m.node_tree.nodes.new(kind)
    for k, v in values.items():
        if k.startswith("_"):
            setattr(n, k[1:], v)
        else:
            n.inputs[k.replace("_", " ")].default_value = v
    return n


def scratched(m, cut=None):
    """Steel that has been in a pocket: fine scratches every way, and what is cut in it."""
    t = m.node_tree
    b = t.nodes["Principled BSDF"]
    where = node(m, "ShaderNodeTexCoord")
    ways = []
    for k, turn in enumerate((0.3, 1.5, 2.4)):
        go = node(m, "ShaderNodeMapping", Rotation=(0, turn, 0), Scale=(260, 1, 5200))
        fine = node(m, "ShaderNodeTexNoise", Scale=1.0, Detail=2.0)
        t.links.new(where.outputs["Object"], go.inputs[0]), t.links.new(go.outputs[0], fine.inputs["Vector"])
        ways.append(fine.outputs[0])
    both = node(m, "ShaderNodeMath", _operation="MAXIMUM")
    t.links.new(ways[0], both.inputs[0]), t.links.new(ways[1], both.inputs[1])
    all_ = node(m, "ShaderNodeMath", _operation="MAXIMUM")
    t.links.new(both.outputs[0], all_.inputs[0]), t.links.new(ways[2], all_.inputs[1])
    bend = node(m, "ShaderNodeBump", Strength=0.12, Distance=0.0002)
    t.links.new(all_.outputs[0], bend.inputs["Height"])
    stain = node(m, "ShaderNodeTexNoise", Scale=190.0, Detail=5.0)
    t.links.new(where.outputs["Object"], stain.inputs["Vector"])
    rough = node(m, "ShaderNodeMapRange", From_Min=0.35, From_Max=0.7, To_Min=0.24, To_Max=0.44)
    t.links.new(stain.outputs[0], rough.inputs["Value"]), t.links.new(rough.outputs[0], b.inputs["Roughness"])
    last = bend
    if cut:
        uv = node(m, "ShaderNodeUVMap")
        tex = node(m, "ShaderNodeTexImage")
        tex.image = bpy.data.images.load(cut)
        tex.image.colorspace_settings.name = "Non-Color"
        t.links.new(uv.outputs[0], tex.inputs[0])
        groove = node(m, "ShaderNodeBump", Strength=1.0, Distance=0.00022)
        t.links.new(tex.outputs[0], groove.inputs["Height"]), t.links.new(bend.outputs[0], groove.inputs["Normal"])
        mix = node(m, "ShaderNodeMix", _data_type="RGBA")
        mix.inputs[6].default_value, mix.inputs[7].default_value = (0.022, 0.020, 0.018, 1), tuple(b.inputs["Base Color"].default_value)
        t.links.new(tex.outputs[0], mix.inputs[0]), t.links.new(mix.outputs[2], b.inputs["Base Color"])
        last = groove
    t.links.new(last.outputs[0], b.inputs["Normal"])


def turned(o, at, tilt=0.0, spin=0.0):
    from mathutils import Matrix
    o.matrix_world = Matrix.Translation(at) @ Matrix.Rotation(spin, 4, "Y") @ Matrix.Rotation(tilt, 4, "Z")


def picture():
    scene = stage(64, WIDE, HIGH, (0.45, 0.60, 0.70), 0.05)
    r = 0.0262
    steel = material("steel", STEEL, 0.3, 1.0)
    scratched(steel)
    lid = material("lid", STEEL * 1.05, 0.3, 1.0)
    scratched(lid, engraving())
    # The case lies on its face with the back open. It opens to the left, and lies almost flat.
    case = F.lathe([(0.0001, 0.0), (r * 0.80, 0.0), (r * 0.97, 0.0014), (r * 1.02, 0.0042), (r * 1.00, 0.0072), (r * 0.965, 0.0080), (r * 0.935, 0.0078), (r * 0.925, 0.0070), (r * 0.90, 0.0068), (0.0001, 0.0068)], 160)
    turned(add("case", *case, steel), (0.0284, 0, 0))
    inside = F.lathe([(r * 1.005, 0.0), (r * 1.01, 0.0010), (r * 0.985, 0.0018), (r * 0.955, 0.0017), (r * 0.94, 0.0004), (r * 0.90, -0.0010), (r * 0.70, -0.0016), (0.0001, -0.0018)], 160)
    turned(add("lid", *inside, lid), (-0.0274, 0.0060, 0.0), -0.10, 0.0)
    for k in range(5):  # the hinge
        p, f = F.lathe([(0.0001, 0), (0.0013, 0), (0.0013, 0.0024), (0.0001, 0.0024)], 20, (0, 0, 1), (0, 0, -0.0063 + 0.0026 * k))
        add("hinge", p, f, steel).location = (0.0006, 0.0070, 0)
    # At the top the stem, the crown, the bow, and the chain it hangs by.
    top = np.array([0.0284, 0.0042, -r])
    p, f = F.lathe([(0.0001, -0.001), (0.0032, -0.001), (0.0030, 0.0042), (0.0046, 0.0046), (0.0050, 0.0056), (0.0050, 0.0090), (0.0044, 0.0100), (0.0001, 0.0104)], 48, (0, 0, -1), top)
    a = np.arctan2(p[:, 1] - top[1], p[:, 0] - top[0])
    ridge = np.hypot(p[:, 0] - top[0], p[:, 1] - top[1]) > 0.0045
    p[:, :2] = np.where(ridge[:, None], top[:2] + (p[:, :2] - top[:2]) * (1 + 0.05 * np.cos(24 * a))[:, None], p[:, :2])
    add("crown", p, f, steel)
    t = np.linspace(-2.3, 2.3, 60)
    bow = np.stack([0.0088 * np.sin(t), 0 * t, -0.0062 - 0.0088 * np.cos(t)], 1) + top
    add("bow", *F.tube(bow, 0.00115, 14), steel)
    t = np.linspace(0, 1, 38)
    way = np.stack([0.0284 + 0.002 + 0.055 * t ** 1.4 + 0.004 * np.sin(6 * t), 0.0016 + 0.003 * (1 - t) ** 6, -r - 0.0152 - 0.045 * t + 0.010 * np.sin(4.5 * t)], 1)
    for k in range(37):
        d, up = unit(way[k + 1] - way[k]), np.array([0, 1.0, 0])
        side = unit(np.cross(d, up)) if k % 2 else up
        s = np.linspace(0, 2 * np.pi, 25)[:-1]
        link = way[k] + 0.0019 * np.cos(s)[:, None] * d + 0.00095 * np.sin(s)[:, None] * side
        p, f = F.tube(np.r_[link, link[:1]], 0.00036, 8)
        add("link", p, f, steel)
    # Her picture, cut round with nail scissors, and not quite round.
    s = np.linspace(0, 2 * np.pi, 97)[:-1]
    edge = r * 0.872 * (1 - 0.010 * np.abs(np.sin(s * 5.5 + 0.4)) - 0.006 * np.sin(s * 3))
    rings = [np.stack([edge * q * np.cos(s), 0.0070 + 0.00035 * q ** 6 * (1 + np.sin(s * 2 + 1)), edge * q * np.sin(s)], 1) for q in (0.0001, 0.3, 0.6, 0.8, 0.92, 1.0)]
    paper = material("print", (1, 1, 1), 0.34, 0.0, 0.25)
    uv, tex = node(paper, "ShaderNodeUVMap"), node(paper, "ShaderNodeTexImage")
    tex.image = bpy.data.images.load(f"{make.CACHE}/helen-print.png")
    paper.node_tree.links.new(uv.outputs[0], tex.inputs[0]), paper.node_tree.links.new(tex.outputs[0], paper.node_tree.nodes["Principled BSDF"].inputs["Base Color"])
    add("print", np.concatenate(rings), [f[::-1] for f in F.grid(6, 96, True)], paper).location = (0.0284, 0, 0)
    # The teacher's table, thirty years under.
    wood = material("wood", (0.05, 0.03, 0.02), 0.5, 0.0, 0.0)
    t = wood.node_tree
    where = node(wood, "ShaderNodeTexCoord")
    go = node(wood, "ShaderNodeMapping", Scale=(9, 1, 110))
    grain = node(wood, "ShaderNodeTexNoise", Scale=1.0, Detail=7.0, Roughness=0.62, Distortion=0.6)
    ramp = node(wood, "ShaderNodeValToRGB")
    ramp.color_ramp.elements[0].position, ramp.color_ramp.elements[0].color = 0.36, (0.010, 0.0065, 0.0045, 1)
    ramp.color_ramp.elements[1].position, ramp.color_ramp.elements[1].color = 0.70, (0.085, 0.055, 0.036, 1)
    t.links.new(where.outputs["Object"], go.inputs[0]), t.links.new(go.outputs[0], grain.inputs["Vector"]), t.links.new(grain.outputs[0], ramp.inputs[0])
    t.links.new(ramp.outputs[0], t.nodes["Principled BSDF"].inputs["Base Color"])
    wet = node(wood, "ShaderNodeTexNoise", Scale=38.0, Detail=3.0)
    shine = node(wood, "ShaderNodeMapRange", From_Min=0.44, From_Max=0.56, To_Min=0.10, To_Max=0.62)
    t.links.new(where.outputs["Object"], wet.inputs["Vector"]), t.links.new(wet.outputs[0], shine.inputs["Value"]), t.links.new(shine.outputs[0], t.nodes["Principled BSDF"].inputs["Roughness"])
    bump = node(wood, "ShaderNodeBump", Strength=0.7, Distance=0.0006)
    t.links.new(grain.outputs[0], bump.inputs["Height"]), t.links.new(bump.outputs[0], t.nodes["Principled BSDF"].inputs["Normal"])
    s = 0.4
    add("table", np.array([[-s, 0, -s], [s, 0, -s], [s, 0, s], [-s, 0, s]]), [[3, 2, 1, 0]], wood, True)
    rng = np.random.default_rng(1953)
    silt = material("silt", (0.10, 0.085, 0.065), 0.8)
    points, faces = F.lathe([(0.0001, 0), (0.8, 0.0), (1.0, 0.35), (0.6, 0.75), (0.0001, 0.9)], 7)
    for _ in range(330):
        x, z = rng.uniform(-0.085, 0.085), rng.uniform(-0.055, 0.055)
        if min(math.hypot(x - 0.0284, z), math.hypot(x + 0.0274, z)) < 0.0275:
            continue
        add("silt", points * rng.uniform(0.00010, 0.00042) * rng.uniform(0.7, 1.3, 3) + [x, 0, z], faces, silt)
    water = material("water", (1, 1, 1), 0.02)
    water.node_tree.nodes["Principled BSDF"].inputs["Transmission Weight"].default_value = 1.0
    water.node_tree.nodes["Principled BSDF"].inputs["IOR"].default_value = 1.33
    points, faces = F.lathe([(1.0, 0.0), (1.02, 0.12), (0.93, 0.32), (0.72, 0.50), (0.38, 0.62), (0.0001, 0.66)], 40)
    for _ in range(46):
        x, z = rng.uniform(-0.08, 0.08), rng.uniform(-0.05, 0.05)
        if min(math.hypot(x - 0.0284, z), math.hypot(x + 0.0274, z)) > 0.0295:
            add("drop", points * rng.uniform(0.0005, 0.0021) * [rng.uniform(0.8, 1.2), 1, rng.uniform(0.8, 1.2)] + [x, 0, z], faces, water)
    # His flashlight, and a little of the night.
    look.lamp((-0.02, 0.36, 0.30), (0.004, 0, 0), 0.62, 0.045, (1.0, 0.86, 0.66))
    look.lamp((-0.30, 0.22, -0.26), (-0.02, 0, 0), 0.22, 0.25, (0.55, 0.72, 0.85))
    look.lamp((-0.06, 0.42, -0.10), (-0.03, 0, 0), 0.22, 0.12, (1.0, 0.90, 0.78))
    eye = camera(scene, (0.0, 0.225, 0.062), (0.0, 0, -0.003), math.radians(38))
    eye.data.dof.use_dof, eye.data.dof.focus_distance, eye.data.dof.aperture_fstop = True, 0.2285, 4.0
    raw = f"{make.CACHE}/watch.png"
    scene.render.filepath = raw
    bpy.ops.render.render(write_still=True)
    a = np.asarray(Image.open(raw).convert("RGB"), np.float32) / 255
    y, x = np.mgrid[-1:1:a.shape[0] * 1j, -1:1:a.shape[1] * 1j]
    a = a * (1 - 0.45 * np.clip(x ** 2 + 0.7 * y ** 2 - 0.25, 0, 1))[..., None]
    Image.fromarray(np.uint8(np.clip(a, 0, 1) * 255)).save(f"{make.OUT}/watch.jpg", quality=88)


if __name__ == "__main__":
    words = [w for w in sys.argv[1:] if not w.startswith("--")] or ["helen", "portrait", "picture"]
    if "helen" in words:
        bpy.ops.wm.read_factory_settings(use_empty=True)
        helen("--quick" in sys.argv)
    if "portrait" in words:
        portrait()
    if "picture" in words:
        picture()
