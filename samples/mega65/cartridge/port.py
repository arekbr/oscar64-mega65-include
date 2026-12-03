"""Generate MEGA65 cartridge examples from the pinned Oscar64 sources."""
import argparse
from pathlib import Path
import re
import shutil
import subprocess
import sys

HERE = Path(__file__).resolve().parent
REPO = HERE.parents[2]
SAMPLES = ("easyflash", "easyflashcall", "easyflashlow", "easyflashreloc", "easyflashshared", "magicdesk")
MAIN_REGION = "#pragma region(main, 0x2080, 0x6000, , , {code, data, bss, heap, stack})"


def port_text(original, name):
    """Retain the sample's six bodies and select their native execution address."""
    window = 0x7000 if name == "easyflashreloc" else 0x6000
    source = re.sub(r"^#include <c64/[^>]+>\n", "", original, flags=re.M)
    source = re.sub(r"^#pragma region\( main,.*\)$", MAIN_REGION, source, flags=re.M)

    def convert_region(match):
        bank, sections = match.groups()
        end = window + (0xf00 if name == "easyflashshared" else 0x1000)
        return (f"#pragma overlay(cart{bank}, {bank})\n"
                f"#pragma region(bank{bank}, 0x{window:04x}, 0x{end:04x}, , {bank}, {{{sections}}})")

    source, regions = re.subn(
        r"^#pragma region\(bank([1-6]),[^\n{]+\{\s*([^}]+)\s*\}[^\n]*\)$",
        convert_region, source, flags=re.M,
    )
    if regions != 6:
        raise ValueError(f"{name}: expected six upstream banks, got {regions}")
    source = re.sub(r"^CharWin\s+cw;\s*$", "", source, flags=re.M)
    source = re.sub(r"^\s*(mmap_set|cia_init|vic_setmode|cwin_init)\([^\n]*\);\s*$",
                    "", source, flags=re.M)
    source = source.replace("cwin_clear(&cw);", "io_select_mega65();\n\tm65_kernal_put(147);")
    source = source.replace("cwin_put_string(&cw, ", "cartridge_text(")
    source = source.replace("cwin_cursor_newline(&cw)", "m65_kernal_put(13)")
    source = source.replace("cwin_cursor_move(&cw, ", "cartridge_cursor(")
    source = re.sub(r"^void (print[1-6]\w*)\(", r"__noinline void \1(", source, flags=re.M)
    source = re.sub(r"eflash\.bank = ([^;]+);", r"cartridge_bank(\1);", source)
    if name == "easyflashreloc":
        source = re.sub(r"\s*memcpy\(\(char \*\)0x7000,.*?;", "", source)
    if name == "easyflashshared":
        source = source.replace("0xbf00, 0xc000", "0x6f00, 0x7000")
    source = source.replace("while (true)", "*(volatile byte *)0x1600 = 0x5a;\n\twhile (true)")
    prefix = f'#define CART_WINDOW 0x{window:04x}\n#include "console.h"\n'
    return prefix + source


def magicdesk_source(original):
    """The original copies a routine from its ROM bank and calls it in RAM."""
    match = re.search(r"void print1\(void\)\s*\{[^}]+\}", original)
    if not match:
        raise ValueError("Missing second-bank routine in the Magic Desk sample")
    routine = match[0].replace("cwin_put_string(&cw, ", "cartridge_text(")
    routine = routine.replace("cwin_cursor_newline(&cw)", "m65_kernal_put(13)")
    return f'''#define CART_WINDOW 0x7000
#define CART_BANKS 1
#include "console.h"

{MAIN_REGION}
#pragma overlay(cart1, 1)
#pragma section(copied, 0)
#pragma region(copiedram, 0x7000, 0x8000, , 1, {{copied}})
#pragma code(copied)
__noinline {routine}
#pragma code(code)

int main(void)
{{
    io_select_mega65();
    m65_kernal_put(147);
    cartridge_text("HELLO WORLD", 7);
    m65_kernal_put(13);
    cartridge_bank(1);
    print1();
    cartridge_text("FINAL WORDS", 14);
    m65_kernal_put(13);
    *(volatile byte *)0x1600 = 0x5a;
    for (;;) {{}}
    return 0;
}}
'''


def build(compiler, upstream, name, directory, opt):
    directory.mkdir(parents=True, exist_ok=True)
    suffix = "cpp" if name.endswith("call") else "c"
    source = directory / f"{name}.{suffix}"
    original = (upstream / "samples/memmap" / source.name).read_text()
    if name == "easyflashlow":
        shutil.copyfile(HERE / "low.c", source)
    else:
        source.write_text(magicdesk_source(original) if name == "magicdesk" else port_text(original, name))
    prg = directory / f"{name}.prg"
    args = [compiler, "-tm=mega65", "-tf=prg", "-n", f"-O{opt}",
            f"-i={REPO / 'include'}", f"-i={HERE}", f"-o={prg}", f"-d81={directory / 'overlays.d81'}", source]
    with (directory / "build.log").open("w") as log:
        subprocess.run(args, cwd=directory, stdout=log, stderr=subprocess.STDOUT, check=True)
    count = 1 if name in {"magicdesk", "easyflashlow"} else 6
    overlays = [directory / f"cart{bank}.prg" for bank in range(1, count + 1)]
    cart = directory / f"{name}.crt"
    subprocess.run([sys.executable, HERE / "pack.py", prg, cart, *overlays], check=True)
    return cart


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("upstream", type=Path)
    parser.add_argument("name", choices=SAMPLES)
    parser.add_argument("output", type=Path)
    parser.add_argument("--compiler", default="oscar64")
    parser.add_argument("--opt", choices=(0, 2), type=int, default=2)
    args = parser.parse_args()
    print(build(args.compiler, args.upstream.resolve(), args.name, args.output.resolve(), args.opt))


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, subprocess.SubprocessError) as error:
        sys.exit(f"Cartridge build: {error}")
