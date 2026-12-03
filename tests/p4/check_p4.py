#!/usr/bin/env python3
"""Build standalone native probes and check raster/CIA readbacks in Xemu."""
from itertools import product
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent
REPO = HERE.parents[1]
sys.path.insert(0, str(HERE.parent / "p1"))
from xemu_smoke import check


# (define, top IRQs, bottom IRQs, sampled colors, pending ACK flag)
CASES = (
    ("", 8, 8, 0x52, 0),
    ("P4_NO_RASTER", 0, 0, 0x00, 0),
    ("P4_BAD_COMPARE", 0, 0, 0x00, 0),
    ("P4_NO_ACK", 1, 0, 0x22, 0x08),
)


def probe(oscar64, xemu, output, standard, opt, case):
    define, want_top, want_bottom, want_colors, ack_flag = case
    suffix = "ok" if not define else define[3:].lower()
    tag = f"p4-{standard.lower()}-{opt}-{suffix}"
    flags = [f"-{opt}", "-tm=mega65", "-tf=prg",
             f"-i={REPO / 'include'}", f"-o={output / tag}.prg"]
    if standard == "NTSC":
        flags.append("-dP4_NTSC")
    if define:
        flags.append(f"-d{define}")
    with (output / f"{tag}.build.log").open("wb") as build_log:
        subprocess.run([oscar64, *flags, REPO / "samples/mega65/p4_raster_cia.c"],
                       cwd=REPO, stdout=build_log, stderr=subprocess.STDOUT, check=True)

    result = check(xemu, output / f"{tag}.prg", output / f"{tag}.xemu.log")
    _, state, top, bottom, cia, colors, low, high = result
    last_physical = low | (high << 8)
    want_last = 525 if standard == "NTSC" else 623
    want_state = 0x67 | ack_flag | (0x10 if standard == "NTSC" else 0)
    # Pinned Xemu checks 32 CIA ticks per physical scanline. Allow two
    # timer intervals of slack around the eight complete video frames.
    expected_cia = 8 * (want_last + 1) * 32 // 1200

    print(f"{tag}: {result.hex(' ')} (CIA {cia}, physical line {last_physical})",
          flush=True)
    (output / f"{tag}.result").write_text(result.hex(" ") + "\n")
    if (state, top, bottom, colors) != (want_state, want_top, want_bottom, want_colors):
        raise RuntimeError(f"{tag}: expected state={want_state:#04x}, raster "
                           f"counts={want_top}/{want_bottom}, colors={want_colors:#04x}.")
    if abs(cia - expected_cia) > 2:
        raise RuntimeError(f"{tag}: expected approximately {expected_cia} CIA IRQs.")
    if last_physical != want_last:
        raise RuntimeError(f"{tag}: expected physical line {want_last}.")


def executable(env, default):
    name = os.environ.get(env) or default
    path = shutil.which(name)
    if path is None:
        raise RuntimeError(f"Set {env} to the path of {default}.")
    return Path(path).resolve()


def run(output):
    oscar64 = executable("OSCAR64", "oscar64")
    xemu = executable("XEMU", "xmega65")
    output.mkdir(parents=True, exist_ok=True)
    for standard, opt in product(("PAL", "NTSC"), ("O0", "O2")):
        for case in CASES if opt == "O2" else CASES[:1]:
            probe(oscar64, xemu, output, standard, opt, case)
    print("P4 PASS (4 positive and 6 negative probes)")


if __name__ == "__main__":
    try:
        if os.environ.get("ARTIFACTS"):
            run(Path(os.environ["ARTIFACTS"]).resolve())
        else:
            with tempfile.TemporaryDirectory(prefix="m65-p4-") as temp:
                run(Path(temp))
    except (OSError, RuntimeError, ValueError, subprocess.CalledProcessError) as error:
        print(error, file=sys.stderr)
        raise SystemExit(1) from error
