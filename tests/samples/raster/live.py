"""Capture completed Xemu frames from a private X11 display."""
from contextlib import contextmanager
import os
from pathlib import Path
import re
import socket
import subprocess
import tempfile
import time

from native_rom import ONBOARDING, check_rom, command, read_bytes
from native_sample import require_basic65_prg, require_vic4


def wait(check, description, timeout=16):
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        value = check()
        if value:
            return value
        time.sleep(0.06)
    raise RuntimeError(f"Timed out waiting for {description}.")


def xdo(*args):
    return subprocess.check_output(["xdotool", *args], text=True, timeout=12).strip()


def dialog():
    windows = subprocess.check_output(["xwininfo", "-root", "-tree"], text=True, timeout=5)
    match = re.search(r'\b(0x[0-9a-f]+) "XEMU":', windows)
    return str(int(match[1], 16)) if match else None


@contextmanager
def machine_live(xemu, rom, prg, mode, log, ready=None):
    if mode != "65":
        raise ValueError(f"Native MEGA65 is required for {prg.name}")
    check_rom(rom)
    with tempfile.TemporaryDirectory(prefix="m65-raster-live-") as directory, log.open("wb") as stream:
        root = Path(directory)
        sd = root / "sd"
        sd.mkdir()
        profile = root / "xdg" / "xemu-lgb" / "mega65"
        profile.mkdir(parents=True)
        (profile / "i2c.bin").write_bytes(bytes(4096))
        monitor = root / "uart"
        image = prg.read_bytes()
        load = int.from_bytes(image[:2], "little")
        loader_bytes = image[2:14]
        args = [xemu, "-skipconfigfile", "-gui", "none", "-besure", "-virtsd",
                "-sdimg", str(sd), "-rom", str(rom), "-uartmon", str(monitor),
                "-prg", str(prg), "-prgmode", "65", "-nosound",
                "-videostd", "0", "-lockvideostd",
                "-curskeyjoy", "-joyport", "2"]
        env = dict(os.environ, XDG_DATA_HOME=str(root / "xdg"), SDL_VIDEODRIVER="x11",
                   SDL_RENDER_DRIVER="software", SDL_AUDIODRIVER="dummy")
        proc = subprocess.Popen(args, env=env, stdout=stream, stderr=subprocess.STDOUT)
        try:
            with socket.socket(socket.AF_UNIX) as conn:
                conn.settimeout(4)

                def connect():
                    if proc.poll() is not None:
                        raise RuntimeError(f"Xemu exited. See {log}")
                    try:
                        conn.connect(str(monitor))
                    except (FileNotFoundError, ConnectionRefusedError):
                        return False
                    return True

                wait(connect, "Xemu UART monitor")
                window = xdo("search", "--onlyvisible", "--sync", "--pid", str(proc.pid)).splitlines()[0]
                xdo("windowfocus", "--sync", window)
                onboarded = injected = False

                def started():
                    nonlocal onboarded, injected
                    state = command(conn, "r")
                    if ONBOARDING.search(state) and not onboarded:
                        onboarded = True
                        command(conn, "s ffd3615 01")
                        xdo("windowfocus", "--sync", wait(dialog, "SD onboarding reset"))
                        xdo("key", "Return")
                        command(conn, "s ffd3615 7f")
                        xdo("windowfocus", "--sync", window)
                        return False
                    if not injected:
                        injected = read_bytes(conn, load)[:len(loader_bytes)] == loader_bytes
                        if not injected:
                            return False
                        time.sleep(.28)
                    if ready is not None:
                        return ready(conn)
                    pc = re.search(rb"\r\n([0-9A-F]{4}) ", state)
                    return pc is not None and load <= int(pc[1], 16) < load + len(image) - 2

                wait(started, f"RUN of {prg.name}", timeout=25)
                require_vic4(conn)
                yield conn, proc, window
        finally:
            if proc.poll() is None:
                proc.terminate()
            try:
                proc.wait(timeout=3)
            except subprocess.TimeoutExpired:
                proc.kill()
                proc.wait()
        require_basic65_prg(prg, log)


def capture(window, path):
    from PIL import Image

    subprocess.run(["import", "-window", window, str(path)], check=True, timeout=6)
    with Image.open(path) as image:
        return image.convert("RGB")
