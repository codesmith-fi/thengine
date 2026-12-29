#!/usr/bin/env python3
"""Writes animbox/assets/models/floor.gltf, .bin and .png: a still model without
a skin, with its texture in a file of its own. The tile repeats over the floor.
Needs numpy and Pillow.
"""
import json
import pathlib

import numpy as np
from PIL import Image, ImageDraw

OUT = pathlib.Path(__file__).resolve().parent.parent / "animbox/assets/models"
HALF, REPEAT = 2.4, 4

tile = Image.new("RGB", (64, 64), (52, 66, 92))
paint = ImageDraw.Draw(tile)
paint.rectangle([0, 0, 31, 31], (70, 88, 120))
paint.rectangle([32, 32, 63, 63], (70, 88, 120))
paint.rectangle([0, 0, 63, 63], outline=(36, 46, 66))
tile.save(OUT / "floor.png", optimize=True)

positions = [[-HALF, 0, HALF], [HALF, 0, HALF], [HALF, 0, -HALF], [-HALF, 0, -HALF]]
arrays = [("VEC3", 5126, np.array(positions, "<f4")), ("VEC3", 5126, np.array([[0, 1, 0]] * 4, "<f4")),
          ("VEC2", 5126, np.array([[0, REPEAT], [REPEAT, REPEAT], [REPEAT, 0], [0, 0]], "<f4")),
          ("SCALAR", 5123, np.array([0, 1, 2, 0, 2, 3], "<u2"))]
blob, views, accessors = b"", [], []
for kind, component, array in arrays:
    data = array.tobytes()
    accessors.append({"bufferView": len(views), "componentType": component, "count": len(array), "type": kind})
    views.append({"buffer": 0, "byteOffset": len(blob), "byteLength": len(data)})
    blob += data
accessors[0].update(min=[-HALF, 0, -HALF], max=[HALF, 0, HALF])
(OUT / "floor.bin").write_bytes(blob)
(OUT / "floor.gltf").write_text(json.dumps({
    "asset": {"version": "2.0", "generator": "make_floor_gltf.py"}, "scene": 0, "scenes": [{"nodes": [0]}],
    "nodes": [{"name": "Floor", "mesh": 0}],
    "meshes": [{"name": "Floor", "primitives": [
        {"attributes": {"POSITION": 0, "NORMAL": 1, "TEXCOORD_0": 2}, "indices": 3, "material": 0}]}],
    "materials": [{"name": "tile", "pbrMetallicRoughness": {"baseColorTexture": {"index": 0}}}],
    "textures": [{"source": 0, "sampler": 0}], "images": [{"uri": "floor.png"}],
    "samplers": [{"magFilter": 9729, "wrapS": 10497, "wrapT": 10497}],
    "buffers": [{"uri": "floor.bin", "byteLength": len(blob)}], "bufferViews": views, "accessors": accessors,
}, indent=1) + "\n")
