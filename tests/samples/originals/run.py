"""Run the original Oscar64 console example through BASIC 65."""
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "tests/support"))
from native_rom import machine
from native_sample import require_basic65_prg


def hello_case(compiler, xemu, rom, source, output, opt):
    prg = output.with_suffix(".prg")
    with output.with_suffix(".build.log").open("wb") as stream:
        subprocess.run([compiler, "-tm=mega65", "-tf=prg", "-n", f"-O{opt}",
                        f"-o={prg}", source], cwd=source.parent, stdout=stream,
                       stderr=subprocess.STDOUT, check=True)

    screen = output.with_suffix(".screen")
    log = output.with_suffix(".xemu.log")
    args = ("-prg", str(prg), "-prgmode", "65", "-prgexit", "-dumpscreen", str(screen))
    with machine(xemu, rom, log, args) as (_, process):
        if process.wait(timeout=20):
            raise RuntimeError("The Hello World program did not return to BASIC")
    require_basic65_prg(prg, log)

    text = screen.read_text()
    if not re.search(r"BASIC 65 V920413.*\n(?:.*\n)*?\{H\}ELLO \{W\}ORLD\n+READY\.", text):
        raise RuntimeError(f"Expected Hello World and READY. See {screen}")
    print(f"PASS samples/stdio/helloworld.c native O{opt}: Hello World and READY.")


def run(artifacts):
    artifacts.mkdir(parents=True, exist_ok=True)
    compiler = shutil.which(os.environ.get("OSCAR64", "oscar64"))
    xemu = shutil.which(os.environ.get("XEMU", "xmega65"))
    rom = Path(os.environ["MEGA65_ROM"]).resolve()
    source = Path(os.environ["OSCAR64_SOURCE"]).resolve() / "samples/stdio/helloworld.c"
    if not compiler or not xemu:
        raise RuntimeError("Set OSCAR64 and XEMU to the pinned executables")
    for opt in (0, 2):
        hello_case(compiler, xemu, rom, source, artifacts / f"helloworld-O{opt}", opt)


if __name__ == "__main__":
    try:
        if os.environ.get("ARTIFACTS"):
            run(Path(os.environ["ARTIFACTS"]).resolve() / "originals")
        else:
            with tempfile.TemporaryDirectory(prefix="m65-originals-") as directory:
                run(Path(directory))
    except (KeyError, OSError, RuntimeError, subprocess.SubprocessError) as error:
        sys.exit(f"Original console sample: {error}")
