#!/usr/bin/env python3
"""Check that visible Xemu frames came from distinct Attic RAM cache slots."""
import argparse
import os
from pathlib import Path
import sys
import time

from PIL import ImageChops

sys.dont_write_bytecode = True
ROOT = Path(__file__).resolve().parents[3]
sys.path[:0] = [str(ROOT / "tests/support"), str(ROOT / "tests/samples/raster")]
from live import capture, machine_live, wait
from native_rom import command, read_bytes
from native_sample import CPU_IO

CACHE = 0x080F8000
FRAME_BYTES = 64000
PAGES = {0x48: 0x40000, 0x50: 0x50000}
# Sample eight FCM glyph runs, including bytes on either side of the
# first slot's 1 MiB boundary. Values come from the emulated RAM bus.
OFFSETS = (0x4B40, 0x58C0, 0x68C0, 0x7CE0, 0x7FF0, 0x8000, 0x9CC0, 0xB700)


def checksum_sample(conn, address):
    return b"".join(read_bytes(conn, address + offset) for offset in OFFSETS)


def visible_page(conn):
    reg = read_bytes(conn, CPU_IO + 0xD061)[0]
    return PAGES.get(reg) if read_bytes(conn, CPU_IO + 0xD011)[0] & 16 else None


def space(conn):
    # Emulated keyboard scan code for Space. Driving it over UART avoids
    # capturing the next page while X11 dispatches the key.
    command(conn, "s ffd3615 3c")
    time.sleep(0.045)
    command(conn, "s ffd3615 7f")


def freeze(conn, window, output, frame_cache):
    space(conn)
    time.sleep(0.10)
    chip = visible_page(conn)
    if chip is None:
        raise RuntimeError("Display did not select either native Chip RAM page.")
    before = checksum_sample(conn, chip)
    picture = capture(window, output)
    if chip != visible_page(conn) or before != checksum_sample(conn, chip):
        raise RuntimeError("Space did not pause Chip RAM DMA playback.")
    hidden_page = PAGES[0x50] if chip == PAGES[0x48] else PAGES[0x48]
    hidden = checksum_sample(conn, hidden_page)
    if before not in frame_cache or hidden not in frame_cache or before == hidden:
        raise RuntimeError("The two Chip RAM pages do not match separate Attic slots.")
    return chip, frame_cache[before], frame_cache[hidden], picture


def verify(prg, output):
    output.mkdir(parents=True, exist_ok=True)
    with machine_live(Path(os.environ["XEMU"]), Path(os.environ["MEGA65_ROM"]),
                      prg, "65", output / "xemu.log",
                      lambda c: read_bytes(c, CPU_IO + 0xD054)[0] & 0x40) as (conn, _, window):
        wait(lambda: visible_page(conn), "16 generated Attic RAM frames", timeout=100)
        frame_cache = {checksum_sample(conn, CACHE + index * FRAME_BYTES): index
                       for index in range(16)}
        if len(frame_cache) != 16:
            raise RuntimeError("Attic frames are missing or their sampled glyph data is identical.")
        page_a, slot_a, hidden_a, first = freeze(conn, window, output / "aurora_a.png", frame_cache)
        for _ in range(4):
            space(conn)
            wait(lambda: visible_page(conn) not in (None, page_a), "alternating Chip RAM page", timeout=4)
            page_b, slot_b, hidden_b, second = freeze(conn, window, output / "aurora_b.png", frame_cache)
            if slot_a != slot_b:
                break
        else:
            raise RuntimeError(f"Expected distinct visible Attic slots, got {slot_a}, {slot_b}.")
        crop = (36, 132, 668, 367)
        a, b = first.crop(crop), second.crop(crop)
        color_count = len(a.getcolors(maxcolors=512) or [])
        red, green, blue = ImageChops.difference(a, b).split()
        unequal = ImageChops.lighter(ImageChops.lighter(red, green), blue)
        changed = a.width * a.height - unequal.histogram()[0]
        if color_count < 50 or changed < 12000:
            raise RuntimeError(f"The visible aurora is missing or static ({color_count} colors, {changed} pixels).")
        print("16 distinct Attic frames sampled and VIC-IV display alternation observed.")
        print(f"Both Chip RAM pages hold valid cache frames: visible slot {slot_a} at "
              f"${page_a:05X} and hidden slot {hidden_a}; then visible slot {slot_b} at "
              f"${page_b:05X} and hidden slot {hidden_b}.")
        print(f"Live H320 FCM image: {color_count} colors and {changed} changed pixels in the aurora crop.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("prg", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    verify(args.prg.resolve(), args.output.resolve())
