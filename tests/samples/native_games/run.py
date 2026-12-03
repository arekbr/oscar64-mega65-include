#!/usr/bin/env python3
"""Exercise the original Oscar64 game logic using native MEGA65 hardware."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from contextlib import contextmanager
import os
from pathlib import Path
import re
import shutil
import sys
import tempfile
import time

from PIL import Image

sys.dont_write_bytecode = True
REPO = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(REPO / "tests/support"))
sys.path.insert(0, str(REPO / "samples/mega65/games"))
from build_games import build
from native_rom import command, exit_xemu, machine, press, read_bytes
from native_sample import CPU_IO, require_basic65_prg, require_vic4

CURSOR_RIGHT = 0x02
CURSOR_DOWN = 0x07
GAME_SCREEN = 0x9000
COLOR_RAM = 0xff80000
ART = {
    "lander": ((0xa000, "landersprites.bin", 192),),
    "connectfour": ((0xa000, "connect4chars.bin", 2048), (0xa800, "connect4sprites.bin", 256)),
    "maze3d": ((0xd000, "maze3dchars.bin", 1024),),
    "hscrollshmup": ((0xa000, "hscrollshmupchars.bin", 1328), (0xa800, "breakoutchars.bin", 1224),
                    (0xb000, "hscrollshmupsprites.bin", 4096)),
    "missile": ((0xc000, "missilesprites.bin", 1024), (0xc800, "missilechars.bin", 768)),
}


def wait_state(sample, predicate, description):
    deadline = time.monotonic() + 16
    while time.monotonic() < deadline:
        observed = sample()
        if predicate(observed):
            return observed
        time.sleep(.025)
    raise RuntimeError(f"Expected {description}, last observation {observed!r}")


@contextmanager
def joystick(conn, scan):
    command(conn, f"s ffd3615 {scan:02x}")
    try:
        yield
    finally:
        command(conn, "s ffd3615 7f")


def sprite(conn, index):
    regs = read_bytes(conn, CPU_IO + 0xd000)
    high = read_bytes(conn, CPU_IO + 0xd010)
    x = regs[2 * index] + (256 if high[0] & (1 << index) else 0)
    y = regs[2 * index + 1]
    return x, y


def sprite_region(x, y):
    return 2 * x + 31, 2 * y + 4, 2 * x + 79, 2 * y + 46


def cell_region(x, y):
    return 80 + 16 * x, 104 + 16 * y, 80 + 16 * (x + 1), 104 + 16 * (y + 1)


def expect_sprite_image(conn, index, address):
    if not read_bytes(conn, CPU_IO + 0xd015)[0] & (1 << index):
        raise RuntimeError(f"Sprite {index} is disabled")
    pointers = read_bytes(conn, CPU_IO + 0xd06c)
    if pointers[:3] != b"\xf0\x94\x80":
        raise RuntimeError("The game did not select its native PTR16 sprite table")
    pointer = read_bytes(conn, 0x94f0 + 2 * index)[:2]
    if int.from_bytes(pointer, "little") * 64 != address:
        raise RuntimeError(f"Unexpected image address for sprite {index}: {pointer.hex()}")


def expect_raster_progress(conn, labels):
    counter = lambda: read_bytes(conn, labels["frames"])[0]
    before = counter()
    wait_state(counter, lambda current: current != before, "native raster IRQ completing frames")


def snake(conn, labels):
    state = lambda: read_bytes(conn, labels["TheGame"])
    initial = wait_state(state, lambda s: s[0] == 1 and s[5] == 0, "active snake moving horizontally")
    with joystick(conn, CURSOR_DOWN):
        wait_state(state, lambda s: s[0] == 1 and s[5] == 1 and s[3] > initial[3] + 1,
                   "head moving down after joystick input")
        command(conn, "t 1")
        turned = state()
    x, y = turned[2:4]
    for row in (y, y - 1):
        if read_bytes(conn, GAME_SCREEN + 40 * row + x)[0] == 81:
            return f"head {initial[2:4].hex(' ')} -> {turned[2:4].hex(' ')}", cell_region(x, row)
    raise RuntimeError("No body glyph at the snake's new row")


def lander(conn, labels):
    state = lambda: read_bytes(conn, labels["TheGame"])[0]
    wait_state(state, lambda s: s == 1, "active lander")
    previous, _ = sprite(conn, 0)
    with joystick(conn, CURSOR_RIGHT):
        wait_state(lambda: sprite(conn, 0), lambda s: previous + 2 < s[0] < previous + 90,
                   "right thrust moving the lander")
        command(conn, "t 1")
    x, y = sprite(conn, 0)
    expect_sprite_image(conn, 0, 0xa040)
    return f"lander X {previous} -> {x}", sprite_region(x, y)


def connectfour(conn, labels):
    state = lambda: read_bytes(conn, labels["TheGame"])
    wait_state(state, lambda s: s[0] == 1 and not s[3], "first player turn")
    press(conn, 0x0b)
    move = wait_state(state, lambda s: s[3] == 1 and s[4] == 3, "piece in the fourth column")
    x, y = 12, 20
    cell = 40 * y + x
    wait_state(lambda: read_bytes(conn, GAME_SCREEN + cell)[0], lambda value: value == 73,
               "landed player piece in native screen RAM")
    if read_bytes(conn, COLOR_RAM + cell)[0] != 15 or read_bytes(conn, labels["board"] + 43)[0] != 5:
        raise RuntimeError("The new board glyph did not receive the player's color")
    command(conn, "t 1")
    region = cell_region(x, y)[:2] + cell_region(x + 2, y + 2)[2:]
    return f"move {move[3]}, column {move[4] + 1}, board row 6", region


def maze3d(conn, labels):
    def orientation():
        return tuple(read_bytes(conn, labels[key])[0] for key in ("dx", "dy"))

    def view():
        screen = int.from_bytes(read_bytes(conn, CPU_IO + 0xd060)[:3], "little")
        if screen not in (0xc800, 0xcc00):
            return None
        return b"".join(read_bytes(conn, screen + offset) for offset in (160, 323, 484, 651, 820))

    initial = wait_state(orientation, lambda direction: any(direction), "starting view orientation")
    scene = wait_state(view, lambda data: data and len(set(data)) >= 3, "maze tiles on the native screen")
    expected = ((-initial[1]) & 255, initial[0])
    with joystick(conn, CURSOR_RIGHT):
        wait_state(orientation, lambda direction: direction == expected, "rotated view")
    wait_state(view, lambda data: data and data != scene, "room pixels changing after rotation")
    expect_raster_progress(conn, labels)
    time.sleep(.28)
    return f"right turn {initial} -> {expected}; changed room tiles", (110, 125, 690, 480)


def hscrollshmup(conn, labels):
    state = lambda: read_bytes(conn, labels["game"])[0]
    ship_y = lambda: read_bytes(conn, labels["player"])[5]
    wait_state(state, lambda s: s == 2, "active ship and scrolling")
    sample_y = ship_y()
    _, y0 = wait_state(lambda: sprite(conn, 0), lambda s: s[1] == sample_y + 50,
                       "ship at its initial playfield row")
    tile = lambda: read_bytes(conn, GAME_SCREEN + 360)
    tiles0 = tile()
    with joystick(conn, CURSOR_DOWN):
        wait_state(ship_y, lambda y: sample_y + 2 < y < sample_y + 70, "ship moving down")
        wait_state(tile, lambda data: data != tiles0, "playfield scrolling")
    expect_raster_progress(conn, labels)
    x, y = sprite(conn, 0)
    address = 64 * int.from_bytes(read_bytes(conn, 0x94f0)[:2], "little")
    if not 0xb000 <= address < 0xb400:
        raise RuntimeError("Player is not using the native ship artwork")
    expect_sprite_image(conn, 0, address)
    return f"ship Y {y0} -> {y} and tile map progressed", sprite_region(x, y)


def missile(conn, labels):
    state = lambda: read_bytes(conn, labels["TheGame"])
    wait_state(state, lambda s: s[0] == 2 and s[2] == 1, "active first level")
    x0, _ = sprite(conn, 0)
    with joystick(conn, CURSOR_RIGHT):
        wait_state(lambda: sprite(conn, 0), lambda s: x0 + 3 < s[0] < x0 + 80,
                   "crosshair moving right")
    expect_raster_progress(conn, labels)
    x, y = sprite(conn, 0)
    expect_sprite_image(conn, 0, 0xc000)
    return f"level 1, crosshair X {x0} -> {x}", sprite_region(x, y)


GAMES = {check.__name__: check for check in (snake, lander, connectfour, maze3d, hscrollshmup, missile)}


def game_case(xemu, rom, compiler, upstream, name, directory):
    prg = build(compiler, upstream, name, directory)
    labels = {key: int(address, 16) for address, key in re.findall(
        r"^al ([0-9a-f]+) \.(\S+)", prg.with_suffix(".lbl").read_text(), re.M | re.I
    )}
    png = directory / "after.png"
    log = directory / "xemu.log"
    args = ("-prg", str(prg), "-prgmode", "65", "-joyport", "2", "-curskeyjoy",
            "-videostd", "0", "-lockvideostd", "-screenshot", str(png),
            "-dumpmem", str(directory / "after.ram"))
    with machine(xemu, rom, log, args) as (conn, process):
        trace, region = GAMES[name](conn, labels)
        require_vic4(conn)
        exit_xemu(conn, process)
    require_basic65_prg(prg, log)
    ram = (directory / "after.ram").read_bytes()
    for address, name_on_disk, length in ART.get(name, ()):
        expected = (upstream / "samples/resources" / name_on_disk).read_bytes()[:length]
        if len(expected) != length or ram[address:address + length] != expected:
            raise RuntimeError(f"Original game artwork {name_on_disk} differs in Chip RAM")
    with Image.open(png) as picture:
        image = picture.convert("RGB")
    if image.size != (800, 625) or len(image.crop(region).getcolors(256) or ()) < 2:
        raise RuntimeError(f"{name} did not render the chosen gameplay area {region}")
    print(f"PASS samples/games/{name}.c (native): {trace}", flush=True)


def main(output, names):
    executable = lambda variable, default: shutil.which(os.environ.get(variable, default))
    compiler, xemu = executable("OSCAR64", "oscar64"), executable("XEMU", "xmega65")
    if not compiler or not xemu:
        raise ValueError("Set OSCAR64 and XEMU to the executable paths")
    upstream = Path(os.environ["OSCAR64_SOURCE"]).resolve()
    rom = Path(os.environ["MEGA65_ROM"]).resolve()
    with ThreadPoolExecutor(max_workers=3) as executor:
        jobs = {name: executor.submit(game_case, xemu, rom, compiler, upstream, name, output / name)
                for name in names}
        failures = []
        for name, result in jobs.items():
            try:
                result.result()
            except Exception as error:
                failures.append(name)
                print(f"{name}: {error}", file=sys.stderr)
    if failures:
        raise SystemExit(1)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("names", nargs="*")
    args = parser.parse_args()
    names = args.names or tuple(GAMES)
    if any(name not in GAMES for name in names):
        parser.error(f"Choose from {', '.join(GAMES)}")
    if os.environ.get("ARTIFACTS"):
        main(Path(os.environ["ARTIFACTS"]).resolve() / "native_games", names)
    else:
        with tempfile.TemporaryDirectory(prefix="m65-native-games-") as directory:
            main(Path(directory), names)
