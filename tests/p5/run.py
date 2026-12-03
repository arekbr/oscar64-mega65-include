#!/usr/bin/env python3
"""Verify MEGA65 input from X11 events and SID output from SDL stereo PCM."""

from array import array
from contextlib import contextmanager
import hashlib
import math
import os
from pathlib import Path
import re
import shutil
import signal
import socket
import subprocess
import sys
import tempfile
import time

sys.dont_write_bytecode = True
HERE = Path(__file__).resolve().parent
REPO = HERE.parents[1]
sys.path.insert(0, str(HERE.parent / "p1"))
from xemu_smoke import command, read_result, write

SAMPLE_RATE = 44100
FREQUENCIES = (0x1234, 0x197e, 0x20bd, 0x28eb)


def xdo(*args):
    return subprocess.check_output(["xdotool", *args], text=True, timeout=5).strip()


def reset_dialog():
    windows = subprocess.check_output(["xwininfo", "-root", "-tree"], text=True, timeout=5)
    match = re.search(r'\b(0x[0-9a-f]+) "XEMU":', windows)
    return str(int(match[1], 16)) if match else None


def wait_until(check, description, timeout=5):
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        value = check()
        if value:
            return value
        time.sleep(0.02)
    raise RuntimeError(f"Timed out waiting for {description}")


@contextmanager
def machine(xemu, rom, prg, prefix, sidmask, sample=False):
    with tempfile.TemporaryDirectory(prefix="m65-p5-") as directory, prefix.with_suffix(".log").open("wb") as stream:
        root = Path(directory)
        sd = root / "sd"
        sd.mkdir()
        # A fresh profile would open a modal dialog about this missing file.
        # The test uses an empty I2C register image and a fresh virtual SD.
        profile = root / "xdg" / "xemu-lgb" / "mega65"
        profile.mkdir(parents=True)
        (profile / "i2c.bin").write_bytes(bytes(4096))
        mon = root / "mon.sock"
        pcm = prefix.with_suffix(".pcm").resolve()
        args = [xemu, "-skipconfigfile", "-gui", "none", "-besure", "-virtsd", "-sdimg", str(sd),
                "-rom", str(rom), "-uartmon", str(mon), "-prg", str(prg), "-prgmode", "65",
                "-joyport", "2", "-sidmask", str(sidmask)]
        if sample:
            args.extend(["-prgexit", "-dumpscreen", str(prefix.with_suffix(".screen"))])
        env = dict(os.environ, XDG_DATA_HOME=str(root / "xdg"), SDL_VIDEODRIVER="x11", SDL_RENDER_DRIVER="software",
                   SDL_AUDIODRIVER="disk", SDL_DISKAUDIOFILE=str(pcm))
        proc = subprocess.Popen(args, stdout=stream, stderr=subprocess.STDOUT, env=env,
                                start_new_session=True)
        try:
            with socket.socket(socket.AF_UNIX) as conn:
                conn.settimeout(4)

                def connect():
                    if proc.poll() is not None:
                        raise RuntimeError(f"Xemu exited. See {stream.name}")
                    try:
                        conn.connect(str(mon))
                    except (FileNotFoundError, ConnectionRefusedError):
                        return False
                    return True

                wait_until(connect, "Xemu UART monitor", timeout=30)
                windows = xdo("search", "--onlyvisible", "--sync", "--pid", str(proc.pid))
                window = windows.splitlines()[0]
                xdo("windowfocus", "--sync", window)
                deadline = time.monotonic() + 30
                while time.monotonic() < deadline:
                    if not sample and read_result(conn)[0] == 0x5a:
                        break
                    state = command(conn, "r")
                    pc = re.search(rb"\r\n([0-9A-F]{4}) ", state)
                    if sample and pc and 0x2080 <= int(pc[1], 16) < 0x2001 + prg.stat().st_size - 2:
                        break
                    if re.search(rb"\r\n(?:11[DEF][0-9A-F]|12[0-3][0-9A-F])(?: [0-9A-F]{2}){4} 00 01[0-9A-F]{2} ", state):
                        command(conn, "s ffd3615 01")
                        # The onboarding utility requests a hard reset. Xemu
                        # opens its confirmation dialog before processing UART.
                        dialog = wait_until(reset_dialog, "Xemu FPGA reset confirmation")
                        xdo("windowfocus", "--sync", dialog)
                        xdo("key", "Return")
                        command(conn, "s ffd3615 7f")
                        xdo("windowfocus", "--sync", window)
                        time.sleep(.5)
                    else:
                        time.sleep(.08)
                else:
                    raise RuntimeError(f"BASIC 65 RUN did not reach the PRG. See {stream.name}")

                wait_until(lambda: pcm.is_file() and pcm.stat().st_size, "SDL disk audio")
                yield conn, pcm, proc
        finally:
            try:
                os.killpg(proc.pid, signal.SIGTERM)
            except ProcessLookupError:
                pass
            try:
                proc.wait(timeout=3)
            except subprocess.TimeoutExpired:
                os.killpg(proc.pid, signal.SIGKILL)
                proc.wait()


