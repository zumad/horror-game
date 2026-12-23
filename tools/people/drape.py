"""Clothes: cut from MakeHuman's helper suit, then dropped on the moving body by Blender's cloth solver."""
import bpy
import numpy as np
from scipy import sparse
from scipy.spatial import cKDTree

import human
import mesh as M
import pose


class Piece:
    """A garment in the rest pose: faces over its own vertices, and how those come from the base mesh."""

    def __init__(self, base, pos, faces, fine=2):
        quads, self.used = M.pick([base.faces[f] for f in faces], len(pos))
        self.faces, m, _ = M.smooth(quads, len(self.used), fine)
        self.rows = m  # fine vertices from the used ones
        self.points = m @ pos[self.used]
        self.normals = M.normals(self.points, M.Mesh(self.faces).triangles())

    def weights(self, w):
        return self.rows @ w[self.used]

    def keep(self, mask):
        """Drops the faces with any corner where mask is False."""
        faces = [f for f in self.faces if all(mask[v] for v in f)]
        self.faces, self.used2 = M.pick(faces, len(self.points))
        self.take(self.used2)

    def take(self, index):
        self.points, self.normals, self.rows = self.points[index], self.normals[index], self.rows[index]

    def split(self, mask, side):
        """Cuts the cloth along the vertices in mask; side(face middle) says which half keeps the old ones."""
        twin = {}
        for f in self.faces:
            if side(self.points[f].mean(0)):
                for k, v in enumerate(f):
                    if mask[v]:
                        f[k] = twin.setdefault(v, len(self.points) + len(twin))
        self.take(np.concatenate([np.arange(len(self.points)), np.array(list(twin), int)]))

    def rim(self):
        """Vertices on an open edge."""
        count = {}
        for f in self.faces:
            for k in range(len(f)):
                e = tuple(sorted((f[k], f[(k + 1) % len(f)])))
                count[e] = count.get(e, 0) + 1
        out = np.zeros(len(self.points), bool)
        for (a, b), n in count.items():
            if n == 1:
                out[a] = out[b] = True
        return out

    def even(self, times, mask=None):
        """Smooths places, along the mesh."""
        n = len(self.points)
        a = np.array([(f[k], f[(k + 1) % len(f)]) for f in self.faces for k in range(len(f))])
        g = sparse.csr_matrix((np.ones(2 * len(a)), (np.r_[a[:, 0], a[:, 1]], np.r_[a[:, 1], a[:, 0]])), shape=(n, n))
        g = sparse.diags(1 / np.maximum(np.asarray(g.sum(1)).ravel(), 1)) @ g
        free = ~self.rim() if mask is None else mask
        for _ in range(times):
            self.points[free] += 0.5 * (g @ self.points - self.points)[free]
        self.normals = M.normals(self.points, M.Mesh(self.faces).triangles())


def part(sk, t):
    """The same skeleton, only part of the way from its rest to its pose."""
    out = pose.Skeleton.__new__(pose.Skeleton)
    out.rest, out.parent, out.at, out.by, out.names = sk.rest, sk.parent, {}, {}, []
    out.at["Root"], out.by["Root"] = sk.start("Root") * (1 - t) + sk.at["Root"] * t, np.eye(3)

    def share(r):
        w = np.arccos(np.clip((np.trace(r) - 1) / 2, -1, 1))
        axis = np.array([r[2, 1] - r[1, 2], r[0, 2] - r[2, 0], r[1, 0] - r[0, 1]])
        return np.eye(3) if w < 1e-6 else pose.turn(axis, w * t)

    for bone in sk.names:
        up = sk.parent[bone]
        out.put(bone, out.by[up] @ share(sk.by[up].T @ sk.by[bone]))
    return out


def blender(name, points, faces):
    m = bpy.data.meshes.new(name)
    m.from_pydata([tuple(p) for p in points], [], [tuple(int(v) for v in f) for f in faces])
    m.polygons.foreach_set("use_smooth", [True] * len(m.polygons))
    m.update()
    o = bpy.data.objects.new(name, m)
    bpy.context.collection.objects.link(o)
    return o


