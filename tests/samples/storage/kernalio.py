#!/usr/bin/env python3
"""Run the native KERNAL disk samples against private D81 images."""

from concurrent.futures import ThreadPoolExecutor
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import time

from PIL import Image

sys.dont_write_bytecode = True
REPO = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(REPO / "tests/support"))
from native_rom import exit_xemu, machine, read_bytes, type_keys

CHARS = bytes(range(128))
SCORES = (("AAA", 10000), ("BBB", 9000), ("CCC", 8000), ("DDD", 4000))
SCORE_DATA = b"".join(struct.pack("<5sH", name.encode(), points) for name, points in SCORES)
MONO_BITMAP = (bytes([0xff]) * 160 + bytes(160)) * 25


def executable(variable, default):
    value = shutil.which(os.environ.get(variable, default))
    if not value:
        raise RuntimeError(f"Set {variable} to the {default} executable")
    return value


def build(compiler, source, directory, flags=()):
    target = directory / (source.stem + ".prg")
    with target.with_suffix(".build.log").open("w") as log:
        subprocess.run(
            [compiler, "-tm=mega65", "-tf=prg", "-n", "-O2",
             f"-i={REPO / 'include'}", f"-o={target}", *flags, source],
            stdout=log, stderr=subprocess.STDOUT, check=True,
        )
    return target


def setup_disk(c1541, directory, files):
    disk = directory / "fixture.d81"
    disk.unlink(missing_ok=True)
    args = [c1541, "-format", "storage,65", "d81", disk]
    for name, data in files.items():
        path = directory / (name + ".input")
        path.write_bytes(data)
        args.extend(("-write", path, name))
    with (directory / "disk.log").open("w") as log:
        subprocess.run(args + ["-list"], stdout=log, stderr=subprocess.STDOUT, check=True)
    return disk


def read_disk(c1541, disk, name):
    path = disk.with_name(name + ".readback")
    path.unlink(missing_ok=True)
    subprocess.run([c1541, "-attach", disk, "-read", name, path],
                   capture_output=True, check=True, timeout=15)
    return path.read_bytes()


def run_native(xemu, rom, prg, disk, bitmap=False):
    prefix = prg.with_name(prg.stem + "-returned") if bitmap else prg
    screen = prefix.with_suffix(".screen")
    ram = prefix.with_suffix(".ram")
    with machine(xemu, rom, prefix.with_suffix(".xemu.log"), (
        "-8", str(disk), "-prg", str(prg), "-prgmode", "65", "-prgexit",
        "-dumpscreen", str(screen), "-dumpmem", str(ram),
    )) as (conn, process):
        if bitmap:
            wait_bitmap(conn, prg.stem)
            type_keys(conn, "\n")
        if process.wait(timeout=45):
            raise RuntimeError(f"BASIC 65 failed when running {prg}")
    text = screen.read_text()
    if "READY." not in text:
        raise RuntimeError(f"Expected the BASIC 65 READY prompt in {screen}")
    return text, ram.read_bytes()


def symbol(prg, name):
    labels = prg.with_suffix(".lbl").read_text()
    match = re.search(rf"^al ([0-9a-f]+) \.[_]?{name}$", labels, re.MULTILINE | re.IGNORECASE)
    if not match:
        raise RuntimeError(f"Missing {name} in the listing for {prg}")
    return int(match[1], 16)


def fixture_lzo(compiler, c1541, directory, parts):
    source = directory / "pack.c"
    source.write_text("int main(void) { return 0; }\n")
    args = [compiler, "-tm=mega65", "-tf=prg", "-n", "-o=pack.prg", "-d81=pack.d81"]
    for name, data in parts.items():
        raw = directory / (name + ".bin")
        raw.write_bytes(data)
        args.append(f"-fz={raw.name}")
    with source.with_suffix(".log").open("w") as log:
        subprocess.run(args + [source.name], cwd=directory, stdout=log,
                       stderr=subprocess.STDOUT, check=True)
    streams = [read_disk(c1541, directory / "pack.d81", name) for name in parts]
    if any(not stream or stream[-1] for stream in streams):
        raise RuntimeError("The upstream compressor did not emit complete LZO streams")
    return b"".join(streams)


def wait_bitmap(conn, name):
    deadline = time.monotonic() + 25
    while time.monotonic() < deadline:
        if read_bytes(conn, 0x777d010)[1] & 0x20:
            return
        time.sleep(.10)
    raise RuntimeError(f"{name} did not enter VIC-IV bitmap mode")


