"""Generate original Orientation Block PBR maps using only Python's standard library."""

import math
from pathlib import Path
import random
import struct
import sys
import zlib

TILE = 256
COLORS = {
    "steel": (66, 75, 82),
    "frame": (45, 50, 54),
    "edge": (110, 117, 121),
    "seam": (21, 24, 27),
    "paint": (226, 105, 23),
    "bolt": (122, 129, 133),
}


def png(path, width, height, pixels):
    def chunk(name, data):
        return struct.pack(">I", len(data)) + name + data + struct.pack(">I", zlib.crc32(name + data))

    rows = b"".join(b"\0" + row for row in pixels)
    header = struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)
    path.write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header)
                     + chunk(b"IDAT", zlib.compress(rows, 9)) + chunk(b"IEND", b""))


def panel(x, y, tile):
    border = min(x, y, 1 - x, 1 - y)
    if tile == 0:
        arrow = (0.32 < x < 0.57 and abs(y - 0.5) < 0.025
                 or 0.55 <= x < 0.72 and abs(y - 0.5) < (0.72 - x) * 0.52)
        if arrow:
            return "paint", 0.57, 0.6
    elif tile == 1 and 0.87 < y < 0.945 and 0.073 < x < 0.927:
        return "paint", 0.55, 0.61

    for u in (0.102, 0.898):
        for v in (0.107, 0.893):
            d = math.hypot(u - x, v - y)
            if d < 0.022:
                if d > 0.018:
                    return "seam", 0.40, 0.36
                slot = abs(x - u) < 0.003 or abs(y - v) < 0.003
                return ("seam", 0.50, 0.45) if slot else ("bolt", 0.30, 0.65)

    if border < 0.013:
        return "seam", 0.50, 0.56
    if border < 0.035:
        return "edge", 0.32, 0.66
    if border < 0.112:
        return "frame", 0.49, 0.59
    if border < 0.127:
        return "seam", 0.64, 0.39
    if border < 0.14:
        return "edge", 0.36, 0.49

    # Shallow ventilation slots on the two outer rails of the side panel.
    if tile == 1 and (0.18 < x < 0.28 or 0.72 < x < 0.82) and 0.24 < y < 0.65:
        if (y * 17) % 1 < 0.42:
            return "seam", 0.59, 0.38
    seam = abs(y - (0.72 if tile == 0 else 0.73)) < 0.004
    seam = seam or (tile == 0 and y > 0.73 and abs(x - 0.53) < 0.004)
    return ("seam", 0.57, 0.40) if seam else ("steel", 0.43, 0.50)


def byte(value):
    return min(255, max(0, round(value)))


def generate(destination):
    destination.mkdir(parents=True, exist_ok=True)
    rng = random.Random(1837)
    color_rows, packed_rows, heights = [], [], []
    for row in range(TILE * 2):
        color, packed, height = bytearray(), bytearray(), []
        for column in range(TILE * 2):
            tile = (row // TILE) * 2 + column // TILE
            x, y = (column % TILE + 0.5) / TILE, (row % TILE + 0.5) / TILE
            name, roughness, relief = panel(x, y, tile)
            grain = 2.4 * math.sin(771 * y + 0.9 * math.sin(47 * x)) + rng.gauss(0, 1.4)
            mottling = 2 * math.sin(41 * x + 24 * y) * math.sin(19 * x - 35 * y)
            color.extend(byte(c + grain + mottling) for c in COLORS[name])
            metallic = 0.12 if name == "paint" else 0.83
            packed.extend((255, byte(255 * roughness + 2.2 * grain), byte(255 * metallic)))
            height.append(relief + grain * 0.0015)
        color_rows.append(color)
        packed_rows.append(packed)
        heights.append(height)

    normal_rows = []
    for row, heights_row in enumerate(heights):
        normals = bytearray()
        for column, center in enumerate(heights_row):
            left = center if column % TILE == 0 else heights_row[column - 1]
            right = center if column % TILE == TILE - 1 else heights_row[column + 1]
            above = center if row % TILE == 0 else heights[row - 1][column]
            below = center if row % TILE == TILE - 1 else heights[row + 1][column]
            x = (left - right) * 1.8
            y = (above - below) * 1.8
            length = math.sqrt(x * x + y * y + 1.0)
            normals.extend(byte(127.5 + 127.5 * c / length) for c in (x, y, 1.0))
        normal_rows.append(normals)

    for name, rows in (("T_BlockColor", color_rows), ("T_BlockSurface", packed_rows), ("T_BlockNormal", normal_rows)):
        png(destination / (name + ".png"), TILE * 2, TILE * 2, rows)

    icon_rows = [bytearray((29, 33, 38) * 128) for _ in range(128)]
    # Project three textured faces of the cube onto the icon.
    for origin, u, v, tile_x, shade in (
        ((64, 15), (49, 24), (-49, 24), 0, 1.24),
        ((15, 39), (49, 24), (0, 49), TILE, 0.82),
        ((64, 63), (49, -24), (0, 49), TILE, 0.99),
    ):
        determinant = u[0] * v[1] - u[1] * v[0]
        for y in range(128):
            for x in range(128):
                dx, dy = x + 0.5 - origin[0], y + 0.5 - origin[1]
                a = (dx * v[1] - dy * v[0]) / determinant
                b = (u[0] * dy - u[1] * dx) / determinant
                if 0 <= a < 1 and 0 <= b < 1:
                    start = 3 * (tile_x + int(a * TILE))
                    icon_rows[y][3*x:3*x+3] = bytes(byte(channel * shade)
                                                    for channel in color_rows[int(b * TILE)][start:start+3])
    png(destination / "T_BlockIcon.png", 128, 128, icon_rows)


if __name__ == "__main__":
    generate(Path(sys.argv[1]))