def request(conn, op, chip=0, frequency=0):
    write(conn, 0x1601, bytes((op, chip, frequency & 255, frequency >> 8)))

    def finished():
        result = read_result(conn)
        return result[8:14] if result[1] == 0 else None

    return wait_until(finished, f"probe command {op}")


def check_input(conn):
    def expect(name, actual, expected):
        print(f"  {name}: {actual.hex(' ')}")
        if actual != bytes(expected):
            raise RuntimeError(f"{name}: expected {bytes(expected).hex(' ')}")

    expect("ASCII idle", request(conn, 1), (0,) * 6)
    xdo("key", "--delay", "5", "a", "b")
    time.sleep(.1)
    expect("ASCII a/b and explicit peek/pop", request(conn, 1), (0x61, 0x61, 0x61, 0x62, 0, 0))
    xdo("keydown", "Shift_L")
    try:
        xdo("key", "a")
        time.sleep(.1)
        shifted = request(conn, 2)
        expect("left Shift and ASCII A", bytes((shifted[0] & 0x03,)) + shifted[1:4], (1, 0x41, 0, 0))
    finally:
        xdo("keyup", "Shift_L")
    time.sleep(.1)
    expect("released Shift", bytes((request(conn, 2)[0] & 0x03,)), (0,))

    for port in (2, 1):
        if port == 1:
            xdo("key", "KP_Enter")
            time.sleep(.1)
        expect(f"joystick {port} idle", request(conn, 3)[:2], (0, 0))
        for key, name, mask in (("KP_8", "up", 1), ("KP_2", "down", 2),
                                ("KP_4", "left", 4), ("KP_6", "right", 8),
                                ("KP_5", "fire", 16)):
            xdo("keydown", key)
            try:
                time.sleep(.08)
                expect(f"joystick {port} {name}", request(conn, 3)[:2],
                       (mask, 0) if port == 1 else (0, mask))
            finally:
                xdo("keyup", key)
            time.sleep(.08)
            expect(f"joystick {port} release {name}", request(conn, 3)[:2], (0, 0))


def split_sid_groups(conn):
    # Xemu's mixer treats the first SID pair as source 0 and the second as
    # source 2. Route them according to their core names: 1/2 right, 3/4 left.
    # Set identical coefficients for speaker and headphone output selections.
    for output in (0x00, 0xc0):
        for offset, level in ((0x00, 0), (0x02, 0xffff), (0x20, 0xffff), (0x22, 0),
                              (0x1e, 0xffff), (0x3e, 0xffff)):
            for byte_index, value in enumerate((level >> 8, level & 255)):
                write(conn, 0xffd36f4, bytes((output + offset + byte_index, value)))


def capture(pcm, start):
    frame_bytes = 4
    threshold = start + int(.33 * SAMPLE_RATE) * frame_bytes

    def captured_end():
        size = pcm.stat().st_size
        return size if size >= threshold else None

    end = wait_until(captured_end, "complete PCM window")
    end -= end % frame_bytes
    sample_count = SAMPLE_RATE // 5
    with pcm.open("rb") as stream:
        stream.seek(end - sample_count * frame_bytes)
        data = array("h")
        data.frombytes(stream.read(sample_count * frame_bytes))
    return data[::2], data[1::2]


def measure(samples):
    dc = sum(samples) / len(samples)
    rms = math.sqrt(sum((value - dc) ** 2 for value in samples) / len(samples))
    rises = [index for index in range(1, len(samples)) if samples[index - 1] <= dc < samples[index]]
    frequency = (len(rises) - 1) * SAMPLE_RATE / (rises[-1] - rises[0]) if len(rises) > 1 else 0
    return rms, frequency


def check_audio(conn, pcm, sidmask):
    differences = set()
    split_sid_groups(conn)
    if request(conn, 4, 0, 0x2400)[0] or request(conn, 5, 5)[0]:
        raise RuntimeError("The invalid SID numbers 0 and 5 were accepted")
    for chip, raw in enumerate(FREQUENCIES, start=1):
        if request(conn, 4, chip, raw)[0] != 1:
            raise RuntimeError(f"SID {chip} play failed")
        left, right = map(measure, capture(pcm, pcm.stat().st_size))
        print(f"  SID{chip} active mask={sidmask:x}: L {left[0]:.1f} RMS {left[1]:.1f} Hz, "
              f"R {right[0]:.1f} RMS {right[1]:.1f} Hz")
        audible, quiet = (right, left) if chip <= 2 else (left, right)
        if sidmask & (1 << (chip - 1)):
            target = raw * 1_000_000 / (1 << 24)  # SID clock in the pinned Xemu build
            if audible[0] < 500 or abs(audible[1] - target) > max(5, target * .02):
                differences.add(f"SID{chip} tone")
            if quiet[0] > 10:
                differences.add(f"SID{chip} channel")
        elif audible[0] > 10 or quiet[0] > 10:
            differences.add(f"SID{chip} masked")

        if request(conn, 5, chip)[0] != 1:
            raise RuntimeError(f"SID {chip} stop failed")
        left, right = map(measure, capture(pcm, pcm.stat().st_size))
        print(f"  SID{chip} after release: L {left[0]:.1f}, R {right[0]:.1f} RMS")
        if left[0] > 10 or right[0] > 10:
            differences.add(f"SID{chip} stop")
    return differences


