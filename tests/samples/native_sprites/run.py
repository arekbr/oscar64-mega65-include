"""Verify native VIC-IV sprite coordinates and completed raster frames."""
from argparse import ArgumentParser
from collections import Counter
from dataclasses import dataclass
import hashlib
import json
import math
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import time

from PIL import Image, ImageChops

ROOT = Path(__file__).resolve().parents[3]
sys.path[:0] = [str(ROOT / "tests/support"), str(ROOT / "tests/samples/raster")]
from native_rom import command, exit_xemu, read_bytes, wait_byte
from native_sample import require_basic65_prg, require_vic4
from live import capture, machine_live, wait

PIN = "156307c3e6433839858feae59dea9dac400720bf"
SAMPLES = ROOT / "samples/mega65/sprites"
CASES = ("creditroll", "joycontrol", "multiplexer", "sprmux32", "sprmux64")
PHASES = {"creditroll": (0, 7), "multiplexer": (0, 25), "sprmux32": (0, 39), "sprmux64": (80, 100)}
PALETTE = ((0, 0, 0), (240, 240, 240), (240, 0, 0), (0, 240, 240),
           (240, 0, 240), (0, 240, 0), (0, 0, 240), (240, 240, 0),
           (240, 96, 0), (160, 64, 0), (240, 112, 112), (80, 80, 80),
           (128, 128, 128), (144, 240, 144), (144, 144, 240), (176, 176, 176))


@dataclass(frozen=True)
class Sprite:
    x: int
    y: int
    color: int
    image: bytes
    multicolor: bool = False


def expect(condition, message):
    if not condition:
        raise RuntimeError(message)


def compile_sample(compiler, upstream, name, directory, opt):
    port = SAMPLES / (name + ".c")
    if not port.is_file():
        port = directory / (name + ".c")
        subprocess.run(["patch", "--batch", "--fuzz=0", "-o", port,
                        upstream / "sprites" / (name + ".c"), SAMPLES / (name + ".patch")],
                       check=True, stdout=subprocess.DEVNULL)
    prg = directory / (name + ".prg")
    with (directory / "build.log").open("w") as stream:
        subprocess.run([compiler, "-tm=mega65", "-tf=prg", "-n", f"-O{opt}",
                        f"-i={ROOT / 'include'}", f"-i={SAMPLES}", f"-i={upstream / 'resources'}",
                        "-dM65_SPRITE_TEST", f"-o={prg}", port],
                       check=True, stdout=stream, stderr=subprocess.STDOUT)
    return prg


def cpu_register(conn, address):
    return read_bytes(conn, 0x7770000 + address)


def physical_bytes(conn, address, size):
    return b"".join(read_bytes(conn, address + offset)
                    for offset in range(0, size, 16))[:size]


def read_symbols(prg):
    entries = re.findall(r"^al ([a-fA-F0-9]+) \.(\S+)$",
                         prg.with_suffix(".lbl").read_text(), re.MULTILINE)
    return {name: int(address, 16) for address, name in entries}


def source_table(source, name):
    raw = re.search(rf"{name}\[256\] = \{{([^}}]+)}}", source)[1]
    return [int(value) for value in re.findall(r"-?\d+", raw)]