def drape(piece, moved, pins, body_faces, body_moved, *, moving=36, still=30, thick=0.004, loose=0.0, stiff=8.0, bend=0.6, mass=0.25, quality=8, self_gap=0.003, air=1.0):
    """moved(t): the garment stuck to the body at t in 0..1, for its start and its pins. body_moved(t): the body.
    pins: 0..1 per vertex. loose: how much bigger than its pattern the cloth is, as a share."""
    scene = bpy.context.scene
    scene.gravity = (0, -9.8, 0)
    scene.frame_start, scene.frame_end = 1, moving + still
    steps = 13
    made = []

    def animated(name, faces, at):
        o = blender(name, at(0.0), faces)
        o.shape_key_add(name="0")
        for k in range(1, steps):
            t = k / (steps - 1)
            key = o.shape_key_add(name=str(k))
            key.data.foreach_set("co", at(t * t * (3 - 2 * t)).astype(np.float32).ravel())
            for j, v in ((k - 1, 0), (k, 1), (k + 1, 0)):
                if j < steps:
                    key.value = v
                    key.keyframe_insert("value", frame=1 + moving * j / (steps - 1))
        for curve in curves(o.data.shape_keys):
            for p in curve.keyframe_points:
                p.interpolation = "LINEAR"
        made.append(o)
        return o

    body = animated("body", body_faces, body_moved)
    hit = body.modifiers.new("hit", "COLLISION")
    body.collision.thickness_outer = thick
    body.collision.thickness_inner = 0.02
    body.collision.damping = 0.6
    body.collision.cloth_friction = 6

    cloth = animated("cloth", piece.faces, moved)
    group = cloth.vertex_groups.new(name="pin")
    for v in np.nonzero(pins > 0)[0]:
        group.add([int(v)], float(pins[v]), "REPLACE")
    c = cloth.modifiers.new("cloth", "CLOTH")
    s = c.settings
    s.quality, s.mass, s.air_damping = quality, mass, air
    s.tension_stiffness = s.compression_stiffness = stiff
    s.shear_stiffness = stiff * 0.4
    s.bending_stiffness = bend
    s.tension_damping = s.compression_damping = 5
    s.vertex_group_mass = "pin"
    s.pin_stiffness = 1
    s.shrink_min = -loose
    c.collision_settings.use_collision = True
    c.collision_settings.collision_quality = 4
    c.collision_settings.distance_min = 0.002
    c.collision_settings.use_self_collision = self_gap > 0
    c.collision_settings.self_distance_min = self_gap
    c.point_cache.frame_end = moving + still
    for f in range(1, moving + still + 1):
        scene.frame_set(f)
    done = cloth.evaluated_get(bpy.context.evaluated_depsgraph_get()).data
    out = np.empty(len(done.vertices) * 3, np.float32)
    done.vertices.foreach_get("co", out)
    for o in made:
        bpy.data.objects.remove(o)
    return out.reshape(-1, 3).astype(float)


def curves(keys):
    action = keys.animation_data.action
    if hasattr(action, "fcurves"):
        return action.fcurves
    return [c for layer in action.layers for strip in layer.strips for bag in strip.channelbags for c in bag.fcurves]


def solid(points, faces, thick, deep=3):
    """Gives cloth a thickness: a band along every open edge, and the inside of it as far as anyone can look in (deep faces)."""
    n = M.normals(points, M.Mesh(faces).triangles())
    count = len(points)
    edges = {}
    for f in faces:
        for k in range(len(f)):
            a, b = f[k], f[(k + 1) % len(f)]
            edges.setdefault((min(a, b), max(a, b)), []).append((a, b))
    rim = [e[0] for e in edges.values() if len(e) == 1]
    near = np.zeros(count, bool)
    near[[v for e in rim for v in e]] = True
    for _ in range(deep):
        for f in [f for f in faces if near[f].any()]:
            near[f] = True
    inside = [[v + count for v in reversed(f)] for f in faces if near[f].all()]
    return np.concatenate([points, points - n * thick]), list(faces) + inside + [[b, a, a + count, b + count] for a, b in rim]