def capture_bitmap(xemu, rom, prg, disk, bitmap, screen_colors, extra_colors=None):
    png = prg.with_suffix(".png")
    ram = prg.with_suffix(".ram")
    with machine(xemu, rom, prg.with_suffix(".xemu.log"), (
        "-8", str(disk), "-prg", str(prg), "-prgmode", "65",
        "-screenshot", str(png), "-dumpmem", str(ram), "-videostd", "0", "-lockvideostd",
    )) as (conn, process):
        wait_bitmap(conn, prg.stem)
        registers = read_bytes(conn, 0x777d060)
        if registers[:4] != b"\x00\x90\x00\x00" or registers[8:11] != b"\x00\xa0\x00":
            raise RuntimeError("Unexpected bitmap or screen-address registers")
        if extra_colors is not None:
            for offset in (0, 400, 984):
                if read_bytes(conn, 0xff80000 + offset) != extra_colors[offset:offset + 16]:
                    raise RuntimeError(f"VIC-IV color RAM differs at offset {offset}")
        time.sleep(.12)
        exit_xemu(conn, process)
    data = ram.read_bytes()
    if data[0xa000:0xbf40] != bitmap or data[0x9000:0x93e8] != screen_colors:
        raise RuntimeError("The exact bitmap and color attributes were not loaded in RAM")
    if extra_colors is not None:
        start = symbol(prg, "extra_colors")
        if data[start:start + len(extra_colors)] != extra_colors:
            raise RuntimeError("The third compressed stream did not produce the expected color data")
    with Image.open(png) as screenshot:
        image = screenshot.convert("RGB")
    if image.size != (800, 625):
        raise RuntimeError(f"Unexpected PAL bitmap screenshot size: {image.size}")
    if extra_colors is None:
        yellow, black = (240, 240, 0), (0, 0, 0)
        for y in (0, 50, 100, 147, 199):
            for x in (0, 40, 100, 159, 160, 240, 319):
                want = yellow if bitmap_pixel(bitmap, x, y) else black
                if image.getpixel((80 + 2 * x, 104 + 2 * y)) != want:
                    raise RuntimeError(f"Mono bitmap pixel differs at {(x, y)}")
    else:
        observed = {}
        for y in range(0, 200, 3):
            for x in range(160):
                cell = (y // 8) * 40 + x // 4
                pattern = bitmap[cell * 8 + y % 8]
                code = (pattern >> (6 - 2 * (x % 4))) & 3
                colors = (0, screen_colors[cell] >> 4, screen_colors[cell] & 15, extra_colors[cell] & 15)
                color = image.getpixel((80 + 4 * x, 104 + 2 * y))
                if observed.setdefault(colors[code], color) != color:
                    raise RuntimeError(f"Multicolor bitmap pixel differs at {(x, y)}")
        if len(set(observed.values())) != len(observed) or len(observed) < 6:
            raise RuntimeError("Multicolor bitmap has missing or collapsed palette indices")


def bitmap_pixel(bitmap, x, y):
    offset = (y // 8) * 320 + (x // 8) * 8 + (y % 8)
    return bool(bitmap[offset] & (0x80 >> (x % 8)))


def check_sample(name, output, xemu, rom, compiler, c1541):
    directory = output / name
    directory.mkdir(parents=True, exist_ok=True)
    source = REPO / f"samples/mega65/kernalio/{name}.c"
    prg = build(compiler, source, directory)
    fixtures = {
        "charread": {"chars": CHARS},
        "charwrite": {"chars": b"old data"},
        "fileread": {"highscore": SCORE_DATA},
        "filewrite": {"highscore": b"old data"},
        "diskdir": {"flight": bytes(80), "highscore": bytes(1024)},
        "hiresread": {"testimage": MONO_BITMAP},
        "hireswrite": {"testimage": b"old image"},
    }
    if name == "hiresfload":
        upstream = Path(os.environ["OSCAR64_SOURCE"])
        original = (upstream / "samples/resources/blumba2.bin").read_bytes()
        bitmap, screen_colors, color = original[:8000], original[8000:9000], original[9000:]
        archive = fixture_lzo(compiler, c1541, directory,
                              {"bitmap": bitmap, "screen": screen_colors, "color": color})
        disk = setup_disk(c1541, directory, {"blumba2": archive})
        capture_bitmap(xemu, rom, prg, disk, bitmap, screen_colors, color)
        if "BLUMBA2 SHOWN" not in run_native(xemu, rom, prg, disk, bitmap=True)[0]:
            raise RuntimeError("BLUMBA2 did not restore native BASIC after Return")
        failed = directory / "truncated"
        failed.mkdir(exist_ok=True)
        disk = setup_disk(c1541, failed, {"blumba2": archive[:-1]})
        bad_prg = failed / prg.name
        shutil.copyfile(prg, bad_prg)
        screen, _ = run_native(xemu, rom, bad_prg, disk)
        if "INVALID BLUMBA2 STREAMS" not in screen:
            raise RuntimeError("A truncated compressed stream was accepted")
        return name

    disk = setup_disk(c1541, directory, fixtures[name])
    if name == "hiresread":
        capture_bitmap(xemu, rom, prg, disk, MONO_BITMAP, bytes([0x70]) * 1000)
        if "TESTIMAGE SHOWN" not in run_native(xemu, rom, prg, disk, bitmap=True)[0]:
            raise RuntimeError("TESTIMAGE did not restore native BASIC after Return")
        return name

    screen, ram = run_native(xemu, rom, prg, disk)
    if name == "charread":
        start = symbol(prg, "values")
        if ram[start:start + 128] != CHARS or not re.search(r"127\s*:\s*127", screen):
            raise RuntimeError("charread did not load the 128 values and print the final byte")
    elif name == "charwrite":
        if "CHARS WRITTEN" not in screen or read_disk(c1541, disk, "chars") != CHARS:
            raise RuntimeError("charwrite did not replace CHARS with bytes 0 through 127")
    elif name == "fileread":
        start = symbol(prg, "scores")
        if ram[start:start + len(SCORE_DATA)] != SCORE_DATA:
            raise RuntimeError("fileread did not load the four exact score records")
        for label, score in SCORES:
            if not re.search(rf"{label}\s*:\s*{score}", screen):
                raise RuntimeError(f"fileread did not print {label} and {score}")
    elif name == "filewrite":
        if "HIGHSCORE WRITTEN" not in screen or read_disk(c1541, disk, "highscore") != SCORE_DATA:
            raise RuntimeError("filewrite did not replace HIGHSCORE with the exact score records")
    elif name == "diskdir":
        if not re.search(r'1\s+"FLIGHT"', screen) or not re.search(r'5\s+"HIGHSCORE"', screen):
            raise RuntimeError("diskdir did not print both fixture names and their block counts")
        if "BLOCKS FREE" not in screen or "TRUNCATED" in screen:
            raise RuntimeError("diskdir did not parse through the last directory line")
    elif name == "hireswrite":
        bitmap = read_disk(c1541, disk, "testimage")
        expected = {(20, 20): False, (160, 25): True, (90, 100): True,
                    (120, 80): False, (200, 80): False, (160, 80): True,
                    (160, 157): False, (160, 175): True}
        if len(bitmap) != 8000 or "TESTIMAGE WRITTEN" not in screen:
            raise RuntimeError("hireswrite did not replace TESTIMAGE with an 8000-byte bitmap")
        observed = {position: bitmap_pixel(bitmap, *position) for position in expected}
        if observed != expected:
            raise RuntimeError(f"The saved bitmap does not contain the expected smiley: {observed}")
    return name


def main(output):
    xemu = executable("XEMU", "xmega65")
    compiler = executable("OSCAR64", "oscar64")
    c1541 = executable("C1541", "c1541")
    rom = Path(os.environ["MEGA65_ROM"]).resolve()
    names = ("charread", "charwrite", "fileread", "filewrite", "diskdir",
             "hiresread", "hireswrite", "hiresfload")
    with ThreadPoolExecutor(max_workers=4) as executor:
        jobs = {name: executor.submit(check_sample, name, output, xemu, rom, compiler, c1541)
                for name in names}
        failures = []
        for name, job in jobs.items():
            try:
                print(f"PASS samples/kernalio/{job.result()}.c: native D81 input and output")
            except Exception as error:
                print(f"{name}: {error}", file=sys.stderr)
                failures.append(name)
    if failures:
        raise SystemExit(1)


if __name__ == "__main__":
    if os.environ.get("ARTIFACTS"):
        main(Path(os.environ["ARTIFACTS"]).resolve() / "kernalio")
    else:
        with tempfile.TemporaryDirectory(prefix="m65-kernalio-") as directory:
            main(Path(directory))
