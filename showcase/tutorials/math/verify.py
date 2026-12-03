#!/usr/bin/env python3
"""Check hardware math results and CIA timings in native BASIC 65."""

from argparse import ArgumentParser
import os
from pathlib import Path
import re
import sys

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parents[3] / "tests/support"))
from native_rom import machine
from native_sample import require_basic65_prg


def run(xemu, rom, prg, output):
    log = output / "math_unit.log"
    screen = output / "math_unit.screen"
    args = ("-prg", str(prg), "-prgmode", "65", "-prgexit", "-dumpscreen", str(screen))
    with machine(xemu, rom, log, args) as (_, process):
        if process.wait(timeout=20):
            raise RuntimeError(f"Xemu exited unsuccessfully. See {log}")
    require_basic65_prg(prg, log)
    if "Exiting because of -prgexit and READY prompt hit." not in log.read_text(errors="replace"):
        raise RuntimeError(f"BASIC 65 did not regain control. See {log}")
    return screen.read_text(errors="replace").upper()


def check(text, mutation):
    if not re.search(r"(?m)^READY\.\s*$", text):
        raise RuntimeError("The math tutorial did not return to native BASIC 65")
    if mutation:
        if "MATH CHECK   FAIL" not in text or "$86CB36506541D598" in text:
            raise RuntimeError("A corrupt high product was not rejected")
        print("PASS math_unit negative control: a changed high product caused MATH CHECK FAIL")
        return

    checksum = 0
    for i in range(128):
        checksum ^= (0xfedcba98 + i) * (0x87654321 - i)
    for expected in ("$86CB36506541D598", "$00000002.55555555", "DIV BY ZERO  REJECTED",
                     f"CHECKSUM     ${checksum:016X}", "128 PRODUCTS", "MATH CHECK   PASS"):
        if expected not in text:
            raise RuntimeError(f"Expected {expected!r} in the native screen.\n{text}")
    hardware = re.search(r"(?m)^HARDWARE\s+(\d+)", text)
    software = re.search(r"(?m)^SOFTWARE\s+(\d+)", text)
    if not hardware or not software or not 0 < int(hardware[1]) < int(software[1]):
        raise RuntimeError(f"Invalid CIA benchmark output:\n{text}")
    print(f"PASS math_unit: full 64-bit results, {hardware[1]}/{software[1]} CIA ticks (hardware/software)")


def main():
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("prg", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--bad-product", action="store_true")
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    screen = run(Path(os.environ["XEMU"]), Path(os.environ["MEGA65_ROM"]),
                 args.prg.resolve(), args.output.resolve())
    check(screen, args.bad_product)


if __name__ == "__main__":
    main()
