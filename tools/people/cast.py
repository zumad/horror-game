"""Who is who: the shape of each person, in MakeHuman's targets."""
from human import macro

DOT = {
    **macro("female", 62, muscle=0.40, weight=0.56, height=0.42),
    # A soft, kind, tired face that smiles for a living.
    "head/head-round": 0.15, "head/head-oval": 0.25, "head/head-fat-incr": 0.18, "head/head-age-incr": 0.45,
    "head/head-scale-depth-incr": 0.2, "head/head-scale-horiz-decr": 0.15,
    "forehead/forehead-scale-vert-decr": 0.25, "forehead/forehead-temple-decr": 0.2,
    "cheek/*-cheek-volume-incr": 0.12, "cheek/*-cheek-bones-incr": 0.5, "cheek/*-cheek-trans-down": 0.25,
    "chin/chin-width-decr": 0.35, "chin/chin-prominent-incr": 0.2, "chin/chin-height-incr": 0.15, "neck/neck-double-incr": 0.35,
    "eyes/*-eye-scale-incr": 0.35, "eyes/*-eye-bag-incr": 0.45, "eyes/*-eye-corner2-down": 0.4,
    "eyes/*-eye-eyefold-down": 0.4, "eyes/*-eye-height2-incr": 0.2,
    "eyebrows/eyebrows-trans-up": 0.35, "eyebrows/eyebrows-angle-down": 0.25,
    "nose/nose-point-up": 0.15, "nose/nose-width1-decr": 0.2, "nose/nose-width3-incr": 0.1, "nose/nose-volume-decr": 0.15, "nose/nose-hump-incr": 0.15,
    "mouth/mouth-scale-horiz-incr": 0.3, "mouth/mouth-laugh-lines-in": 0.35, "mouth/mouth-dimples-in": 0.3,
    "mouth/mouth-lowerlip-volume-incr": 0.35, "mouth/mouth-upperlip-volume-incr": 0.2, "mouth/mouth-angles-up": 0.15,
    "ears/*-ear-scale-decr": 0.35, "ears/*-ear-wing-decr": 0.4,
    "asym/asym-brown-1-l": 0.3, "asym/asym-mouth-1-r": 0.25, "asym/asym-nose-1-l": 0.25, "asym/asym-eye-1-r": 0.25,
}

EARL = {
    **macro("male", 45, muscle=0.58, weight=0.55, height=0.56),
    # Works outdoors, sleeps badly, does not know why.
    "head/head-rectangular": 0.15, "head/head-age-incr": 0.35, "head/head-scale-depth-incr": 0.2,
    "forehead/forehead-scale-vert-decr": 0.3, "forehead/forehead-trans-backward": 0.25,
    "eyebrows/eyebrows-trans-down": 0.35, "eyebrows/eyebrows-trans-forward": 0.35, "eyebrows/eyebrows-angle-down": 0.3,
    "eyes/*-eye-bag-incr": 0.5, "eyes/*-eye-corner2-down": 0.4, "eyes/*-eye-eyefold-down": 0.4, "eyes/*-eye-scale-incr": 0.1,
    "nose/nose-hump-incr": 0.4, "nose/nose-width1-incr": 0.35, "nose/nose-width3-incr": 0.3, "nose/nose-point-down": 0.15,
    "cheek/*-cheek-bones-incr": 0.35, "cheek/*-cheek-inner-decr": 0.35, "cheek/*-cheek-volume-decr": 0.25,
    "chin/chin-prominent-incr": 0.2, "chin/chin-cleft-incr": 0.4, "chin/chin-bones-incr": 0.15, "chin/chin-width-incr": 0.1,
    "mouth/mouth-laugh-lines-in": 0.5, "mouth/mouth-upperlip-volume-decr": 0.25, "mouth/mouth-scale-horiz-incr": 0.2, "mouth/mouth-angles-up": 0.1,
    "neck/neck-scale-horiz-incr": 0.15, "ears/*-ear-wing-incr": 0.3,
    "asym/asym-nose-2-r": 0.45, "asym/asym-brown-2-r": 0.35, "asym/asym-jaw-1-l": 0.35, "asym/asym-mouth-2-l": 0.3, "asym/asym-eye-3-l": 0.3,
}

