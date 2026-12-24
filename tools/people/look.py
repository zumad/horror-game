"""Pictures of a finished person, straight from the figure the game gets."""
import math

import bpy
import numpy as np
from mathutils import Matrix, Vector

import make

SHOTS = {  # where from, at what, how wide (degrees), relative to the eyes
    "face": ((0.30, 0.02, 0.95), (0, -0.045, 0), 22),
    "side": ((-0.85, 0.03, 0.45), (0, -0.04, -0.03), 24),
    "whole": ((0.55, 0.10, 1.75), (0, -0.30, 0), 38),
    "back": ((-0.70, 0.15, -2.10), (0, -0.42, 0), 40),
}


def aim(o, at, to):
    f = (Vector(to) - Vector(at)).normalized()
    r = f.cross(Vector((0, 1, 0))).normalized()
    u = r.cross(f)
    o.matrix_world = Matrix(((r.x, u.x, -f.x, at[0]), (r.y, u.y, -f.y, at[1]), (r.z, u.z, -f.z, at[2]), (0, 0, 0, 1)))


def lamp(at, to, power, size, color):
    light = bpy.data.lights.new("l", "AREA")
    light.energy, light.size, light.color = power, size, color
    o = bpy.data.objects.new("l", light)
    bpy.context.collection.objects.link(o)
    aim(o, at, to)


def creased(t, b):
    """Cloth that has been worn all day: pulled and folded, and woven out of something."""
    where = t.nodes.new("ShaderNodeTexCoord")
    last = None
    for scale, detail, bend, deep, strong in ((7.0, 3.0, 1.6, 0.030, 0.55), (26.0, 4.0, 1.0, 0.006, 0.45), (900.0, 1.0, 0.0, 0.0005, 0.5)):
        n = t.nodes.new("ShaderNodeTexNoise")
        n.inputs["Scale"].default_value, n.inputs["Detail"].default_value, n.inputs["Distortion"].default_value = scale, detail, bend
        t.links.new(where.outputs["Object"], n.inputs["Vector"])
        up = t.nodes.new("ShaderNodeBump")
        up.inputs["Distance"].default_value, up.inputs["Strength"].default_value = deep, strong
        t.links.new(n.outputs[0], up.inputs["Height"])
        if last:
            t.links.new(last.outputs[0], up.inputs["Normal"])
        last = up
    t.links.new(last.outputs[0], b.inputs["Normal"])


def show(name, parts):
    """Puts a figure's parts into the scene. name: whose painted skin the face has."""
    materials = {}
    for part in parts:
        kind = part["material"]
        if kind not in materials:
            m = bpy.data.materials.new(str(kind))
            m.use_nodes = True
            t = m.node_tree
            b = t.nodes["Principled BSDF"]
            if kind == make.F.FACE:
                uv = t.nodes.new("ShaderNodeUVMap")
                for picture, label in ((f"{make.CACHE}/{name}-skin.png", "Base Color"), (f"{make.CACHE}/{name}-relief.png", "Normal")):
                    tex = t.nodes.new("ShaderNodeTexImage")
                    tex.image = bpy.data.images.load(picture)
                    tex.image.colorspace_settings.name = "Non-Color"
                    tex.image.alpha_mode = "CHANNEL_PACKED"
                    t.links.new(uv.outputs[0], tex.inputs[0])
                    if label == "Normal":
                        bend = t.nodes.new("ShaderNodeNormalMap")
                        t.links.new(tex.outputs[0], bend.inputs[1]), t.links.new(bend.outputs[0], b.inputs[label])
                    else:
                        square = t.nodes.new("ShaderNodeVectorMath")
                        square.operation = "MULTIPLY"
                        t.links.new(tex.outputs[0], square.inputs[0]), t.links.new(tex.outputs[0], square.inputs[1])
                        t.links.new(square.outputs[0], b.inputs[label]), t.links.new(tex.outputs[1], b.inputs["Roughness"])
            else:
                tint = t.nodes.new("ShaderNodeVertexColor")
                tint.layer_name = "tint"
                t.links.new(tint.outputs[0], b.inputs["Base Color"])
                b.inputs["Roughness"].default_value = {make.F.ENAMEL: 0.08, make.F.EYE: 0.06, make.F.LEAD: 0.3, make.F.SKIN: 0.5, make.F.STRAND: 0.45}.get(kind, 0.92)
                b.inputs["Metallic"].default_value = 1.0 if kind == make.F.LEAD else 0.0
                if kind == make.F.CLOTH:
                    creased(t, b)
            if kind in (make.F.FACE, make.F.SKIN):
                b.inputs["Subsurface Weight"].default_value = 0.35
                b.inputs["Subsurface Radius"].default_value = (1, 0.3, 0.15)
                b.inputs["Subsurface Scale"].default_value = 0.004
            materials[kind] = m
        mesh = bpy.data.meshes.new(part["name"])
        mesh.from_pydata([tuple(p) for p in part["points"]], [], [tuple(int(v) for v in t) for t in part["tris"]])
        layer = mesh.uv_layers.new(name="uv")
        layer.data.foreach_set("uv", part["uv"][part["tris"].ravel()].astype(np.float32).ravel())
        color = mesh.color_attributes.new("tint", "FLOAT_COLOR", "POINT")
        color.data.foreach_set("color", np.c_[part["tint"], np.ones(len(part["tint"]))].astype(np.float32).ravel())
        mesh.polygons.foreach_set("use_smooth", [True] * len(mesh.polygons))
        mesh.update()
        mesh.normals_split_custom_set_from_vertices([tuple(n) for n in part["normals"]])
        mesh.materials.append(materials[kind])
        bpy.context.collection.objects.link(bpy.data.objects.new(part["name"], mesh))


def pictures(name, body, fig, folder):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.samples, scene.cycles.use_denoising = 24, True
    scene.render.resolution_x, scene.render.resolution_y = 760, 760
    scene.view_settings.view_transform = "AgX"
    world = bpy.data.worlds.new("w")
    scene.world = world
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs[0].default_value = (0.45, 0.48, 0.55, 1)
    world.node_tree.nodes["Background"].inputs[1].default_value = 0.30
    show(name, fig.parts)
    eyes = (body.sk.at["head"] + fig.bones[fig.index["eye_l"]][2] + fig.bones[fig.index["eye_r"]][2]) - body.sk.at["head"]
    eyes = eyes / 2
    lamp(eyes + [-0.9, 0.75, 1.0], eyes, 13, 0.35, (1, 0.92, 0.82))
    lamp(eyes + [1.2, 0.1, 0.5], eyes, 4, 0.5, (0.7, 0.8, 1))
    lamp(eyes + [0.3, 0.9, -1.0], eyes, 9, 0.3, (1, 0.95, 0.9))
    cam = bpy.data.cameras.new("c")
    cam.clip_start = 0.01
    eye = bpy.data.objects.new("c", cam)
    bpy.context.collection.objects.link(eye)
    scene.camera = eye
    for shot, (at, to, wide) in SHOTS.items():
        cam.angle = math.radians(wide)
        aim(eye, eyes + at, eyes + to)
        scene.render.filepath = f"{folder}/{name}-{shot}.png"
        bpy.ops.render.render(write_still=True)
