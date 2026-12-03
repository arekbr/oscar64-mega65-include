#!/usr/bin/env python3
"""Apply an Oscar64 sample's native MEGA65 platform patch and build its PRG."""

import argparse
import os
from pathlib import Path
import shutil
import subprocess

HERE = Path(__file__).resolve().parent
REPO = HERE.parents[2]
UPSTREAM = "156307c3e6433839858feae59dea9dac400720bf"
GAMES = ("breakout", "connectfour", "hscrollshmup", "lander", "maze3d", "missile", "snake")


def build(compiler, upstream, name, output, optimization=2):
    if name not in GAMES:
        raise ValueError(f"Unknown Oscar64 game {name!r}")
    head = subprocess.check_output(["git", "-C", upstream, "rev-parse", "HEAD"], text=True).strip()
    if head != UPSTREAM:
        raise ValueError(f"Oscar64 source must be {UPSTREAM}, found {head}")

    output.mkdir(parents=True, exist_ok=True)
    sources = output / "games"
    sources.mkdir(exist_ok=True)
    resources = output / "resources"
    source_resources = upstream / "samples/resources"
    if not resources.exists():
        resources.symlink_to(source_resources, target_is_directory=True)
    if resources.resolve() != source_resources.resolve():
        raise ValueError(f"Unexpected sample resources at {resources}")

    original = upstream / f"samples/games/{name}.c"
    source = sources / original.name
    shutil.copyfile(original, source)
    patch = HERE / (name + ".patch")
    prefix = output / name
    with prefix.with_suffix(".build.log").open("wb") as stream:
        subprocess.run(["patch", "--batch", "--forward", "--fuzz=0", source.name, str(patch)], cwd=sources,
                       stdout=stream, stderr=subprocess.STDOUT, check=True)
        prg = prefix.with_suffix(".prg")
        command = [compiler, "-tm=mega65", "-tf=prg", "-n", f"-O{optimization}",
                   f"-i={REPO / 'include'}", f"-i={HERE}", f"-o={prg}", source.name]
        subprocess.run(command, cwd=sources, stdout=stream, stderr=subprocess.STDOUT, check=True)
    if prg.read_bytes()[:2] != b"\x01\x20":
        raise ValueError(f"{name} did not emit a native BASIC 65 PRG")
    return prg


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("name", choices=GAMES)
    parser.add_argument("output", type=Path)
    parser.add_argument("-O", type=int, choices=(0, 2), default=2)
    args = parser.parse_args()
    compiler = os.environ.get("OSCAR64", "oscar64")
    upstream = Path(os.environ["OSCAR64_SOURCE"]).resolve()
    print(build(compiler, upstream, args.name, args.output.resolve(), args.O))
