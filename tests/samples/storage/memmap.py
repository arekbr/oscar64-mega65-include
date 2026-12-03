#!/usr/bin/env python3
"""Measure native BASIC 65 memory-map and character-set samples in Xemu."""

from concurrent.futures import ThreadPoolExecutor
import os
from pathlib import Path
import re
import sys
import tempfile
import time

from PIL import Image

sys.dont_write_bytecode = True
from kernalio import (REPO, build, executable, exit_xemu, fixture_lzo, machine, read_disk,
                      read_bytes, run_native, setup_disk, symbol)
from native_rom import press, wait_byte

CHARSETS = {
    "charsetlo": (0x5000, 0x6000),
    "charsethi": (0xc800, 0xc000),
    "charsetcopy": (0xd000, 0xcc00),
    "charsetexpand": (0xd000, 0xcc00),
    "charsetload": (0xc000, 0xcc00),
}


def expected_cells(greeting):
    if not greeting:
        return bytes(i & 255 for i in range(1000))
    text = bytes(ord(ch) - 64 if ch != " " else 32 for ch in "HELLO WORLD")
    rows = (bytes((48 + i, 32)) + text + bytes([32]) * 27 for i in range(10))
    return b"".join(rows) + bytes([32]) * 600


def check_charset_image(png, charset, cells):
    with Image.open(png) as screenshot:
        image = screenshot.convert("RGB")
    if image.size != (800, 625):
        raise RuntimeError(f"Unexpected PAL character-screen size: {image.size}")
    counts = [0, 0]
    for cell in range(1000):
        column, row = cell % 40, cell // 40
        code = cells[cell]
        for glyph_y in (1, 3, 5, 7):
            bits = charset[code * 8 + glyph_y]
            for glyph_x in (1, 3, 5, 7):
                foreground = bool(bits & (0x80 >> glyph_x))
                counts[foreground] += 1
                expected = (240, 240, 240) if foreground else (0, 0, 0)
                position = (80 + 2 * (8 * column + glyph_x),
                            104 + 2 * (8 * row + glyph_y))
                if image.getpixel(position) != expected:
                    raise RuntimeError(f"Custom glyph {code} at cell {cell}, screenshot pixel {position}")
    if min(counts) < 100:
        raise RuntimeError("The test did not cover both set and clear glyph pixels")


def capture_charset(xemu, rom, prg, disk, addresses, charset):
    char_address, screen_address = addresses
    expected = screen_address.to_bytes(4, "little")
    ram = prg.with_suffix(".ram")
    png = prg.with_suffix(".png")
    with machine(xemu, rom, prg.with_suffix(".xemu.log"), (
        "-8", str(disk), "-prg", str(prg), "-prgmode", "65",
        "-videostd", "0", "-lockvideostd", "-screenshot", str(png), "-dumpmem", str(ram),
    )) as (conn, process):
        deadline = time.monotonic() + 20
        while time.monotonic() < deadline:
            registers = read_bytes(conn, 0x777d060)
            if registers[:4] == expected and registers[8:11] == char_address.to_bytes(3, "little"):
                break
            time.sleep(.10)
        else:
            raise RuntimeError(f"{prg.stem} did not configure the expected character screen")
        time.sleep(.12)
        exit_xemu(conn, process)
    memory = ram.read_bytes()
    if memory[char_address:char_address + len(charset)] != charset:
        raise RuntimeError("Physical VIC-IV font data differs from the upstream asset")
    cells = expected_cells(prg.stem == "charsetlo")
    if memory[screen_address:screen_address + len(cells)] != cells:
        raise RuntimeError("Physical VIC-IV screen data differs")
    check_charset_image(png, charset, cells)


def check_overlay(xemu, rom, c1541, prg, disk):
    seen = set()
    for bank in range(1, 7):
        overlay = read_disk(c1541, disk, f"ovl{bank}")
        if len(overlay) <= 2 or overlay[:2] != b"\x00\x80" or overlay in seen:
            raise RuntimeError(f"OVL{bank} is absent, has the wrong address or repeats a bank")
        seen.add(overlay)

    screen = prg.with_suffix(".screen")
    marker = symbol(prg, "overlay_results")
    with machine(xemu, rom, prg.with_suffix(".xemu.log"), (
        "-8", str(disk), "-autoload", "-dumpscreen", str(screen),
    )) as (conn, process):
        wait_byte(conn, marker + 5, 0xd2)
        if read_bytes(conn, marker)[:6] != bytes.fromhex("b4 96 a5 e1 b4 d2"):
            raise RuntimeError("The six overlay routines did not evolve the shared accumulator")
        time.sleep(.2)
        exit_xemu(conn, process)

    text = screen.read_text()
    indices = [text.find(f"THIS IS {name} OVERLAY")
               for name in ("FIRST", "SECOND", "THIRD", "FOURTH", "FIFTH", "SIXTH")]
    if -1 in indices or indices != sorted(indices) or "READY." not in text:
        raise RuntimeError("BASIC did not display all ordered overlays and return to READY")


