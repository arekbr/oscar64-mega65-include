"""Verify the native Breakout port through video, gameplay and Chip RAM."""
from contextlib import contextmanager
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile

from PIL import ImageChops

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
sys.path[:0] = [str(ROOT / "tests/support"), str(HERE.parent / "raster"),
                str(ROOT / "samples/mega65/games")]
from build_games import build
from live import capture, machine_live, wait, xdo
from native_rom import exit_xemu, read_bytes
from native_sample import CPU_IO, require_vic4

BRICK_COLORS = {(240, 0, 0), (0, 240, 240), (240, 0, 240),
                (0, 240, 0), (0, 0, 240), (240, 240, 0)}


@contextmanager
def hold(key):
    xdo("keydown", key)
    try:
        yield
    finally:
        xdo("keyup", key)


def memory(conn, start, size):
    return b"".join(read_bytes(conn, start + offset) for offset in range(0, size, 16))[:size]


def paddle_x(conn):
    low = read_bytes(conn, CPU_IO + 0xd000)[0]
    high = read_bytes(conn, CPU_IO + 0xd010)[0]
    return low + 256 * (high & 1)


def check_assets(conn, resources):
    font = (resources / "breakoutchars.bin").read_bytes()
    sprites = (resources / "breakoutsprites.bin").read_bytes()[:256]
    assert memory(conn, 0x10000, len(font)) == font, "Font DMA data"
    assert memory(conn, 0x10800, len(sprites)) == sprites, "Sprite DMA data"
    assert memory(conn, 0x9400, 16) == bytes.fromhex("2304 2204 2104 2004 2104 2004 2104 2004")
    layout = read_bytes(conn, CPU_IO + 0xd060)
    assert layout[:4] == bytes.fromhex("00900000"), "VIC-IV screen address"
    assert layout[8:11] == bytes.fromhex("000001"), "VIC-IV font address"
    assert layout[12:15] == bytes.fromhex("009480"), "VIC-IV 16-bit sprite table"
    assert read_bytes(conn, CPU_IO + 0xd054)[0] & 0x40, "VIC-IV VFAST"


def play(xemu, rom, prg, upstream):
    match = re.search(r"^al ([a-fA-F0-9]+) \.TheGame$", prg.with_suffix(".lbl").read_text(), re.M)
    assert match, "Game state address"
    state_address = int(match[1], 16)
    log = prg.with_suffix(".xemu.log")

    def state(conn):
        return read_bytes(conn, state_address)[0]

    with machine_live(xemu, rom, prg, "65", log, ready=lambda conn: state(conn) == 1) as (conn, process, window):
        check_assets(conn, upstream / "samples/resources")
        before = capture(window, prg.with_suffix(".ready.png"))
        assert BRICK_COLORS.issubset(set(before.getdata())), "Missing visible brick colors"
        initial = paddle_x(conn)
        with hold("Right"):
            moved = wait(lambda: (x := paddle_x(conn)) > initial + 8 and x, "paddle moving right")
        after = capture(window, prg.with_suffix(".paddle.png"))
        difference = ImageChops.difference(before, after).getbbox()
        assert difference and difference[1] > before.height * 4 // 5, "Paddle did not move in the picture"

        with hold("Control_R"):
            wait(lambda: state(conn) == 2, "fire launches the ball")
        capture(window, prg.with_suffix(".playing.png"))

        def nonzero_score():
            digits = read_bytes(conn, 0x9008)[:6]
            return int(digits) if digits.isdigit() else 0

        score = wait(nonzero_score, "a brick hit increments score", timeout=12)
        assert score % 5 == 0, f"Unexpected score after brick hit: {score}"
        scored = capture(window, prg.with_suffix(".score.png"))
        status = (0, 0, scored.width, scored.height // 5)
        assert ImageChops.difference(before.crop(status), scored.crop(status)).getbbox(), "Score pixels did not change"
        require_vic4(conn)
        exit_xemu(conn, process)
    return initial, moved, score


def run(artifacts):
    compiler = shutil.which(os.environ.get("OSCAR64", "oscar64"))
    xemu = shutil.which(os.environ.get("XEMU", "xmega65"))
    rom = Path(os.environ["MEGA65_ROM"]).resolve()
    upstream = Path(os.environ["OSCAR64_SOURCE"]).resolve()
    if not compiler or not xemu:
        raise RuntimeError("Set OSCAR64 and XEMU to the pinned executables.")
    artifacts.mkdir(parents=True, exist_ok=True)
    for opt in (0, 2):
        prg = build(compiler, upstream, "breakout", artifacts / f"O{opt}", opt)
        initial, moved, score = play(xemu, rom, prg, upstream)
        print(f"PASS samples/games/breakout.c native O{opt}: DMA assets, paddle {initial} -> {moved}, score {score}")


if __name__ == "__main__":
    try:
        if os.environ.get("ARTIFACTS"):
            run(Path(os.environ["ARTIFACTS"]).resolve() / "breakout")
        else:
            with tempfile.TemporaryDirectory(prefix="m65-breakout-") as directory:
                run(Path(directory))
    except (AssertionError, KeyError, OSError, RuntimeError, subprocess.SubprocessError) as error:
        sys.exit(f"Breakout: {error}")
