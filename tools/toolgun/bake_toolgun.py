"""Convert the credited Gmod toolgun GLB into Mango's little-endian PGS1 mesh.

Run: python tools/toolgun/bake_toolgun.py path/to/gmod_toolgun.glb
Requires NumPy and Pillow. Neither the importer nor the GLB is needed at runtime.
"""
import argparse
import hashlib
import io
import json
from pathlib import Path
import struct

import numpy as np
from PIL import Image


SHA256 = "033e5962d6eba0ab0ae8b886433202008a3e71b7c28386a8792a79e44dace07a"
DEST = Path(__file__).resolve().parents[2] / "resources/toolgun/toolgun.mpg"
# OBJ-local grip pivot, muzzle and axes measured on the supplied mesh.
# PGS1 uses +Y forward and +Z up. Its viewmodel projection has a fixed lens.
GRIP = np.array([-.141, 4.4, -5.7])
MUZZLE = np.array([-.141, -7.770, .601])
ROTATE = np.array([-1., -1., 1.])
SCALE = .0385


def local(p):
    return (p - GRIP) * ROTATE * SCALE


def bake(source):
    blob = source.read_bytes()
    if hashlib.sha256(blob).hexdigest() != SHA256:
        raise ValueError("Expected the original Gmod toolgun GLB. See resources/toolgun/CREDITS.txt.")
    size = struct.unpack_from("<I", blob, 12)[0]
    root = json.loads(blob[20:20 + size])
    binary = memoryview(blob)[28 + size:]

    def array(index):
        accessor = root["accessors"][index]
        view = root["bufferViews"][accessor["bufferView"]]
        columns = {"SCALAR": 1, "VEC2": 2, "VEC3": 3}[accessor["type"]]
        dtype = {5125: "<u4", 5126: "<f4"}[accessor["componentType"]]
        offset = view.get("byteOffset", 0) + accessor.get("byteOffset", 0)
        stride = view.get("byteStride", columns * 4)
        return np.ndarray((accessor["count"], columns), dtype, binary, offset, (stride, 4))

    vertices, faces = [], []
    atlas = Image.new("RGBA", (1024, 1024))
    first = 0
    for i, mesh in enumerate(root["meshes"]):
        part = mesh["primitives"][0]
        attrs = part["attributes"]
        xyz = local(array(attrs["POSITION"]))
        normals = array(attrs["NORMAL"]) * ROTATE
        uv = array(attrs["TEXCOORD_0"])
        indices = array(part["indices"]).reshape(-1, 3)
        if indices.max() >= len(xyz) or uv.min() < .001 or uv.max() > .999:
            raise ValueError("Invalid Toolgun surface")

        # Keep the display, receiver and two gadget materials together in one
        # draw. The source UV margins exceed one texel after downsampling.
        col, row = i % 2, i // 2
        material = root["materials"][part["material"]]
        tex = material["pbrMetallicRoughness"]["baseColorTexture"]["index"]
        image = root["images"][root["textures"][tex]["source"]]
        view = root["bufferViews"][image["bufferView"]]
        start = view["byteOffset"]
        with Image.open(io.BytesIO(binary[start:start + view["byteLength"]])) as page:
            method = Image.Resampling.NEAREST if material["name"] == "screen" else Image.Resampling.LANCZOS
            atlas.paste(page.convert("RGBA").resize((512, 512), method), (512 * col, 512 * row))
        vertices.append(np.column_stack((xyz, normals, (uv + [col, row]) / 2)))
        faces.append(np.column_stack((indices + first, np.zeros(len(indices), dtype="<u2"))))
        first += len(xyz)

    points = np.vstack(vertices).astype("<f4")
    triangles = np.vstack(faces).astype("<u2")
    if points.shape != (5218, 8) or triangles.shape != (4962, 4):
        raise ValueError("Unexpected Toolgun topology")
    header = struct.pack("<4s4I3f", b"PGS1", len(points), len(triangles), *atlas.size, *local(MUZZLE))
    return header + points.tobytes() + triangles.tobytes() + atlas.tobytes()


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("--out", type=Path, default=DEST)
    args = parser.parse_args()
    data = bake(args.source)
    args.out.parent.mkdir(parents=True, exist_ok=True)
    args.out.write_bytes(data)
    print(f"{args.out.name}: {len(data)} bytes, SHA-256 {hashlib.sha256(data).hexdigest()}")
