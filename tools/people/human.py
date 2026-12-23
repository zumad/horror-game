"""The MakeHuman base mesh (CC0) and its shape targets, read without MakeHuman.

Everything here is in the game's axes: y up, the face toward +z, the left hand at +x, meters.
"""
import gzip
import json
import os

import numpy as np

DATA = os.environ.get("MPFB_DATA", "/opt/blend/mh/anny/data")
CORE = f"{DATA}/mpfb2"
PHOTO = os.environ.get("SKIN_PHOTOS", "/tmp/npm/ara3d-data/package/assets/textures")  # MakeHuman's photographed skins, CC0


class Base:
    def __init__(self):
        pos, uv, faces, face_uvs, groups = [], [], [], [], {}
        group = None
        for line in open(f"{CORE}/3dobjs/base.obj"):
            part = line.split()
            if not part:
                continue
            if part[0] == "v":
                pos.append([float(x) for x in part[1:4]])
            elif part[0] == "vt":
                uv.append([float(x) for x in part[1:3]])
            elif part[0] == "g":
                group = part[1]
            elif part[0] == "f":
                corner = [c.split("/") for c in part[1:]]
                groups.setdefault(group, []).append(len(faces))
                faces.append([int(c[0]) - 1 for c in corner])
                face_uvs.append([int(c[1]) - 1 for c in corner])
        self.pos = np.array(pos)
        self.uv = np.array(uv)
        self.faces, self.face_uvs, self.groups = faces, face_uvs, groups

    def group_faces(self, *names):
        return [f for n in names for f in self.groups[n]]


def read_target(path):
    opened = gzip.open(path, "rt") if path.endswith(".gz") else open(path)
    where, by = [], []
    for line in opened:
        part = line.split()
        if len(part) < 4 or part[0].startswith("#"):
            continue
        where.append(int(part[0]))
        by.append([float(x) for x in part[1:4]])
    return np.array(where, dtype=int), np.array(by).reshape(-1, 3)


def target(name):
    """name: a path under targets/, or a face unit such as jawOpen."""
    for path in (f"{CORE}/targets/{name}.target.gz", f"{DATA}/faceunits01/targets/faceunits/{name}.target"):
        if os.path.exists(path):
            return read_target(path)
    raise FileNotFoundError(name)


def macro(gender, years, muscle=0.5, weight=0.5, height=0.5):
    """How much of each whole-body target makes a person of this build. gender: 'male' or 'female'."""
    old, grown = np.clip((years - 25) / 65, 0, 1), np.clip((years - 12) / 13, 0, 1)
    ages = {"old": old, "young": grown - old, "child": (1 - grown) * np.clip((years - 1) / 11, 0, 1), "baby": np.clip((12 - years) / 11, 0, 1)}

    def split(v, low, high):  # 0 .. 0.5 .. 1 between three targets
        return {low: max(0.0, 1 - 2 * v), "average" + low[3:]: 1 - abs(2 * v - 1), high: max(0.0, 2 * v - 1)}

    out = {}
    for age, a in ages.items():
        if a <= 0:
            continue
        out[f"macrodetails/caucasian-{gender}-{age}"] = a
        for m, mv in split(muscle, "minmuscle", "maxmuscle").items():
            for w, wv in split(weight, "minweight", "maxweight").items():
                out[f"macrodetails/universal-{gender}-{age}-{m}-{w}"] = a * mv * wv
                tall = "maxheight" if height > 0.5 else "minheight"
                out[f"macrodetails/height/{gender}-{age}-{m}-{w}-{tall}"] = a * mv * wv * abs(2 * height - 1)
    return {k: v for k, v in out.items() if v > 1e-4}


def both(shapes):
    """'eyes/*-eye-bag-incr' stands for the left and the right one."""
    out = {}
    for name, v in shapes.items():
        for full in ([name.replace("*", "l"), name.replace("*", "r")] if "*" in name else [name]):
            out[full] = out.get(full, 0) + v
    return out


def shaped(base, shapes):
    p = base.pos.copy()
    for name, v in both(shapes).items():
        where, by = target(name)
        p[where] += v * by
    return p


def joint(pos, base, name):
    """The middle of one of the little cubes that mark the joints."""
    corners = {v for f in base.groups[f"joint-{name}"] for v in base.faces[f]}
    return pos[sorted(corners)].mean(axis=0)


def weights(rig="game_engine"):
    return json.load(open(f"{CORE}/rigs/standard/weights.{rig}.json"))["weights"]


def bones(pos, base, rig="game_engine"):
    """name -> (head, tail, parent)"""
    out = {}
    data = json.load(open(f"{CORE}/rigs/standard/rig.{rig}.json"))
    for name, b in data.get("bones", data).items():
        ends = []
        for end in ("head", "tail"):
            e = b[end]
            if e["strategy"] == "CUBE":
                ends.append(joint(pos, base, e["cube_name"][len("joint-"):]))
            elif e["strategy"] == "VERTEX":
                ends.append(pos[e["vertex_index"]])
            elif e["strategy"] == "MEAN":
                ends.append(pos[e["vertex_indices"]].mean(axis=0))
            else:
                x, y, z = e["default_position"]
                ends.append(np.array([x, z, -y]) * 10)
        out[name] = (ends[0], ends[1], b.get("parent") or None)
    return out
