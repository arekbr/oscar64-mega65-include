"""Compile and verify the PAL and NTSC VIC-IV probes."""
from concurrent.futures import ThreadPoolExecutor, as_completed
import hashlib
from pathlib import Path
import re
import subprocess
import sys

from capture import capture
from check import verify


CASES = {
    "text40": "DEMO_TEXT40",
    "text80": "DEMO_TEXT80",
    "extended": "DEMO_EXTENDED",
    "shift": "DEMO_SHIFT",
    "wrong_pitch": "PROBE_WRONG_PITCH",
    "wrong_palette": "PROBE_WRONG_PALETTE",
    "wrong_sprite_table": "PROBE_WRONG_SPRITE_TABLE",
    "no_gotox": "PROBE_NO_GOTOX",
    "no_fcm": "PROBE_NO_FCM",
    "no_ncm": "PROBE_NO_NCM",
    "wrong_colptr": "PROBE_WRONG_COLPTR",
}


def build(compiler, opt, source, output, define=None):
    repo = Path(__file__).resolve().parents[2]
    prg = output.with_suffix(".prg")
    args = [compiler, "-tm=mega65", "-tf=prg", "-n", f"-O{opt}",
            f"-i={repo / 'include'}", f"-o={prg}", source]
    if define:
        args.append(f"-dP2_PROBE_MODE={define}")
    result = subprocess.run(args, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    log = output.with_suffix(".build")
    log.write_text(result.stdout)
    if result.returncode or re.search(r"\bwarning\b", result.stdout, re.IGNORECASE):
        raise RuntimeError(f"Compilation failed. See {log}")
    return prg


def trial(xemu, prg, output, mode, ntsc):
    capture(xemu, prg, output, ntsc)
    verify(output, mode, ntsc)


def main(compiler, xemu, output):
    here = Path(__file__).resolve().parent
    demo = here.parents[1] / "samples/mega65/p2_graphics.c"
    output.mkdir(parents=True, exist_ok=True)
    for binary in (compiler, xemu):
        print(f"{binary} SHA-256 {hashlib.sha256(binary.read_bytes()).hexdigest()}", flush=True)

    failed = False
    with ThreadPoolExecutor(max_workers=4) as executor:
        pending = {}
        for opt in (0, 2):
            build(compiler, opt, demo, output / f"demo-O{opt}")
            for mode in (*CASES, "bounds", "static_layout"):
                source = demo if mode in CASES else here / f"{mode}.c"
                prg = build(compiler, opt, source, output / f"{mode}-O{opt}", CASES.get(mode))
                standards = ("PAL", "NTSC") if mode in {"text40", "text80", "extended", "shift"} else ("PAL",)
                for standard in standards:
                    prefix = output / f"{mode}-O{opt}-{standard}"
                    pending[executor.submit(trial, xemu, prg, prefix, mode, standard == "NTSC")] = prefix
        for job in as_completed(pending):
            prefix = pending[job]
            try:
                job.result()
            except Exception as error:
                failed = True
                print(f"{prefix.name} FAIL {error}. Evidence at {prefix}", file=sys.stderr, flush=True)
            else:
                print(f"{prefix.name} PASS", flush=True)
    if failed:
        raise SystemExit(1)
    print(f"P2 PASS: {len(pending)} Xemu trials")


if __name__ == "__main__":
    main(*(Path(value).resolve() for value in sys.argv[1:]))
