#!/usr/bin/env python3
"""Writes animbox/assets/models/robot.glb, the textured test character.

It is built like common character packs: several skinned meshes on one skin,
one embedded atlas texture, and a hat and a sword as unskinned meshes under
bones. The sword has a plain colour. Needs numpy and Pillow.
"""
import io
import json
import math
import pathlib
import struct

import numpy as np
from PIL import Image, ImageDraw

OUT = pathlib.Path(__file__).resolve().parent.parent / "animbox/assets/models/robot.glb"
CELL = 32  # The atlas is 4 x 4 cells.

# ---- atlas ----------------------------------------------------------------
RAMPS = {"blue": (0, (58, 120, 205)), "steel": (1, (170, 184, 200)), "dark": (2, (62, 68, 88)),
         "red": (3, (214, 66, 58)), "green": (4, (90, 180, 90))}
atlas = Image.new("RGB", (4 * CELL, 4 * CELL), (255, 0, 255))
paint = ImageDraw.Draw(atlas)
for index, color in RAMPS.values():
    for y in range(CELL):  # Light at the top of the cell.
        shade = 1.2 - 0.5 * y / CELL
        x0, y0 = index % 4 * CELL, index // 4 * CELL
        paint.line([(x0, y0 + y), (x0 + CELL - 1, y0 + y)], tuple(min(255, int(c * shade)) for c in color))
FACE, BADGE = 5, 6
x0, y0 = FACE % 4 * CELL, FACE // 4 * CELL
paint.rectangle([x0, y0, x0 + 31, y0 + 31], (170, 184, 200))
paint.rectangle([x0 + 3, y0 + 7, x0 + 28, y0 + 17], (25, 30, 45))
paint.rectangle([x0 + 6, y0 + 9, x0 + 11, y0 + 14], (110, 240, 255))   # The eye at the left of the image
paint.rectangle([x0 + 20, y0 + 11, x0 + 25, y0 + 13], (255, 190, 70))  # winks, so a mirrored UV shows.
paint.rectangle([x0 + 9, y0 + 23, x0 + 22, y0 + 25], (25, 30, 45))
x0, y0 = BADGE % 4 * CELL, BADGE // 4 * CELL
paint.rectangle([x0, y0, x0 + 31, y0 + 31], (58, 120, 205))
paint.polygon([(x0 + 16, y0 + 5), (x0 + 26, y0 + 24), (x0 + 6, y0 + 24)], (255, 205, 70))
png = io.BytesIO()
atlas.save(png, "PNG", optimize=True)

# ---- file -----------------------------------------------------------------
blob = bytearray()
doc = {"asset": {"version": "2.0", "generator": "make_robot_glb.py"}, "scene": 0, "scenes": [{"nodes": [0]}],
       "nodes": [], "meshes": [], "skins": [], "accessors": [], "bufferViews": [], "animations": [],
       "images": [{"mimeType": "image/png", "name": "robot_atlas"}],
       "samplers": [{"magFilter": 9729, "minFilter": 9987}],
       "textures": [{"source": 0, "sampler": 0}],
       "materials": [{"name": "atlas", "pbrMetallicRoughness": {"baseColorTexture": {"index": 0}}},
                     {"name": "gold", "pbrMetallicRoughness": {"baseColorFactor": [1, 0.78, 0.25, 1]}}]}


def view(data):
    while len(blob) % 4:
        blob.append(0)
    doc["bufferViews"].append({"buffer": 0, "byteOffset": len(blob), "byteLength": len(data)})
    blob.extend(data)
    return len(doc["bufferViews"]) - 1


def accessor(array, kind, component):
    array = np.asarray(array, {5126: "<f4", 5123: "<u2", 5121: "u1"}[component])
    entry = {"bufferView": view(array.tobytes()), "componentType": component, "count": len(array), "type": kind}
    if kind == "VEC3" or (kind == "SCALAR" and component == 5126):
        rows = array.reshape(len(array), -1)
        entry["min"], entry["max"] = rows.min(0).tolist(), rows.max(0).tolist()
    doc["accessors"].append(entry)
    return len(doc["accessors"]) - 1


