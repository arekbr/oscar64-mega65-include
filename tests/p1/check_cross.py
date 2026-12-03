#!/usr/bin/env python3
"""Compare the iomap-derived addresses against cc65 and LLVM-MOS."""
import argparse
from collections import Counter
import csv
from pathlib import Path
import re
import subprocess
import sys
import tempfile

from check_p1 import CheckError, HERE, RECORD, REFS, Sources, addresses, rows, verify_refs


def llvm_values(refs, cc, directory):
    layouts = {
        "VICIV": "__vic4",
        "DMA": "DMAgicController",
        "F018B": "DMAList_F018B",
        "PALETTE": "__color_palette",
    }
    source = directory / "llvm-offsets.c"
    binary = directory / "llvm-offsets"
    lines = ["#include <mega65.h>", "#include <stddef.h>", "#include <stdio.h>",
             "int main(void) {"]
    for ref in refs:
        macro, _, field = ref.partition(".")
        if macro in layouts:
            base = f"(uintptr_t)&{macro}" if macro != "F018B" else f"0x{RECORD:04x}"
            offset = f"offsetof(struct {layouts[macro]}, {field})"
            width = f"sizeof(((struct {layouts[macro]} *)0)->{field})"
        elif not field:
            base, offset, width = f"(uintptr_t)&{macro}", "0", f"sizeof({macro})"
        elif macro.startswith("SID") and field == "v1.freq":
            # 65xx unsigned is 16 bits. Here we compare the first voice's base
            # address only, and check its byte offsets against cc65's asm map.
            base, offset, width = f"(uintptr_t)&{macro}.v1.freq", "0", "1"
        else:
            raise CheckError(f"unrecognised LLVM-MOS reference {ref!r}")
        lines.append(f'    printf("%u %u\\n", (unsigned)({base} + {offset}), (unsigned)({width}));')
    lines.extend(["    return 0;", "}"])
    source.write_text("\n".join(lines))
    cmd = [cc, "-std=gnu11", "-Wall", "-Wextra", "-Werror", "-fpack-struct=1",
           f"-I{REFS / 'llvm-mos'}", f"-I{REFS / 'cc65'}", str(source), "-o", str(binary)]
    subprocess.run(cmd, check=True)
    data = subprocess.check_output([binary], text=True)
    return dict(zip(refs, (tuple(map(int, line.split())) for line in data.splitlines()), strict=True))


def check(cc, directory):
    verify_refs()
    sources = Sources()
    expected = {row.expr: row for row in rows(HERE / "expected.tsv")}
    cc65 = {name: int(value, 16) for name, value in
            re.findall(r"^([A-Za-z0-9_]+)\s*:=\s*\$([0-9a-fA-F]+)\b",
                       (REFS / "cc65/mega65.inc").read_text(), re.M)}
    with (HERE / "cross.tsv").open() as stream:
        cross = list(csv.DictReader(stream, delimiter="\t"))
    refs = list(dict.fromkeys(row["reference"] for row in cross if row["source"] == "llvm-mos"))
    llvm = llvm_values(refs, cc, directory)
    checked = Counter()
    seen = set()
    for entry in cross:
        expr, source, ref = (entry[key] for key in ("expr", "source", "reference"))
        key = expr, source
        if key in seen:
            raise CheckError(f"cross-check: duplicate {key}")
        seen.add(key)
        wanted = addresses(sources, expected[expr])
        if source == "cc65":
            got = tuple(cc65[symbol] for symbol in ref.split("|"))
            if len(got) == 1 and len(wanted) == 2 and ref.startswith("CIA"):
                # The assembler include documents CIA timers as words.
                got += (got[0] + 1,)
        elif source == "llvm-mos":
            address, width = llvm[ref]
            got = tuple(range(address, address + width))
            if ref.startswith("SID") and ref.endswith(".v1.freq"):
                wanted = wanted[:1]
        else:
            raise CheckError(f"unknown source {source}")
        if got != wanted:
            raise CheckError(f"cross-check {expr} against {source}:{ref}: "
                             f"expected {[hex(a) for a in wanted]}, got {[hex(a) for a in got]}")
        checked[source] += len(got)
    print(f"WYNIK: cross-check {len(cross)} fields ({', '.join(f'{name} {count} bytes' for name, count in sorted(checked.items()))})")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cc", default="gcc")
    args = parser.parse_args()
    try:
        with tempfile.TemporaryDirectory(prefix="mega65-cross-") as work:
            check(args.cc, Path(work))
    except (CheckError, KeyError, ValueError, OSError, subprocess.SubprocessError) as error:
        print(f"!! {error}", file=sys.stderr)
        sys.exit(1)
