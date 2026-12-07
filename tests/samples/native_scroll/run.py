"""Verify the seven VIC-IV text scrolling ports started by native BASIC 65."""
from contextlib import contextmanager
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import time

from PIL import ImageChops

ROOT = Path(__file__).resolve().parents[3]
sys.path[:0] = [str(ROOT / "tests/support"), str(ROOT / "tests/samples/raster")]
from live import capture, machine_live, wait
from native_rom import command, exit_xemu, read_bytes
from native_sample import CPU_IO, require_basic65_prg, require_vic4

SCREEN = 0x5000
COLORS = 0xff80000
CHAR_ROM = 0x2d000
YELLOW = (240, 240, 0)
BLACK = (0, 0, 0)


def expect(condition, error):
    if not condition:
        raise RuntimeError(error)


def memory(conn, address, length):
    data = bytearray()
    for delta in range(0, length, 256):
        reply = command(conn, f"M {address + delta:x}")
        rows = re.findall(rb":[0-9A-F]{8}:([0-9A-F]{32})", reply)
        expect(len(rows) == 16, f"Incomplete read at {address + delta:#x}.")
        data.extend(bytes.fromhex(b"".join(rows).decode("ascii")))
    return bytes(data[:length])


def origins(conn):
    value = read_bytes(conn, CPU_IO + 0xd04c)
    return value[0] | ((value[1] & 15) << 8), value[2] | ((value[3] & 15) << 8)


def layout_ready(conn):
    return read_bytes(conn, CPU_IO + 0xd060)[:6] == bytes((0, 0x50, 0, 0, 0, 0))


def layout(conn):
    require_vic4(conn)
    pitch = read_bytes(conn, CPU_IO + 0xd058)
    charset = read_bytes(conn, CPU_IO + 0xd068)
    controls = read_bytes(conn, CPU_IO + 0xd054)
    expect(layout_ready(conn) and pitch[:2] == b"\x28\x00" and pitch[6] == 40
           and not (pitch[5] & 0x80) and not (controls[0] & 1)
           and charset[:3] == b"\x00\xd0\x02",
           "Expected an 8-bit 40-column VIC-IV layout with independent native geometry.")


def pc(conn):
    response = command(conn, "r")
    return int(re.search(rb"\r\n([0-9A-F]{4}) ", response)[1], 16)


def visuals(window, output):
    initial = capture(window, output.with_suffix(".before.png"))
    time.sleep(.28)
    final = capture(window, output.with_suffix(".after.png"))
    expect(ImageChops.difference(initial, final).getbbox(), "Rendered animation is static.")
    return initial, final


def bigfont(conn, window, output, labels):
    time.sleep(.68)
    font = memory(conn, labels["font"], 2048)
    expect(any(font) and font == memory(conn, CHAR_ROM, len(font)),
           "The 2 KiB DMA copy of the native ROM font differs from the ROM.")
    glyphs = SCREEN + 5 * 40
    before = memory(conn, glyphs, 16 * 40)
    first, second = visuals(window, output)
    after = memory(conn, glyphs, len(before))
    colors = len(set(second.getdata()))
    expect(before != after and set(after) == {0x20, 0xa0} and colors >= 12,
           "The expanded colored characters did not move in the viewport.")
    return f"DMA font 2048 B, moving 16-row glyphs, {colors} visible colors"


def colorram(conn, window, output, labels):
    time.sleep(.68)
    before = memory(conn, COLORS, 1000)
    first, second = visuals(window, output)
    after = memory(conn, COLORS, 1000)
    colors = len({value & 15 for value in after})
    expect(before != after and colors >= 12 and len(set(second.getdata())) >= 10,
           "The native Color RAM viewport did not animate.")
    return f"{colors} colors moving in physical Color RAM and rendered characters"


def tunnel(conn, window, output, labels):
    before = memory(conn, SCREEN, 1000)
    initial = capture(window, output.with_suffix(".before.png"))

    def scrolled():
        # The tunnel reverses direction, so a later frame can repeat the first one.
        if memory(conn, SCREEN, 1000) == before:
            return None
        final = capture(window, output.with_suffix(".after.png"))
        return final if ImageChops.difference(initial, final).getbbox() else None

    final = wait(scrolled, "the tunnel wall mask and the rendered frame to change")
    expect(set(final.getdata()) == {YELLOW, BLACK},
           "The scrolled tunnel frame must contain only black and yellow.")
    return "changing tunnel wall mask and matching black/yellow frames"


def grid2d(conn, window, output, labels):
    before = memory(conn, SCREEN + 200, 800)
    initial = capture(window, output.with_suffix(".before.png"))
    x0, y0 = origins(conn)
    seen_x, seen_y = {x0}, {y0}

    def moved():
        x, y = origins(conn)
        seen_x.add(x)
        seen_y.add(y)
        return len(seen_x) > 1 and len(seen_y) > 1 and memory(conn, SCREEN + 200, 800) != before

    wait(moved, "tile movement and two independent VIC-IV fine offsets")
    final = capture(window, output.with_suffix(".after.png"))
    changed = ImageChops.difference(initial, final).getbbox()
    expect(changed and changed[1] >= 178 and changed[3] <= 498
           and memory(conn, SCREEN, 200) == b"\x20" * 200,
           "The tile motion must stay below the fixed five-row upper band.")
    return f"two-axis fine offsets and moving tiles clipped to image rows {changed[1]}–{changed[3] - 1}"


@contextmanager
def joystick(conn, scan):
    command(conn, f"s ffd3615 {scan:02x}")
    try:
        yield
    finally:
        command(conn, "s ffd3615 7f")


