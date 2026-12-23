"""Putting a body into a chair, or behind a counter: bones, reach, and skin that follows them."""
import numpy as np

import human

SIDES = {"l": 1.0, "r": -1.0}
FINGERS = ("thumb", "index", "middle", "ring", "pinky")


def unit(v):
    return v / np.linalg.norm(v)


def turn(axis, angle):
    x, y, z = unit(np.asarray(axis, float))
    c, s = np.cos(angle), np.sin(angle)
    k = np.array([[0, -z, y], [z, 0, -x], [-y, x, 0]])
    return np.eye(3) + s * k + (1 - c) * k @ k


def frame(along, side):
    """A rotation whose y runs along the bone and whose x leans to the side."""
    y = unit(along)
    x = unit(side - y * (side @ y))
    return np.stack([x, y, np.cross(x, y)], 1)


def between(a, b):
    """The shortest turn from one direction to another."""
    a, b = unit(a), unit(b)
    axis = np.cross(a, b)
    if np.linalg.norm(axis) < 1e-8:
        return np.eye(3)
    return turn(axis, np.arctan2(np.linalg.norm(axis), a @ b))


def twist(rotation, axis):
    """How much of a rotation is a twist about this axis."""
    w = 1 + np.trace(rotation)
    v = np.array([rotation[2, 1] - rotation[1, 2], rotation[0, 2] - rotation[2, 0], rotation[1, 0] - rotation[0, 1]])
    return 2 * np.arctan2(v @ unit(axis), w)


def reach(start, end, upper, lower, pole):
    way = end - start
    far = np.clip(np.linalg.norm(way), abs(upper - lower) + 0.01, upper + lower - 0.002)
    way = unit(way)
    along = (upper ** 2 - lower ** 2 + far ** 2) / (2 * far)
    side = unit(pole - way * (pole @ way))
    return start + way * along + side * np.sqrt(max(0, upper ** 2 - along ** 2)), start + way * far


class Skeleton:
    """The joints of one body as MakeHuman leaves it, arms out, and then of the same body posed."""

    def __init__(self, base, pos):
        self.rest = {k: (np.array(h), np.array(t)) for k, (h, t, _) in human.bones(pos, base).items()}
        self.parent = {k: p for k, (_, _, p) in human.bones(pos, base).items()}
        self.at, self.by = {}, {}  # where each bone starts now, and the turn that got it there
        self.names = []
        self.held = {}  # side -> what each finger bone does

    def start(self, bone):
        return self.rest[bone][0]

    def put(self, bone, by=None, at=None):
        """Places a bone after its parent. by: its whole turn since the rest pose, or None to go along."""
        up = self.parent[bone]
        if at is None:
            at = self.at[up] + self.by[up] @ (self.start(bone) - self.start(up))
        self.at[bone], self.by[bone] = at, self.by[up] if by is None else by
        if bone not in self.names:
            self.names.append(bone)

    def palm(self, side):
        s = f"_{side}"
        fingers = unit(self.start("middle_01" + s) - self.start("hand" + s))
        across = self.start("index_01" + s) - self.start("pinky_01" + s)
        palm = np.cross(fingers, across) * SIDES[side]
        return fingers, unit(palm - fingers * (palm @ fingers))

    def limb(self, a, b, c, target, pole):
        """Two bones, a and b, so that the start of c is at the target."""
        p, q, r = self.start(a), self.start(b), self.start(c)
        joint, end = reach(self.at[a], np.asarray(target, float), np.linalg.norm(q - p), np.linalg.norm(r - q), np.asarray(pole, float))
        bent = q - (p + (r - p) * ((q - p) @ (r - p)) / ((r - p) @ (r - p)))
        out = joint - (self.at[a] + unit(end - self.at[a]) * ((joint - self.at[a]) @ unit(end - self.at[a])))
        self.put(a, frame(joint - self.at[a], out) @ frame(q - p, bent).T, self.at[a])
        self.put(b, frame(end - joint, out) @ frame(r - q, bent).T, joint)
        return end

    def hand(self, side, wrist, fingers, palm, pole, grip):
        s = f"_{side}"
        end = self.limb("upperarm" + s, "lowerarm" + s, "hand" + s, wrist, pole)
        was_f, was_p = self.palm(side)
        f = unit(np.asarray(fingers, float))
        self.put("hand" + s, frame(f, np.asarray(palm, float)) @ frame(was_f, was_p).T, end)
        self.grip(side, grip)

    def curl(self, side, grip):
        """Each finger bone's own turn, in the hand's rest frame. grip: finger -> (three curls, spread), in degrees."""
        s, out = f"_{side}", {}
        f, p = self.palm(side)
        for finger in FINGERS:
            curls, spread = grip[finger]
            for k, angle in enumerate(curls):
                bone = f"{finger}_0{k + 1}{s}"
                start, tail = self.rest[bone]
                way = unit(tail - start)
                if finger == "thumb":  # it closes across the palm, toward the root of the middle finger
                    toward = self.start("middle_01" + s) + 0.012 * p - self.start("thumb_02" + s)
                    axis = np.cross(way, 0.55 * unit(toward) + 0.8 * p)
                else:
                    axis = np.cross(way, p)
                by = turn(axis, np.radians(angle))
                if k == 0:
                    by = turn(p, np.radians(spread) * SIDES[side]) @ by
                out[bone] = by
        return out

    def grip(self, side, grip):
        self.held[side] = self.curl(side, grip)
        for bone, own in self.held[side].items():
            self.put(bone, self.by[self.parent[bone]] @ own)


def bend(skeleton, weights, pos):
    """Moves points with their bones. weights: bone -> how much of it each point has. Forearms twist along their length."""
    out, total = np.zeros_like(pos), np.zeros(len(pos))
    for _, w, by, at, start in influences(skeleton, weights, pos):
        out += w[:, None] * ((pos - start) @ by.T + at)
        total += w
    return out / np.maximum(total, 1e-9)[:, None]


def influences(sk, weights, pos):
    """(name, weight of every point, turn, place, rest place) for each bone, with the long bones of the arms split."""
    out = []
    for bone in sk.names:
        if bone not in weights or not weights[bone].any():
            continue
        w, by, at, start = weights[bone], sk.by[bone], sk.at[bone], sk.start(bone)
        side = bone[-2:]
        if bone.startswith("lowerarm") and "hand" + side in sk.by:
            end = sk.start("hand" + side)
            axis = unit(end - start)
            angle = twist(by.T @ sk.by["hand" + side], axis)
            t = np.clip((pos - start) @ axis / np.linalg.norm(end - start), 0, 1)
            half, full = by @ turn(axis, angle / 2), by @ turn(axis, angle)
            out.append((bone, w * np.clip(1 - 2 * t, 0, 1), by, at, start))
            out.append(("half" + side, w * (1 - np.abs(2 * t - 1)), half, at, start))
            out.append(("cuff" + side, w * np.clip(2 * t - 1, 0, 1), full, at, start))
        elif bone.startswith("upperarm"):
            end = sk.start("lowerarm" + side)
            axis = unit(end - start)
            up = sk.by["clavicle" + side]
            swing = between(up @ axis, by @ axis) @ up
            t = np.clip((pos - start) @ axis / np.linalg.norm(end - start) * 1.5, 0, 1)
            out.append(("round" + side, w * (1 - t), swing, at, start))
            out.append((bone, w * t, by, at, start))
        else:
            out.append((bone, w, by, at, start))
    return out
