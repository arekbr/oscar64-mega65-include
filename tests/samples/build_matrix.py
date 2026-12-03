"""Compile the unmodified Oscar64 samples for MEGA65 with and without include/mega65."""
from concurrent.futures import ThreadPoolExecutor
from itertools import repeat
import csv
import hashlib
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys

CARTRIDGE_FORMATS = {
    "memmap/easyflash.c": "crt",
    "memmap/easyflashcall.cpp": "crt",
    "memmap/easyflashlow.c": "crt",
    "memmap/easyflashreloc.c": "crt",
    "memmap/easyflashshared.c": "crt",
    "memmap/magicdesk.c": "crt8",
}
DISK_SAMPLES = {"memmap/charsetload.c", "memmap/overlay.c", "memmap/overlaylzo.c"}
FLAGS = {
    "memmap/magicdesk.c": ["-cid=19"],
    "memmap/tsr.c": ["-dNOFLOAT", "-dNOLONG"],
    "sprites/sprmux32.c": ["-dVSPRITES_MAX=32", "-dNUM_IRQS=28"],
}
INCLUDE = re.compile(r'^\s*#\s*include\s*[<"]([^>"]+)[>"]', re.MULTILINE)


def build(source, samples, destination, oscar64, library):
    relative = source.relative_to(samples)
    name = relative.as_posix()
    flags = FLAGS.get(name, [])
    format_name = CARTRIDGE_FORMATS.get(name, "prg")
    extension = "crt" if name in CARTRIDGE_FORMATS else "prg"
    results = []
    for mode in ("stock", "with-include"):
        out = destination / mode / relative.parent / relative.stem
        out.mkdir(parents=True, exist_ok=True)
        target = out / relative.with_suffix(f".{extension}").name
        args = [oscar64, "-tm=mega65", "-n", "-O2", f"-tf={format_name}", f"-o={target}", *flags]
        if mode == "with-include":
            args.append(f"-i={library}")
        outputs = [target]
        if name in DISK_SAMPLES:
            disk = target.with_suffix(".d81")
            args.append(f"-d81={disk}")
            outputs.append(disk)
        if name == "memmap/charsetload.c":
            args.append("-fz=../resources/charset.bin")
        result = subprocess.run([*args, source.name], cwd=source.parent,
                                capture_output=True, timeout=120)
        output = result.stdout + result.stderr
        target.with_suffix(".log").write_bytes(output)
        signature = tuple(
            (path.name, hashlib.sha256(path.read_bytes()).hexdigest())
            for path in sorted(out.iterdir())
            if path.suffix in (".prg", ".crt", ".d81") and path.is_file() and path.stat().st_size
        )
        if result.returncode == 0 and any(not path.is_file() or not path.stat().st_size for path in outputs):
            build_status = "missing-output"
        else:
            build_status = "ok" if result.returncode == 0 else f"error-{result.returncode}"
        results.append((build_status, signature))
    includes = INCLUDE.findall(source.read_text())
    dependencies = sorted({header for header in includes
                           if header.startswith(("c64/", "mega65/"))})
    if results[0][0] != "ok" or results[1][0] != "ok":
        parity = "-"
    elif results[0][1] == results[1][1]:
        parity = "identical"
    else:
        parity = "differs"
    return ("samples/" + name, format_name, results[0][0], results[1][0],
            parity, ", ".join(dependencies) or "-")


def main():
    samples, library, destination = (Path(arg).resolve() for arg in sys.argv[1:])
    oscar64 = shutil.which(os.environ.get("OSCAR64", "oscar64"))
    if not oscar64:
        raise SystemExit("Set OSCAR64 to the compiler executable")
    sources = sorted(path for path in samples.glob("*/*") if path.suffix in (".c", ".cpp"))
    if not sources or destination.exists():
        raise SystemExit("Expected upstream samples and a fresh output directory")
    destination.mkdir(parents=True)
    with ThreadPoolExecutor(max_workers=4) as pool:
        results = pool.map(build, sources, repeat(samples), repeat(destination),
                           repeat(oscar64), repeat(library))
        with (destination / "build.tsv").open("w") as stream:
            writer = csv.writer(stream, delimiter="\t", lineterminator="\n")
            writer.writerow(("source", "format", "stock", "with_include", "binary", "direct_platform_headers"))
            writer.writerows(results)


if __name__ == "__main__":
    main()