def box(center, size, ramp, front=None, taper=1.0):
    """Positions, normals, UVs and indices of a box. front = atlas cell of the +Z face."""
    pos, nor, uvs, idx = [], [], [], []
    for axis in range(3):
        for sign in (1, -1):
            n = np.zeros(3)
            n[axis] = sign
            up = np.array([0, 1, 0]) if axis != 1 else np.array([0, 0, -1.0])
            right = np.cross(up, n)
            start = len(pos)
            for u, v in ((0, 1), (1, 1), (1, 0), (0, 0)):  # v grows downwards, as in the image
                p = n + (2 * u - 1) * right + (1 - 2 * v) * up
                if p[1] > 0:
                    p = p * (taper, 1, taper)
                pos.append(np.array(center) + p * np.array(size) / 2)
                nor.append(n)
                cell = front if front is not None and axis == 2 and sign > 0 else RAMPS[ramp][0]
                inset = 0.5 / CELL if cell == front else 0.15
                uvs.append(((cell % 4 + inset + u * (1 - 2 * inset)) / 4, (cell // 4 + inset + v * (1 - 2 * inset)) / 4))
            idx += [start, start + 1, start + 2, start, start + 2, start + 3]
    return pos, nor, uvs, idx


BONES = [("hips", None, (0, 0.8, 0)), ("chest", "hips", (0, 0.25, 0)), ("head", "chest", (0, 0.5, 0)),
         ("arm.l", "chest", (0.42, 0.4, 0)), ("arm.r", "chest", (-0.42, 0.4, 0)),
         ("handslot.r", "arm.r", (0, -0.62, 0)), ("leg.l", "hips", (0.18, 0, 0)), ("leg.r", "hips", (-0.18, 0, 0))]
at = {}
doc["nodes"].append({"name": "Rig", "children": []})
node = {"Rig": 0}
for name, parent, offset in BONES:
    node[name] = len(doc["nodes"])
    doc["nodes"].append({"name": name, "translation": list(offset)})
    doc["nodes"][node[parent or "Rig"]].setdefault("children", []).append(node[name])
    at[name] = np.array(offset, float) + (at[parent] if parent else 0)
joints = [b[0] for b in BONES]


def mesh(name, boxes, material, parent="Rig", **placement):
    """boxes: [(bone, box)]. Skinned to each box's bone; a None bone makes an unskinned mesh."""
    pos, nor, uvs, idx, joint = [], [], [], [], []
    for owner, (p, n, t, i) in boxes:
        idx += [k + len(pos) for k in i]
        pos, nor, uvs = pos + p, nor + n, uvs + t
        joint += [[joints.index(owner) if owner else 0, 0, 0, 0]] * len(p)
    attributes = {"POSITION": accessor(pos, "VEC3", 5126), "NORMAL": accessor(nor, "VEC3", 5126)}
    if material == 0:
        attributes["TEXCOORD_0"] = accessor(uvs, "VEC2", 5126)
    skinned = boxes[0][0] is not None
    if skinned:
        attributes["JOINTS_0"] = accessor(joint, "VEC4", 5121)
        attributes["WEIGHTS_0"] = accessor([[1, 0, 0, 0]] * len(pos), "VEC4", 5126)
    doc["meshes"].append({"name": name, "primitives": [{"attributes": attributes, "material": material,
                                                        "indices": accessor(idx, "SCALAR", 5123)}]})
    entry = {"name": name, "mesh": len(doc["meshes"]) - 1, **placement}
    if skinned:
        entry["skin"] = 0
    doc["nodes"][node[parent]].setdefault("children", []).append(len(doc["nodes"]))
    doc["nodes"].append(entry)


def limb(bone, x, top, length, ramp, end):
    return [(bone, box((x, top - length / 2, 0), (0.2, length, 0.2), ramp)),
            (bone, box((x, top - length, 0.03), (0.26, 0.16, 0.32), end))]


mesh("Robot_Body", [("chest", box((0, 1.3, 0), (0.6, 0.55, 0.38), "blue", BADGE, 1.1)),
                    ("hips", box((0, 0.9, 0), (0.46, 0.24, 0.32), "dark"))], 0)
mesh("Robot_Head", [("head", box((0, 1.86, 0), (0.56, 0.5, 0.48), "steel", FACE))], 0)
mesh("Robot_ArmLeft", limb("arm.l", 0.42, 1.5, 0.6, "steel", "blue"), 0)
mesh("Robot_ArmRight", limb("arm.r", -0.42, 1.5, 0.6, "steel", "blue"), 0)
mesh("Robot_LegLeft", limb("leg.l", 0.18, 0.8, 0.72, "steel", "dark"), 0)
mesh("Robot_LegRight", limb("leg.r", -0.18, 0.8, 0.72, "steel", "dark"), 0)
# Unskinned: in the space of their own node under the bone.
mesh("Robot_Hat", [(None, box((0, 0.17, 0), (0.42, 0.34, 0.42), "red", taper=0.35))], 0, parent="head",
     translation=[0, 0.52, 0], scale=[1.1, 1.0, 1.1])
s = math.sin(math.pi / 4)
mesh("Robot_Sword", [(None, box((0, 0.5, 0), (0.09, 0.8, 0.03), "steel", taper=0.6)),
                     (None, box((0, 0.1, 0), (0.3, 0.06, 0.08), "steel"))], 1, parent="handslot.r",
     rotation=[s, 0, 0, s])

inverse = []
for name in joints:
    m = np.eye(4)
    m[:3, 3] = -at[name]
    inverse.append(m.T.reshape(-1))
doc["skins"].append({"joints": [node[n] for n in joints], "skeleton": 0,
                     "inverseBindMatrices": accessor(inverse, "MAT4", 5126)})


def clip(name, seconds, tracks):
    """tracks: {bone: (axis, angle(phase 0..1))}"""
    times = np.linspace(0, seconds, 17)
    key = accessor(times, "SCALAR", 5126)
    animation = {"name": name, "samplers": [], "channels": []}
    for bone, (axis, angle) in tracks.items():
        rows = []
        for t in times:
            half = angle(t / seconds) / 2
            q = [0, 0, 0, math.cos(half)]
            q[axis] = math.sin(half)
            rows.append(q)
        animation["channels"].append({"sampler": len(animation["samplers"]),
                                      "target": {"node": node[bone], "path": "rotation"}})
        animation["samplers"].append({"input": key, "output": accessor(rows, "VEC4", 5126), "interpolation": "LINEAR"})
    doc["animations"].append(animation)


swing = lambda size, phase=0.0: lambda t: size * math.sin(2 * math.pi * (t + phase))
clip("Walk", 1.0, {"leg.l": (0, swing(0.6)), "leg.r": (0, swing(-0.6)), "arm.l": (0, swing(-0.5)),
                   "arm.r": (0, swing(0.5)), "head": (2, swing(0.06))})
clip("Wave", 1.2, {"arm.l": (2, lambda t: 2.5 + 0.35 * math.sin(2 * math.pi * t)), "arm.r": (0, lambda t: -0.6),
                   "head": (1, swing(0.3)), "chest": (2, swing(0.05))})

doc["images"][0]["bufferView"] = view(png.getvalue())
while len(blob) % 4:
    blob.append(0)
doc["buffers"] = [{"byteLength": len(blob)}]
text = json.dumps(doc, separators=(",", ":")).encode()
text += b" " * (-len(text) % 4)
OUT.write_bytes(struct.pack("<III", 0x46546C67, 2, 28 + len(text) + len(blob)) +
                struct.pack("<II", len(text), 0x4E4F534A) + text +
                struct.pack("<II", len(blob), 0x004E4942) + blob)
print(f"{OUT.name}: {OUT.stat().st_size} bytes, {len(doc['meshes'])} meshes")
