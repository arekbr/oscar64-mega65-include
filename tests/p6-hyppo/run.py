"""Check HDOS traps and bounded FAT32 reads after a native BASIC 65 RUN."""
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tests/support"))
from native_rom import machine

READ_REPLY = re.compile(
    r"HDOS: leaving function #\$1A \(readfile\) with carry (SET|CLEAR)"
    r" \(A,X,Y,Z=\$([0-9A-F]{2}),\$([0-9A-F]{2}),\$([0-9A-F]{2}),"
)


def build(oscar64, artifacts, opt):
    tag = f"p6-hyppo-{opt}"
    prg = artifacts / f"{tag}.prg"
    flags = ["-n", "-tm=mega65", "-tf=prg", f"-{opt}", f"-i={ROOT / 'include'}",
             f"-o={prg}", ROOT / "samples/mega65/p6_hyppo.c"]
    with (artifacts / f"{tag}.build.log").open("wb") as log:
        subprocess.run([oscar64, *flags], cwd=ROOT, stdout=log, stderr=subprocess.STDOUT,
                       check=True)
    return prg


def probe(xemu, rom, prg, artifacts, corrupt=False):
    tag = f"{prg.stem}-bad-data" if corrupt else prg.stem
    log = artifacts / f"{tag}.xemu.log"
    ram = artifacts / f"{tag}.ram"
    screen = artifacts / f"{tag}.screen"
    data = bytes((0x55 + i * 37 + (i >> 8) * 19) & 255 for i in range(529))
    if corrupt:
        data = data[:523] + bytes((data[523] ^ 0xff,)) + data[524:]

    with tempfile.TemporaryDirectory(prefix="m65-hyppo-sd-") as directory:
        sd = Path(directory)
        (sd / "PAYLOAD.BIN").write_bytes(data)
        (sd / "FULL.BIN").write_bytes(data[:512])
        args = ("-sdimg", str(sd), "-prg", str(prg), "-prgmode", "65", "-prgexit",
                "-dumpmem", str(ram), "-dumpscreen", str(screen))
        with machine(xemu, rom, log, args) as (_, proc):
            if proc.wait(timeout=25):
                raise RuntimeError(f"{tag}: Xemu did not return to BASIC. See {log}")

    result = ram.read_bytes()[0x1600:0x160d]
    expected = bytes.fromhex("5a ff 3f 00 85 88 01 02 00 11 02 00 00")
    if corrupt:
        expected = expected[:1] + b"\x7f" + expected[2:]
    print(f"{tag}: {result.hex(' ')}")
    if result != expected:
        raise RuntimeError(f"{tag}: expected {expected.hex(' ')}. See {log}")
    display = screen.read_text()
    if "BASIC 65 V920413" not in display or "RUN:" not in display or "READY." not in display:
        raise RuntimeError(f"{tag}: expected BASIC 65 V920413, RUN and READY. See {screen}")
    trace = log.read_text()
    if "HDOS: virtualization is DISABLED" not in trace:
        raise RuntimeError(f"{tag}: expected FAT32 access by native HDOS. See {log}")

    # The first two opens are the capacity probes, followed by eight complete
    # 529-byte loads and a 512-byte load. Each successful full load reaches EOF.
    full = ("SET", "1A", "00", "02")
    short = ("SET", "1A", "11", "00")
    eof = ("CLEAR", "00", "00", "00")
    expected_replies = [full, full, short] + [full, short, eof] * 8 + [full, eof]
    if READ_REPLY.findall(trace) != expected_replies:
        raise RuntimeError(f"{tag}: unexpected pinned-Hyppo sector length or EOF. See {log}")


def run(artifacts):
    oscar64 = shutil.which(os.environ.get("OSCAR64", "oscar64"))
    xemu = shutil.which(os.environ.get("XEMU", "xmega65"))
    rom = os.environ.get("MEGA65_ROM")
    if not all((oscar64, xemu, rom)):
        raise RuntimeError("Set OSCAR64, XEMU and MEGA65_ROM to the pinned tools and ROM")
    artifacts.mkdir(parents=True, exist_ok=True)
    rom = Path(rom).resolve()
    for opt in ("O0", "O2"):
        prg = build(oscar64, artifacts, opt)
        probe(xemu, rom, prg, artifacts)
    probe(xemu, rom, prg, artifacts, corrupt=True)
    print("P6 Hyppo PASS (native FAT32 at -O0/-O2, changed final-sector byte detected)")


if __name__ == "__main__":
    try:
        if os.environ.get("ARTIFACTS"):
            run(Path(os.environ["ARTIFACTS"]).resolve() / "p6-hyppo")
        else:
            with tempfile.TemporaryDirectory(prefix="m65-p6-hyppo-") as directory:
                run(Path(directory))
    except (OSError, RuntimeError, ValueError, subprocess.SubprocessError) as error:
        sys.exit(f"P6 Hyppo: {error}")
