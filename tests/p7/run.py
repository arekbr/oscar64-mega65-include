"""Verify the assembled P7 D81 through BASIC 65, VIC-IV and SID output."""
from array import array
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

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tests/support"))
from native_rom import check_rom, exit_xemu, machine, read_bytes, type_keys, wait_byte

ENTRY_X = 88
ENTRY_Y = 164
STEPS = (("1", 120, 0x1168), ("2", 166, 0x15ef), ("3", 212, 0x1a19))
SPRITE_REGISTERS = (
    0xd000, 0xd001, 0xd010, 0xd015, 0xd017, 0xd01b, 0xd01c, 0xd01d, 0xd027,
    0xd055, 0xd057, 0xd05d, 0xd05f, 0xd06b, 0xd06c, 0xd06d, 0xd06e,
    0xd074, 0xd076, 0xd077, 0xd078,
)


def register(conn, address):
    return read_bytes(conn, 0x7770000 + address)


def sprite_state(conn):
    blocks = {start: register(conn, start)
              for start in sorted({address & ~15 for address in SPRITE_REGISTERS})}
    return bytes(blocks[address & ~15][address & 15] for address in SPRITE_REGISTERS)


def current_sprite(conn, x, image):
    wait_byte(conn, 0x777d000, x)
    if register(conn, 0xd000)[1] != ENTRY_Y or register(conn, 0xd015)[0] != 1:
        raise RuntimeError("Unexpected sprite Y coordinate or enable mask")
    pointer = int.from_bytes(register(conn, 0xd06c)[:3], "little")
    if not pointer & 0x800000 or pointer & 15:
        raise RuntimeError(f"Invalid VIC-IV sprite table configuration ${pointer:06X}")
    table = pointer & 0x7fffff
    address = 64 * int.from_bytes(read_bytes(conn, table)[:2], "little")
    physical = b"".join(read_bytes(conn, address + offset) for offset in range(0, 64, 16))
    if physical != image:
        raise RuntimeError(f"DMA sprite contents at ${address:04X} differ from D81 payload")
    return {"x": x, "y": ENTRY_Y, "table": table, "image": address,
            "sha256": hashlib.sha256(physical).hexdigest()}


def audio_window(pcm):
    start = pcm.stat().st_size
    start = (start + 3) & ~3
    count = 44100
    deadline = time.monotonic() + 3
    while pcm.stat().st_size < start + count and time.monotonic() < deadline:
        time.sleep(.025)
    with pcm.open("rb") as stream:
        stream.seek(start)
        data = stream.read(count)
    if len(data) != count:
        raise RuntimeError("SDL did not produce the expected PCM window")
    samples = array("h", data)
    if sys.byteorder != "little":
        samples.byteswap()
    channels = [samples[0::2], samples[1::2]]
    signal = max(channels, key=lambda channel: max(channel) - min(channel))
    mean = sum(signal) / len(signal)
    crossings = sum(a < mean <= b for a, b in zip(signal, signal[1:]))
    return {"offset": start, "bytes": count, "peak_to_peak": max(signal) - min(signal),
            "hz": crossings * 44100 / len(signal)}


def plays(xemu, rom, directory, image):
    disk = directory / "flight.d81"
    screen = directory / "screen.txt"
    pcm = directory / "audio.pcm"
    pcm.unlink(missing_ok=True)
    args = ("-8", str(disk), "-autoload", "-dumpscreen", str(screen),
            "-headless", "0", "-besure", "-nosound", "0", "-sidmask", "8",
            "-setenv", f"SDL_VIDEODRIVER=dummy:SDL_AUDIODRIVER=disk:SDL_DISKAUDIOFILE={pcm}")
    with machine(xemu, rom, directory / "xemu.log", args) as (conn, proc):
        sessions = []
        for attempt in range(2):
            if attempt:
                type_keys(conn, "RUN\n")
            wait_byte(conn, 0x777d015, 1)
            trace = [current_sprite(conn, ENTRY_X, image)]
            for key, x, frequency in STEPS:
                type_keys(conn, key)
                state = current_sprite(conn, x, image)
                tone = audio_window(pcm)
                expected_hz = frequency * 1_000_000 / (2 ** 24)
                if tone["peak_to_peak"] < 1000 or abs(tone["hz"] / expected_hz - 1) > 0.05:
                    raise RuntimeError(f"Key {key} played {tone}, expected roughly {expected_hz:.2f} Hz")
                state["audio"] = tone
                trace.append(state)
            type_keys(conn, "4")
            wait_byte(conn, 0x777d015, 0)
            restored = sprite_state(conn).hex(" ")
            mute = audio_window(pcm)
            if mute["peak_to_peak"] > 32:
                raise RuntimeError(f"SID is still audible after exit: {mute}")
            sessions.append({"trace": trace, "restored": restored, "mute": mute})
            type_keys(conn, "PRINT 12+34\n")
        exit_xemu(conn, proc)
    text = screen.read_text()
    if text.count("P7 COMPLETE") != 2 or text.count("READY.") < 2 or len(re.findall(r"(?<!\S)46(?!\S)", text)) < 2:
        raise RuntimeError(f"Expected two BASIC runs and two PRINT results. See {screen}")
    paths = [[{k: v for k, v in state.items() if k != "audio"} for state in run["trace"]]
             for run in sessions]
    if paths[0] != paths[1] or sessions[0]["restored"] != sessions[1]["restored"]:
        raise RuntimeError("Sprite state differs on the repeated RUN")
    (directory / "execution.json").write_text(json.dumps(sessions, indent=2) + "\n")
    print(f"{directory.name} two D81 runs, X 88/120/166/212, "
          f"SID4 {[state['audio']['hz'] for state in sessions[0]['trace'][1:]]} Hz", flush=True)
    return sessions[0]["restored"]


