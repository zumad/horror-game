"""How each of them stands or sits in the diner. x, z at the middle of them, y = 0 the floor, facing +z."""
import numpy as np

from pose import Skeleton, turn

X = (1, 0, 0)

# finger -> (curls of its three joints, spread), degrees, on top of how MakeHuman's hand already hangs
FLAT = {"thumb": ((0, 6, 6), 0), "index": ((-14, 4, 2), 3), "middle": ((-12, 6, 3), 0), "ring": ((-10, 8, 4), -3), "pinky": ((-8, 10, 6), -8)}
FOLDED = {"thumb": ((2, 12, 10), 0), "index": ((12, 26, 14), 1), "middle": ((16, 28, 16), 0), "ring": ((18, 30, 18), -1), "pinky": ((20, 32, 20), -2)}
ROUND_MUG = {"thumb": ((4, 10, 12), 0), "index": ((14, 22, 12), 2), "middle": ((18, 24, 14), 0), "ring": ((22, 26, 16), -1), "pinky": ((26, 28, 18), -3)}
HOLD = {"thumb": ((14, 26, 30), 0), "index": ((44, 62, 34), 0), "middle": ((50, 64, 36), 0), "ring": ((54, 64, 38), 0), "pinky": ((58, 62, 40), 0)}
PINCH = {"thumb": ((10, 14, 22), 0), "index": ((34, 40, 22), 0), "middle": ((44, 50, 26), 0), "ring": ((48, 54, 30), 0), "pinky": ((50, 56, 34), -2)}


def torso(sk, hips, pelvis, spine, neck, head, side=0.0):
    """Angles are how far each part leans forward in all, in radians."""
    lean = lambda a, s=0.0: turn((0, 0, 1), s) @ turn(X, a)
    sk.at["Root"], sk.by["Root"] = np.asarray(hips, float) - (sk.start("pelvis") - sk.start("Root")), np.eye(3)
    sk.put("pelvis", lean(pelvis), np.asarray(hips, float))
    sk.put("spine_01", lean(spine[0], side * 0.3))
    sk.put("spine_02", lean(spine[1], side * 0.7))
    sk.put("spine_03", lean(spine[2], side))
    sk.put("neck_01", lean(neck, side * 0.5))
    sk.put("head", lean(head))


def shoulders(sk, drop=0.0, forward=0.0):
    for s, x in (("l", 1), ("r", -1)):
        sk.put(f"clavicle_{s}", sk.by["spine_03"] @ turn((0, 0, 1), -x * drop) @ turn((0, 1, 0), -x * forward))
        sk.put(f"upperarm_{s}")


def leg(sk, side, ankle, pole, toe):
    s = f"_{side}"
    sk.put("thigh" + s)
    end = sk.limb("thigh" + s, "calf" + s, "foot" + s, ankle, pole)
    was = sk.rest["foot" + s][1] - sk.start("foot" + s)
    want = np.asarray(toe, float)
    yaw = np.arctan2(want[0], want[2]) - np.arctan2(was[0], was[2])
    sk.put("foot" + s, turn((0, 1, 0), yaw) @ turn(X, toe[1] if len(toe) > 1 else 0), end)
    sk.put("ball" + s)


def ring(sk):
    """Where it sits on the ring finger of his left hand."""
    a, b = sk.at["ring_01_l"], sk.at["ring_02_l"]
    return a + 0.55 * (b - a)


def pinch(sk, side):
    tips = [sk.at[f"{f}_03_{side}"] + sk.by[f"{f}_03_{side}"] @ (sk.rest[f"{f}_03_{side}"][1] - sk.start(f"{f}_03_{side}")) for f in ("thumb", "index")]
    return (tips[0] + tips[1]) / 2


