#!/usr/bin/env python3
"""Measure the native VIC-IV compositing demo in Xemu."""
from argparse import ArgumentParser
import os
from pathlib import Path
import sys
import time

sys.dont_write_bytecode = True
ROOT = Path(__file__).resolve().parents[3]
sys.path[:0] = [str(ROOT / "tests/support"), str(ROOT / "tests/samples/raster")]
from live import capture, machine_live, wait
from native_rom import press, read_bytes

VIC4 = 0xffd3000
OPACITY = (0, 32, 64, 96, 128, 160, 224, 255)
ICE = ((14, 24, 48), (222, 246, 254))
EMBER = ((52, 18, 30), (254, 145, 110))


def require(condition, message):
    if not condition:
        raise RuntimeError(message)


def matches(actual, expected):
    return all(abs(a - e) <= 1 for a, e in zip(actual, expected))


def sample(frame, column, row):
    return frame.getpixel((32 + column * 16 + 8, 98 + row * 16 + 8))


def lens_mask(x, y):
    distance = (x - 47) ** 2 + (y - 47) ** 2

    def ring(inner, outer):
        return min(255, max(0, 2 * min(distance - inner, outer - distance)))

    focus = 30 + (600 - distance) // 8 if distance < 600 else 0
    if abs(x - y) <= 1 and distance < 940:
        focus = 225
    if abs(x + y - 94) <= 1 and distance < 760:
        focus = 175
    if distance < 16:
        focus = 255
    return max(focus, ring(1435, 1940), ring(961, 1112))


def blend(background, ink, alpha):
    return tuple((fg * alpha + bg * (255 - alpha)) // 255
                 for bg, fg in zip(background, ink))


def check_frame(frame, colors):
    background, ink = colors
    for level, alpha in enumerate(OPACITY):
        expected = blend(background, ink, alpha)
        pixel = sample(frame, 8 + 3 * level + 1, 20)
        require(matches(pixel, expected), f"Alpha {alpha}: {pixel}, expected {expected}")
    for y in range(96):
        for x in range(96):
            alpha = lens_mask(x, y)
            hard = frame.getpixel((97 + x * 2, 179 + y * 2))
            smooth = frame.getpixel((417 + x * 2, 179 + y * 2))
            require(matches(hard, ink if alpha >= 128 else background),
                    f"Wrong thresholded lens pixel ({x}, {y}): {hard}")
            require(matches(smooth, blend(background, ink, alpha)),
                    f"Wrong alpha lens pixel ({x}, {y}): {smooth}")
    left = frame.crop((96, 178, 288, 370))
    right = frame.crop((416, 178, 608, 370))
    left_colors = set(left.getdata())
    right_colors = set(right.getdata())
    require(len(left_colors) == 2, f"Thresholded lens has {len(left_colors)} RGB colors")
    require(len(right_colors) >= 40, f"Blended lens has only {len(right_colors)} RGB values")
    print(f"Eight blend samples passed, hard lens {len(left_colors)} RGB values, "
          f"smooth lens {len(right_colors)} values. Theme background {background}.", flush=True)


def verify(program, output):
    xemu = Path(os.environ["XEMU"]).resolve()
    rom = Path(os.environ["MEGA65_ROM"]).resolve()
    output.mkdir(parents=True, exist_ok=True)

    def ready(conn):
        return (read_bytes(conn, VIC4 + 0x11)[0] & 16
                and read_bytes(conn, VIC4 + 0x60)[:2] == bytes((0, 0xc0)))

    with machine_live(xemu, rom, program, "65", output / "glass-signal.log",
                      ready=ready) as (conn, _, window):
        flags = read_bytes(conn, VIC4 + 0x54)[0]
        require(flags & 0x85 == 0x85, f"Missing FCM alpha mode, D054 = {flags:02X}")
        offset = (5 * 40 + 24) * 2
        attrs = read_bytes(conn, 0xff80000 + offset)
        require(attrs[:2] == bytes((0x20, 0x12)), "Wrong alpha or ink Color RAM bytes")
        time.sleep(0.08)
        cold = capture(window, output / "glass-ice.png")
        check_frame(cold, ICE)
        # 0x3c is Space in the native MEGA65 keyboard matrix.
        press(conn, 0x3c)
        wait(lambda: read_bytes(conn, VIC4 + 0x110)[0] == 0x43,
             "Space selects warm background")
        time.sleep(0.08)
        heated = capture(window, output / "glass-ember.png")
        check_frame(heated, EMBER)
        press(conn, 0x3c)
        wait(lambda: read_bytes(conn, VIC4 + 0x110)[0] == 0xe0,
             "Space restores cool background")


def main():
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("prg", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    verify(args.prg.resolve(), args.output.resolve())


if __name__ == "__main__":
    main()
