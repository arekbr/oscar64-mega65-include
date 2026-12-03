"""Capture a VIC-IV frame after an Oscar64 probe has completed."""
import argparse
import os
from pathlib import Path
import re
import socket
import subprocess
import sys
import tempfile
import time

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "p1"))
from xemu_smoke import command, read_result, write


def boot(conn, deadline):
    # A fresh virtual SD launches the Xemu configuration utility.
    while time.monotonic() < deadline:
        registers = command(conn, "r")
        if re.search(rb"\r\nE0[0-9A-F]{2}(?: [0-9A-F]{2}){4} 00 01[0-9A-F]{2} 0000 0000 ", registers):
            command(conn, "t 1")
            return
        if re.search(rb"\r\n(?:11[DEF][0-9A-F]|12[0-3][0-9A-F])(?: [0-9A-F]{2}){4} 00 01[0-9A-F]{2} ", registers):
            command(conn, "s ffd3615 01")
            time.sleep(0.3)
            command(conn, "s ffd3615 7f")
            time.sleep(1)
        else:
            time.sleep(0.05)
    raise RuntimeError("Xemu did not boot its stub ROM")


def capture(xemu, prg, output, ntsc=False):
    data = prg.read_bytes()
    header = re.match(rb"\x01\x20.{4}\x9e(\d+)\x00", data, re.DOTALL)
    if not header:
        raise ValueError(f"{prg} has no MEGA65 SYS line at $2001")
    entry = int(header[1])
    if not 0x2001 <= entry < 0x1fff + len(data) <= 0x4000:
        raise ValueError(f"{prg} is outside the probe's load area")

    screenshot = output.with_suffix(".png").resolve()
    screenshot.unlink(missing_ok=True)
    with tempfile.TemporaryDirectory(prefix="m65-video-") as temp:
        root = Path(temp)
        sd = root / "sd"
        sd.mkdir()
        mon = root / "mon.sock"
        args = [xemu, "-skipconfigfile", "-headless", "-gui", "none", "-virtsd",
                "-sdimg", str(sd), "-usestubrom", "-nosound",
                "-videostd", str(int(ntsc)), "-lockvideostd",
                "-uartmon", str(mon), "-screenshot", str(screenshot)]
        env = dict(os.environ, XDG_DATA_HOME=str(root / "xdg"),
                   SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy")
        with output.with_suffix(".log").open("wb") as logfile:
            proc = subprocess.Popen(args, stdout=logfile, stderr=subprocess.STDOUT, env=env)
            try:
                deadline = time.monotonic() + 24
                with socket.socket(socket.AF_UNIX) as conn:
                    conn.settimeout(3)
                    while True:
                        try:
                            conn.connect(str(mon))
                            break
                        except (FileNotFoundError, ConnectionRefusedError):
                            if proc.poll() is not None or time.monotonic() >= deadline:
                                raise RuntimeError("Xemu monitor unavailable")
                            time.sleep(0.05)
                    boot(conn, deadline)
                    write(conn, 0x2001, data[2:])
                    write(conn, 0x1600, bytes(8))
                    write(conn, 0x1620, bytes((0x78, 0xd8, 0x4c, entry & 255, entry >> 8)))
                    command(conn, "g 1620")
                    command(conn, "t 0")
                    deadline = time.monotonic() + 5
                    while time.monotonic() < deadline:
                        result = read_result(conn)
                        if result[0] == 0x5a:
                            break
                        time.sleep(0.05)
                    else:
                        raise RuntimeError("Probe did not write its completion byte")

                    # Keep register and data read-backs with the actual frame.
                    with output.with_suffix(".mon").open("wb") as monitor:
                        for address in ("1600", "777d010", "777d030", "777d040", "777d050",
                                        "777d060", "777d070", "4000", "5000", "5014", "1700",
                                        "7000", "7010", "7020", "7030", "7040", "7e00", "7e10",
                                        "777d130", "777d230", "777d330", "ff80018", "ff80108",
                                        "ff80402", "ff80416"):
                            monitor.write(command(conn, f"m {address}"))
                    time.sleep(0.1)
                    conn.sendall(b"~exit\n")
                    if proc.wait(timeout=5) or not screenshot.is_file():
                        raise RuntimeError("Xemu did not save its final frame")
            finally:
                if proc.poll() is None:
                    proc.terminate()
                    try:
                        proc.wait(timeout=3)
                    except subprocess.TimeoutExpired:
                        proc.kill()
                        proc.wait()


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("xemu", type=Path)
    parser.add_argument("prg", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--ntsc", action="store_true")
    args = parser.parse_args()
    try:
        capture(args.xemu.resolve(), args.prg, args.output, args.ntsc)
    except (OSError, RuntimeError, subprocess.TimeoutExpired, ValueError) as error:
        raise SystemExit(f"{error}. See {args.output.with_suffix('.log')}") from error
