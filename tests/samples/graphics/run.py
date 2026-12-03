"""Build original Oscar64 graphics examples with their native MEGA65 adapters."""
from argparse import ArgumentParser
from collections import Counter
from concurrent.futures import ThreadPoolExecutor, as_completed
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import time

from PIL import Image

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "tests/support"))
from native_rom import command, exit_xemu, machine, press, read_bytes, type_keys, wait_byte

PIN = "156307c3e6433839858feae59dea9dac400720bf"
SAMPLES = ROOT / "samples/mega65"
CASES = {
    "fractals/mbfixed": ("mc", "fixed-point escape bands and paired raster colors"),
    "fractals/mbhires": ("mono", "independent Mandelbrot escape samples and 320x200 pixels"),
    "fractals/mbmulti": ("mc", "floating-point escape bands and paired raster colors"),
    "fractals/mbmulti3d": ("mc", "lit projected Mandelbrot relief with clear horizon"),
    "fractals/mbtext": ("text", "all 1000 escape counts and solid text-cell pixels"),
    "fractals/mbzoom": ("text", "keyboard zoom changes the original color map"),
    "hires/bitblit": ("mono", "eleven raster operations in their original tiles"),
    "hires/cube3d": ("mono", "two frames of the fixed-point rotating cube"),
    "hires/fractaltree": ("mono", "recursive branching and attached vertical trunk"),
    "hires/func3d": ("mono", "projected, depth-sorted and shaded function surface"),
    "hires/lines": ("mono", "original four-sided line pattern in every quadrant"),
    "hires/polygon": ("mono", "filled and outlined polygon scene"),
    "hires/qsort": ("mono", "shuffled bars become all 160 ordered heights"),
    "hires/splitscreen": ("split", "live PAL bitmap/text raster split and typed circle coordinates"),
    "hiresmc/floodfill": ("mc", "seed pixels change to flood-fill colors"),
    "hiresmc/func3d": ("mc", "projected function surface with multicolor shading"),
    "hiresmc/paint": ("mc", "keyboard color select and brush stamp with VIC-IV cursor"),
    "hiresmc/polygon": ("mc", "filled polygons display all four bitmap colors"),
    "particles/fireworks_hires": ("mono", "nonempty particle frames from updates 40 and 100"),
    "particles/fireworks_ptr": ("mc", "pointer-based particle frames from updates 40 and 100"),
    "particles/fireworks_stripe": ("mc", "striped particle frames from updates 40 and 100"),
}
CHECKPOINTS = {"hires/cube3d", "hiresmc/floodfill"}


def memory(conn, start, count):
    data = bytearray()
    for offset in range(0, count, 256):
        reply = command(conn, f"M {start + offset:x}")
        values = re.findall(rb":([0-9A-F]{8}):([0-9A-F]{32})", reply)
        if [int(address, 16) for address, _ in values] != list(range(start + offset, start + offset + 256, 16)):
            raise RuntimeError(f"Bad monitor dump at ${start + offset:X}")
        data.extend(b"".join(bytes.fromhex(value.decode("ascii")) for _, value in values))
    return bytes(data[:count])


def check(condition, message):
    if not condition:
        raise RuntimeError(message)


