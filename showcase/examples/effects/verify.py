#!/usr/bin/env python3
"""Check Orbital Freight's RAM, palette pixels and independent layer movement."""
import argparse
import os
from pathlib import Path
import sys
import time

sys.dont_write_bytecode = True
ROOT = Path(__file__).resolve().parents[3]
sys.path[:0] = [str(ROOT / "tests/support"), str(ROOT / "tests/samples/raster")]
from live import capture, machine_live, wait, xdo
from native_rom import read_bytes
from native_sample import CPU_IO

ROW_ENTRIES = 93
ROW_BYTES = ROW_ENTRIES * 2
FAR_GOTO, NEAR_GOTO, CRAFT_GOTO = 40, 62, 84
ART_GLYPH = 0x7A00 // 64
FAR_ROW, NEAR_ROW, CRAFT_ROW = 9, 13, 11
FAR_TILE, NEAR_TILE = 53, 181
FAR_RGB = {(154, 82, 147), (102, 53, 121), (60, 43, 95), (36, 31, 72), (24, 20, 50)}
NEAR_RGB = {(64, 182, 191), (156, 241, 238), (210, 124, 91),
            (244, 202, 125), (74, 78, 124), (146, 98, 177)}
CRAFT_RGB = {(244, 237, 218), (204, 196, 221), (142, 122, 176),
             (198, 250, 243), (94, 190, 213), (28, 89, 134), (62, 54, 105)}
VIEW_LEFT, VIEW_RIGHT = 36, 668


def word_at(conn, address):
    return int.from_bytes(read_bytes(conn, address)[:2], "little")


def layer_phase(conn, screen, row, index, first_tile):
    # One monitor read returns the offset and glyph words together.
    entry = read_bytes(conn, screen + row * ROW_BYTES + index * 2)
    fine = (-int.from_bytes(entry[:2], "little")) & 15
    coarse = int.from_bytes(entry[2:4], "little") - first_tile
    if not 0 <= coarse < 16:
        raise RuntimeError(f"Unexpected RRB glyph index {coarse}.")
    return coarse * 16 + fine


def displayed_screen(conn):
    screen = word_at(conn, CPU_IO + 0xD060)
    if screen not in (0x4000, 0x5400):
        raise RuntimeError(f"Unexpected VIC-IV screen ${screen:04X}.")
    return screen


def far_phase(conn):
    return layer_phase(conn, displayed_screen(conn), FAR_ROW, FAR_GOTO, ART_GLYPH + FAR_TILE)


def state(conn):
    screen = displayed_screen(conn)
    far = layer_phase(conn, screen, FAR_ROW, FAR_GOTO, ART_GLYPH + FAR_TILE)
    near = layer_phase(conn, screen, NEAR_ROW, NEAR_GOTO, ART_GLYPH + NEAR_TILE)
    craft = word_at(conn, screen + CRAFT_ROW * ROW_BYTES + CRAFT_GOTO * 2)
    return screen, far, near, craft


def pixels(image, colors, top, bottom):
    rgb = image.load()
    return {(x, y): rgb[x, y] for y in range(top, bottom)
            for x in range(VIEW_LEFT, VIEW_RIGHT) if rgb[x, y] in colors}


def shifted_match(first, second, dx):
    projected = {(x + dx, y): rgb for (x, y), rgb in first.items()
                 if VIEW_LEFT <= x + dx < VIEW_RIGHT}
    observed = {(x, y): rgb for (x, y), rgb in second.items()
                if VIEW_LEFT <= x - dx < VIEW_RIGHT}
    union = projected.keys() | observed.keys()
    return sum(projected.get(point) == observed.get(point) for point in union) / len(union)


def compare(first, second, name, colors, y_range, dx, threshold):
    a = pixels(first, colors, *y_range)
    b = pixels(second, colors, *y_range)
    if min(len(a), len(b)) < 700:
        raise RuntimeError(f"{name} has too few visible pixels for a motion test.")
    moving = shifted_match(a, b, dx)
    fixed = shifted_match(a, b, 0)
    if moving < threshold or moving < fixed + 0.20:
        raise RuntimeError(f"{name}: expected {dx:+d}px, match {moving:.2%}, static {fixed:.2%}.")
    print(f"{name}: {dx:+d}px, translated RGB match {moving:.1%}, static {fixed:.1%}")


def snapshot(conn, window, path):
    xdo("key", "space")
    time.sleep(0.13)
    before = state(conn)
    image = capture(window, path)
    if before != state(conn):
        raise RuntimeError("Space did not pause all screen-list updates.")
    return before, image


def verify(prg, output):
    output.mkdir(parents=True, exist_ok=True)
    with machine_live(Path(os.environ["XEMU"]), Path(os.environ["MEGA65_ROM"]),
                      prg, "65", output / "xemu.log",
                      lambda c: read_bytes(c, CPU_IO + 0xD05E)[0] == ROW_ENTRIES
                      and read_bytes(c, CPU_IO + 0xD011)[0] & 16) as (conn, _, window):
        flags = read_bytes(conn, CPU_IO + 0xD054)[0]
        if flags & 0x45 != 0x45:
            raise RuntimeError("Expected CHR16, FCLRHI and VFAST to be active.")
        if word_at(conn, CPU_IO + 0xD058) != ROW_BYTES:
            raise RuntimeError("VIC-IV row stride differs from the packed list.")
        for row, index, expected in ((FAR_ROW, FAR_GOTO, b"\x90\x00\x08\x40"),
                                     (NEAR_ROW, NEAR_GOTO, b"\x90\x00\x08\x60"),
                                     (CRAFT_ROW, CRAFT_GOTO, b"\x90\x00\x00\x00")):
            address = 0xFF80000 + row * ROW_BYTES + index * 2
            if read_bytes(conn, address)[:4] != expected:
                raise RuntimeError("DMA did not upload the transparent RRB attribute list.")

        phase_a, first = snapshot(conn, window, output / "paused_a.png")

        # Wait at least eight mountain pixels before pausing again. Poll only
        # the far layer: a full state() read can skip this six-pixel window.
        # Record the final phase from RAM instead of assuming host timings.
        xdo("key", "space")
        wait(lambda: 8 <= (far_phase(conn) - phase_a[1]) % 256 <= 13,
             "movement of both RRB layers", timeout=4)
        phase_b, second = snapshot(conn, window, output / "paused_b.png")

        far_dx = (phase_b[1] - phase_a[1]) % 256
        near_dx = (phase_b[2] - phase_a[2]) % 256
        craft_dx = phase_b[3] - phase_a[3]
        if not (8 <= far_dx <= 18 and abs(near_dx - 4 * far_dx) <= 2 and abs(craft_dx) >= 6):
            raise RuntimeError(f"Expected independent phases, got {phase_a} and {phase_b}.")
        if first.crop((36, 108, 668, 269)).tobytes() != second.crop((36, 108, 668, 269)).tobytes():
            raise RuntimeError("Static sky pixels changed when the RRB lists moved.")

        compare(first, second, "Mountains", FAR_RGB, (292, 320), -2 * far_dx, 0.63)
        compare(first, second, "City", NEAR_RGB, (325, 420), -2 * near_dx, 0.84)
        compare(first, second, "Courier", CRAFT_RGB, (280, 325), 2 * craft_dx, 0.82)
        print(f"Native H320 VIC-IV and transparent RRB passes; screen phase {phase_a} -> {phase_b}.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("prg", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    verify(args.prg.resolve(), args.output.resolve())