def check_resident(xemu, rom, prg, disk):
    screen = prg.with_suffix(".screen")
    ram = prg.with_suffix(".ram")
    with machine(xemu, rom, prg.with_suffix(".xemu.log"), (
        "-8", str(disk), "-prg", str(prg), "-prgmode", "65",
        "-dumpscreen", str(screen), "-dumpmem", str(ram),
    )) as (conn, process):
        wait_byte(conn, 0x9000, 0xa2)
        time.sleep(.3)
        # SYS 36864 + Return in the real BASIC editor
        for scan in (0x0d, 0x19, 0x0d, 0x3c, 0x08, 0x13, 0x1b, 0x13, 0x0b, 0x01):
            press(conn, scan)
        time.sleep(.3)
        exit_xemu(conn, process)
    text = screen.read_text()
    if "RESIDENT READY. TYPE SYS 36864" not in text or not re.search(
            r"(?m)^\s*SYS 36864\s*\nHELLO WORLD", text):
        raise RuntimeError("The second BASIC SYS did not call the installed resident routine")
    if text.count("READY.") < 3 or ram.read_bytes()[0x9010:0x901d] != b"HELLO WORLD\r\x00":
        raise RuntimeError("Resident code or return to BASIC missing")


def check_sample(name, output, xemu, rom, compiler, c1541, upstream):
    directory = output / name
    directory.mkdir(parents=True, exist_ok=True)
    source = REPO / f"samples/mega65/memmap/{name}.c"
    resources = upstream / "samples/resources"
    if name in ("overlay", "overlaylzo"):
        disk = directory / "fixture.d81"
        prg = build(compiler, source, directory, (f"-d81={disk}",))
        check_overlay(xemu, rom, c1541, prg, disk)
        return name

    prg = build(compiler, source, directory, (f"-i={resources}",))
    files = {}
    if name in CHARSETS:
        charset = (resources / "charset.bin").read_bytes()
        if name == "charsetload":
            files["charset"] = fixture_lzo(compiler, c1541, directory, {"font": charset})
        disk = setup_disk(c1541, directory, files)
        capture_charset(xemu, rom, prg, disk, CHARSETS[name], charset)
        return name

    disk = setup_disk(c1541, directory, files)
    if name == "tsr":
        check_resident(xemu, rom, prg, disk)
        return name

    screen, ram = run_native(xemu, rom, prg, disk)
    if name == "largemem":
        match = re.search(r"ALLOCATED (\d+) KIB FROM ([0-9A-F]+) TO ([0-9A-F]+)", screen)
        if not match:
            raise RuntimeError("The large-heap sample did not return its allocation bounds")
        count, start, end = int(match[1]), int(match[2], 16), int(match[3], 16)
        if count <= 32 or start < 0x2001 or end >= 0xd000:
            raise RuntimeError("The heap did not reach beyond the original BASIC split")
        for pattern in (0xA0 ^ i for i in range(count)):
            if bytes((pattern,)) * 1024 not in ram[start:end + 1]:
                raise RuntimeError(f"Heap block pattern {pattern:02x} is missing")
    elif name == "allmem":
        if ram[0x6000] != 0x33 or ram[0x7fff] != 0xcc:
            raise RuntimeError("The bank-zero CPU window guards changed")
        for page in range(16):
            base = 0x40000 + page * 8192
            expected = bytes((0x50 + page) ^ i for i in range(256)) * 32
            if ram[base:base + 8192] != expected:
                raise RuntimeError(f"Physical Chip RAM page 0x{base:05X} differs")
        if "128 KIB CHIP RAM VERIFIED AND SYS MAP RESTORED" not in screen:
            raise RuntimeError("BASIC did not resume after the native map was restored")
    return name


def main(output):
    xemu = executable("XEMU", "xmega65")
    compiler = executable("OSCAR64", "oscar64")
    c1541 = executable("C1541", "c1541")
    rom = Path(os.environ["MEGA65_ROM"]).resolve()
    upstream = Path(os.environ["OSCAR64_SOURCE"]).resolve()
    names = ("allmem", "largemem", *CHARSETS, "overlay", "overlaylzo", "tsr")
    with ThreadPoolExecutor(max_workers=4) as executor:
        jobs = {name: executor.submit(check_sample, name, output, xemu, rom, compiler, c1541, upstream)
                for name in names}
        failures = []
        for name, job in jobs.items():
            try:
                print(f"PASS samples/memmap/{job.result()}.c: native mapping and asset checks")
            except Exception as error:
                print(f"{name}: {error}", file=sys.stderr)
                failures.append(name)
    if failures:
        raise SystemExit(1)


if __name__ == "__main__":
    if os.environ.get("ARTIFACTS"):
        main(Path(os.environ["ARTIFACTS"]).resolve() / "memmap")
    else:
        with tempfile.TemporaryDirectory(prefix="m65-memmap-") as directory:
            main(Path(directory))