def dot(base, pos):
    """Behind her counter, one hand flat on it, the other on the coffee pot."""
    sk = Skeleton(base, pos)
    floor = pos[:13380, 1].min()
    hips = sk.start("pelvis") - [0, floor, 0]
    torso(sk, [0, hips[1] - 0.004, -0.045], 0.03, (0.05, 0.10, 0.16), 0.24, 0.02)
    shoulders(sk, 0.10, 0.06)
    for s, x in (("l", 1), ("r", -1)):
        leg(sk, s, [x * 0.085, sk.start("foot_l")[1] - floor, -0.045], [0, 0, 1], (x * 0.15, 0, 1))
    sk.hand("l", [0.115, 0.994, 0.315], [-0.62, -0.05, 1], [0, -1, 0], [0.75, -0.6, -0.35], FLAT)
    sk.hand("r", [-0.235, 1.052, 0.174], [0, 0, 1], [1, 0, 0], [-0.75, -0.6, -0.35], HOLD)
    return sk


def earl(base, pos):
    """On a stool, forearms on the counter, turning a ring he cannot account for."""
    sk = Skeleton(base, pos)
    torso(sk, [0, 0.715, -0.085], 0.10, (0.24, 0.38, 0.52), 0.42, 0.16)
    shoulders(sk, 0.06, 0.16)
    for s, x in (("l", 1), ("r", -1)):
        leg(sk, s, [x * 0.135, 0.255, 0.235], [x * 0.25, 0.3, 1], (x * 0.25, 0.10, 1))
    sk.hand("l", [0.085, 1.000, 0.445], [-0.72, -0.08, 0.62], [0, -1, 0.05], [0.8, -0.6, -0.2], FLAT)
    wrist = np.array([-0.100, 1.060, 0.400])
    for _ in range(4):  # until finger and thumb meet on the ring
        sk.hand("r", wrist, [0.80, -0.16, 0.55], [0.15, -0.8, 0.5], [-0.8, -0.6, -0.2], PINCH)
        wrist = wrist + ring(sk) - pinch(sk, "r")
    return sk


def harry(base, pos):
    """In his booth, both hands round a mug that has been empty a while."""
    sk = Skeleton(base, pos)
    torso(sk, [0, 0.545, -0.055], 0.02, (0.16, 0.34, 0.56), 0.66, 0.16)
    shoulders(sk, 0.10, 0.14)
    for s, x in (("l", 1), ("r", -1)):
        leg(sk, s, [x * 0.10, 0.085, 0.40], [0, 0.4, 1], (x * 0.12, 0, 1))
        sk.hand(s, [x * 0.092, 0.790, 0.335], [-x * 0.14, 0.02, 1.0], [-x, -0.12, 0.05], [x * 0.9, -0.5, -0.3], ROUND_MUG)
    return sk


def howard(base, pos):
    """At the teacher's table, very straight, hands folded, like the best pupil in the class."""
    sk = Skeleton(base, pos)
    torso(sk, [0, 0.545, -0.070], -0.02, (0.02, 0.07, 0.13), 0.14, -0.01)
    shoulders(sk, 0.05, 0.10)
    for s, x in (("l", 1), ("r", -1)):
        leg(sk, s, [x * 0.125, 0.085, 0.30], [x * 0.1, 0.4, 1], (x * 0.12, 0, 1))
    sk.hand("l", [0.098, 0.789, 0.345], [-0.80, -0.06, 0.52], [0.05, -1, 0.05], [0.9, -0.55, -0.35], FOLDED)
    sk.hand("r", [-0.092, 0.812, 0.372], [0.84, -0.13, 0.30], [-0.10, -1, -0.10], [-0.9, -0.55, -0.35], FOLDED)
    return sk


STANCE = {"dot": dot, "earl": earl, "harry": harry, "howard": howard}
COUNTER = {"dot": ((-0.6, 0.965, 0.27), (0.6, 0.965, 0.87)), "earl": ((-0.6, 0.965, 0.33), (0.6, 0.965, 0.93)), "harry": ((-0.6, 0.745, 0.15), (0.6, 0.745, 0.85)), "howard": ((-0.6, 0.745, 0.17), (0.6, 0.745, 0.87))}
