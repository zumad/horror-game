"""Meshes as plain arrays, and the subdivision that rounds them off.

Subdividing is a matrix, so whatever hangs on the vertices (bones, a blink, a mask) goes through it
the same way as their places do.
"""
import numpy as np
from scipy import sparse


class Mesh:
    def __init__(self, faces, uvs=None):
        self.faces = [list(f) for f in faces]
        self.uvs = uvs  # one array (corners, 2) per face, or None

    def triangles(self):
        out = []
        for f in self.faces:
            for k in range(1, len(f) - 1):
                out.append((f[0], f[k], f[k + 1]))
        return np.array(out, dtype=np.int32)

    def border(self):
        """Vertices on an open edge."""
        count = {}
        for f in self.faces:
            for a, b in zip(f, [*f[1:], f[0]]):
                count[min(a, b), max(a, b)] = count.get((min(a, b), max(a, b)), 0) + 1
        return np.unique([v for e, n in count.items() if n == 1 for v in e])


def pick(faces, count):
    """Renumbers the vertices the faces use. Returns the new faces and the old number of each vertex."""
    used = np.unique(np.concatenate([np.asarray(f) for f in faces]))
    to = np.full(count, -1)
    to[used] = np.arange(len(used))
    return [[int(to[v]) for v in f] for f in faces], used


def subdivide(faces, count, corners=None):
    """Catmull-Clark, once. corners: per face, an array with a row for each corner (texture coordinates).
    Returns new faces, the matrix from old vertices to new ones, and the new corners."""
    edges, edge_faces = {}, []
    for fi, f in enumerate(faces):
        for k in range(len(f)):
            e = (f[k], f[(k + 1) % len(f)])
            key = (min(e), max(e))
            if key not in edges:
                edges[key] = len(edges)
                edge_faces.append([])
            edge_faces[edges[key]].append(fi)
    nf, ne = len(faces), len(edges)
    rows, cols, vals = [], [], []

    def put(r, c, v):
        rows.append(r), cols.append(c), vals.append(v)

    vertex_faces = [[] for _ in range(count)]
    vertex_edges = [[] for _ in range(count)]
    for fi, f in enumerate(faces):
        for v in f:
            vertex_faces[v].append(fi)
            put(count + ne + fi, v, 1 / len(f))
    for (a, b), e in edges.items():
        vertex_edges[a].append((e, b)), vertex_edges[b].append((e, a))
        inside = edge_faces[e]
        if len(inside) == 2:
            put(count + e, a, 0.25), put(count + e, b, 0.25)
            for fi in inside:
                for v in faces[fi]:
                    put(count + e, v, 0.25 / len(faces[fi]))
        else:
            put(count + e, a, 0.5), put(count + e, b, 0.5)
    for v in range(count):
        around = vertex_edges[v]
        rim = [b for e, b in around if len(edge_faces[e]) != 2]
        if not around:
            put(v, v, 1)
        elif rim:
            if len(rim) == 2:
                put(v, v, 0.75), put(v, rim[0], 0.125), put(v, rim[1], 0.125)
            else:
                put(v, v, 1)
        else:
            n = len(around)
            put(v, v, (n - 2) / n)
            for _, b in around:
                put(v, b, 1 / (n * n))
            for fi in vertex_faces[v]:
                for w in faces[fi]:
                    put(v, w, 1 / (n * n * len(faces[fi])))
    matrix = sparse.csr_matrix((vals, (rows, cols)), shape=(count + ne + nf, count))
    out, out_corners = [], []
    for fi, f in enumerate(faces):
        n = len(f)
        e = [edges[(min(f[k], f[(k + 1) % n]), max(f[k], f[(k + 1) % n]))] for k in range(n)]
        if corners is not None:
            c = np.asarray(corners[fi])
            mid, half = c.mean(axis=0), [(c[k] + c[(k + 1) % n]) / 2 for k in range(n)]
        for k in range(n):
            out.append([f[k], count + e[k], count + ne + fi, count + e[k - 1]])
            if corners is not None:
                out_corners.append(np.array([c[k], half[k], mid, half[k - 1]]))
    return out, matrix, out_corners if corners is not None else None


def smooth(faces, count, times, corners=None):
    total = sparse.identity(count, format="csr")
    for _ in range(times):
        faces, m, corners = subdivide(faces, total.shape[0], corners)
        total = m @ total
    return faces, total, corners


def normals(pos, tris):
    a, b, c = pos[tris[:, 0]], pos[tris[:, 1]], pos[tris[:, 2]]
    n = np.cross(b - a, c - a)
    out = np.zeros_like(pos)
    for k in range(3):
        np.add.at(out, tris[:, k], n)
    return out / np.maximum(np.linalg.norm(out, axis=1, keepdims=True), 1e-12)