def captures(xemu, rom, directory, image):
    for label, x in (("start", ENTRY_X), ("moved", STEPS[-1][1])):
        png = directory / f"{label}.png"
        args = ("-8", str(directory / "flight.d81"), "-autoload", "-videostd", "0",
                "-lockvideostd", "-screenshot", str(png))
        with machine(xemu, rom, directory / f"{label}.log", args) as (conn, proc):
            wait_byte(conn, 0x777d015, 1)
            if x != ENTRY_X:
                type_keys(conn, "3")
            current_sprite(conn, x, image)
            time.sleep(.1)
            exit_xemu(conn, proc)

        with Image.open(png) as picture:
            frame = picture.convert("RGB")
        if frame.size != (800, 625):
            raise RuntimeError(f"Unexpected PAL screenshot dimensions in {png}")
        for row in range(21):
            bits = int.from_bytes(image[row * 3:row * 3 + 3], "big")
            for column in range(24):
                lit = bits & (1 << (23 - column))
                rgb = (240, 240, 240) if lit else (0, 0, 240)
                position = (2 * x + 31 + 2 * column, 2 * ENTRY_Y + 4 + 2 * row)
                if frame.getpixel(position) != rgb:
                    raise RuntimeError(f"{label} fixture differs at pixel {position}")


def wait_for_error(conn):
    # BASIC 65 uses single-byte screen codes on its default text display.
    expected = bytes(ord(char) - 64 if "A" <= char <= "Z" else ord(char)
                     for char in "P7 ASSET ERROR")
    deadline = time.monotonic() + 10
    while time.monotonic() < deadline:
        base = int.from_bytes(register(conn, 0xd060)[:3], "little")
        pitch = int.from_bytes(register(conn, 0xd058)[:2], "little")
        if pitch == 80:
            for row in range(25):
                if read_bytes(conn, base + row * pitch).startswith(expected):
                    return
        time.sleep(.05)
    raise RuntimeError("Program did not report the altered SEQ header")


def bad_resource(xemu, rom, c1541, directory, original, baseline, resource):
    disk = directory / "bad-version.d81"
    shutil.copyfile(original, disk)
    changed = directory / "bad-version.seq"
    changed.write_bytes(resource[:3] + b"\x02" + resource[4:])
    with (directory / "bad-version.d81.log").open("w") as stream:
        subprocess.run([c1541, "-attach", disk, "-delete", "asset", "-write",
                        changed, "asset,s", "-list"],
                       stdout=stream, stderr=subprocess.STDOUT, check=True)
    screen = directory / "bad-version.screen"
    with machine(xemu, rom, directory / "bad-version.xemu.log",
                 ("-8", str(disk), "-autoload", "-dumpscreen", str(screen))) as (conn, proc):
        wait_for_error(conn)
        if sprite_state(conn).hex(" ") != baseline:
            raise RuntimeError("The invalid resource changed sprite state")
        type_keys(conn, "PRINT 12+34\n")
        exit_xemu(conn, proc)
    text = screen.read_text()
    if ("P7 ASSET ERROR" not in text or "FLIGHT MARKER." in text
            or "P7 COMPLETE" in text or not re.search(r"(?<!\S)46(?!\S)", text)):
        raise RuntimeError(f"The invalid resource did not exit cleanly. See {screen}")
    print("Bad SEQ version rejected. Sprite state preserved and BASIC PRINT returned 46.", flush=True)


def run(artifacts):
    compiler = shutil.which(os.environ.get("OSCAR64", "oscar64"))
    xemu = shutil.which(os.environ.get("XEMU", "xmega65"))
    c1541 = shutil.which(os.environ.get("C1541", "c1541"))
    rom = Path(os.environ["MEGA65_ROM"]).resolve()
    check_rom(rom)
    if not all((compiler, xemu, c1541)):
        raise RuntimeError("Set OSCAR64, XEMU and C1541 to the corresponding executables")
    for binary in (compiler, xemu, c1541, rom):
        print(f"{binary} SHA-256 {hashlib.sha256(Path(binary).read_bytes()).hexdigest()}", flush=True)
    for opt in (0, 2):
        directory = artifacts / f"O{opt}"
        env = dict(os.environ, OSCAR64=compiler, C1541=c1541, OSCAR64_OPT=str(opt))
        subprocess.run([ROOT / "samples/mega65/P7/build.sh", directory], env=env, check=True)
        disk = directory / "flight.d81"
        if disk.stat().st_size != 819200:
            raise RuntimeError(f"{disk} is not a standard D81")
        resource = (directory / "asset.seq").read_bytes()
        if len(resource) != 68 or resource[:4] != b"M65\x01":
            raise RuntimeError("Broken generated sprite resource")
        baseline = plays(xemu, rom, directory, resource[4:])
    captures(xemu, rom, directory, resource[4:])
    bad_resource(xemu, rom, c1541, artifacts, disk, baseline, resource)
    print("P7 PASS. Native BASIC and D81, repeatable inputs, VIC-IV frames, SID4 PCM and bad asset control.")


if __name__ == "__main__":
    try:
        if os.environ.get("ARTIFACTS"):
            run(Path(os.environ["ARTIFACTS"]).resolve() / "p7")
        else:
            with tempfile.TemporaryDirectory(prefix="m65-p7-") as directory:
                run(Path(directory))
    except (OSError, KeyError, RuntimeError, ValueError, subprocess.SubprocessError) as error:
        sys.exit(f"P7: {error}")