def check_sample(pcm, proc, prefix):
    xdo("key", "1")
    left, right = map(measure, capture(pcm, pcm.stat().st_size))
    print(f"  demo SID1: L {left[0]:.1f} RMS {left[1]:.1f} Hz, R {right[0]:.1f} RMS {right[1]:.1f} Hz")
    rms, hz = max(left, right)
    if rms < 500 or abs(hz - 0x1a00 * 1_000_000 / (1 << 24)) > 8:
        raise RuntimeError("The demo did not play its SID1 tone")

    xdo("key", "space")
    left, right = map(measure, capture(pcm, pcm.stat().st_size))
    print(f"  demo after space: L {left[0]:.1f}, R {right[0]:.1f} RMS")
    if max(left[0], right[0]) > 10:
        raise RuntimeError("The demo did not stop its SID1 tone")

    xdo("key", "Escape")
    if proc.wait(timeout=10) != 0:
        raise RuntimeError("BASIC 65 did not regain control after Escape")
    screen = prefix.with_suffix(".screen").read_text()
    if "1-4 PLAY" not in screen or "READY." not in screen:
        raise RuntimeError("The demo banner or BASIC 65 READY prompt is missing")


def build(compiler, source, include, prefix, optimization):
    prg = prefix.with_suffix(".prg")
    completed = subprocess.run(
        [compiler, "-tm=mega65", "-tf=prg", "-n", f"-O{optimization}", f"-i={include}",
         f"-o={prg}", str(source)], capture_output=True, text=True,
    )
    diagnostics = completed.stdout + completed.stderr
    prefix.with_suffix(".build.log").write_text(diagnostics)
    if completed.returncode or re.search(r"\bwarning\b", diagnostics, re.I):
        raise RuntimeError(f"Compilation failed or warned: {diagnostics}")
    return prg


def validate(output):
    compiler = os.environ.get("OSCAR64", "oscar64")
    xemu = os.environ.get("XEMU", "xmega65")
    rom = Path(os.environ["MEGA65_ROM"]).resolve()
    print(f"ROM SHA-256 {hashlib.sha256(rom.read_bytes()).hexdigest()}")
    source = HERE / "probe.c"
    include = REPO / "include"
    for optimization in (0, 2):
        prefix = output / f"sample-O{optimization}"
        sample = build(compiler, REPO / "samples/mega65/p5_input_audio.c", include, prefix, optimization)
        print(prefix.name)
        with machine(xemu, rom, sample, prefix, 15, sample=True) as (_, pcm, proc):
            check_sample(pcm, proc, prefix)
        prefix = output / f"probe-O{optimization}"
        prg = build(compiler, source, include, prefix, optimization)
        print(prefix.name)
        with machine(xemu, rom, prg, prefix, 15) as (conn, pcm, _):
            check_input(conn)
            if differences := check_audio(conn, pcm, 15):
                raise RuntimeError(f"Unexpected audio observations: {sorted(differences)}")

    for chip in range(1, 5):
        prefix = output / f"sidmask-sid{chip}"
        sidmask = 1 << (chip - 1)
        print(prefix.name)
        with machine(xemu, rom, prg, prefix, sidmask) as (conn, pcm, _):
            if differences := check_audio(conn, pcm, sidmask):
                raise RuntimeError(f"Unexpected audio observations: {sorted(differences)}")

    routes = "\n\t\t".join(f"case {chip}: return &sid{{}};" for chip in range(1, 5))
    for name, old, new, witness in (
        ("omit-gate", "SID_CTRL_TRI | SID_CTRL_GATE", "SID_CTRL_TRI", "SID1 tone"),
        ("swap-routes", routes.format(1, 2, 3, 4), routes.format(3, 4, 1, 2), "SID1 channel"),
    ):
        with tempfile.TemporaryDirectory(prefix="m65-p5-mut-") as directory:
            mutated = Path(directory) / "include"
            shutil.copytree(include, mutated)
            path = mutated / "mega65/audio.c"
            text = path.read_text()
            if text.count(old) != 1:
                raise RuntimeError(f"Mutation {name} no longer matches the library")
            path.write_text(text.replace(old, new))
            prefix = output / name
            prg = build(compiler, source, mutated, prefix, 2)
            print(prefix.name)
            with machine(xemu, rom, prg, prefix, 15) as (conn, pcm, _):
                detected = check_audio(conn, pcm, 15)
            if witness not in detected:
                raise RuntimeError(f"Mutation {name} did not fail its required check")
            print(f"  detected by {witness}")

    print("P5 PASS. Keyboard and joysticks at O0/O2, four SID routes, two detected audio mutations.")


if __name__ == "__main__":
    artifacts = os.environ.get("ARTIFACTS")
    if artifacts:
        output = Path(artifacts).resolve() / "p5"
        output.mkdir(parents=True, exist_ok=True)
        validate(output)
    else:
        with tempfile.TemporaryDirectory(prefix="m65-p5-output-") as directory:
            validate(Path(directory))