HARRY = {
    **macro("male", 82, muscle=0.35, weight=0.42, height=0.48),
    # In his seventies, and pleased about something he could not tell you.
    "head/head-age-incr": 0.45, "head/head-oval": 0.4, "head/head-scale-horiz-decr": 0.25, "head/head-fat-decr": 0.35,
    "forehead/forehead-scale-vert-incr": 0.15, "forehead/forehead-temple-decr": 0.45,
    "eyebrows/eyebrows-trans-forward": 0.3, "eyebrows/eyebrows-angle-down": 0.45,
    "eyes/*-eye-bag-incr": 0.65, "eyes/*-eye-corner2-down": 0.4, "eyes/*-eye-eyefold-down": 0.55, "eyes/*-eye-push1-in": 0.15,
    "nose/nose-scale-vert-incr": 0.3, "nose/nose-volume-incr": 0.3, "nose/nose-hump-incr": 0.35, "nose/nose-point-down": 0.4, "nose/nose-nostrils-width-incr": 0.3,
    "cheek/*-cheek-volume-decr": 0.45, "cheek/*-cheek-bones-incr": 0.45,
    "chin/chin-prominent-incr": 0.3, "chin/chin-width-decr": 0.15,
    "mouth/mouth-upperlip-volume-decr": 0.5, "mouth/mouth-lowerlip-volume-decr": 0.3, "mouth/mouth-laugh-lines-in": 0.6, "mouth/mouth-angles-up": 0.25,
    "ears/*-ear-scale-incr": 0.6, "ears/*-ear-lobe-incr": 0.7, "ears/*-ear-wing-incr": 0.35,
    "neck/neck-scale-horiz-decr": 0.2, "neck/neck-double-incr": 0.25,
    "asym/asym-nose-3-l": 0.4, "asym/asym-brown-1-r": 0.4, "asym/asym-cheek-1-l": 0.4, "asym/asym-ear-1-r": 0.4, "asym/asym-mouth-1-l": 0.35,
}

HOWARD = {
    **macro("male", 57, muscle=0.62, weight=0.72, height=0.60),
    # Built like someone who could lift the thing he is measuring. Thirty years of looking up at walls.
    "head/head-square": 0.30, "head/head-scale-horiz-incr": 0.20, "head/head-age-incr": 0.35, "head/head-fat-incr": 0.12, "head/head-scale-depth-incr": 0.15,
    "forehead/forehead-scale-vert-incr": 0.20, "forehead/forehead-temple-decr": 0.15,
    "eyebrows/eyebrows-trans-forward": 0.35, "eyebrows/eyebrows-angle-down": 0.15,
    "eyes/*-eye-bag-incr": 0.60, "eyes/*-eye-eyefold-down": 0.30, "eyes/*-eye-corner2-down": 0.25, "eyes/*-eye-scale-incr": 0.15,
    "nose/nose-scale-vert-incr": 0.15, "nose/nose-width1-incr": 0.25, "nose/nose-width2-incr": 0.30, "nose/nose-width3-incr": 0.20, "nose/nose-hump-incr": 0.20,
    "cheek/*-cheek-bones-incr": 0.30, "cheek/*-cheek-volume-incr": 0.05, "cheek/*-cheek-inner-decr": 0.20,
    "chin/chin-width-incr": 0.30, "chin/chin-bones-incr": 0.25, "chin/chin-prominent-incr": 0.20, "neck/neck-scale-horiz-incr": 0.30, "neck/neck-double-incr": 0.25,
    "mouth/mouth-scale-horiz-incr": 0.30, "mouth/mouth-upperlip-volume-decr": 0.25, "mouth/mouth-laugh-lines-in": 0.45,
    "ears/*-ear-scale-incr": 0.25, "ears/*-ear-lobe-incr": 0.3,
    "asym/asym-nose-1-r": 0.35, "asym/asym-brown-2-l": 0.30, "asym/asym-jaw-1-r": 0.25, "asym/asym-mouth-1-r": 0.20, "asym/asym-eye-1-l": 0.25,
}

