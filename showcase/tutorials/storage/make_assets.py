#!/usr/bin/env python3
"""Generate the original 320×176 pictures that SD Gallery loads from FAT32."""
import argparse
import math
from pathlib import Path
import struct

WIDTH = 320
HEIGHT = 176
PART_ROWS = (7, 7, 8)


def shade(group, intensity):
    return group + min(31, max(0, int(intensity)))


def dusk_orbit(x, y):
    # A sunset behind a planet arc with a star field and silhouetted ridges.
    horizon = 124
    glow = max(0, 23 - math.hypot((x - 223) * .28, (y - horizon) * .23))
    if y > horizon:
        ripple = math.sin(y * .81 + math.sin(x * .06) * 2)
        reflection = glow * (1 - (y - horizon) / 55)
        return shade(0x40 if ripple > .48 and reflection > 4 else 0x20,
                     reflection * (.6 + .4 * ripple) if reflection > 4 else 10 + ripple * 2)
    if y > 115 + 4 * math.sin(x * .04) + 2 * math.sin(x * .13) and x < 207:
        return shade(0x20, 2 + (x // 10 % 2))
    distance = math.hypot(x - 218, y - 79)
    if distance < 43:
        cloud = math.sin((y + math.sin(x / 8) * 3) / 2.8)
        return shade(0x40, 20 + cloud * 3 + (x - 218) / 5 + (y - 79) / 10)
    if distance < 45:
        return shade(0xa0, 24)
    ring = math.hypot((x - 218) * .65, (y - 79) * 2.8)
    if 39 < ring < 47 and y < 94 and (y > 79 or x > 258):
        return shade(0xe0, 12 + (ring - 39) * 1.8)
    if glow > 11:
        return shade(0x80, glow * .85 + (y % 3))
    star = (x * 193 + y * 137 + (x ^ y) * 31 + (x * y) % 161) % 487
    if y < 109 and star < 3:
        return shade(0xa0, 17 + star * 5)
    return shade(0x20, 3 + y / 9 + math.sin(x / 52) * 2)


def deep_reef(x, y):
    light = max(0, 22 - y / 8 - abs(x - 148 - y / 2) / 11)
    optical = 4 * math.sin(x / 13 + y / 6) + 2 * math.sin(x / 7 - y / 10)
    reef = 153 + 7 * math.sin(x / 19) + 4 * math.sin(x / 5)
    if y > reef:
        pattern = (x * 9 + y * 13 + (x ^ y)) % 16
        return shade(0xe0 if pattern < 5 else 0x80, 5 + (y - reef) / 2 + pattern / 2)
    # Three jellyfish, with semitransparent-looking parallel tentacles.
    for cx, cy, radius in ((104, 78, 35), (231, 66, 24), (165, 111, 17)):
        dx, dy = x - cx, y - cy
        if dy <= 2 and dx * dx + 3 * dy * dy < radius * radius:
            rim = radius - math.sqrt(dx * dx + 3 * dy * dy)
            return shade(0x80 if dy < -4 else 0xe0,
                         26 - min(12, rim / 2) + 3 * math.sin(x / 4))
        if 2 < dy < radius * 1.4 and abs(dx) < radius * .7:
            tendril = (dx - 3 * math.sin(dy / 5 + x / 11)) % 9
            if tendril < 1.8:
                return shade(0xe0, 27 - dy / 2)
    bubble = (x * 173 + y * 163 + x * y % 107) % 401
    if bubble < 3 and y < 142:
        return shade(0x60, 21 + bubble * 3)
    return shade(0x60 if light > 9 else 0xc0, 6 + light + optical)


def generate(directory):
    directory.mkdir(parents=True, exist_ok=True)
    for frame, (name, paint) in enumerate((("AURA", dusk_orbit), ("REEF", deep_reef))):
        y = 0
        for part, tile_rows in enumerate(PART_ROWS):
            payload = bytes(paint(x + dx, y + dy)
                            for y0 in range(tile_rows)
                            for x in range(0, WIDTH, 8)
                            for dy in range(y0 * 8, y0 * 8 + 8)
                            for dx in range(8))
            header = struct.pack("<4sBBH", b"SDF1", frame, part, sum(payload) & 0xFFFF)
            (directory / f"{name}{part}.FCM").write_bytes(header + payload)
            y += tile_rows * 8
        assert y == HEIGHT


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    generate(parser.parse_args().directory)
