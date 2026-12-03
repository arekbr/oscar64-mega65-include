"""Exercise Prism Forge in native BASIC 65, with visible frames and stereo PCM."""
from argparse import ArgumentParser
from array import array
from contextlib import contextmanager
import math
import os
from pathlib import Path
import re
import sys
import time
import wave

from PIL import ImageChops

sys.dont_write_bytecode = True
ROOT = Path(__file__).resolve().parents[3]
sys.path[:0] = [str(ROOT / "tests/support"), str(ROOT / "tests/samples/raster")]
from live import capture, machine_live, wait, xdo
from native_rom import command, exit_xemu, machine, press, read_bytes
from native_sample import CPU_IO, require_basic65_prg

RATE = 44100
ROW = 160


@contextmanager
def hold(key):
    xdo("keydown", key)
    try:
        yield
    finally:
        xdo("keyup", key)


def symbols(prg):
    listing = prg.with_suffix(".lbl").read_text()
    return {name: int(address, 16) for address, name in
            re.findall(r"^al ([a-fA-F0-9]+) \.(\S+)$", listing, re.M)}


def verify_game(xemu, rom, prg, output):
    labels = symbols(prg)

    def state(conn, name):
        return read_bytes(conn, labels[name])[0]

    def word(conn, name):
        return int.from_bytes(read_bytes(conn, labels[name])[:2], "little")

    with machine_live(xemu, rom, prg, "65", output / "game.log",
                      ready=lambda conn: state(conn, "game_state") == 1) as (conn, process, window):
        assert read_bytes(conn, CPU_IO + 0xd031)[0] & 0x80, "H640"
        assert read_bytes(conn, CPU_IO + 0xd054)[0] & 0x47 == 0x45, "CHR16/FCLRHI/VFAST"
        assert read_bytes(conn, CPU_IO + 0xd058)[:2] == ROW.to_bytes(2, "little")
        assert read_bytes(conn, CPU_IO + 0xd06b)[0] == 0x7f, "7 native 16-color sprites"
        assert read_bytes(conn, CPU_IO + 0xd06c)[:3] == bytes((0, 0xa0, 0x80)), "PTR16"
        assert read_bytes(conn, 0xa000)[:14] == bytes.fromhex("5005 5105 5205 5305 5305 5305 5305")
        assert read_bytes(conn, 0xff80f90)[:16] == bytes(16), "Color RAM past 2 KiB"
        assert state(conn, "remaining") == 48 and word(conn, "score") == 0

        ready = capture(window, output / "prism-forge.png")
        pixels = set(ready.getdata())
        assert len(pixels) >= 60, f"Only {len(pixels)} visible RGB colors"
        assert (248, 255, 255) in pixels, "Missing light-colored sprite pixels"

        initial = state(conn, "paddle_x")
        with hold("Right"):
            wait(lambda: state(conn, "paddle_x") > initial + 8, "joystick moves paddle")
        moved = capture(window, output / "paddle.png")
        area = (0, ready.height * 2 // 3, ready.width * 3 // 4, ready.height * 5 // 6)
        assert ImageChops.difference(ready.crop(area), moved.crop(area)).getbbox(), "Paddle pixels did not move"

        with hold("Control_R"):
            wait(lambda: state(conn, "game_state") == 2, "Fire serves the ball")
        wait(lambda: word(conn, "score") == 10, "brick hit scores ten")
        assert state(conn, "remaining") == 47
        wait(lambda: read_bytes(conn, CPU_IO + 0xd015)[0] & 0x78, "four spark sprites after hit", timeout=1)
        scored = capture(window, output / "hit.png")
        bricks = (0, ready.height // 3, ready.width * 3 // 4, ready.height // 2 + 5)
        assert ImageChops.difference(ready.crop(bricks), scored.crop(bricks)).getbbox(), "Brick pixels did not change"

        rack = b"".join(read_bytes(conn, labels["bricks"] + index) for index in (0, 16, 32))
        hit, = [index for index, value in enumerate(rack) if value == 0xff]
        row, column = divmod(hit, 8)
        cell = 0x9000 + (row + 6) * ROW + (4 + column * 3) * 4
        empty = bytes.fromhex("8004 8104") * 3
        assert read_bytes(conn, cell)[:12] == empty, "Hit brick's six CHR16 words were not cleared"

        with hold("Left"):
            wait(lambda: state(conn, "paddle_x") < 48, "paddle moves away")
        wait(lambda: state(conn, "game_state") == 1 and state(conn, "lives") == 2, "miss costs one life")

        # Fixture for the last-brick transition. The hit and the rack
        # change still run through regular gameplay with actual input.
        command(conn, f"s {labels['remaining']:x} 01")
        with hold("Control_R"):
            wait(lambda: state(conn, "game_state") == 2, "second serve")
        wait(lambda: state(conn, "game_state") == 3, "last brick clears the wave")
        assert word(conn, "score") == 20
        with hold("Control_R"):
            wait(lambda: state(conn, "stage") == 2, "Fire starts the next wave")
        assert state(conn, "remaining") < 48 and state(conn, "lives") == 2
        capture(window, output / "wave-2.png")

        exit_xemu(conn, process)
    print(f"PASS H640, {len(pixels)} RGB colors, sprite pixels, joystick, scoring, sparks, life loss, next wave")


def rms(samples):
    return math.sqrt(sum(x * x for x in samples) / max(1, len(samples)))


def verify_audio(xemu, rom, prg, output):
    log = output / "sound.log"
    pcm = output / "prism-forge.pcm"
    labels = symbols(prg)

    def record(seconds, start=None):
        if start is None:
            start = pcm.stat().st_size // 4 * 4
        time.sleep(seconds)
        data = pcm.read_bytes()[start:]
        data = data[:len(data) // 4 * 4]
        samples = array("h", data)
        if sys.byteorder != "little":
            samples.byteswap()
        left, right = samples[::2], samples[1::2]
        return data, (rms(left), rms(right), rms([l - r for l, r in zip(left, right)]))

    def toggle(conn, value):
        press(conn, 0x24)  # M on the native keyboard matrix
        wait(lambda: read_bytes(conn, labels["muted"])[0] == value, "change music state")

    args = ("-prg", str(prg), "-prgmode", "65", "-videostd", "0", "-lockvideostd")
    with machine(xemu, rom, log, args, audio=pcm) as (conn, process):
        wait(lambda: read_bytes(conn, labels["game_state"])[0] == 1, "music on ready screen")
        wait(lambda: pcm.exists() and pcm.stat().st_size, "SDL disk audio")
        data, levels = record(2.5)
        toggle(conn, 1)
        time.sleep(.2)
        _, silenced = record(.25)
        event_start = pcm.stat().st_size // 4 * 4
        press(conn, 0x3c)  # Space serves the ball with music muted.
        event, effect = record(.18, event_start)
        tail = array("h", event[-RATE // 20 * 4:])
        if sys.byteorder != "little":
            tail.byteswap()
        assert max(effect[:2]) > 50 and rms(tail) < 20, f"Missing or sustained serve SFX: {effect}"
        toggle(conn, 0)
        _, resumed = record(.4)
        exit_xemu(conn, process)
    require_basic65_prg(prg, log)
    assert len(data) > RATE * 4 and min(levels) > 60, f"Missing distinct stereo audio: {levels}"
    assert max(silenced) < 10, f"Music remained audible after M: {silenced}"
    assert min(resumed[:2]) > 60, f"Music did not resume: {resumed}"
    with wave.open(str(output / "prism-forge.wav"), "wb") as stream:
        stream.setparams((2, 2, RATE, 0, "NONE", "not compressed"))
        stream.writeframes(data)
    print(f"PASS captured stereo music, RMS L/R/difference {levels}, mute {silenced}, serve SFX {effect}, resume {resumed}")


def main():
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("prg", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    env = (os.environ["XEMU"], Path(os.environ["MEGA65_ROM"]))
    verify_game(*env, args.prg.resolve(), args.output.resolve())
    verify_audio(*env, args.prg.resolve(), args.output.resolve())


if __name__ == "__main__":
    main()