# What each face does when it is doing nothing.
REST = {
    "dot": {"mouthSmileLeft": 0.30, "mouthSmileRight": 0.24, "cheekSquintLeft": 0.2, "cheekSquintRight": 0.2, "browInnerUp": 0.15},
    "earl": {"mouthSmileLeft": 0.10, "mouthSmileRight": 0.16, "browInnerUp": 0.25, "eyeSquintLeft": 0.15, "eyeSquintRight": 0.15},
    "harry": {"mouthSmileLeft": 0.38, "mouthSmileRight": 0.34, "cheekSquintLeft": 0.3, "cheekSquintRight": 0.3, "eyeSquintLeft": 0.15, "eyeSquintRight": 0.15},
    # As if company were expected. The eyes do not have much to do with it.
    "howard": {"mouthSmileLeft": 0.95, "mouthSmileRight": 0.90, "cheekSquintLeft": 0.45, "cheekSquintRight": 0.45, "browInnerUp": 0.25, "eyeWideLeft": 0.20, "eyeWideRight": 0.20},
}
# The other face, for those who have one.
MOOD = {
    "howard": {"browInnerUp": 1.30, "browDownLeft": 0.30, "browDownRight": 0.30, "eyeSquintLeft": 0.28, "eyeSquintRight": 0.24, "cheekSquintLeft": 0.35, "cheekSquintRight": 0.30, "noseSneerLeft": 0.20, "noseSneerRight": 0.15,
               "mouthFrownLeft": 0.72, "mouthFrownRight": 0.60, "mouthStretchLeft": 0.40, "mouthStretchRight": 0.30, "mouthLowerDownLeft": 0.20, "mouthLowerDownRight": 0.18, "mouthShrugLower": 0.40, "jawOpen": 0.05},
}

# The rest of the bowling team, who are only in a photograph. What is left of Frank stands on Main Street (told.py).
CARL = {
    **macro("male", 60, muscle=0.50, weight=0.86, height=0.50),
    "head/head-round": 0.35, "head/head-age-incr": 0.3, "head/head-fat-incr": 0.45, "head/head-scale-horiz-incr": 0.2,
    "neck/neck-double-incr": 0.6, "neck/neck-scale-horiz-incr": 0.3, "cheek/*-cheek-volume-incr": 0.35,
    "nose/nose-volume-incr": 0.5, "nose/nose-width3-incr": 0.45, "nose/nose-point-up": 0.1,
    "eyes/*-eye-bag-incr": 0.5, "eyes/*-eye-eyefold-down": 0.45, "chin/chin-width-incr": 0.25, "eyebrows/eyebrows-trans-forward": 0.3,
    "mouth/mouth-upperlip-volume-decr": 0.4, "mouth/mouth-laugh-lines-in": 0.4, "ears/*-ear-scale-incr": 0.35, "asym/asym-nose-1-r": 0.4, "asym/asym-jaw-1-r": 0.3,
}
FRANK = {
    **macro("male", 47, muscle=0.58, weight=0.52, height=0.62),
    "head/head-oval": 0.35, "head/head-age-incr": 0.2, "head/head-fat-decr": 0.35, "head/head-scale-vert-incr": 0.25,
    "forehead/forehead-scale-vert-incr": 0.25, "forehead/forehead-temple-decr": 0.3, "cheek/*-cheek-bones-incr": 0.55, "cheek/*-cheek-volume-decr": 0.4,
    "nose/nose-scale-vert-incr": 0.35, "nose/nose-hump-incr": 0.5, "nose/nose-width1-decr": 0.25, "nose/nose-point-down": 0.25,
    "eyes/*-eye-corner2-down": 0.35, "eyes/*-eye-bag-incr": 0.35, "chin/chin-prominent-incr": 0.35, "chin/chin-height-incr": 0.3, "chin/chin-width-decr": 0.25,
    "mouth/mouth-scale-horiz-incr": 0.35, "mouth/mouth-upperlip-volume-decr": 0.35, "mouth/mouth-laugh-lines-in": 0.5, "ears/*-ear-wing-incr": 0.45,
    "asym/asym-brown-1-l": 0.35, "asym/asym-mouth-1-r": 0.35, "asym/asym-nose-2-l": 0.3,
}
LOU = {
    **macro("male", 41, muscle=0.72, weight=0.66, height=0.42),
    "head/head-square": 0.4, "head/head-scale-horiz-incr": 0.25, "forehead/forehead-scale-vert-decr": 0.35, "eyebrows/eyebrows-trans-down": 0.3, "eyebrows/eyebrows-trans-forward": 0.45,
    "nose/nose-volume-incr": 0.35, "nose/nose-width2-incr": 0.4, "nose/nose-width3-incr": 0.35, "nose/nose-hump-incr": 0.25, "chin/chin-width-incr": 0.35, "chin/chin-cleft-incr": 0.5,
    "chin/chin-bones-incr": 0.35, "neck/neck-scale-horiz-incr": 0.5, "cheek/*-cheek-volume-incr": 0.15, "mouth/mouth-lowerlip-volume-incr": 0.3, "mouth/mouth-scale-horiz-incr": 0.25,
    "asym/asym-nose-1-l": 0.6, "asym/asym-eye-2-r": 0.3,
}
SONNY = {
    **macro("male", 23, muscle=0.50, weight=0.40, height=0.66),
    "head/head-oval": 0.3, "head/head-scale-horiz-decr": 0.2, "nose/nose-point-up": 0.3, "nose/nose-width3-incr": 0.1, "eyes/*-eye-scale-incr": 0.2, "ears/*-ear-wing-incr": 0.65,
    "ears/*-ear-scale-incr": 0.2, "chin/chin-width-decr": 0.25, "mouth/mouth-scale-horiz-incr": 0.35, "mouth/mouth-dimples-in": 0.5, "neck/neck-scale-horiz-decr": 0.2,
    "asym/asym-mouth-2-r": 0.3, "asym/asym-brown-2-l": 0.3,
}