def tile_overlap(before, after, dx, dy):
    matches = total = 0
    for y in range(25 - dy):
        for x in range(40 - dx):
            matches += before[x + dx + 40 * (y + dy)] == after[x + 40 * y]
            total += 1
    return matches / total


def cgrid8way(conn, window, output, labels):
    time.sleep(.25)
    fetch = lambda: memory(conn, SCREEN, 1000)
    before = fetch()
    initial = capture(window, output.with_suffix(".before.png"))
    matches = []
    for scan, port_mask, horizontal in ((0x02, 8, True), (0x07, 2, False)):
        with joystick(conn, scan):
            wait(lambda: not (read_bytes(conn, CPU_IO + 0xdc00)[0] & port_mask),
                 "pressed direction on native CIA1 joystick port")
            wait(lambda: fetch() != before, "joystick moving the visible tile grid")
        time.sleep(.26)
        after = fetch()
        offsets = [(n, 0) if horizontal else (0, n) for n in range(1, 7)]
        overlap = max(tile_overlap(before, after, dx, dy) for dx, dy in offsets)
        expect(overlap > .85, "Wrong axis or merged tiles after joystick movement.")
        matches.append(overlap)
        before = after
    final = capture(window, output.with_suffix(".after.png"))
    expect(ImageChops.difference(initial, final).getbbox(), "Joystick left the image unchanged.")
    return f"native CIA1 joystick, horizontal/vertical coarse overlap {matches[0]:.0%}/{matches[1]:.0%}"


def crawler(conn, window, output, labels, automatic):
    address = labels["crawler_frames"]
    frame = read_bytes(conn, address)[0]
    wait(lambda: read_bytes(conn, address)[0] != frame, "repeated lower-row raster IRQ")
    row = lambda: memory(conn, SCREEN + 40 * 24, 40)
    before = row()
    initial = capture(window, output.with_suffix(".before.png"))
    idle = pc(conn)
    after = wait(lambda: (value if (value := row()) != before else None), "next crawl character")
    # Give VIC-IV a full frame to display the new contents.
    time.sleep(.05)
    final = capture(window, output.with_suffix(".after.png"))
    changed = ImageChops.difference(initial, final).getbbox()
    expect(any(before[i:] == after[:40 - i] for i in range(1, 4))
           and changed and changed[1] >= 482 and changed[3] <= 498,
           "The same text must move within only the last visible row.")
    if automatic:
        expect(pc(conn) == idle, "The autonomous crawl did not leave the mainline idle.")
    return f"native lower-row raster and same-message movement ({'IRQ' if automatic else 'mainline'} copy)"


CHECKS = {fn.__name__: fn for fn in (bigfont, cgrid8way, colorram, grid2d, tunnel)}
SOURCES = {**dict.fromkeys(("autocrawler", "textcrawler"), "rasterirq"),
           **dict.fromkeys(CHECKS, "scrolling")}


def compile_sample(compiler, upstream, output, name):
    category = SOURCES[name]
    source = upstream / "samples" / category / f"{name}.c"
    port = ROOT / "samples/mega65" / category
    extension = ".native.patch" if category == "rasterirq" else ".patch"
    adapted = output.with_suffix(".c")
    adapted.unlink(missing_ok=True)
    subprocess.run(["patch", "--batch", "--ignore-whitespace", "-o", adapted, source, port / (name + extension)],
                   check=True, stdout=subprocess.DEVNULL)
    args = [compiler, "-tm=mega65", "-tf=prg", "-n", "-O2",
            f"-i={ROOT / 'include'}", f"-i={port}", f"-o={output}", adapted]
    log = output.with_suffix(".build.log")
    with log.open("wb") as stream:
        subprocess.run(args, cwd=output.parent, stdout=stream, stderr=subprocess.STDOUT, check=True)
    expect("warning" not in log.read_text().lower(), f"Compilation warning. See {log}.")
    labels = {symbol: int(address, 16) for address, symbol in re.findall(
        r"^al ([a-fA-F0-9]+) \.(\S+)$", output.with_suffix(".lbl").read_text(), re.MULTILINE)}
    expect(labels["BSSEnd"] <= SCREEN, "Program static allocations overlap the native screen.")
    return labels


def run(destination, names):
    compiler = shutil.which(os.environ.get("OSCAR64", "oscar64"))
    xemu = shutil.which(os.environ.get("XEMU", "xmega65"))
    rom = Path(os.environ["MEGA65_ROM"]).resolve()
    upstream = Path(os.environ["OSCAR64_SOURCE"]).resolve()
    expect(compiler and xemu, "Set OSCAR64 and XEMU to the pinned executables.")
    destination.mkdir(parents=True, exist_ok=True)
    for name in names:
        prg = destination / (name + ".prg")
        labels = compile_sample(compiler, upstream, prg, name)
        log = prg.with_suffix(".xemu.log")
        with machine_live(xemu, rom, prg, "65", log, layout_ready) as (conn, process, window):
            layout(conn)
            if name in CHECKS:
                observation = CHECKS[name](conn, window, prg, labels)
            else:
                observation = crawler(conn, window, prg, labels, name == "autocrawler")
            exit_xemu(conn, process)
        require_basic65_prg(prg, log)
        print(f"PASS samples/{SOURCES[name]}/{name}.c (native): {observation}", flush=True)


if __name__ == "__main__":
    try:
        names = sys.argv[1:] or SOURCES
        directory = os.environ.get("ARTIFACTS")
        if directory:
            run(Path(directory).resolve() / "native_scroll", names)
        else:
            with tempfile.TemporaryDirectory(prefix="m65-native-scroll-") as directory:
                run(Path(directory), names)
    except (OSError, KeyError, RuntimeError, subprocess.SubprocessError) as error:
        sys.exit(f"Native scrolling samples: {error}")
