"""A head: the shaped mesh, its new texture coordinates and its painted skin."""
import bpy
import numpy as np
from PIL import Image
from scipy import ndimage

import human
import mesh as M
import skin

BASE = human.Base()

# How each face looks up close. Colors are linear.
LOOKS = {
    "dot": dict(photo={"old_caucasian_female": 0.55, "middleage_caucasian_female": 0.45}, age=0.60, skin=(0.50, 0.325, 0.245), ruddy=0.45, blush=0.55, freckles=0.6, spots=0.10, tired=0.55, shadow=0.35, forehead=0.75, frown=0.5, crow=1.0, under=1.0,
                laugh=0.55, pucker=0.45, neck=0.8, beard=0, stubble_tint=(0.1, 0.1, 0.1), scalp=0.75, root=(0.075, 0.058, 0.046), lip=(0.290, 0.118, 0.100), lipstick=True, oily=0.8, brow=(0.075, 0.042, 0.028)),
    "earl": dict(photo={"middleage_caucasian_male": 0.6, "old_caucasian_male": 0.4}, age=0.45, skin=(0.42, 0.262, 0.188), ruddy=0.75, blush=0, freckles=0.5, spots=0.05, tired=0.95, shadow=0, forehead=0.85, frown=0.75, crow=0.9, under=0.8,
                 laugh=0.7, pucker=0.15, neck=0.6, beard=0.85, stubble_tint=(0.050, 0.045, 0.045), scalp=0.7, root=(0.045, 0.034, 0.028), lip=(0.40, 0.205, 0.170), lipstick=False, oily=0.95, brow=(0.040, 0.030, 0.024)),
    "harry": dict(bald=True, photo={"old_caucasian_male": 1.0}, age=1.0, skin=(0.485, 0.325, 0.245), ruddy=0.95, blush=0, freckles=0.4, spots=0.85, tired=0.9, shadow=0, forehead=1.0, frown=0.55, crow=1.15, under=1.1,
                  laugh=1.1, pucker=0.75, neck=1.2, beard=0.35, stubble_tint=(0.45, 0.43, 0.41), scalp=0.35, root=(0.40, 0.36, 0.33), lip=(0.43, 0.235, 0.200), lipstick=False, oily=0.9, brow=(0.36, 0.33, 0.30)),
    # Three days wet and two unshaved.
    "howard": dict(brows=0.34, photo={"old_caucasian_male": 0.5, "middleage_caucasian_male": 0.5}, age=0.60, skin=(0.435, 0.312, 0.255), ruddy=0.35, blush=0, freckles=0.3, spots=0.25, tired=1.15, shadow=0.2, forehead=0.95, frown=0.45, crow=0.9, under=1.0,
                   laugh=0.9, pucker=0.35, neck=0.8, beard=1.0, stubble_tint=(0.17, 0.16, 0.155), scalp=0.6, root=(0.085, 0.072, 0.064), lip=(0.35, 0.225, 0.215), lipstick=False, oily=1.5, brow=(0.085, 0.060, 0.045)),
}


def head_faces(pos):
    """Everything above the collarbones."""
    chin = human.joint(pos, BASE, "neck")
    out = []
    for f in BASE.group_faces("body"):
        at = pos[BASE.faces[f]].mean(axis=0)
        if at[1] > chin[1] - 0.045 and abs(at[0]) < 0.115:
            out.append(f)
    return out


def blender_mesh(name, pos, faces, layers):
    m = bpy.data.meshes.new(name)
    m.from_pydata([tuple(p) for p in pos], [], [tuple(int(v) for v in f) for f in faces])
    for layer, corners in layers.items():
        uv = m.uv_layers.new(name=layer)
        uv.data.foreach_set("uv", np.concatenate(corners).astype(np.float32).ravel())
    m.polygons.foreach_set("use_smooth", [True] * len(m.polygons))
    m.update()
    o = bpy.data.objects.new(name, m)
    bpy.context.collection.objects.link(o)
    return o


def plain(name):
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    return mat


def on_face(quads, near, raw):
    """Which corners are the face's own, and not the inside of the mouth behind it: the largest crowd of them."""
    corner = np.concatenate([near[np.asarray(f)] for f in quads])
    middle = np.median(raw[corner], axis=0)
    return corner & (np.abs(raw - middle).max(1) < 0.2)


