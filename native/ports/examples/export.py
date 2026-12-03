#!/usr/bin/env python3
"""Materialize the pinned Oscar64 sample ports for browsing."""

import argparse
import csv
from pathlib import Path
import runpy
import shutil
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
ADAPTATIONS = ROOT / "samples/mega65"
PIN = "156307c3e6433839858feae59dea9dac400720bf"


def samples():
    with (ROOT / "docs/samples-build.tsv").open(newline="") as stream:
        return [Path(row["source"]).relative_to("samples")
                for row in csv.DictReader(stream, delimiter="\t")]


def materialize(upstream, output, corpus):
    head = subprocess.check_output(
        ["git", "-C", upstream, "rev-parse", "HEAD"], text=True).strip()
    if head != PIN:
        raise ValueError(f"Oscar64 sample sources must be at {PIN}, found {head}")
    if subprocess.check_output(
        ["git", "-C", upstream, "status", "--porcelain", "--", "samples"]
    ):
        raise ValueError("Use a clean checkout of the original Oscar64 samples")

    cartridge = runpy.run_path(str(ADAPTATIONS / "cartridge/port.py"))
    for sample in corpus:
        original = upstream / "samples" / sample
        out = output / sample
        out.parent.mkdir(parents=True, exist_ok=True)
        replacement = ADAPTATIONS / sample
        patch = replacement.with_suffix(".patch")
        crawler_patch = replacement.with_suffix(".native.patch")
        if replacement.is_file():
            shutil.copyfile(replacement, out)
        elif sample.stem == "easyflashlow":
            shutil.copyfile(ADAPTATIONS / "cartridge/low.c", out)
        elif sample.stem == "magicdesk":
            out.write_text(cartridge["magicdesk_source"](original.read_text()))
        elif sample.stem in cartridge["SAMPLES"]:
            out.write_text(cartridge["port_text"](original.read_text(), sample.stem))
        elif crawler_patch.is_file() or sample.parent == Path("scrolling"):
            # The scrolling ports use whitespace-tolerant patch application.
            subprocess.run(
                ["patch", "-f", "-l", "-o", out, original,
                 crawler_patch if crawler_patch.is_file() else patch],
                check=True, stdout=subprocess.DEVNULL,
            )
        elif patch.is_file():
            shutil.copyfile(original, out)
            strip = "-p3" if sample.stem == "breakout" else "-p0"
            subprocess.run(
                ["git", "-C", out.parent, "apply", strip, "--unidiff-zero",
                 "--whitespace=nowarn", patch], check=True,
            )
        elif sample == Path("stdio/helloworld.c"):
            shutil.copyfile(original, out)
        else:
            raise ValueError(f"No native adaptation found for {sample}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--upstream", type=Path, default=ROOT / "upstream/oscar64")
    parser.add_argument("--check", action="store_true", help="compare with the checked-in source files")
    args = parser.parse_args()
    corpus = samples()
    with tempfile.TemporaryDirectory(prefix="mega65-example-sources-") as directory:
        generated = Path(directory)
        materialize(args.upstream.resolve(), generated, corpus)
        if args.check:
            present = {p.relative_to(HERE) for p in HERE.glob("*/*")
                       if p.suffix in {".c", ".cpp"}}
            stale = sorted(present ^ set(corpus))
            stale.extend(path for path in corpus if path in present and
                         (HERE / path).read_bytes() != (generated / path).read_bytes())
            if stale:
                parser.exit(1, "Example sources differ:\n" + "\n".join(map(str, stale)) + "\n")
        else:
            for path in corpus:
                target = HERE / path
                target.parent.mkdir(parents=True, exist_ok=True)
                shutil.copyfile(generated / path, target)
    print(f"{len(corpus)} native example sources {'match' if args.check else 'exported'}")


if __name__ == "__main__":
    main()
