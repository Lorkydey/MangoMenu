"""Bake the credited Phys Gun GLB into Mango's little-endian PGS1 mesh.

Run: python tools/physgun/bake_physgun.py path/to/phys_gun.glb
Requires NumPy and Pillow. No model importer or network access at runtime.
"""

import argparse
import hashlib
import io
import json
from pathlib import Path
import struct

import numpy as np
from PIL import Image


SOURCE_SHA256 = "c1085f6c2bf4b9b0141a6734223a9ec1616514f1b2342cf6171fff564db15999"
DEST = Path(__file__).resolve().parents[2] / "resources/physgun/physgun.mpg"


def unit(v):
    return v / np.linalg.norm(v, axis=-1, keepdims=True)


def bake(source):
    # This asset has measured grip and barrel anchors in its OBJ-local space.
    # Deliberately refuse to put unrelated meshes into that coordinate frame.
    blob = source.read_bytes()
    if hashlib.sha256(blob).hexdigest() != SOURCE_SHA256:
        raise ValueError("Expected the original Sketchfab Phys Gun GLB. See resources/physgun/CREDITS.txt.")
    size = struct.unpack_from("<I", blob, 12)[0]
    root = json.loads(blob[20:20 + size])
    binary = memoryview(blob)[28 + size:]
    mesh = root["meshes"][0]["primitives"][0]

    def array(index):
        src = root["accessors"][index]
        view = root["bufferViews"][src["bufferView"]]
        cols = {"SCALAR": 1, "VEC2": 2, "VEC3": 3}[src["type"]]
        dtype = {5125: "<u4", 5126: "<f4"}[src["componentType"]]
        offset = view.get("byteOffset", 0) + src.get("byteOffset", 0)
        stride = view.get("byteStride", cols * 4)
        return np.ndarray((src["count"], cols), dtype, binary, offset, (stride, 4))

    attr = mesh["attributes"]
    pos = array(attr["POSITION"])
    normal = array(attr["NORMAL"])
    uv = array(attr["TEXCOORD_0"])
    faces = array(mesh["indices"]).reshape(-1, 3)
    if pos.shape != (3868, 3) or faces.shape != (3262, 3) or faces.max() >= len(pos):
        raise ValueError("Unexpected Phys Gun topology")

    # Metres. The right hand grips the origin. Local +Y is the aim direction.
    grip = [-10.008, -2.38, .203]
    forward = unit(np.array([-.00735, 1., .024]))
    right = unit(np.cross(forward, [0., 0., 1.]))
    basis = np.column_stack((right, forward, np.cross(right, forward)))
    xyz = ((pos - grip) @ basis) * .21
    normals = unit(normal @ basis)

    # The source contains 84 coplanar sheets with separate UVs on each side.
    # Give those sheets a 1 mm thickness to keep the back texture from
    # flashing through the front when the renderer draws both sides.
    ids = np.unique(pos, axis=0, return_inverse=True)[1].reshape(-1)
    _, sheet, counts = np.unique(np.sort(ids[faces], axis=1), axis=0,
                                 return_inverse=True, return_counts=True)
    pairs = faces[counts[sheet.reshape(-1)] == 2]
    if len(pairs) != 168:
        raise ValueError("Unexpected two-sided sheets")
    a, b, c = xyz[pairs].transpose(1, 0, 2)
    front = unit(np.cross(b - a, c - a))
    shifts = np.zeros_like(xyz)
    np.add.at(shifts, pairs.ravel(), np.repeat(front, 3, axis=0))
    mask = np.linalg.norm(shifts, axis=1) > .0001
    xyz[mask] += unit(shifts[mask]) * .0005

    # Single sRGB base-colour page. glTF and Mango both use top-left UVs.
    base = root["materials"][0]["pbrMetallicRoughness"]["baseColorTexture"]["index"]
    image = root["images"][root["textures"][base]["source"]]
    view = root["bufferViews"][image["bufferView"]]
    start = view["byteOffset"]
    with Image.open(io.BytesIO(binary[start:start + view["byteLength"]])) as tex:
        texture = tex.convert("RGB").resize((512, 512), Image.Resampling.LANCZOS).convert("RGBA")

    # The beam begins at the centre of the three prong tips.
    header = struct.pack("<4s4I3f", b"PGS1", len(pos), len(faces), *texture.size, 0., .700, .080)
    vertices = np.column_stack((xyz, normals, uv)).astype("<f4")
    triangles = np.column_stack((faces, np.zeros(len(faces), dtype="<u2"))).astype("<u2")
    return header + vertices.tobytes() + triangles.tobytes() + texture.tobytes()


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("--out", type=Path, default=DEST)
    args = parser.parse_args()
    data = bake(args.source)
    args.out.parent.mkdir(parents=True, exist_ok=True)
    args.out.write_bytes(data)
    print(f"{args.out.name}: {len(data)} bytes, SHA-256 {hashlib.sha256(data).hexdigest()}")
