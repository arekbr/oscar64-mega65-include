"""Verify the H640 Mandelbrot framebuffer and its interactive controls."""
import argparse
import os
from pathlib import Path
import re
import sys
import time

sys.dont_write_bytecode = True
ROOT = Path(__file__).resolve().parents[3]
sys.path[:0] = [str(ROOT / "tests/support"), str(ROOT / "tests/samples/raster")]
from live import capture, machine_live, wait
from native_rom import exit_xemu, press, read_bytes
from native_sample import CPU_IO

POINTS = ((0, 0), (319, 0), (579, 19), (100, 64), (244, 83), (374, 99),
          (540, 97), (639, 99), (374, 100), (159, 147), (639, 199), (320, 145))
VIEWS = ((-9344, 22), (-6400, 7), (-5632, 3))


def pixel_address(x, y):
    return 0x40000 + ((y // 8) * 80 + x // 8) * 64 + (y % 8) * 8 + x % 8


def expected_color(view, x, y):
    left, step = VIEWS[view]
    cx = left + x * step
    cy = (2 * y - 199) * step
    xr = yr = 0
    for i in range(28):
        xx = xr * xr >> 12
        yy = yr * yr >> 12
        if abs(xr) > 8192 or abs(yr) > 8192 or xx + yy > 16384:
            return 32 + i * 4
        xy = (abs(xr * yr) >> 12) * 2
        if (xr < 0) != (yr < 0):
            xy = -xy
        xr, yr = xx - yy + cx, xy + cy
    return 17


def resources(prg):
    listing = prg.with_suffix(".lbl").read_text()
    return {name: int(address, 16) for address, name in
            re.findall(r"^al ([a-fA-F0-9]+) \.(\S+)$", listing, re.M)}


def verify(prg, out, *, quick=False):
    symbols = resources(prg)
    xemu = os.environ["XEMU"]
    rom = Path(os.environ["MEGA65_ROM"])

    def value(conn, name):
        return read_bytes(conn, symbols[name])[0]

    def pixels(conn, view):
        expected = [expected_color(view, x, y) for x, y in POINTS]
        actual = [read_bytes(conn, pixel_address(x, y))[0] for x, y in POINTS]
        assert actual == expected, (expected, actual)
        for (x, y), color in zip(POINTS, actual):
            assert read_bytes(conn, pixel_address(x, 199 - y))[0] == color
        return actual

    start = time.monotonic()
    with machine_live(xemu, rom, prg, "65", out / "fractal.log",
                      ready=lambda conn: read_bytes(conn, CPU_IO + 0xd031)[0] & 0x80) as (conn, process, window):
        wait(lambda: value(conn, "render_complete") == 1, "full 640×200 fractal", timeout=140)
        duration = time.monotonic() - start
        assert value(conn, "bands_done") == 13
        assert read_bytes(conn, CPU_IO + 0xd054)[0] & 0x45 == 0x45
        assert read_bytes(conn, CPU_IO + 0xd058)[:2] == bytes((160, 0))
        first = pixels(conn, 0)
        initial = capture(window, out / "fractal.png")
        assert len(set(initial.getdata())) >= 18, "Fractal colors are missing from the image"
        print(f"PASS H640, 13 DMA bands, fixed-point pixel reference and mirrored rows, {duration:.1f} s including BASIC boot", flush=True)

        if not quick:
            palette = read_bytes(conn, CPU_IO + 0xd120)
            press(conn, 0x3c)  # Space switches on palette cycling.
            wait(lambda: value(conn, "palette_phase") > 2, "palette cycle")
            assert read_bytes(conn, CPU_IO + 0xd120) != palette
            assert pixels(conn, 0) == first
            capture(window, out / "fractal-cycle.png")
            press(conn, 0x3c)
            wait(lambda: value(conn, "cycling") == 0, "palette stops")

            previous = first
            for index, key in enumerate((0x3b, 0x08), start=1):  # Native keys 2 and 3.
                press(conn, key)
                wait(lambda: value(conn, "view") == index, "viewport changes")
                wait(lambda: value(conn, "render_complete") == 1, "zoom frame", timeout=140)
                current = pixels(conn, index)
                assert current != previous
                previous = current
                capture(window, out / f"fractal-zoom-{index + 1}.png")
            print("PASS Space changes RGB without changing the framebuffer; 2 and 3 render distinct viewports", flush=True)
        exit_xemu(conn, process)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("prg", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--quick", action="store_true", help="check the initial view only")
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    verify(args.prg.resolve(), args.output.resolve(), quick=args.quick)


if __name__ == "__main__":
    main()
