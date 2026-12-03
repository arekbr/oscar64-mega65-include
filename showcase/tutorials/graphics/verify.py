#!/usr/bin/env python3
"""Verify the three graphics lessons in native Xemu using UART and live pixels."""

from argparse import ArgumentParser
import os
from pathlib import Path
import sys
import time

from PIL import ImageChops

sys.dont_write_bytecode = True
ROOT = Path(__file__).resolve().parents[3]
sys.path[:0] = [str(ROOT / "tests/support"), str(ROOT / "tests/samples/raster")]
from live import capture, machine_live, wait
from native_rom import read_bytes

VIC4 = 0xFFD3000
TRACE_COLOR = (68, 250, 208)
WAVE = (0, 5, 10, 15, 20, 25, 30, 34, 38, 42, 45, 48, 50, 52, 53, 54,
        54, 53, 52, 50, 48, 45, 42, 38, 34, 30, 25, 20, 15, 10, 5, 0)
GREEN = (0, 50, 105, 154, 183, 210, 232, 252)
RASTER_COLORS = {(14, 27, 43), (22, 38, 60), (28, 54, 68), (38, 68, 80)}


def require(condition, message):
    if not condition:
        raise RuntimeError(message)


def vic(conn, register):
    return read_bytes(conn, VIC4 + register)[0]


def check_hires(conn, frame):
    require(vic(conn, 0x31) & 0x88 == 0x88, "Expected H640 and V400")
    require(vic(conn, 0x5B) == 1, "Expected one physical raster per glyph row")
    require(read_bytes(conn, 0x5F30)[:12:2] == bytes((18, 15, 23, 32, 53, 48)),
            "The row 50 screen codes are missing")
    require(read_bytes(conn, 0xFF81F30)[1:12:2] == bytes((6,)) * 6,
            "The expected row 50 colors did not reach physical Color RAM")

    # The graph starts at (56,178) in the private live PAL window.
    previous = 128
    for x in range(416):
        direction = 1 if x & 32 else -1
        y = 128 + direction * WAVE[x & 31] + (WAVE[(x >> 1) & 31] >> 2)
        for pixel in range(min(y, previous), max(y, previous) + 1):
            require(frame.getpixel((x + 56, pixel + 178)) == TRACE_COLOR,
                    f"Missing trace pixel ({x},{pixel})")
        previous = y
    print("640×400 plot and row 50 match the expected pixels and Color RAM")


def check_palette(conn, frame):
    require(vic(conn, 0x54) & 5 == 5, "Expected CHR16 and FCLRHI")
    require(vic(conn, 0x70) == 0xAC, "Expected separate text and sprite palette banks")

    # Sample the center of each swatch. Testing actual RGB catches incorrect
    # FCM handling of $FF, even if the palette registers hold the right value.
    for index in range(256):
        expected = ((index >> 5) * 36, GREEN[(index >> 2) & 7], (index & 3) * 85)
        observed = frame.getpixel((72 + (index % 16) * 16, 186 + (index // 16) * 16))
        require(observed == expected, f"Swatch {index}: {observed} != {expected}")
    print("All 256 displayed RGB swatches match")


def check_sprites(conn, frame):
    require(read_bytes(conn, VIC4 + 0x55)[:3] == bytes((255, 28, 255)),
            "Expected extended height and width for all eight sprites")
    require(vic(conn, 0x70) == 0xDD, "Expected separate sprite palette bank")
    require(read_bytes(conn, 0x5000) == bytes((0x80, 1)) * 8,
            "The eight 16-bit sprite pointers do not point at $6000")

    initial = read_bytes(conn, VIC4)[1::2]
    moved = set()

    def all_moved():
        current = read_bytes(conn, VIC4)[1::2]
        moved.update(index for index, (old, new) in enumerate(zip(initial, current)) if old != new)
        return len(moved) == 8

    wait(all_moved, "all eight sprite Y positions to change", timeout=4)
    source = b"".join(read_bytes(conn, 0x6000 + offset) for offset in range(0, 224, 16))
    indices = {index for packed in source for index in (packed >> 4, packed & 15)}
    require(indices == set(range(16)), "The image does not use all fifteen opaque shades")
    pixels = set(frame.getdata())
    require(RASTER_COLORS <= pixels, "Four expected raster background colors are missing")
    require(len(pixels) >= 120, f"Expected over one hundred visible colors, found {len(pixels)}")
    print(f"Eight moving 16×28 sprites, fifteen opaque shades, four raster bands, {len(pixels)} RGB colors")


CHECKS = {"hires": check_hires, "palette": check_palette, "sprites": check_sprites}


def ready(conn, name):
    if name == "sprites":
        return vic(conn, 0x6B) == 255 and vic(conn, 0x1A) & 1
    expected = (160, 80, 49) if name == "hires" else (80, 40, 24)
    return tuple(vic(conn, register) for register in (0x58, 0x5E, 0x7B)) == expected and vic(conn, 0x11) & 16


def verify(name, prg, output, xemu, rom):
    with machine_live(xemu, rom, prg, "65", output.with_suffix(".xemu.log"),
                      ready=lambda conn: ready(conn, name)) as (conn, _, window):
        # Wait a frame after the registers match to capture the complete mode.
        time.sleep(0.06)
        frame = capture(window, output.with_suffix(".png"))
        require(frame.width >= 640 and frame.height >= 498, "Incomplete live PAL window")
        CHECKS[name](conn, frame)
        return frame


def main():
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("o0", type=Path, help="directory of -O0 PRGs")
    parser.add_argument("o2", type=Path, help="directory of -O2 PRGs")
    parser.add_argument("output", type=Path, help="directory for live PNGs and Xemu logs")
    args = parser.parse_args()
    if not os.environ.get("XEMU") or not os.environ.get("MEGA65_ROM"):
        parser.error("set XEMU and MEGA65_ROM")
    if not os.environ.get("DISPLAY"):
        parser.error("run this verifier under X11 or xvfb-run")
    xemu = Path(os.environ["XEMU"]).resolve()
    rom = Path(os.environ["MEGA65_ROM"]).resolve()
    args.output.mkdir(parents=True, exist_ok=True)
    for name in CHECKS:
        frames = [verify(name, (directory / f"{name}.prg").resolve(),
                         args.output / f"{name}-O{opt}", xemu, rom)
                  for opt, directory in ((0, args.o0), (2, args.o2))]
        if name != "sprites":
            require(frames[0].size == frames[1].size
                    and ImageChops.difference(*frames).getbbox() is None,
                    f"{name}: -O0 and -O2 frames differ")
            print(f"{name}: -O0 and -O2 frames match pixel for pixel")
    print("Six native graphics runs passed")


if __name__ == "__main__":
    main()
