"""Measure native raster effects from the Oscar64 examples."""
from collections import Counter
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import time

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "tests/support"))
from native_rom import command, exit_xemu, machine, read_bytes
from native_sample import require_basic65_prg, require_vic4, vic4_pixel
from live import capture, machine_live

ORANGE = (240, 96, 0)

PALETTE = ("000000", "f0f0f0", "f00000", "00f0f0", "f000f0", "00f000",
           "0000f0", "f0f000", "f06000", "a04000", "f07070", "505050",
           "808080", "90f090", "9090f0")


def compile_sample(compiler, source, output, flags=()):
    args = [compiler, "-n", "-O2", "-tm=mega65", "-tf=prg",
            f"-i={ROOT / 'include'}", f"-o={output}", *flags, source]
    with output.with_suffix(".build.log").open("wb") as stream:
        subprocess.run(args, cwd=source.parent, stdout=stream, stderr=subprocess.STDOUT,
                       check=True)


def symbols(prg):
    return {name: int(address, 16) for address, name in re.findall(
        r"^al ([a-fA-F0-9]+) \.(\S+)$", prg.with_suffix(".lbl").read_text(), re.MULTILINE)}


def poll(predicate, description, timeout=12):
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        result = predicate()
        if result:
            return result
        time.sleep(0.06)
    raise RuntimeError(f"Timed out waiting for {description}.")


def colorbars(compiler, xemu, rom, artifacts, upstream):
    source = ROOT / "samples/mega65/rasterirq/colorbars.c"
    prg = artifacts / "colorbars.prg"
    compile_sample(compiler, source, prg)
    frame = symbols(prg)["frames"]
    with machine(xemu, rom, prg.with_suffix(".xemu.log"),
                 ("-prg", str(prg), "-prgmode", "65")) as (conn, process):
        poll(lambda: read_bytes(conn, frame)[0] >= 3, "three complete raster schedules")
        require_vic4(conn)
        actual = tuple(vic4_pixel(conn, 40, 168 + 16 * index) for index in range(15))
        exit_xemu(conn, process)
    require_basic65_prg(prg, prg.with_suffix(".xemu.log"))
    (artifacts / "colorbars.pixels").write_text("\n".join(actual) + "\n")
    if actual != PALETTE:
        raise RuntimeError("Colorbars does not show all 15 bands in palette order.")
    print(f"PASS samples/rasterirq/colorbars.c: live VIC-IV pixels {' '.join(actual)}", flush=True)


def movingbars(compiler, xemu, rom, artifacts, upstream):
    source = ROOT / "samples/mega65/rasterirq/movingbars.c"
    prg = artifacts / "movingbars.prg"
    compile_sample(compiler, source, prg)
    frame = symbols(prg)["frames"]
    with machine_live(xemu, rom, prg, "65", prg.with_suffix(".xemu.log"),
                      ready=lambda conn: read_bytes(conn, frame)[0] >= 3) as (conn, process, window):
        red = (240, 0, 0)
        yellow = (240, 240, 0)
        borders = []
        for i in range(6):
            image = capture(window, prg.with_suffix(f".frame-{i}.png"))
            stripes = [[y for y in range(image.height) if image.getpixel((4, y)) == color]
                       for color in (red, yellow)]
            if all(len(stripe) >= 20 for stripe in stripes):
                borders.append(tuple(stripe[0] for stripe in stripes))
            time.sleep(.15)
        exit_xemu(conn, process)
    if len({front for front, _ in borders}) < 2 or len({back for _, back in borders}) < 2:
        raise RuntimeError(f"Expected both moving bands in multiple raster positions. Observed {borders}.")
    print(f"PASS samples/rasterirq/movingbars.c: red and yellow moving VIC-IV bands {borders}", flush=True)


def openborder(compiler, xemu, rom, artifacts, upstream):
    source = ROOT / "samples/mega65/rasterirq/openborder.c"
    asset = f"-i={upstream / 'samples/resources'}"
    for closed in (False, True):
        tag = "openborder-closed" if closed else "openborder"
        prg = artifacts / f"{tag}.prg"
        flags = (asset, "-dP8_BORDER_CLOSED") if closed else (asset,)
        compile_sample(compiler, source, prg, flags)
        with machine_live(xemu, rom, prg, "65", prg.with_suffix(".xemu.log")) as (conn, process, window):
            rows = set()
            deadline = time.monotonic() + 5.0
            while time.monotonic() < deadline:
                shot = capture(window, prg.with_suffix(".frame.png"))
                orange_pixels = Counter(offset // shot.width for offset, pixel in enumerate(shot.getdata())
                                        if pixel == ORANGE)
                rows.update(row for row, count in orange_pixels.items() if count >= 5)
                if not closed and any(row >= 515 for row in rows):
                    shot.save(prg.with_suffix(".below-normal-border.png"))
                    break
            exit_xemu(conn, process)
        last = max(rows, default=-1)
        if last < 0 or (closed and last >= 515) or (not closed and last < 515):
            raise RuntimeError(
                f"{tag}: expected visible sprites with the specified border, observed last row {last}.")
        print(f"{tag}: orange sprite tiles rendered to output row {last}", flush=True)
    print("PASS samples/rasterirq/openborder.c: extended border and clipped control", flush=True)


def run(artifacts, cases):
    compiler = shutil.which(os.environ.get("OSCAR64", "oscar64"))
    xemu = shutil.which(os.environ.get("XEMU", "xmega65"))
    rom = Path(os.environ["MEGA65_ROM"]).resolve()
    upstream = Path(os.environ["OSCAR64_SOURCE"]).resolve()
    if not compiler or not xemu:
        raise RuntimeError("Set OSCAR64 and XEMU to the pinned executables.")
    artifacts.mkdir(parents=True, exist_ok=True)
    for case in cases:
        NATIVE[case](compiler, xemu, rom, artifacts, upstream)


NATIVE = {fn.__name__: fn for fn in (colorbars, movingbars, openborder)}


if __name__ == "__main__":
    try:
        cases = sys.argv[1:] or tuple(NATIVE)
        if os.environ.get("ARTIFACTS"):
            run(Path(os.environ["ARTIFACTS"]).resolve() / "raster", cases)
        else:
            with tempfile.TemporaryDirectory(prefix="m65-raster-") as directory:
                run(Path(directory), cases)
    except (KeyError, OSError, RuntimeError, subprocess.SubprocessError) as error:
        sys.exit(f"Raster samples: {error}")
