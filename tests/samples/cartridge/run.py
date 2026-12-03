"""Verify boot, copied banks, cross-bank calls and character ROM on native CRTs."""
from concurrent.futures import ThreadPoolExecutor
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "tests/support"))
from native_rom import exit_xemu, machine, wait_byte
sys.path.insert(0, str(ROOT / "samples/mega65/cartridge"))
from pack import cartridge
from port import build, SAMPLES

ORDINALS = ("FIRST", "SECOND", "THIRD", "FOURTH", "FIFTH", "SIXTH")
BANK_LINES = [f"THIS IS {ordinal} BANK" for ordinal in ORDINALS]


def read_cart(xemu, rom, image):
    screen = image.with_suffix(".screen")
    dump = image.with_suffix(".ram")
    log = image.with_suffix(".xemu.log")
    with machine(xemu, rom, log, (
        "-cart", str(image), "-dumpscreen", str(screen), "-dumpmem", str(dump),
    )) as (conn, process):
        wait_byte(conn, 0x1600, 0x5a)
        exit_xemu(conn, process)
    if "CART: attached, autostart = 1" not in log.read_text():
        raise RuntimeError(f"No native cartridge autostart in {log}")
    lines = re.sub(r"\{([A-Z])\}", r"\1", screen.read_text()).splitlines()
    return [line for line in lines if line.strip()], dump.read_bytes()


def check_case(xemu, rom, compiler, upstream, output, name, opt):
    image = build(compiler, upstream, name, output / f"{name}-O{opt}", opt)
    screen, ram = read_cart(xemu, rom, image)
    if name == "easyflashlow":
        if screen != ["HELLO WORLD"] or ram[0x1601] != 0xa5:
            raise RuntimeError("Low startup code or output did not run")
        if ram[0x7000:0x8000] != rom.read_bytes()[0xd000:0xe000]:
            raise RuntimeError("Character ROM was not copied into visible Chip RAM")
        number = 1
        expected_address = 0x1800
    elif name == "magicdesk":
        if screen != ["HELLO WORLD", BANK_LINES[0], "FINAL WORDS"]:
            raise RuntimeError(f"Magic Desk routine or resident return missing: {screen}")
        number = 1
        expected_address = 0x7000
    else:
        expected = BANK_LINES.copy()
        if name == "easyflashcall":
            expected[1] += ":HELLO"
            expected[3] = " " * 5 + expected[3]
            expected.extend(["THIS IS FIFTH BANK SECOND", "THIS IS SIXTH BANK AGAIN"])
        if screen != expected:
            raise RuntimeError(f"{name} O{opt}: expected {expected}, got {screen}")
        # Typed calls restore the bank that was active on entry, including
        # the outer call of bank six from the resident program.
        number = 1 if name == "easyflashcall" else 6
        expected_address = 0x7000 if name == "easyflashreloc" else 0x6000
    data = (image.parent / f"cart{number}.prg").read_bytes()
    address = int.from_bytes(data[:2], "little")
    if address != expected_address or ram[address:address + len(data) - 2] != data[2:]:
        raise RuntimeError(f"Bank {number} was not installed at ${expected_address:04x}")
    print(f"PASS samples/memmap/{name}.{ 'cpp' if name == 'easyflashcall' else 'c' } "
          f"(native O{opt}) CRT boot, bank {number} at ${address:04X} and observable output")
    return image


def negative_control(xemu, rom, image):
    directory = image.parent
    program = image.with_suffix(".prg")
    slots = [(directory / f"cart{number}.prg").read_bytes()[2:] for number in range(1, 7)]
    slots[3] = slots[2]
    altered = directory / "wrong-bank.crt"
    altered.write_bytes(cartridge(program.read_bytes(), slots))
    lines, _ = read_cart(xemu, rom, altered)
    want = BANK_LINES.copy()
    want[3] = want[2]
    if lines != want:
        raise RuntimeError(f"Changed cartridge slot did not produce the predicted output: {lines}")
    print("Wrong physical cartridge slot detected in the fourth bank")


def run(output):
    compiler = shutil.which(os.environ.get("OSCAR64", "oscar64"))
    xemu = shutil.which(os.environ.get("XEMU", "xmega65"))
    rom = Path(os.environ["MEGA65_ROM"]).resolve()
    upstream = Path(os.environ["OSCAR64_SOURCE"]).resolve()
    if not compiler or not xemu:
        raise RuntimeError("Set OSCAR64 and XEMU")
    with ThreadPoolExecutor(max_workers=3) as pool:
        jobs = {(name, opt): pool.submit(check_case, xemu, rom, compiler, upstream, output, name, opt)
                for name in SAMPLES for opt in (0, 2)}
        good = {}
        for key, job in jobs.items():
            try:
                good[key] = job.result()
            except Exception as error:
                print(f"FAIL {key}: {type(error).__name__} {error}", file=sys.stderr)
    if good.keys() != jobs.keys():
        raise RuntimeError("Cartridge coverage failed")
    negative_control(xemu, rom, good["easyflash", 2])


if __name__ == "__main__":
    try:
        if os.environ.get("ARTIFACTS"):
            run(Path(os.environ["ARTIFACTS"]).resolve() / "cartridge")
        else:
            with tempfile.TemporaryDirectory(prefix="m65-cartridge-") as directory:
                run(Path(directory))
    except (OSError, KeyError, RuntimeError, subprocess.SubprocessError) as error:
        sys.exit(f"Cartridge suite: {error}")
