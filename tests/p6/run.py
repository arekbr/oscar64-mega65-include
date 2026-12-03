"""Check native BASIC 65, D81 byte I/O, IRQ, return and another BASIC command."""
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "support"))
from native_rom import check_rom, exit_xemu, machine, read_bytes, type_keys, wait_byte

ROOT = Path(__file__).resolve().parents[2]


def build(oscar64, artifacts, source, tag, opt):
    prg = artifacts / f"{tag}.prg"
    result = subprocess.run([oscar64, "-tm=mega65", "-tf=prg", "-n", f"-O{opt}",
                             f"-i={ROOT / 'include'}", f"-o={prg}", str(source)],
                            capture_output=True, text=True)
    (artifacts / f"{tag}.build.log").write_text(result.stdout + result.stderr)
    if result.returncode or "warning" in result.stderr.lower():
        raise RuntimeError(f"Oscar64 compilation failed. See {tag}.build.log")
    return prg


def make_disk(c1541, prg, assets, tag, asset_bytes):
    disk = assets / f"{tag}.d81"
    disk.unlink(missing_ok=True)
    asset = assets / f"{tag}.seq"
    asset.write_bytes(asset_bytes)
    with (assets / f"{tag}.d81.log").open("w") as log:
        # c1541 translates lower-case host names to $41-$5A PETSCII.
        subprocess.run([c1541, "-format", "probe,65", "d81", str(disk),
                        "-write", str(prg), "first", "-write", str(asset), "asset,s",
                        "-list"], stdout=log, stderr=subprocess.STDOUT, check=True)
    if disk.stat().st_size != 819200:
        raise RuntimeError("Invalid D81 fixture size")
    return disk


def probe(xemu, rom, disk, positive):
    screen = disk.with_suffix(".screen")
    log = disk.with_suffix(".xemu.log")
    with machine(xemu, rom, log, ("-8", str(disk), "-autoload", "-dumpscreen", str(screen))) as (conn, proc):
        wait_byte(conn, 0x1600, 1)
        first = read_bytes(conn, 0x1600) + read_bytes(conn, 0x1610)[:3]
        if positive:
            type_keys(conn, "PRINT 12+34\n")
            type_keys(conn, "RUN\n")
            wait_byte(conn, 0x1600, 2)
            second = read_bytes(conn, 0x1600) + read_bytes(conn, 0x1610)[:3]
        else:
            second = None
        exit_xemu(conn, proc)
    return first, second, screen.read_text()


def check(first, second, screen, mismatches):
    before_irq = bytes.fromhex("80 01 01 00 01") + bytes((mismatches, int(mismatches == 0))) + bytes.fromhex(
        "01 81 01 01 01"
    )
    for result in (first,) if second is None else (first, second):
        print(f"Native D81 read-back {result.hex(' ')}")
        if result[1:13] != before_irq or result[13] == 0 or result[14:] != bytes.fromhex("01 01 05 01 01"):
            raise RuntimeError("D81 status, data, guards, KERNAL IRQ, vector or ZP differs")
    if "BASIC 65 V920413" not in screen:
        raise RuntimeError("ROM banner missing")
    if second is not None and (not re.search(r"(?<!\S)46(?!\S)", screen)
                               or screen.count("P6 DISK DONE") != 2 or screen.count("READY.") < 2):
        raise RuntimeError("Expected BASIC PRINT, two program runs and a return to READY")


def run(artifacts):
    oscar64 = shutil.which(os.environ.get("OSCAR64", "oscar64"))
    xemu = shutil.which(os.environ.get("XEMU", "xmega65"))
    c1541 = shutil.which(os.environ.get("C1541", "c1541"))
    rom = Path(os.environ["MEGA65_ROM"]).resolve()
    check_rom(rom)
    if not all((oscar64, xemu, c1541)):
        raise RuntimeError("Set OSCAR64, XEMU and C1541 to the corresponding executables")
    artifacts.mkdir(parents=True, exist_ok=True)
    data = bytes((i * 17) & 255 for i in range(313))
    for opt in (0, 2):
        tag = f"p6-O{opt}"
        prg = build(oscar64, artifacts, ROOT / "tests/p6/probe.c", tag, opt)
        build(oscar64, artifacts, ROOT / "samples/mega65/p6_kernal.c", f"p6-sample-O{opt}", opt)
        disk = make_disk(c1541, prg, artifacts, tag, data)
        check(*probe(xemu, rom, disk, positive=True), mismatches=0)
    # One different byte in the second sector must be found in the buffer and checksum.
    changed = data[:301] + bytes((data[301] ^ 0xff,)) + data[302:]
    disk = make_disk(c1541, prg, artifacts, "p6-bad-data", changed)
    check(*probe(xemu, rom, disk, positive=False), mismatches=1)
    print("P6 KERNAL: D81, native IRQ, PRINT and repeated RUN at -O0/-O2; bad byte detected")


if __name__ == "__main__":
    try:
        if os.environ.get("ARTIFACTS"):
            run(Path(os.environ["ARTIFACTS"]).resolve() / "p6")
        else:
            with tempfile.TemporaryDirectory(prefix="m65-p6-") as directory:
                run(Path(directory))
    except (OSError, KeyError, RuntimeError, ValueError, subprocess.SubprocessError) as error:
        sys.exit(f"P6 KERNAL: {error}")