def upstream_credits(upstream, phase):
    text = (upstream / "sprites/creditroll.c").read_text()
    strings = re.findall(r'"([^"]*)"', text.split("scrolltext[] = {", 1)[1].split("};", 1)[0])
    font = (upstream / "resources/scifiglyph.bin").read_bytes()
    bands = (len(strings) + 1) // 2
    fragments = []
    for band in range(bands):
        pair = [strings[i] if i < len(strings) else "" for i in (2 * band, 2 * band + 1)]
        pair = [" " * ((18 - len(line[:18])) // 2) + line[:18] for line in pair]
        for column in range(6):
            image = bytearray(64)
            for line, text in enumerate(pair):
                for part in range(3):
                    index = 3 * column + part
                    char = text[index] if index < len(text) else " "
                    glyph = (ord(char) & 31) * 8
                    for row in range(8):
                        image[36 * line + 3 * row + part] = font[glyph + row]
            fragments.append(bytes(image))
    top = (phase + 47) // 48
    offset = (-phase) % 48
    for row in range(6):
        y = offset + 48 * row
        if y < 255:
            for column in range(6):
                image = fragments[(top + row) % bands * 6 + column]
                yield Sprite(40 + 48 * column, y, 1, image)


def upstream_motion(upstream, name, phase, sine):
    if name == "creditroll":
        yield from upstream_credits(upstream, phase)
        return
    source = (upstream / "sprites" / (name + ".c")).read_text()
    if name == "sprmux64":
        cosines = source_table(source, "costab")
        image = (upstream / "resources/ballsprite.bin").read_bytes()
        for row in range(8):
            angle = (phase + 11 * row) & 255
            step = cosines[angle]
            left = [172 - (step >> 1) - step * i for i in reversed(range(4))]
            right = [172 + (step >> 1) + step * i for i in range(4)]
            positions = left + right
            for i in (range(8) if angle & 128 else reversed(range(8))):
                yield Sprite(positions[i], 52 + 25 * row, 8 + i, image, True)
        return
    digits = (upstream / "resources/digitsprites.bin").read_bytes()
    if name == "multiplexer":
        slow = (phase >> 4) & 127
        for i in range(16):
            angle = (phase + 8 * i) & 127
            x = 200 + sine[angle] + sine[slow]
            y = 150 + sine[(angle + 32) & 127] + sine[(slow + 32) & 127]
            if 0 <= y < 255:
                yield Sprite(x, y, (i & 7) + 8, digits[64 * i:64 * i + 64])
        return
    sines = source_table(source, "sintab")
    cosines = source_table(source, "costab")
    j = (phase << 8) & 65535
    for i in range(32):
        x = 170 + cosines[((j >> 8) + 8 * i) & 255]
        y = 140 + sines[(phase + 8 * i) & 255]
        image = 64 * (i & 15)
        yield Sprite(x, y, (i & 7) + 8, digits[image:image + 64])
        j = (j + 91 + phase // 3) & 65535


def fit_on_raster(sprites, height):
    slots = [None] * 8
    result = []
    for sprite in sorted(sprites, key=lambda item: item.y):
        slot = min(range(8), key=lambda index: slots[index] or 0)
        end = slots[slot]
        if end is None or end <= sprite.y - 2:
            slots[slot] = sprite.y + height + 2
            result.append((slot, sprite))
    return result


def render(sprites, background=0, expand=1, multicolor=(0, 1)):
    # Xemu's cropped PAL viewport starts at physical X=48. Legacy sprite
    # coordinates are doubled with origin (31,4) in physical pixels.
    frame = Image.new("RGB", (705, 576), PALETTE[background])
    pixels = frame.load()
    for _, sprite in sorted(sprites, key=lambda item: -item[0]):
        base_x, base_y = 2 * sprite.x - 17, 2 * sprite.y + 4
        mode = 2 if sprite.multicolor else 1
        for row in range(21):
            data = int.from_bytes(sprite.image[3 * row:3 * row + 3], "big")
            for column in range(24 // mode):
                code = (data >> (24 - mode * (column + 1))) & ((1 << mode) - 1)
                if not code:
                    continue
                palette_index = (0, multicolor[0], sprite.color, multicolor[1])[code] if mode == 2 else sprite.color
                for dy in range(2 * expand):
                    y = base_y + 2 * expand * row + dy
                    for dx in range(2 * expand * mode):
                        x = base_x + 2 * expand * mode * column + dx
                        if 32 <= x < 671 and 104 <= y < 504:
                            pixels[x, y] = PALETTE[palette_index]
    return frame


def verify_image(actual, expected, path):
    expect(actual.size == expected.size, f"Unexpected cropped PAL viewport {actual.size}")
    difference = ImageChops.difference(actual, expected)
    if (box := difference.getbbox()) is not None:
        expected.save(path.with_suffix(".expected.png"))
        difference.save(path.with_suffix(".difference.png"))
        raise RuntimeError(f"Native sprite pixels differ from the upstream projection at {box}. See {path}")


def coordinates(conn):
    xy = cpu_register(conn, 0xd000)
    high = cpu_register(conn, 0xd010)[0]
    return tuple((xy[2 * i] + (256 if high & (1 << i) else 0), xy[2 * i + 1]) for i in range(2))


def joycontrol(conn, window, upstream, directory):
    resource = (upstream / "resources/friendlybear.bin").read_bytes()
    table = physical_bytes(conn, 0x9ff0, 4)
    addresses = (64 * int.from_bytes(table[:2], "little"), 64 * int.from_bytes(table[2:], "little"))
    expect(physical_bytes(conn, addresses[0], 64) == resource[64:]
           and physical_bytes(conn, addresses[1], 64) == resource[:64],
           "VIC-IV pointer table does not reference the two original layers")
    xy = coordinates(conn)
    expect(xy == ((160, 100), (160, 100)), f"Invalid initial bear position {xy}")

    def show(label, x, y):
        pixels = directory / (label + ".png")
        actual = capture(window, pixels)
        expect(all(color in set(actual.getdata()) for color in (PALETTE[0], PALETTE[1], PALETTE[8], PALETTE[9])),
               "The two layers lost their outline or multicolor pixels")
        expected = render([(0, Sprite(x, y, 0, resource[64:])),
                           (1, Sprite(x, y, 8, resource[:64], True))], 6, multicolor=(9, 1))
        verify_image(actual, expected, pixels)

    show("before", *xy[0])
    command(conn, "s ffd3615 02")
    try:
        wait(lambda: coordinates(conn)[0][0] >= 173, "joystick moving the bear right")
    finally:
        command(conn, "s ffd3615 7f")
    time.sleep(.16)
    moved = coordinates(conn)
    expect(moved[0] == moved[1] and moved[0][0] >= 173 and moved[0][1] == xy[0][1],
           f"Bear layers moved apart or left their horizontal path: {moved}")
    show("after", *moved[0])
    return {"coordinates": [xy, moved], "image_addresses": addresses}


def extensions(conn):
    require_vic4(conn)
    expect(cpu_register(conn, 0xd06c)[:3] == b"\xf0\x9f\x80",
           "The 16-bit VIC-IV sprite pointer table is not active")
    expect(not cpu_register(conn, 0xd06f)[0] & 128, "The fixture requires PAL")


def animation(conn, window, upstream, directory, name, opt, prg):
    sine = []
    if name == "multiplexer":
        raw = physical_bytes(conn, read_symbols(prg)["sintab"], 256)
        sine = [int.from_bytes(raw[i:i + 2], "little", signed=True) for i in range(0, len(raw), 2)]
        expect(max(abs(value - int(70 * math.sin(i * math.pi / 64))) for i, value in enumerate(sine)) <= 1,
               "Oscar64 sine table differs from the original orbit")
    evidence = []
    screenshots = []
    for checkpoint, phase in enumerate(PHASES[name], 1):
        wait_byte(conn, 0x1600, checkpoint, 16)
        status = read_bytes(conn, 0x1600)
        expect(int.from_bytes(status[3:5], "little") == phase, "Wrong animation phase")
        height = 42 if name == "creditroll" else 21
        expected = fit_on_raster(upstream_motion(upstream, name, phase, sine), height)
        expect(status[1] == len(expected) > 8, f"Wrong number of raster slots at phase {phase}: {status[1]}")
        if name == "sprmux32":
            expect(len(expected) == 32, "The 32-sprite frame was undersubscribed")
        if name == "sprmux64":
            expect(len(expected) == 64, "The 64-sprite frame was undersubscribed")

        path = directory / f"phase-{phase}.png"
        actual = capture(window, path)
        verify_image(actual, render(expected, expand=2 if height == 42 else 1), path)
        pixel_counts = Counter(actual.getdata())
        expect(len(pixel_counts) >= (2 if name == "creditroll" else 9),
               f"Sprite colors are missing at phase {phase}")
        if name == "sprmux64":
            for band in range(8):
                y = 2 * (52 + 25 * band) + 4
                colors = set(actual.crop((32, y, 671, y + 42)).getdata())
                expect(len(colors & set(PALETTE[8:])) >= 5, f"Missing sprite colors in row {band}")
        evidence.append({"phase": phase, "assigned": status[1],
                         "expected_geometry": [(slot, item.x, item.y, item.color) for slot, item in expected],
                         "visible_colors": len(pixel_counts), "sha256": hashlib.sha256(actual.tobytes()).hexdigest()})
        screenshots.append(actual)
        if checkpoint == 1:
            command(conn, "s 1602 01")
    expect(ImageChops.difference(*screenshots).getbbox(), "Animation phases rendered the same frame")
    return evidence


def run(output, opt, cases):
    compiler = shutil.which(os.environ.get("OSCAR64", "oscar64"))
    xemu = shutil.which(os.environ.get("XEMU", "xmega65"))
    rom = Path(os.environ["MEGA65_ROM"]).resolve()
    source = Path(os.environ["OSCAR64_SOURCE"]).resolve()
    if not compiler or not xemu:
        raise RuntimeError("Set OSCAR64 and XEMU to the pinned executables")
    if subprocess.check_output(["git", "-C", source, "rev-parse", "HEAD"], text=True).strip() != PIN:
        raise RuntimeError(f"Expected Oscar64 source commit {PIN}")
    upstream = source / "samples"
    for name in cases:
        directory = output / f"{name}-O{opt}"
        directory.mkdir(parents=True, exist_ok=True)
        prg = compile_sample(compiler, upstream, name, directory, opt)
        log = directory / "xemu.log"
        with machine_live(xemu, rom, prg, "65", log,
                          ready=lambda conn: read_bytes(conn, 0x1600)[0] == 1) as (conn, process, window):
            extensions(conn)
            evidence = (joycontrol(conn, window, upstream, directory) if name == "joycontrol" else
                        animation(conn, window, upstream, directory, name, opt, prg))
            exit_xemu(conn, process)
        require_basic65_prg(prg, log)
        (directory / "result.json").write_text(json.dumps(evidence, indent=2) + "\n")
        print(f"PASS samples/sprites/{name}.c native O{opt}", flush=True)


if __name__ == "__main__":
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("cases", nargs="*")
    parser.add_argument("-O", type=int, choices=(0, 2), default=2)
    args = parser.parse_args()
    if set(args.cases) - set(CASES):
        parser.error("Unknown sprite sample")
    try:
        if path := os.environ.get("ARTIFACTS"):
            run(Path(path).resolve() / "native-sprites", args.O, args.cases or CASES)
        else:
            with tempfile.TemporaryDirectory(prefix="m65-native-sprites-") as directory:
                run(Path(directory), args.O, args.cases or CASES)
    except (OSError, KeyError, RuntimeError, subprocess.SubprocessError) as error:
        sys.exit(f"Native sprites: {error}")
