"""Read every PRG back from the D81, then boot Prism Forge from drive 8."""
from argparse import ArgumentParser
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

sys.dont_write_bytecode = True
from build import PROGRAMS, ROOT

sys.path.insert(0, str(ROOT / "tests/support"))
from native_rom import exit_xemu, machine, read_bytes, wait_byte
from native_sample import CPU_IO, require_vic4

sys.path.insert(0, str(ROOT / "showcase/examples/prism_forge"))
from verify import symbols


def read_disk(directory, output):
    c1541 = shutil.which(os.environ.get("C1541", "c1541"))
    if not c1541:
        raise ValueError("Set C1541 to the VICE disk-image utility")
    image = directory / "showcase.d81"
    with tempfile.TemporaryDirectory(prefix="mega65-d81-readback-") as path:
        arguments = [c1541, str(image), "-list"]
        for name, (disk_name, _) in PROGRAMS.items():
            arguments += ["-read", disk_name, str(Path(path) / f"{name}.prg")]
        with (output / "disk.txt").open("w") as log:
            subprocess.run(arguments, stdout=log, stderr=subprocess.STDOUT, check=True)
        for name in PROGRAMS:
            file = f"{name}.prg"
            assert (directory / file).read_bytes() == (Path(path) / file).read_bytes(), file
    print(f"PASS D81 readback for {len(PROGRAMS)} PRGs")
    return image


def boot_disk(directory, image, output):
    prg = directory / "prism_forge.prg"
    labels = symbols(prg)
    xemu = Path(os.environ["XEMU"])
    rom = Path(os.environ["MEGA65_ROM"])
    log = output / "disk-boot.log"
    args = ("-8", str(image), "-autoload", "-videostd", "0", "-lockvideostd")
    with machine(xemu, rom, log, args) as (conn, process):
        wait_byte(conn, labels["game_state"], 1)
        require_vic4(conn)
        assert read_bytes(conn, labels["remaining"])[0] == 48, "missing game state"
        assert read_bytes(conn, CPU_IO + 0xd031)[0] & 0x80, "missing H640"
        exit_xemu(conn, process)
    boot = log.read_text(errors="replace")
    assert "Closed-ROMs detected with version 920413" in boot
    print("PASS Prism Forge booted from the showcase D81 in native BASIC 65")


def main():
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("prgs", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    output = args.output.resolve()
    output.mkdir(parents=True, exist_ok=True)
    directory = args.prgs.resolve()
    image = read_disk(directory, output)
    boot_disk(directory, image, output)


if __name__ == "__main__":
    main()
