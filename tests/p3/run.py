#!/usr/bin/env python3
"""Check DMA operations and their guards through Xemu's serial monitor."""

from contextlib import contextmanager
import os
from pathlib import Path
import re
import shutil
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


@contextmanager
def machine(xemu, prg, log):
    data = prg.read_bytes()
    header = re.match(rb"\x01\x20.{4}\x9e(\d+)\x00", data, re.DOTALL)
    if not header:
        raise ValueError(f"{prg} does not start with the MEGA65 BASIC stub")
    entry = int(header[1])
    if not 0x2001 <= entry < 0x2001 + len(data) - 2 or len(data) > 0xa001:
        raise ValueError(f"PRG or SYS address is outside the load area in {prg}")

    with tempfile.TemporaryDirectory(prefix="m65-p3-") as directory, log.open("wb") as logfile:
        root = Path(directory)
        sd = root / "sd"
        sd.mkdir()
        monitor = root / "mon.sock"
        args = [xemu, "-skipconfigfile", "-headless", "-gui", "none", "-virtsd",
                "-sdimg", str(sd), "-usestubrom", "-nosound", "-uartmon", str(monitor)]
        env = dict(os.environ, XDG_DATA_HOME=str(root / "xdg"),
                   SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy")
        proc = subprocess.Popen(args, stdout=logfile, stderr=subprocess.STDOUT, env=env)
        try:
            deadline = time.monotonic() + 24
            with socket.socket(socket.AF_UNIX) as conn:
                conn.settimeout(4)
                while True:
                    try:
                        conn.connect(str(monitor))
                        break
                    except (FileNotFoundError, ConnectionRefusedError):
                        if proc.poll() is not None or time.monotonic() >= deadline:
                            raise RuntimeError(f"Xemu monitor unavailable. See {log}")
                        time.sleep(0.05)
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
                    raise RuntimeError(f"Xemu did not boot its stub ROM. See {log}")
                write(conn, 0x2001, data[2:])
                write(conn, 0x1600, bytes(18))
                # Enter the PRG with IRQ disabled and binary arithmetic selected.
                write(conn, 0x1620, bytes((0x78, 0xd8, 0x4c, entry & 255, entry >> 8)))
                yield conn
        finally:
            proc.terminate()
            try:
                proc.wait(timeout=3)
            except subprocess.TimeoutExpired:
                proc.kill()
                proc.wait()


def read(conn, address, count):
    # Align reads to keep the monitor from mapping the 16-byte request
    # beyond the boundary enclosing the byte we want to inspect.
    block_address = address & ~15
    end = address + count
    output = bytearray()
    for block in range(block_address, end, 16):
        response = command(conn, f"m {block:x}")
        value = re.search(rb":" + f"{block:08X}".encode() + rb":([0-9A-F]{32})", response)
        if not value:
            raise RuntimeError(f"Unexpected memory response {response!r}")
        output.extend(bytes.fromhex(value[1].decode()))
    offset = address - block_address
    return bytes(output[offset:offset + count])


def fill(conn, address, count, value):
    command(conn, f"f {address:x} {address + count:x} {value:02x}")


def start(conn, log):
    command(conn, "g 1620")
    command(conn, "t 0")
    deadline = time.monotonic() + 8
    while time.monotonic() < deadline:
        if read_result(conn)[0] == 0x5a:
            command(conn, "t 1")
            return
        time.sleep(0.05)
    raise RuntimeError(f"The probe did not finish. See {log}")


PATTERN = bytes.fromhex("01 f0 47 93 b5 09 fe")
SLICES = {
    "fill across 64 KiB": (0x0000fffd, b"\x12" + b"\xa6" * 5 + b"\x34"),
    "odd copy": (0x00010010, b"\x87" + PATTERN + b"\x78"),
    "odd copy source": (0x00040100, b"\xd3" + PATTERN + b"\x2c"),
    "copy across Attic MiB boundary": (0x080ffffd, b"\x23" + PATTERN + b"\x32"),
    "copy back from Attic": (0x00001710, b"\x66" + PATTERN + b"\x99"),
    "wide fill start": (0x0821ffff, b"\x73\x9e\x9e"),
    "wide fill interior": (0x08228000, b"\x9e" * 4),
    "wide fill tail": (0x0822fffe, b"\x9e\x9e\x9e\x37"),
    "wide source start": (0x0842ffff, b"\xdd\x45\x46\x47"),
    "wide source tail": (0x0843fffe, b"\x49\x4a\x4b\xee"),
    "wide copy start": (0x0863ffff, b"\x49\x45\x46\x47"),
    "wide copy interior": (0x08648000, b"\xc6\xc5\xc5\xc5"),
    "wide copy tail": (0x0864fffe, b"\x49\x4a\x4b\x94"),
    "rejected and empty requests": (0x000017a0, b"\xd1\x26\x62"),
    "adjacent spans": (0x0000172f, b"\xc9\xae\x5d\x18\xae\x5d\x18\x9c"),
    "last byte of Attic": (0x087ffffe, b"\x32\xeb"),
    "single-byte fill": (0x00001740, b"\x8c\x61\xc8"),
    "Chip RAM upper guard": (0x0001ffff, b"\xfe"),
}


def seed(conn, prg):
    # Seed with the monitor so the oracle does not rely on DMA. All guard and
    # target bytes have distinguishable initial values.
    label = re.search(r"^al ([0-9a-f]+) \.memory_list$", prg.with_suffix(".lbl").read_text(),
                      re.IGNORECASE | re.MULTILINE)
    if not label:
        raise RuntimeError(f"Missing private list label in {prg.with_suffix('.lbl')}")

    for address, pattern in (
        (0x1644, int(label[1], 16).to_bytes(4, "little")),
        (0x0000fffd, b"\x12\x11\x22\x33\x44\x55\x34"),
        (0x00010010, b"\x87" + b"\x56" * 7 + b"\x78"),
        (0x00040100, b"\xd3" + PATTERN + b"\x2c"),
        (0x080ffffd, b"\x23" + b"\x41" * 7 + b"\x32"),
        (0x08000000, b"\xc1" * 7),
        (0x00001710, b"\x66" + b"\x02" * 7 + b"\x99"),
        (0x0821ffff, b"\x73"),
        (0x08230001, b"\x37"),
        (0x0842ffff, b"\xdd"),
        (0x08440001, b"\xee"),
        (0x0863ffff, b"\x49"),
        (0x08650001, b"\x94"),
        (0x000017a0, b"\xd1\x26\x62"),
        (0x0000172f, b"\xc9\xae\x5d\x18\x16\x63\x89\x9c"),
        (0x087ffffe, b"\x32\x21"),
        (0x00001740, b"\x8c\xdf\xc8"),
        (0x0001ffff, b"\xfe"),
    ):
        write(conn, address, pattern)
    fill(conn, 0x08220000, 65537, 0x19)
    fill(conn, 0x08430000, 65537, 0xc5)
    fill(conn, 0x08640000, 65537, 0xbc)
    write(conn, 0x08430000, b"\x45\x46\x47")
    write(conn, 0x08438000, b"\xc6")
    write(conn, 0x0843fffe, b"\x49\x4a\x4b")


def test(xemu, prg, log, sample):
    with machine(xemu, prg, log) as conn:
        if not sample:
            seed(conn, prg)
        start(conn, log)
        if sample:
            cases = {"sample read-back": (0x1600, b"\x5a\x01" + b"\x4d" * 5)}
        else:
            status = bytes((0x5a, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 1, 1, 0, 0, 1))
            cases = dict(SLICES, **{"status bytes": (0x1600, status),
                                   "Attic wrap alias": (0x08000000, b"\xc1" * 7)})
        differences = set()
        for name, (address, expected) in cases.items():
            value = read(conn, address, len(expected))
            print(f"  {name} @{address:07x} {value.hex(' ')}")
            if value != expected:
                differences.add(name)
                print(f"  expected {expected.hex(' ')}")
        return differences


def build(compiler, source, include, output, optimization):
    argv = [compiler, "-tm=mega65", "-tf=prg", "-n", f"-O{optimization}",
            f"-i={include}", f"-o={output}", str(source)]
    completed = subprocess.run(argv, capture_output=True, text=True)
    diagnostics = completed.stdout + completed.stderr
    output.with_suffix(".build.log").write_text(diagnostics)
    if completed.returncode or re.search(r"\bwarning\b", diagnostics, re.I):
        raise RuntimeError(f"Compilation failed or warned: {diagnostics}")


def validate(output):
    compiler = os.environ.get("OSCAR64", "oscar64")
    xemu = os.environ.get("XEMU", "xmega65")
    source = HERE / "probe.c"
    repo_include = REPO / "include"
    mut_path = Path("mega65/dma_memory.c")
    mutants = (
        ("omit-trigger", "dmagic_start_enhanced((word)&memory_list);", "(void)0;",
         "fill across 64 KiB"),
        ("wrong-mb", "(byte)(dst >> 20);",
         "(byte)(dst >> 20) ^ (dst >= DMA_MEMORY_ATTIC_START ? 1 : 0);",
         "copy across Attic MiB boundary"),
        ("no-cross-option", "memory_list.cross_mb = DMA_OPT_CROSS_MB;",
         "memory_list.cross_mb = 0x06;",
         "Attic wrap alias"),
    )
    for optimization in (0, 2):
        for name, path in (("probe", source), ("sample", REPO / "samples/mega65/p3_dma_memory.c")):
            prefix = output / f"{name}-O{optimization}"
            prg = prefix.with_suffix(".prg")
            build(compiler, path, repo_include, prg, optimization)
            print(f"{prefix.name}")
            if test(xemu, prg, prefix.with_suffix(".log"), name == "sample"):
                raise RuntimeError(f"{prefix.name} did not match its memory oracle")

    for name, old, new, witness in mutants:
        with tempfile.TemporaryDirectory(prefix="m65-p3-mut-") as directory:
            include = Path(directory) / "include"
            shutil.copytree(repo_include, include)
            target = include / mut_path
            original = target.read_text()
            if original.count(old) != 1:
                raise RuntimeError(f"Mutation {name} no longer matches the library")
            target.write_text(original.replace(old, new))
            prefix = output / name
            prg = prefix.with_suffix(".prg")
            build(compiler, source, include, prg, 2)
            print(f"{name}-O2")
            differences = test(xemu, prg, prefix.with_suffix(".log"), False)
            if witness not in differences:
                raise RuntimeError(f"Mutation {name} did not fail its required check")
            print(f"  detected by {witness}")

    print("P3 PASS. Four positive trials and three detected mutations.")


if __name__ == "__main__":
    try:
        if "ARTIFACTS" in os.environ:
            output = (Path(os.environ["ARTIFACTS"]) / "p3").resolve()
            output.mkdir(parents=True, exist_ok=True)
            validate(output)
        else:
            with tempfile.TemporaryDirectory(prefix="m65-p3-runs-") as work:
                validate(Path(work))
    except (OSError, RuntimeError, ValueError) as error:
        print(error, file=sys.stderr)
        raise SystemExit(1) from error
