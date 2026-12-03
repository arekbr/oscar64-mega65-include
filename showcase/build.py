#!/usr/bin/env python3
"""Build original native MEGA65 examples and lessons, with an optional D81."""
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
PROGRAMS = {
    "prism_forge": ("prism", "examples/prism_forge/breakout.c"),
    "orbital_freight": ("orbital", "examples/effects/orbital_freight.c"),
    "attic_aurora": ("attic aurora", "examples/effects/attic_aurora.c"),
    "hires": ("hires", "tutorials/graphics/hires.c"),
    "palette": ("palette", "tutorials/graphics/palette.c"),
    "sprites": ("sprites", "tutorials/graphics/sprites.c"),
    "sid_stereo": ("sid stereo", "tutorials/audio/sid_stereo.c"),
    "audio_dma": ("audio dma", "tutorials/audio/audio_dma.c"),
    "math_unit": ("math unit", "tutorials/math/math_unit.c"),
    "fractal": ("fractal", "examples/fractal/fractal.c"),
    "far_cpu": ("far cpu", "tutorials/cpu/far_cpu.c"),
    "glass_signal": ("glass signal", "tutorials/compositing/glass_signal.c"),
    "sd_gallery": ("sd gallery", "tutorials/storage/sd_gallery.c"),
}


def build(compiler, name, output, optimization):
    _, relative = PROGRAMS[name]
    source = ROOT / "showcase" / relative
    prg = output / f"{name}.prg"
    with tempfile.TemporaryDirectory(prefix=f"mega65-{name}-") as path:
        directory = Path(path)
        if name == "prism_forge":
            subprocess.run([sys.executable, source.with_name("assets.py"), directory], check=True)
            source = Path(shutil.copy(source, directory))
        subprocess.run(
            [compiler, "-tm=mega65", "-tf=prg", "-n", f"-O{optimization}",
             f"-i={ROOT / 'include'}", f"-o={prg}", source],
            cwd=directory, check=True,
        )
    with prg.open("rb") as stream:
        if stream.read(2) != b"\x01\x20":
            raise ValueError(f"{name} did not build a native BASIC 65 PRG")
    return prg


def make_disk(output, programs):
    c1541 = shutil.which(os.environ.get("C1541", "c1541"))
    if not c1541:
        raise ValueError("Set C1541 to the VICE disk-image utility")
    with tempfile.TemporaryDirectory(prefix="mega65-d81-", dir=output) as path:
        image = Path(path) / "showcase.d81"
        command = [c1541, "-format", "mega65 showcase,65", "d81", str(image)]
        for name, prg in programs.items():
            disk_name, _ = PROGRAMS[name]
            command += ["-write", str(prg), disk_name]
        subprocess.run(command, check=True)
        if image.stat().st_size != 819200:
            raise ValueError("D81 has an unexpected size")
        image.replace(output / image.name)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    parser.add_argument("programs", nargs="*", metavar="program")
    parser.add_argument("--opt", default=2, choices=(0, 1, 2), type=int)
    parser.add_argument("--disk", action="store_true", help="create showcase.d81")
    args = parser.parse_args()
    names = args.programs or list(PROGRAMS)
    unknown = set(names) - PROGRAMS.keys()
    if unknown:
        parser.error(f"unknown programs {', '.join(sorted(unknown))}; choose from {', '.join(PROGRAMS)}")
    compiler = shutil.which(os.environ.get("OSCAR64", "oscar64"))
    if not compiler:
        parser.error("set OSCAR64 to the compiler executable")
    compiler = os.path.abspath(compiler)
    output = args.output.resolve()
    output.mkdir(parents=True, exist_ok=True)
    programs = {}
    for name in dict.fromkeys(names):
        programs[name] = build(compiler, name, output, args.opt)
        print(f"Built {programs[name]}", flush=True)
    if "sd_gallery" in programs:
        assets = output / "sd_gallery-assets"
        assets.mkdir(exist_ok=True)
        generator = ROOT / "showcase/tutorials/storage/make_assets.py"
        subprocess.run([sys.executable, generator, assets], check=True)
    if args.disk:
        make_disk(output, programs)
    return 0


if __name__ == "__main__":
    sys.exit(main())
