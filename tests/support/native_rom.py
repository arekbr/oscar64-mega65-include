"""Xemu utilities for tests started by BASIC 65 with ROM 920413."""
from contextlib import contextmanager
import hashlib
import os
from pathlib import Path
import re
import socket
import subprocess
import sys
import tempfile
import time

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "p1"))
from xemu_smoke import command

ROM_SHA256 = "af3c447f791a2fdc48cb21e1bd3fab015e32641228d9d30d21259b9e878c6fa0"
ONBOARDING = re.compile(
    rb"\r\n(?:11[DEF][0-9A-F]|12[0-3][0-9A-F])(?: [0-9A-F]{2}){4} 00 01[0-9A-F]{2} "
)
# Native keyboard scan positions for the commands used by the tests.
SCAN_CODES = {"\n": 0x01, " ": 0x3c, "+": 0x28, "R": 0x11, "U": 0x1e, "N": 0x27,
              "P": 0x29, "I": 0x21, "T": 0x16, "1": 0x38, "2": 0x3b,
              "3": 0x08, "4": 0x0b}


def check_rom(rom):
    if hashlib.sha256(rom.read_bytes()).hexdigest() != ROM_SHA256:
        raise ValueError(f"{rom} does not match BASIC 65 ROM 920413")


def press(conn, scan):
    command(conn, f"s ffd3615 {scan:02x}")
    time.sleep(.16)
    command(conn, "s ffd3615 7f")
    time.sleep(.13)


def type_keys(conn, keys):
    for char in keys:
        press(conn, SCAN_CODES[char])


def read_bytes(conn, address):
    reply = command(conn, f"m {address:x}")
    match = re.search(rb":[0-9A-F]{8}:([0-9A-F]{32})", reply)
    if not match:
        raise RuntimeError(f"No memory result at ${address:x}. Reply {reply!r}")
    return bytes.fromhex(match[1].decode("ascii"))


def wait_byte(conn, address, expected, seconds=20):
    deadline = time.monotonic() + seconds
    while time.monotonic() < deadline:
        actual = read_bytes(conn, address)[0]
        if actual == expected:
            return
        time.sleep(.10)
    raise RuntimeError(f"Expected ${expected:02x} at ${address:x}, got ${actual:02x}")


@contextmanager
def machine(xemu, rom, log, args=(), *, audio=None):
    """Yield the UART socket and process. Only BASIC 65 transfers control to the PRG."""
    check_rom(rom)
    with tempfile.TemporaryDirectory(prefix="m65-rom-") as directory, log.open("wb") as stream:
        root = Path(directory)
        sd = root / "sd"
        sd.mkdir()
        mon = root / "mon.sock"
        config = [str(xemu), "-skipconfigfile", "-gui", "none", "-virtsd",
                  "-sdimg", str(sd), "-rom", str(rom), "-uartmon", str(mon)]
        env = dict(os.environ, XDG_DATA_HOME=str(root / "xdg"),
                   SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy")
        if audio is None:
            config.extend(("-headless", "-nosound"))
        else:
            config.append("-besure")
            profile = root / "xdg" / "xemu-lgb" / "mega65"
            profile.mkdir(parents=True)
            (profile / "i2c.bin").write_bytes(bytes(4096))
            audio.unlink(missing_ok=True)
            env.update(SDL_AUDIODRIVER="disk", SDL_DISKAUDIOFILE=str(audio))
        proc = subprocess.Popen([*config, *args], stdout=stream, stderr=subprocess.STDOUT, env=env)
        try:
            with socket.socket(socket.AF_UNIX) as conn:
                conn.settimeout(4)
                deadline = time.monotonic() + 30
                while True:
                    try:
                        conn.connect(str(mon))
                        break
                    except (FileNotFoundError, ConnectionRefusedError):
                        if proc.poll() is not None or time.monotonic() >= deadline:
                            raise RuntimeError(f"Monitor did not start. See {log}")
                        time.sleep(.05)
                # The initial virtual SD triggers the onboarding Return prompt.
                time.sleep(3)
                for _ in range(3):
                    if not ONBOARDING.search(command(conn, "r")):
                        break
                    type_keys(conn, "\n")
                    time.sleep(1)
                yield conn, proc
        finally:
            if proc.poll() is None:
                proc.terminate()
            try:
                proc.wait(timeout=3)
            except subprocess.TimeoutExpired:
                proc.kill()
                proc.wait()


def exit_xemu(conn, proc):
    conn.sendall(b"~exit\n")
    status = proc.wait(timeout=5)
    if status:
        raise RuntimeError(f"Xemu exited with status {status}")
