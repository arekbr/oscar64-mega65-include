"""Run a native Oscar64 smoke probe in Xemu via its Unix serial monitor."""
import argparse
import os
from pathlib import Path
import re
import socket
import subprocess
import sys
import tempfile
import time


def command(conn, text):
    conn.sendall(text.encode("ascii") + b"\n")
    response = bytearray()
    while not response.endswith(b".\r\n"):
        chunk = conn.recv(4096)
        if not chunk:
            raise RuntimeError(f"Monitor disconnected on {text!r}")
        response.extend(chunk)
    if b"?SYNTAX ERROR" in response:
        raise RuntimeError(response.decode("ascii", "replace"))
    return bytes(response)


def write(conn, address, data):
    for offset in range(0, len(data), 16):
        values = data[offset:offset + 16].hex(" ")
        command(conn, f"s {address + offset:x} {values}")


def read_result(conn):
    reply = command(conn, "m 1600")
    match = re.search(rb":00001600:([0-9A-F]{32})", reply)
    if not match:
        raise RuntimeError(f"Unexpected memory response {reply!r}")
    return bytes.fromhex(match[1].decode())


def check(xemu, prg, log):
    data = prg.read_bytes()
    header = re.match(rb"\x01\x20.{4}\x9e(\d+)\x00", data, re.DOTALL)
    if not header:
        raise ValueError("Expected an Oscar64 MEGA65 PRG with a SYS line at $2001")
    entry = int(header[1])
    if not 0x2001 <= entry < 0x2001 + len(data) - 2 or len(data) > 0xa001:
        raise ValueError("PRG or SYS address is outside the smoke probe's load area")

    with tempfile.TemporaryDirectory(prefix="m65-smoke-") as temp:
        root = Path(temp)
        sd = root / "sd"
        sd.mkdir()
        mon = root / "mon.sock"
        args = [xemu, "-skipconfigfile", "-headless", "-gui", "none", "-virtsd",
                "-sdimg", str(sd), "-usestubrom", "-nosound", "-uartmon", str(mon)]
        env = dict(os.environ, XDG_DATA_HOME=str(root / "xdg"),
                   SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy")
        with log.open("wb") as logfile:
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
                                raise RuntimeError(f"Xemu monitor unavailable. See {log}")
                            time.sleep(0.05)
                    # A fresh virtual SD starts the onboarding utility. Send RETURN
                    # during its input loop, then wait until the stub is actually booted.
                    time.sleep(3)
                    while time.monotonic() < deadline:
                        registers = command(conn, "r")
                        if re.search(rb"\r\nE0[0-9A-F]{2}(?: [0-9A-F]{2}){4} 00 01[0-9A-F]{2} 0000 0000 ", registers):
                            command(conn, "t 1")
                            break
                        if re.search(rb"\r\n(?:11[DEF][0-9A-F]|12[0-3][0-9A-F])(?: [0-9A-F]{2}){4} 00 01[0-9A-F]{2} ", registers):
                            command(conn, "s ffd3615 01")
                            time.sleep(0.3)
                            command(conn, "s ffd3615 7f")
                            time.sleep(1)
                        else:
                            time.sleep(0.05)
                    else:
                        raise RuntimeError(f"Xemu did not leave the boot hypervisor. See {log}")
                    write(conn, 0x2001, data[2:])
                    write(conn, 0x1600, bytes(8))
                    # SEI, CLD, JMP to SYS. The probe never returns to the stub.
                    write(conn, 0x1620, bytes((0x78, 0xd8, 0x4c, entry & 255, entry >> 8)))
                    command(conn, "g 1620")
                    command(conn, "t 0")
                    deadline = time.monotonic() + 5
                    while time.monotonic() < deadline:
                        result = read_result(conn)
                        if result[0] == 0x5a:
                            return result[:8]
                        time.sleep(0.05)
                    raise RuntimeError(f"The probe did not write its completion byte. See {log}")
            finally:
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
    parser.add_argument("log", type=Path)
    args = parser.parse_args()
    try:
        result = check(args.xemu.resolve(), args.prg, args.log)
    except (OSError, RuntimeError, ValueError) as error:
        print(error, file=sys.stderr)
        raise SystemExit(2) from error
    expected = bytes.fromhex("5a a5 12 a6 a6 a6 a6 34")
    print(f"Xemu read-back {result.hex(' ')}")
    if result != expected:
        raise SystemExit(f"Expected {expected.hex(' ')}")