# Howard's wife, who is only in a photograph too. She was twenty-nine.
HELEN = {
    **macro("female", 29, muscle=0.40, weight=0.42, height=0.52),
    "head/head-oval": 0.60, "head/head-scale-horiz-decr": 0.45, "forehead/forehead-scale-vert-decr": 0.15,
    "cheek/*-cheek-bones-incr": 0.45, "cheek/*-cheek-volume-decr": 0.25, "chin/chin-width-decr": 0.40, "chin/chin-height-incr": 0.10,
    "eyes/*-eye-scale-incr": 0.45, "eyes/*-eye-bag-incr": 0.10, "eyes/*-eye-corner2-down": 0.15, "eyebrows/eyebrows-trans-up": 0.25,
    "nose/nose-width1-decr": 0.25, "nose/nose-hump-incr": 0.20, "nose/nose-width3-decr": 0.10, "nose/nose-scale-vert-incr": 0.10,
    "mouth/mouth-scale-horiz-incr": 0.25, "mouth/mouth-lowerlip-volume-incr": 0.25, "mouth/mouth-dimples-in": 0.35, "ears/*-ear-scale-decr": 0.2,
    "asym/asym-brown-2-l": 0.25, "asym/asym-mouth-1-l": 0.30, "asym/asym-nose-1-r": 0.20, "asym/asym-eye-1-l": 0.15,
}


def smile(much, open=0.0, teeth=0.0, squint=0.5):
    """For a camera. open: the jaw. teeth: how far the lips part from them."""
    both = {"mouthSmile": much, "cheekSquint": 0.65 * much, "eyeSquint": squint, "mouthUpperUp": teeth, "mouthLowerDown": 0.7 * teeth}
    return {**{k + side: v * (1 if side == "Left" else 0.94) for k, v in both.items() for side in ("Left", "Right")}, "jawOpen": open}


CAST = {"dot": DOT, "earl": EARL, "harry": HARRY, "howard": HOWARD}
AWAKE = {"eyeWideLeft": 0.45, "eyeWideRight": 0.38, "browDownLeft": 0.18, "browDownRight": 0.24}  # for a flash
TEAM = {
    "carl": (CARL, {**smile(1.05, squint=0.15), **AWAKE}), "team-earl": (EARL, {**smile(1.15, 0.12, 0.65, 0.10), **AWAKE}), "frank": (FRANK, {**smile(1.2, 0.14, 0.7, 0.12), **AWAKE}),
    "lou": (LOU, {**smile(0.90, squint=0.05), **AWAKE}), "sonny": (SONNY, {**smile(1.15, 0.26, 0.75, 0.15), **AWAKE}),
}
