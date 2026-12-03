"""Reconcile native MEGA65 emulator tests with the pinned Oscar64 corpus."""
import argparse
import csv
import os
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
UPSTREAM_COMMIT = "156307c3e6433839858feae59dea9dac400720bf"
RECORD_FIELDS = ("source", "profile", "oracle", "runner")


def read_table(path, fields):
    with path.open(newline="") as stream:
        table = csv.DictReader(stream, delimiter="\t")
        if tuple(table.fieldnames or ()) != fields:
            raise ValueError(f"{path.relative_to(ROOT)} has unexpected columns")
        return list(table)


def current_corpus():
    fields = ("source", "format", "stock", "with_include", "binary", "direct_platform_headers")
    expected = [record["source"] for record in read_table(ROOT / "docs/samples-build.tsv", fields)]
    if len(expected) != len(set(expected)):
        raise ValueError("A source appears twice in docs/samples-build.tsv")
    if os.environ.get("OSCAR64_SOURCE"):
        upstream = Path(os.environ["OSCAR64_SOURCE"]).resolve()
        head = subprocess.check_output(["git", "-C", upstream, "rev-parse", "HEAD"], text=True).strip()
        if head != UPSTREAM_COMMIT:
            raise ValueError(f"Expected Oscar64 source {UPSTREAM_COMMIT}, found {head}")
        files = subprocess.check_output(
            ["git", "-C", upstream, "ls-tree", "-r", "--name-only", "HEAD", "samples"],
            text=True,
        ).splitlines()
        if set(expected) != {source for source in files if source.endswith((".c", ".cpp"))}:
            raise ValueError("docs/samples-build.tsv differs from the pinned upstream tree")
    return set(expected)


def coverage(corpus):
    verified = {}
    runners = {}
    for path in sorted((ROOT / "tests/samples").glob("*/coverage.tsv")):
        for record in read_table(path, RECORD_FIELDS):
            source, profile, oracle, runner = (record[key] for key in RECORD_FIELDS)
            if source not in corpus or source in verified:
                raise ValueError(f"Unknown or duplicate example {source!r}")
            if profile != "native":
                raise ValueError(f"Native MEGA65 is required for {source}: {profile!r}")
            if not oracle or not runner:
                raise ValueError(f"Missing test runner or observable result for {source}")
            executable = ROOT / runner
            if (not runner.startswith("tests/samples/") or not executable.resolve().is_relative_to(ROOT)
                    or not executable.is_file() or not os.access(executable, os.X_OK)):
                raise ValueError(f"Invalid test runner for {source}: {runner!r}")
            runners.setdefault(executable, set()).add(source)
            verified[source] = record
    return verified, runners


def run_group(runner, expected):
    results = set()
    with subprocess.Popen([runner], cwd=ROOT, stdout=subprocess.PIPE, text=True) as process:
        for line in process.stdout:
            print(line, end="", flush=True)
            fields = line.split()
            if len(fields) >= 2 and fields[0] == "PASS" and fields[1].startswith("samples/"):
                results.add(fields[1].removesuffix(":"))
        if status := process.wait():
            raise subprocess.CalledProcessError(status, [runner])
    if results != expected:
        raise ValueError(f"{runner.relative_to(ROOT)} reported "
                         f"missing {sorted(expected - results)}, unexpected {sorted(results - expected)}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    output = parser.add_mutually_exclusive_group()
    output.add_argument("--run", action="store_true", help="execute the verified sample groups")
    output.add_argument("--missing", action="store_true", help="list sources still awaiting evidence")
    output.add_argument("--matrix", action="store_true", help="export the merged TSV matrix")
    parser.add_argument("--require-all", action="store_true", help="fail if any source lacks evidence")
    args = parser.parse_args()
    corpus = current_corpus()
    verified, runners = coverage(corpus)
    missing = corpus - verified.keys()
    print(f"{len(verified)}/{len(corpus)} examples with native MEGA65 tests, {len(missing)} pending",
          file=sys.stderr if args.matrix else sys.stdout, flush=True)
    if args.missing:
        print("\n".join(sorted(missing)))
    if args.require_all and missing:
        return 1
    if args.matrix:
        writer = csv.DictWriter(sys.stdout, fieldnames=RECORD_FIELDS, delimiter="\t", lineterminator="\n")
        writer.writeheader()
        writer.writerows(verified[source] for source in sorted(verified))
    if args.run:
        total = 0
        for runner in sorted(runners):
            run_group(runner, runners[runner])
            total += len(runners[runner])
        print(f"PASS {total}/{len(corpus)} native MEGA65 examples")
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (OSError, ValueError, subprocess.SubprocessError) as error:
        sys.exit(f"Sample coverage: {error}")
