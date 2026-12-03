#!/usr/bin/env python3
"""Build the complete MEGA65 sample sources listed in this directory."""

import argparse
import os
from pathlib import Path
import shutil
import subprocess
import sys

from export import ADAPTATIONS, HERE, PIN, ROOT, samples

CARTRIDGE_BANKS = dict.fromkeys(("easyflash", "easyflashcall", "easyflashreloc", "easyflashshared"), 6)
CARTRIDGE_BANKS.update(easyflashlow=1, magicdesk=1)


def build(compiler, upstream, output, sample, opt):
    name = sample.stem
    directory = output / sample.parent / name
    directory.mkdir(parents=True, exist_ok=True)
    source = HERE / sample
    prg = directory / f"{name}.prg"
    includes = [ROOT / "include", ADAPTATIONS / sample.parent,
                ADAPTATIONS / "hires", ADAPTATIONS / "rasterirq",
                upstream / "samples/resources", upstream / "samples" / sample.parent]
    args = [compiler, "-tm=mega65", "-tf=prg", "-n", f"-O{opt}",
            f"-o={prg}", *(f"-i={path}" for path in includes)]
    if name in CARTRIDGE_BANKS:
        args += [f"-i={ADAPTATIONS / 'cartridge'}", f"-d81={directory / 'overlays.d81'}"]
    elif name in {"overlay", "overlaylzo"}:
        args.append(f"-d81={directory / (name + '.d81')}")
    log = directory / "build.log"
    with log.open("w") as stream:
        result = subprocess.run([*args, source], cwd=directory, stdout=stream, stderr=subprocess.STDOUT)
    if result.returncode:
        raise ValueError(f"{sample} did not compile. See {log}")
    if not prg.read_bytes().startswith(b"\x01\x20"):
        raise ValueError(f"{prg} does not load at $2001")
    if name not in CARTRIDGE_BANKS:
        return prg
    cart = prg.with_suffix(".crt")
    banks = [directory / f"cart{bank}.prg" for bank in range(1, CARTRIDGE_BANKS[name] + 1)]
    subprocess.run([sys.executable, ADAPTATIONS / "cartridge/pack.py", prg, cart, *banks], check=True)
    return cart


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    parser.add_argument("examples", metavar="category/source.c", type=Path, nargs="*")
    parser.add_argument("--upstream", type=Path, default=ROOT / "upstream/oscar64")
    parser.add_argument("--opt", default=2, choices=(0, 2), type=int)
    args = parser.parse_args()
    corpus = samples()
    selected = args.examples or corpus
    unknown = set(selected) - set(corpus)
    if unknown:
        parser.error("unknown examples: " + ", ".join(str(path) for path in sorted(unknown)))
    compiler = shutil.which(os.environ.get("OSCAR64", "oscar64"))
    if compiler is None:
        parser.error("set OSCAR64 to the compiler executable")
    upstream = args.upstream.resolve()
    head = subprocess.check_output(
        ["git", "-C", upstream, "rev-parse", "HEAD"], text=True).strip()
    if head != PIN or not (upstream / "samples/resources").is_dir():
        parser.error(f"use the upstream/oscar64 submodule at {PIN}")
    for sample in dict.fromkeys(selected):
        print(build(os.path.abspath(compiler), upstream, args.output.resolve(), sample, args.opt), flush=True)


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, subprocess.SubprocessError) as error:
        sys.exit(f"Sample build: {error}")
