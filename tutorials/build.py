#!/usr/bin/env python3
"""Build the pinned OscarTutorials sources for native BASIC 65."""

import argparse
import csv
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parent
UPSTREAM = "a8ec7255f53c8040c875c2058d76128707b8ce31"
SOURCE_SUFFIXES = {".c", ".cpp"}
EXPORT_SUFFIXES = SOURCE_SUFFIXES | {".h"}
NATIVE_SOURCES = ROOT.parent / "native/ports/tutorials/source"
# Oscar64 8df82b0 can drop the square-table multiplier at O2.
MAX_OPTIMIZATION = {"4030": 0}


def lessons(upstream):
    revision = subprocess.check_output(["git", "-C", upstream, "rev-parse", "HEAD"], text=True).strip()
    if revision != UPSTREAM:
        raise ValueError(f"OscarTutorials must be at {UPSTREAM}, found {revision}")
    if subprocess.check_output(["git", "-C", upstream, "status", "--porcelain"], text=True):
        raise ValueError("Use a clean checkout of OscarTutorials")
    entries = {}
    for folder in sorted(upstream.iterdir()):
        if folder.is_dir() and re.match(r"^\d{4} ", folder.name):
            sources = sorted(p.name for p in folder.iterdir() if p.suffix in SOURCE_SUFFIXES)
            if not sources or folder.name[:4] in entries:
                raise ValueError(f"Unexpected source layout: {folder}")
            entries[folder.name[:4]] = (folder, sources)
    if len(entries) != 96 or sum(len(sources) for _, sources in entries.values()) != 101:
        raise ValueError("The checkout does not contain all 96 lessons and 101 source files")
    return entries


def check_prg(prg):
    header = prg.read_bytes()[:64]
    if not header.startswith(b"\x01\x20"):
        raise ValueError(f"{prg.name} does not load at $2001")
    token = header[6:7]
    if token == b"\x9e":
        address = header[7:].partition(b"\x00")[0].strip()
        if address.isdigit() and 0x2001 <= int(address) < 0x2080:
            return
    raise ValueError(f"{prg.name} has no SYS to native startup code")


def copy_sources(folder, destination, suffixes=None):
    destination.mkdir(parents=True, exist_ok=True)
    for source in folder.iterdir():
        if source.is_file() and (suffixes is None or source.suffix in suffixes):
            shutil.copyfile(source, destination / source.name)


def patch_sources(number, folder, log):
    patch = ROOT / "patches" / f"{number}.patch"
    if patch.is_file():
        tool = shutil.which("gpatch") or "patch"
        subprocess.run([tool, "--quiet", "--batch", "--forward", "--fuzz=0", "-p1", "-i", patch],
                       cwd=folder, stdout=log, stderr=subprocess.STDOUT, check=True)


def export_sources(entry, output):
    folder, _ = entry
    destination = output / folder.name
    copy_sources(folder, destination, EXPORT_SUFFIXES)
    patch_sources(folder.name[:4], destination, None)


def build(compiler, upstream, entry, output, opt, native_sources=False):
    folder, sources = entry
    number = folder.name[:4]
    opt = min(opt, MAX_OPTIMIZATION.get(number, opt))
    shadow = output / "source" / folder.name
    if native_sources:
        folder = NATIVE_SOURCES / folder.name
        missing = [source for source in sources if not (folder / source).is_file()]
        if missing:
            raise ValueError(f"{folder.name} has no checked-in source for {', '.join(missing)}")
    copy_sources(folder, shadow)
    resources = shadow.parent / "Resources"
    if not resources.exists():
        resources.symlink_to(upstream / "Resources", target_is_directory=True)
    prg = output / f"{number}.prg"
    prg.unlink(missing_ok=True)
    with prg.with_suffix(".build.log").open("wb") as log:
        if not native_sources:
            patch_sources(number, shadow, log)
        compiled_by_pragma = {
            name for source in sources
            for name in re.findall(r'#pragma\s+compile\s*\(\s*"([^"/]+)"', (shadow / source).read_text())
        }
        for header in shadow.glob("*.h"):
            compiled_by_pragma.update(re.findall(r'#pragma\s+compile\s*\(\s*"([^"/]+)"', header.read_text()))
        entrypoints = [source for source in sources if source not in compiled_by_pragma]
        subprocess.run([compiler, "-tm=mega65", "-tf=prg", "-n", f"-O{opt}",
                        f"-i={ROOT}", f"-i={ROOT.parent / 'include'}", f"-o={prg}", *entrypoints],
                       cwd=shadow, stdout=log, stderr=subprocess.STDOUT, check=True)
    check_prg(prg)
    return prg


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("upstream", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("ids", nargs="*")
    parser.add_argument("--opt", choices=(0, 2), type=int, default=2)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--list", action="store_true", help="list all source files without building")
    mode.add_argument("--export-sources", action="store_true", help="apply patches and write C/C++ sources only")
    mode.add_argument("--native-sources", action="store_true", help="build the checked-in MEGA65 sources")
    args = parser.parse_args()
    entries = lessons(args.upstream.resolve())
    missing = set(args.ids) - entries.keys()
    if missing:
        parser.error(f"unknown lesson numbers: {', '.join(sorted(missing))}")
    selected = args.ids or entries.keys()
    if args.list:
        writer = csv.writer(sys.stdout, delimiter="\t", lineterminator="\n")
        writer.writerow(("lesson", "source"))
        for number in selected:
            folder, sources = entries[number]
            writer.writerows((number, f"{folder.name}/{name}") for name in sources)
        return 0
    output = args.output.resolve()
    if args.export_sources:
        for number in selected:
            export_sources(entries[number], output)
        print(f"Exported {len(selected)} lessons to {output}")
        return 0
    compiler = shutil.which(os.environ.get("OSCAR64", "oscar64"))
    if not compiler:
        parser.error("set OSCAR64 to the compiler executable")
    compiler = os.path.abspath(compiler)
    failed = []
    for number in selected:
        try:
            prg = build(compiler, args.upstream.resolve(), entries[number], output, args.opt, args.native_sources)
        except (OSError, ValueError, subprocess.SubprocessError) as error:
            failed.append(number)
            print(f"FAIL {number}: {error}. See {args.output / (number + '.build.log')}", file=sys.stderr)
        else:
            print(f"BUILT {prg}", flush=True)
    print(f"{len(selected) - len(failed)}/{len(selected)} native PRGs built", flush=True)
    return bool(failed)


if __name__ == "__main__":
    sys.exit(main())
