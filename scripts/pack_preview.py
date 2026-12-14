"""Convert an artist's XYZ + normal + RGB point samples into a local Mango scene."""
import argparse
import math
from pathlib import Path
import struct

def rows(path):
    with path.open(encoding="utf-8-sig") as src:
        for i, line in enumerate(src, 1):
            values = line.partition("#")[0].split()
            if not values:
                continue
            if len(values) not in (9, 10):
                raise ValueError(f"line {i}: expected XYZ, normal, RGB and optional gloss")
            point = [float(v) for v in values[:6]]
            color = [int(v) for v in values[6:]]
            if not all(math.isfinite(v) for v in point) or not all(0 <= v <= 255 for v in color):
                raise ValueError(f"line {i}: invalid point or colour")
            if len(color) == 3:
                color.append(90)
            yield point[:3], point[3:], color

def pack(source, dest, room, density):
    low = [math.inf] * 3
    high = [-math.inf] * 3
    count = 0
    for pos, _, _ in rows(source):
        count += 1
        for j in range(3):
            low[j] = min(low[j], pos[j])
            high[j] = max(high[j], pos[j])
    size = [b-a for a, b in zip(low, high)]
    if not 0 < count <= 1900000 or not 64 <= density <= 2048 or not all(0 < v <= 300 for v in size):
        raise ValueError("Check sample count, density and metre dimensions")
    out = bytearray(struct.pack("<4sI4fI", b"MNG3", room, *size, density, count))
    for pos, normal, color in rows(source):
        xyz = [round((v-(a+b)/2)*60000/max(size)) for v, a, b in zip(pos, low, high)]
        norm = math.hypot(*normal)
        if not norm:
            raise ValueError("A normal is zero")
        n = [round(v/norm*127) for v in normal]
        out.extend(struct.pack("<3h3b4B", *xyz, *n, *color))
    if len(out) != 28+13*count:
        raise ValueError("Source changed during conversion")
    dest.parent.mkdir(parents=True, exist_ok=True)
    with dest.open("xb") as f:
        f.write(out)

if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("room", choices=("hangar", "counter"))
    cli.add_argument("source", type=Path)
    cli.add_argument("dest", type=Path)
    cli.add_argument("--density", type=float, default=600)
    args = cli.parse_args()
    pack(args.source, args.dest, 1 if args.room == "hangar" else 2, args.density)
