#!/usr/bin/env python3
"""Verify the native Q-instruction lesson in BASIC 65 and physical RAM."""

from argparse import ArgumentParser
import os
from pathlib import Path
import re
import sys
import time

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parents[3] / "tests/support"))
from native_rom import exit_xemu, machine, read_bytes
from native_sample import require_basic65_prg

SOURCE, OUTPUT, INITIAL = 0x081FFFFE, 0x08210082, 0xFFFFFFF0
DELTAS = (0x15, 0xFFFA, 0x01000002, 0xFF000005)
MASK = 0xffffffff


def packed(words):
    return b"".join(word.to_bytes(4, "little") for word in words)


def verify(xemu, rom, prg, output, skip_add):
    log = output / "far_cpu.log"
    screen = output / "far_cpu.screen"
    expected = []
    offset = INITIAL
    for delta in DELTAS:
        offset = (offset + delta) & MASK
        expected.append(delta if skip_add else offset)
    guard_pattern = b"\xa5" + packed(expected) + b"\xa5"
    args = ("-prg", str(prg), "-prgmode", "65", "-dumpscreen", str(screen))
    with machine(xemu, rom, log, args) as (conn, process):
        deadline = time.monotonic() + 10
        while True:
            result = read_bytes(conn, OUTPUT - 1) + read_bytes(conn, OUTPUT + 15)[:2]
            if result == guard_pattern:
                break
            if time.monotonic() >= deadline:
                raise RuntimeError(f"Attic output/guards: {result.hex()} != {guard_pattern.hex()}")
            time.sleep(.1)
        if read_bytes(conn, SOURCE) != packed(DELTAS):
            raise RuntimeError("The original deltas in physical Attic RAM changed")
        # Let the BASIC editor display the final READY prompt.
        time.sleep(.25)
        exit_xemu(conn, process)
    require_basic65_prg(prg, log)

    text = screen.read_text(errors="replace").upper()
    rows = re.findall(r"(?m)^\s*([1-4])\s+\$([0-9A-F]{8})\s+\$([0-9A-F]{8})\s*$", text)
    if [(int(index), int(delta, 16), int(value, 16)) for index, delta, value in rows] != [
        (index, delta, result) for index, (delta, result) in enumerate(zip(DELTAS, expected), 1)
    ]:
        raise RuntimeError(f"Unexpected data on the BASIC 65 screen. See {screen}")
    status = "FAIL" if skip_add else "PASS"
    for marker in (f"FAR CPU CHECK {status}", "GUARD BYTES  INTACT", "SOURCE WORDS INTACT", "READY."):
        if marker not in text:
            raise RuntimeError(f"Missing {marker!r} in {screen}")
    print(f"PASS far_cpu {'negative control' if skip_add else 'native 45GS02'}: "
          "four Attic records, source and guards intact, BASIC 65 READY")


def main():
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("prg", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--skip-add", action="store_true", help="expect FAR_CPU_SKIP_ADD fixture")
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    verify(Path(os.environ["XEMU"]), Path(os.environ["MEGA65_ROM"]),
           args.prg.resolve(), args.output.resolve(), args.skip_add)


if __name__ == "__main__":
    main()
