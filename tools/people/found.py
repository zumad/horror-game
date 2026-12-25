"""The snapshots on the board over the couch in the office: seven people somebody was looking for, all of them found.

    python found.py [names] [--quick]

Made like the crowd in album.py, one to a picture. Writes assets/prints/found-NAME.jpg, square, 384 pixels.
"""
import math
import os
import sys

import bpy
import numpy as np
from PIL import Image

import album
import look
import make
from figure import CLOTH
from watch import camera, stage

# Who, where the light comes from, how hard it is, how far off the camera stood, and what is behind them.
PEOPLE = {"p51": ("female", 26, (-0.8, 0.5, 1.0), 0.5, 1.9, 0.30), "p52": ("male", 44, (0.9, 0.7, 0.8), 0.15, 1.7, 0.12), "p53": ("male", 9, (-0.5, 0.9, 1.1), 0.3, 1.8, 0.45),
          "p54": ("male", 71, (0.6, 0.5, 1.2), 0.6, 1.6, 0.08), "p55": ("female", 58, (-0.7, 0.8, 0.9), 0.2, 1.8, 0.22), "p56": ("male", 20, (0.2, 0.3, 1.4), 0.1, 1.6, 0.35),
          "p57": ("female", 15, (0.8, 0.6, 1.0), 0.4, 1.8, 0.16)}


def snapshot(name):
    sex, years, sun, soft, away, wall = PEOPLE[name]
    made = np.load(f"{make.CACHE}/{name}.npz", allow_pickle=True)
    eyes, rng = made["eyes"], np.random.default_rng(years)
    scene = stage(40, 384, 384, (0.9, 0.95, 1.0), 0.16)
    look.show(name, list(made["parts"]))
    look.show(None, [dict(name="wall", material=CLOTH, points=np.array([[-3, -1, -0.8], [3, -1, -0.8], [3, 4, -0.8], [-3, 4, -0.8]], float), tris=np.array([[0, 1, 2], [0, 2, 3]]),
                          normals=np.tile([0, 0, 1.0], (4, 1)), uv=np.zeros((4, 2)), tint=np.full((4, 3), wall))])
    look.lamp(eyes + np.array(sun), eyes + [0, -0.05, 0], 15, soft, (1, 1, 1))
    look.lamp(eyes + [-sun[0], 0.1, 0.9], eyes, 3, 0.8, (1, 1, 1))
    look.lamp(eyes + [0.45 * np.sign(-sun[0]), 0.7, -0.5], eyes + [0, 0.05, 0], 6, 0.2, (1, 1, 1))
    side = rng.uniform(-0.45, 0.45)
    camera(scene, eyes + [side, rng.uniform(-0.05, 0.10), away], eyes + [rng.uniform(-0.03, 0.03), -0.05, 0], math.radians(17))
    raw = f"{make.CACHE}/{name}.png"
    scene.render.filepath = raw
    bpy.ops.render.render(write_still=True)
    grey = album.plate(raw, (0.24, 0.60, 0.16), years, soft=0.5, glow=0.10)
    folder = os.path.join(make.OUT, "..", "prints")
    os.makedirs(folder, exist_ok=True)
    Image.fromarray(np.uint8(np.clip(grey, 0, 1) * 255)).save(f"{folder}/found-{name}.jpg", quality=88)


if __name__ == "__main__":
    os.makedirs(make.CACHE, exist_ok=True)
    for word in [w for w in sys.argv[1:] if not w.startswith("--")] or list(PEOPLE):
        bpy.ops.wm.read_factory_settings(use_empty=True)
        album.build(word, *PEOPLE[word][:2], "--quick" in sys.argv)
        bpy.ops.wm.read_factory_settings(use_empty=True)
        snapshot(word)