def make(name, pos, scalp, cache=None):
    """pos: the whole base mesh in meters. scalp(p): how much hair grows there, 0..1."""
    faces = head_faces(pos)
    quads, used = M.pick([BASE.faces[f] for f in faces], len(pos))
    old = [BASE.uv[BASE.face_uvs[f]] for f in faces]
    # Where the old texture had an edge, the new one has a seam.
    first, seams = {}, set()
    for f, corner in zip(quads, old):
        for k in range(len(f)):
            j = (k + 1) % len(f)
            key = (min(f[k], f[j]), max(f[k], f[j]))
            ends = tuple(np.round(corner[[k, j] if f[k] < f[j] else [j, k]].ravel(), 5))
            if first.setdefault(key, ends) != ends:
                seams.add(key)
    flat = blender_mesh(name + "-flat", pos[used], quads, {})
    skin.unwrap(flat, seams)
    raw = np.empty(len(flat.data.loops) * 2, np.float32)
    flat.data.uv_layers["skin"].data.foreach_get("uv", raw)
    raw = raw.reshape(-1, 2)
    # Nobody looks at the back of a neck: most of the picture goes to what is between the brow and the chin.
    eye, chin = human.joint(pos, BASE, "l-eye"), human.joint(pos, BASE, "mouth")[1] - 0.030
    front = pos[used]
    near = (np.abs(front[:, 0]) < 0.050) & (front[:, 1] < eye[1] + 0.036) & (front[:, 1] > chin) & (front[:, 2] > eye[2] - 0.004)
    raw = skin.favor(raw, on_face(quads, near, raw))
    corners, at = [], 0
    for f in quads:
        corners.append(np.hstack([raw[at:at + len(f)], old[len(corners)]]))
        at += len(f)
    bpy.data.objects.remove(flat)

    coarse, half, coarse_corners = M.smooth(quads, len(used), 1, corners)
    fine, matrix, corners = M.smooth(coarse, half.shape[0], 1, coarse_corners)
    matrix = matrix @ half
    points = matrix @ pos[used]
    obj = blender_mesh(name, points, fine, {"skin": [c[:, :2] for c in corners], "old": [c[:, 2:] for c in corners]})
    out = dict(coarse=coarse, coarse_uv=[c[:, :2] for c in coarse_corners], faces=fine, matrix=matrix, used=used, points=points, uv=[c[:, :2] for c in corners], object=obj)
    if cache is None:
        return out

    mat = plain(name)
    obj.data.materials.append(mat)
    obj.data.uv_layers.active = obj.data.uv_layers["skin"]
    p = skin.bake(obj, "POSITION")
    n = skin.bake(obj, "NORMAL")[..., :3] * 2 - 1
    ao = skin.bake(obj, "AO", samples=12)[..., 0]
    masks = {}
    tree = mat.node_tree
    emit = tree.nodes.new("ShaderNodeEmission")
    tree.links.new(emit.outputs[0], tree.nodes["Material Output"].inputs["Surface"])
    where = tree.nodes.new("ShaderNodeUVMap")
    where.uv_map = "old"
    for mask in ("lips", "ears", "face", "inside-mouth"):
        tex = tree.nodes.new("ShaderNodeTexImage")
        tex.image = bpy.data.images.load(f"{human.CORE}/textures/mpfb_{mask}.jpg")
        tex.image.colorspace_settings.name = "Non-Color"
        tree.links.new(where.outputs[0], tex.inputs[0])
        tree.links.new(tex.outputs[0], emit.inputs[0])
        masks[mask] = skin.bake(obj, "EMIT")[..., 0]
    for link in list(emit.inputs[0].links):
        tree.links.remove(link)
    tree.links.new(where.outputs[0], emit.inputs[0])
    masks["old-u"], masks["old-v"] = skin.bake(obj, "EMIT")[..., :2].transpose(2, 0, 1)
    np.savez(cache, p=p[..., :3].astype(np.float32), n=n.astype(np.float32), ao=ao.astype(np.float32), **{f"m_{k}": v.astype(np.float32) for k, v in masks.items()})
    return out


def photograph(which, u, v):
    """A photographed skin (or a mix of them) laid on the head: how each spot differs from the whole, and its fine relief."""
    total = 0
    for name, share in which.items():
        shot = np.asarray(Image.open(f"{human.PHOTO}/skin_{name}.jpg").convert("RGB"), np.float32) / 255
        shot = np.where(shot < 0.04045, shot / 12.92, ((shot + 0.055) / 1.055) ** 2.4)
        size = shot.shape[0]
        at = [np.clip((1 - v) * size - 0.5, 0, size - 1), np.clip(u * size - 0.5, 0, size - 1)]
        total = total + share * np.stack([ndimage.map_coordinates(shot[..., k], at, order=1) for k in range(3)], -1)
    light = total.mean(-1)
    fine = ndimage.gaussian_filter(light, 1.0) - ndimage.gaussian_filter(light, 7)
    return total.astype(np.float32), (fine / np.maximum(ndimage.gaussian_filter(light, 7), 0.02)).astype(np.float32)


def texture(name, head, pos, cache, scalp, brow, out):
    data = np.load(cache)
    p, n, ao = data["p"], data["n"], data["ao"]
    masks = {k[2:]: data[k] for k in data.files if k.startswith("m_")}
    who = dict(LOOKS[name])
    shot, detail = photograph(who["photo"], masks.pop("old-u"), masks.pop("old-v"))
    masks["photo"], masks["detail"] = shot, detail
    masks["scalp"] = scalp(p).astype(np.float32)
    masks["brow"] = brow(p).astype(np.float32)
    rng = np.random.default_rng(7)
    tris = np.array([t for f in head["faces"] for t in ((f[0], f[1], f[2]), (f[0], f[2], f[3]))])
    a, b, c = (head["points"][tris[:, k]] for k in range(3))
    area = np.linalg.norm(np.cross(b - a, c - a), axis=1)

    def scatter(count):
        pick = rng.choice(len(tris), count, p=area / area.sum())
        u, v = rng.random((2, count))
        flip = u + v > 1
        u[flip], v[flip] = 1 - u[flip], 1 - v[flip]
        return a[pick] + (b - a)[pick] * u[:, None] + (c - a)[pick] * v[:, None]
    who["pores"] = scatter(150000)
    who["stubble"] = scatter(110000)
    marks = skin.Marks(pos, BASE)
    color, rough, h = skin.paint_covered(p, n, ao, masks, marks, who)
    gum = masks["inside-mouth"][..., None]
    color = color * (1 - gum) + gum * np.array([0.20, 0.045, 0.04])
    rough = rough * (1 - gum[..., 0]) + 0.25 * gum[..., 0]
    bent = skin.normals(p, n, h)
    rgba = np.concatenate([np.sqrt(color), rough[..., None]], -1)
    Image.fromarray((np.flipud(rgba) * 255 + 0.5).astype(np.uint8)).save(f"{out}/{name}-skin.png")
    Image.fromarray((np.flipud(bent * 0.5 + 0.5) * 255 + 0.5).astype(np.uint8)).save(f"{out}/{name}-relief.png")
    return marks