class Frame:
    def __init__(self, conn, mode, prefix):
        ctrl = read_bytes(conn, 0x777d010)
        timing = read_bytes(conn, 0x777d050)
        addresses = read_bytes(conn, 0x777d060)
        self.multicolor = mode == "mc"
        self.text = mode == "text"
        self.background = read_bytes(conn, 0x777d021)[0]
        self.screen_address = int.from_bytes(addresses[:3], "little")
        self.bits_address = int.from_bytes(addresses[8:11], "little")
        check(bool(ctrl[1] & 0x20) != self.text, "Wrong bitmap enable bit")
        check(bool(ctrl[6] & 0x10) == self.multicolor, "Wrong multicolor mode")
        check(timing[8:10] == b"\x28\0" and timing[14] == 40 and not timing[13] & 128,
              "Incorrect row pitch, column count or HOTREG")
        check(self.screen_address == 0x4000 if self.text else self.screen_address in (0x8400, 0x9c00),
              f"Unexpected screen address ${self.screen_address:X}")
        self.screen = memory(conn, self.screen_address, 1000)
        self.colors = memory(conn, 0xff80000 + int.from_bytes(addresses[4:6], "little"), 1000)
        self.bitmap = b""
        if not self.text:
            check(self.bits_address == 0xa000, f"Unexpected bitmap address ${self.bits_address:X}")
            self.bitmap = memory(conn, self.bits_address, 8000)
            prefix.with_suffix(".bitmap.bin").write_bytes(self.bitmap)
        prefix.with_suffix(".screen.bin").write_bytes(self.screen)
        prefix.with_suffix(".colors.bin").write_bytes(self.colors)
        prefix.with_suffix(".registers").write_text(
            f"D010 {ctrl.hex(' ')}\nD050 {timing.hex(' ')}\nD060 {addresses.hex(' ')}\n")

    def pixel(self, x, y):
        byte = self.bitmap[(y // 8) * 320 + (x // 8) * 8 + y % 8]
        if self.multicolor:
            return (byte >> (6 - (x % 8 // 2) * 2)) & 3
        return (byte >> (7 - x % 8)) & 1

    def color(self, x, y):
        if self.text:
            return self.colors[y * 40 + x] & 15
        cell = y // 8 * 40 + x // 8
        attributes = self.screen[cell]
        if self.multicolor:
            return (self.background, attributes >> 4, attributes & 15,
                    self.colors[cell] & 15)[self.pixel(x, y)]
        return attributes >> 4 if self.pixel(x, y) else attributes & 15


def escape(cx, cy, limit):
    x = y = 0.0
    for iteration in range(limit):
        if x * x + y * y > 4:
            return iteration
        x, y = x * x - y * y + cx, 2 * x * y + cy
    return limit


def check_fractal(case, frame):
    if case == "fractals/mbtext":
        expected = bytes(escape(x * 3.5 / 40 - 2.5, y * 2.0 / 25 - 1, 15) - 1
                         for y in range(25) for x in range(40))
        check(frame.colors == expected and frame.screen == bytes([160]) * 1000,
              "Text Mandelbrot differs from the independent escape calculation")
        return
    if case == "fractals/mbhires":
        points = ((0, 0), (319, 199), (160, 100), (195, 100), (240, 100), (315, 100),
                  (75, 35), (86, 155), (130, 180), (160, 15), (216, 89), (254, 103))
        for x, y in points:
            expected = escape(x * 3.5 / 320 - 2.5, y * 2.0 / 200 - 1, 32) < 32
            check(frame.pixel(x, y) == expected, f"Mandelbrot escape mask differs at {(x, y)}")
        return
    if case in {"fractals/mbfixed", "fractals/mbmulti"}:
        for x, y in ((0, 0), (8, 24), (16, 50), (25, 50), (69, 50), (89, 50), (120, 50), (159, 99)):
            iteration = escape(x * 3.5 / 160 - 2.5, y * 2.4 / 100 - 1.2, 32)
            patterns = (0xff, 0xff, 0xee, 0xbb, 0xaa, 0xaa, 0x88, 0x22,
                        0x44, 0x11, 0x55, 0x55, 0xdd, 0x77, 0x33, 0xcc)
            index = (iteration & 7) * 2
            expected = tuple((patterns[index + i] >> (6 - 2 * (x % 4))) & 3
                             for i in range(2)) if iteration < 32 else (0, 0)
            actual = tuple(frame.pixel(x * 2, y * 2 + i) for i in range(2))
            check(actual == expected, f"Multicolor escape bands differ at {(x, y)}")
    elif case == "fractals/mbmulti3d":
        check(not any(frame.pixel(x, y) for x in range(0, 320, 2) for y in range(20)),
              "Relief has pixels above its projection horizon")
        check(len(set(frame.bitmap)) >= 8 and any(frame.bitmap[2000:]), "Relief lacks visible projected shading")


def check_pixels(case, frame, earlier):
    if case.startswith("fractals/") and case != "fractals/mbzoom":
        check_fractal(case, frame)
    if frame.text:
        check(len(set(frame.colors)) >= 12, "Insufficient text fractal colors")
        if earlier is not None:
            check(sum(a != b for a, b in zip(frame.colors, earlier.colors)) > 100,
                  "Zoom did not update the fractal")
        return

    count = sum(byte != 0 for byte in frame.bitmap)
    check(count >= (10 if case.startswith("particles/") or case == "hiresmc/paint" else 100),
          f"Only {count} bitmap bytes are in use")
    if case == "hires/bitblit":
        tile_counts = []
        for i in range(1, 12):
            x, y = 80 * (i % 4) + 8, 66 * (i // 4) + 1
            tile_counts.append(sum(frame.pixel(x + dx, y + dy) for dx in range(64) for dy in range(64)))
        check(len(set(tile_counts)) >= 7, f"Raster-operation tiles look alike: {tile_counts}")
    if case == "hires/fractaltree":
        check(sum(frame.pixel(139, y) or frame.pixel(140, y) for y in range(170, 200)) >= 27,
              "Fractal tree is missing the vertical trunk")
        check(any(frame.pixel(x, y) for x in range(40, 100) for y in range(130)),
              "Fractal tree is missing its branching crown")
    if case.endswith("/func3d"):
        check(sum(bool(frame.pixel(x, y)) for x in range(60, 260) for y in range(55, 175)) > 1800,
              "No large projected function surface away from the title")
    if case == "hires/lines":
        for x0 in (0, 160):
            for y0 in (0, 100):
                check(sum(frame.pixel(x, y) for x in range(x0, x0 + 160) for y in range(y0, y0 + 100)) > 150,
                      "Line drawing leaves a quadrant empty")
    if case.endswith("/polygon"):
        check(len(set(frame.bitmap)) > 30 and frame.bitmap.count(0x55) > 50,
              "Polygon fill lacks edge detail or dither")
    if case == "hires/qsort":
        for column in range(160):
            x, threshold = column * 2, 159 - column
            check(all(frame.pixel(x, y) == (y >= threshold) for y in range(161)),
                  f"Incorrect sorted bar for value {threshold}")
    if case == "hiresmc/floodfill":
        check(frame.pixel(60, 140) == 3, "Second flood fill did not recolor its seed")
        check(earlier.pixel(210, 100) != 2 and earlier.pixel(60, 140) != 3,
              "Flood-fill control already had final colors")
    if case == "hiresmc/paint":
        check(not any(earlier.bitmap) and frame.pixel(160, 100) == 3 and frame.pixel(140, 100) == 0,
              "Selection 3 and Space did not stamp the selected brush")
    if earlier is not None:
        difference = sum(a != b for a, b in zip(frame.bitmap, earlier.bitmap))
        check(difference >= (10 if case.startswith("particles/") or case == "hiresmc/paint" else 60),
              f"Expected an animation or input effect, got {difference} changed bytes")


def check_screenshot(case, png, frame):
    with Image.open(png) as picture:
        image = picture.convert("RGB")
    check(image.size == (800, 625), "Unexpected PAL texture size")
    if case == "hiresmc/paint":
        check(image.getpixel((400, 290)) == image.getpixel((386, 304)) == (240, 240, 240),
              "The native crosshair sprite is missing")
    coords = ((x, y, 88 + 16 * x, 112 + 16 * y) for y in range(25) for x in range(40)) if frame.text else (
        (x, y, 80 + 2 * x, 104 + 2 * y) for y in range(200) for x in range(0, 320, 2 if frame.multicolor else 1))
    colors = {}
    for x, y, px, py in coords:
        # A separate sprite depicts the paint cursor over the bitmap.
        if case == "hiresmc/paint" and 148 <= x <= 183 and 91 <= y <= 114 and (
            y == 100 or 159 <= x <= 160
        ):
            continue
        index = frame.color(x, y)
        rgb = image.getpixel((px, py))
        check(colors.setdefault(index, rgb) == rgb,
              f"Visible pixel {(px, py)} disagrees with bitmap/color index {index}")
    check(len(colors) == len(set(colors.values())) >= 2, "Distinct palette colors were not visible")
    return colors


def live_color(conn, x, y):
    # Xemu's debug pixel is eight pixels ahead of the visible X position.
    command(conn, f"s ffd307d {(x + 8) & 255:02x} {y & 255:02x} "
                  f"{(y >> 4 & 0xf0) | ((x + 8) >> 8):02x}")
    time.sleep(.08)
    mode = read_bytes(conn, 0xffd307c)[0] & 0x3f
    rgb = []
    for channel in (0x40, 0x80, 0xc0):
        command(conn, f"s ffd307c {mode | channel:02x}")
        rgb.append(read_bytes(conn, 0xffd307d)[0])
    return bytes(rgb).hex()


def split_screen(xemu, rom, directory, args):
    samples = ((80, 105), (82, 105), (80, 426), (124, 426))
    with machine(xemu, rom, directory / "xemu.log", args) as (conn, process):
        wait_byte(conn, 0x1600, 0x31)
        regions = [live_color(conn, *point) for point in samples]
        check(regions == ["000000", "f0f0f0", "f0f000", "000000"],
              f"Live checkerboard and text areas differ: {regions}")
        before = memory(conn, 0xa000, 8000)
        type_keys(conn, "112 44 14\n")
        wait_byte(conn, 0x1600, 0x32)
        check(read_bytes(conn, 0x8748).startswith(b"112 44 14"),
              "The native editor did not echo the three coordinates")
        points = ((276, 192), (280, 192), (304, 192), (330, 192), (332, 192))
        circle = [live_color(conn, *point) for point in points]
        check(circle == ["000000", "f0f0f0", "f0f0f0", "f0f0f0", "000000"],
              f"Typed circle did not change the live bitmap pixels: {circle}")
        after = memory(conn, 0xa000, 8000)
        exit_xemu(conn, process)
    difference = sum(a != b for a, b in zip(before, after))
    check(difference > 60, "Typing coordinates did not draw a circle")
    (directory / "before.bitmap.bin").write_bytes(before)
    (directory / "display.bitmap.bin").write_bytes(after)
    (directory / "pixels.json").write_text(json.dumps({
        "split": list(zip(samples, regions)), "circle": list(zip(points, circle)),
        "changed_bytes": difference
    }, indent=2) + "\n")


def build(compiler, upstream, case, directory, opt):
    name = Path(case)
    patch = SAMPLES / name.with_suffix(".patch")
    adapted = SAMPLES / name.with_suffix(".c")
    if patch.is_file():
        adapted = directory / name.with_suffix(".c").name
        subprocess.run(["patch", "--batch", "--fuzz=0", "-o", adapted,
                        upstream / "samples" / name.with_suffix(".c"), patch], check=True,
                       stdout=subprocess.DEVNULL)
    prg = directory / (name.name + ".prg")
    args = [compiler, "-tm=mega65", "-tf=prg", "-n", f"-O{opt}",
            f"-i={ROOT / 'include'}", f"-i={SAMPLES / 'hires'}", f"-i={SAMPLES / 'rasterirq'}",
            f"-o={prg}", "-dM65_SAMPLE_TEST", adapted]
    with (directory / "build.log").open("w") as log:
        subprocess.run(args, stdout=log, stderr=subprocess.STDOUT, check=True)
    return prg


def replay(compiler, upstream, xemu, rom, output, case, opt):
    mode, oracle = CASES[case]
    directory = output / (case.replace("/", "-") + f"-O{opt}")
    directory.mkdir(parents=True, exist_ok=True)
    prg = build(compiler, upstream, case, directory, opt)
    png = directory / "frame.png"
    args = ("-prg", str(prg), "-prgmode", "65", "-sleepless", "-videostd", "0",
            "-lockvideostd")
    if mode == "split":
        split_screen(xemu, rom, directory, args)
        print(f"PASS samples/{case}.c -O{opt}: {oracle}", flush=True)
        return
    args += ("-screenshot", str(png))
    earlier = None
    with machine(xemu, rom, directory / "xemu.log", args) as (conn, process):
        if case in CHECKPOINTS or case.startswith("particles/") or case in {
            "hires/qsort", "hiresmc/paint", "fractals/mbzoom"
        }:
            wait_byte(conn, 0x1600, 0x31, 125)
            earlier = Frame(conn, mode, directory / "before")
            type_keys(conn, "3 " if case == "hiresmc/paint" else "+" if case == "fractals/mbzoom" else "1")
            wait_byte(conn, 0x1600, 0x5a if case == "hires/qsort" else 0x32, 125)
            if case == "hiresmc/floodfill":
                first_fill = Frame(conn, mode, directory / "first-fill")
                check(first_fill.pixel(210, 100) == 2, "First flood fill did not recolor its seed")
                type_keys(conn, "1")
                wait_byte(conn, 0x1600, 0x33, 125)
        else:
            wait_byte(conn, 0x1600, 0x5a, 125)
        frame = Frame(conn, mode, directory / "display")
        if case == "hiresmc/floodfill":
            # The original rand() calls in the argument list can execute
            # in different orders, giving connected or separate regions.
            connected = first_fill.pixel(60, 140) == 2
            check(frame.pixel(210, 100) == (3 if connected else 2),
                  "Second fill did not match the first fill's connected region")
        exit_xemu(conn, process)
    check_pixels(case, frame, earlier)
    colors = check_screenshot(case, png, frame)
    metrics = {"oracle": oracle, "palette": colors,
               "image_sha256": hashlib.sha256(frame.bitmap or frame.colors).hexdigest(),
               "nonzero_bitmap_bytes": sum(byte != 0 for byte in frame.bitmap),
               "packed_bytes": dict(Counter(frame.bitmap).most_common(10))}
    (directory / "result.json").write_text(json.dumps(metrics, indent=2) + "\n")
    print(f"PASS samples/{case}.c -O{opt}: {oracle}", flush=True)


def main(output, args):
    compiler = shutil.which(os.environ.get("OSCAR64", "oscar64"))
    xemu = shutil.which(os.environ.get("XEMU", "xmega65"))
    rom = Path(os.environ["MEGA65_ROM"]).resolve()
    upstream = Path(os.environ["OSCAR64_SOURCE"]).resolve()
    if not all((compiler, xemu)):
        raise RuntimeError("Set OSCAR64 and XEMU to the corresponding executables")
    if subprocess.check_output(["git", "-C", upstream, "rev-parse", "HEAD"], text=True).strip() != PIN:
        raise RuntimeError(f"Expected Oscar64 source commit {PIN}")
    work = [(case, opt) for case in CASES if not args.cases or case in args.cases for opt in args.optimization]
    failed = []
    with ThreadPoolExecutor(max_workers=args.jobs) as executor:
        jobs = {executor.submit(replay, compiler, upstream, xemu, rom, output, case, opt): (case, opt)
                for case, opt in work}
        for job in as_completed(jobs):
            case, opt = jobs[job]
            try:
                job.result()
            except Exception as error:
                failed.append(case)
                print(f"FAIL {case} -O{opt}: {error}", file=sys.stderr, flush=True)
    if failed:
        raise SystemExit(1)
    print(f"PASS {len(work)} MEGA65 graphics trials")


if __name__ == "__main__":
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("cases", nargs="*")
    parser.add_argument("--jobs", type=int, default=3)
    parser.add_argument("-O", "--optimization", action="append", type=int, choices=(0, 2))
    args = parser.parse_args()
    if unknown := set(args.cases) - CASES.keys():
        parser.error(f"Unknown samples: {sorted(unknown)}")
    if not args.optimization:
        args.optimization = [2]
    try:
        if output := os.environ.get("ARTIFACTS"):
            main(Path(output).resolve() / "graphics", args)
        else:
            with tempfile.TemporaryDirectory(prefix="m65-sample-graphics-") as directory:
                main(Path(directory), args)
    except (OSError, KeyError, RuntimeError, subprocess.SubprocessError) as error:
        sys.exit(f"Graphics run: {error}")
