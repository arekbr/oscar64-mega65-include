#!/usr/bin/env python3
"""Verify normal, malformed and missing texture parts on native MEGA65."""
import argparse
import os
from pathlib import Path
import tempfile
import re
import sys
import time

sys.dont_write_bytecode = True
ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "tests/support"))
from make_assets import generate
from native_rom import exit_xemu, machine, press, read_bytes, wait_byte

FRAME_BYTES = 56320
PAGE_A = 0x40000
PAGE_B = 0x50000
VIC4 = 0xFFD3000


def labels(prg):
    found = re.findall(r"^al ([a-fA-F0-9]+) \.(gallery_[a-z]+)$",
                       prg.with_suffix(".lbl").read_text(), re.M)
    return {name: int(address, 16) for address, name in found}


def pixels(directory, stem):
    data = b"".join((directory / f"{stem}{part}.FCM").read_bytes()[8:]
                    for part in range(3))
    assert len(data) == FRAME_BYTES
    return data


def wait_error(conn, address, error):
    deadline = time.monotonic() + 20
    while time.monotonic() < deadline:
        if int.from_bytes(read_bytes(conn, address)[:2], "little") == error:
            return
        time.sleep(0.1)
    raise RuntimeError(f"Expected gallery error ${error:04X}")


def run(prg, out, scenario):
    names = labels(prg)
    log = out / f"{scenario}.log"
    memory = out / f"{scenario}.ram"

    with tempfile.TemporaryDirectory(prefix="m65-sd-gallery-") as directory:
        sd = Path(directory)
        generate(sd)
        dusk = pixels(sd, "AURA")
        reef = pixels(sd, "REEF")
        if scenario == "corrupt":
            file = sd / "REEF2.FCM"
            data = bytearray(file.read_bytes())
            data[-1] ^= 0x7f
            file.write_bytes(data)
        elif scenario == "missing":
            (sd / "REEF1.FCM").unlink()

        args = ("-sdimg", str(sd), "-prg", str(prg), "-prgmode", "65",
                "-dumpmem", str(memory))
        with machine(os.environ["XEMU"], Path(os.environ["MEGA65_ROM"]), log, args) as (conn, proc):
            wait_byte(conn, names["gallery_ready"], 1)
            assert read_bytes(conn, names["gallery_image"])[0] == 1, "Dusk Orbit didn't reach the display"
            assert read_bytes(conn, VIC4 + 0x61)[0] == 0x48, "First display should use screen B"
            press(conn, 0x3B)  # 2
            if scenario == "good":
                wait_byte(conn, names["gallery_reads"], 2)
                assert read_bytes(conn, names["gallery_image"])[0] == 2, "Deep Reef didn't reach the display"
                assert read_bytes(conn, VIC4 + 0x61)[0] == 0x40, "Second display should use screen A"
            else:
                wait_error(conn, names["gallery_error"], 0x200 if scenario == "corrupt" else 0x88)
                assert read_bytes(conn, names["gallery_reads"])[0] == 1
                assert read_bytes(conn, names["gallery_image"])[0] == 1
                assert read_bytes(conn, VIC4 + 0x61)[0] == 0x48, "Failed load flipped the screen"
            exit_xemu(conn, proc)

    trace = log.read_text(errors="replace")
    assert "Closed-ROMs detected with version 920413" in trace
    assert "HDOS: virtualization is DISABLED" in trace
    assert "readfile" in trace, "No native HDOS sector read"
    ram = memory.read_bytes()
    assert ram[PAGE_B:PAGE_B + FRAME_BYTES] == dusk, "Dusk Orbit framebuffer mismatch"
    if scenario == "good":
        assert ram[PAGE_A:PAGE_A + FRAME_BYTES] == reef, "Deep Reef framebuffer mismatch"
    print(f"PASS {scenario}: expected status, visible screen, full native framebuffer")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("prg", type=Path)
    parser.add_argument("output", type=Path)
    parsed = parser.parse_args()
    parsed.output.mkdir(parents=True, exist_ok=True)
    for case in ("good", "corrupt", "missing"):
        run(parsed.prg.resolve(), parsed.output.resolve(), case)
