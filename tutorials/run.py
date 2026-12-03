#!/usr/bin/env python3
"""Check visible OscarTutorials behavior in native Xemu/BASIC 65."""

import argparse
from array import array
from concurrent.futures import ThreadPoolExecutor
import csv
import os
from pathlib import Path
from threading import Lock
import re
import shutil
import sys
import time

from PIL import Image, ImageChops

sys.dont_write_bytecode = True
from build import check_prg, lessons

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tests/support"))
from native_rom import command, exit_xemu, machine, press, read_bytes
from native_sample import CPU_IO, require_basic65_prg, require_vic4, vic4_pixel
sys.path.insert(0, str(ROOT / "tests/samples/raster"))
from live import capture, machine_live

SCREEN = 0xc000
SPRITES = 0xa000
POINTERS = 0xa7f0
LIVE_CHECKS = {"1420", "1530", "1700"}
LIVE_LOCK = Lock()


def need(expected, description):
    if not expected:
        raise ValueError(description)


def poll(observe, accepts, description, seconds=4):
    deadline = time.monotonic() + seconds
    while True:
        value = observe()
        if accepts(value):
            return value
        if time.monotonic() >= deadline:
            raise ValueError(f"Expected {description}, observed {repr(value)[:180]}")
        time.sleep(.025)


def io(conn, address):
    return read_bytes(conn, CPU_IO + address)


def text_screen(conn):
    return int.from_bytes(io(conn, 0xd060)[:3], "little")


def strip_xemu_case(text):
    return re.sub(r"\{([A-Z])\}", r"\1", text.upper())


def lesson_configurations():
    path = Path(__file__).with_name("checks.tsv")
    with path.open() as stream:
        table = csv.DictReader(stream, delimiter="\t")
        need(table.fieldnames == ["id", "check", "expected"], "invalid coverage table columns")
        result = {}
        for row in table:
            need(row["id"] not in result, f"duplicate runtime check for {row['id']}")
            result[row["id"]] = (row["check"], row["expected"])
        return result


def bulk(ram, offset, size):
    block = ram[offset:offset+size]
    need(len(block) == size, f"memory dump ends before ${offset+size:x}")
    return block


def screen_check(number, conn):
    require_vic4(conn)
    screen = poll(lambda: text_screen(conn), lambda x: x == SCREEN, "VIC-IV screen at $C000")
    need(io(conn, 0xd058)[:2] == b'\x28\x00', "VIC-IV row stride is not 40")
    if number == '0200':
        poll(lambda: read_bytes(conn, screen)[0], lambda x: x == 160, "cursor at column zero")
        press(conn, 0x02)
        poll(lambda: read_bytes(conn, screen)[:2], lambda x: x == b'\x20\xa0', "cursor moved right")
    elif number == '0300':
        poll(lambda: read_bytes(conn, screen), lambda x: x == bytes([160])*16, "outer maze wall")
        before = read_bytes(conn, screen+492)
        press(conn, 0x01)
        poll(lambda: read_bytes(conn, screen+492), lambda x: x != before, "new maze after RETURN")
    return screen


def verify_screen(number, ram, picture, screen):
    cells = bulk(ram, screen, 1000)
    colors = bulk(ram, 0x1f800, 1000)
    if number == '0100':
        need(cells[:256] == bytes(range(256)), "the VIC-IV screen lacks the 256-character table")
    elif number == '0110':
        need(cells == bytes([160])*1000, "the color bars lack solid cells")
        expected = bytes(2*x//5 for x in range(40)) * 25
        need(bytes(v & 15 for v in colors) == expected, "wrong color indices in native Color RAM")
    elif number == '0200':
        need(cells[:2] == b'\x20\xa0', "cursor result differs in RAM")
    elif number == '0300':
        need(set(cells) == {32, 160} and cells.count(32) > 250, "maze result is incomplete")
        need(cells[:40] == cells[-40:] == bytes([160])*40, "maze edge is broken")
    elif number == '1110':
        need(set(cells) == {0, 1}, "the random display is missing one of its two glyphs")
        need(any(bulk(ram, 0xc800, 16)), "custom glyphs were not installed")
    elif number == '1120':
        need(cells == bytes(i & 255 for i in range(1000)), "charset table was not displayed")
        need(any(bulk(ram, 0xc800, 1024)), "ROM font was not copied")
    elif number in ('1130','1140'):
        need(cells == bytes(i & 63 for i in range(1000)), "embedded font was not displayed")
        need(len(set(bulk(ram, 0xc800, 512))) > 10, "embedded font is missing")
    elif number == '1150':
        need(set(cells) == {0, 1, 2, 3} and len(set(colors)) == 3, "missing CharPad screen or attributes")
    else:
        raise ValueError(f"No screen check for {number}")
    with Image.open(picture) as image:
        region = image.convert("RGB").crop((80, 105, 720, 485))
        need(ImageChops.difference(region, Image.new("RGB", region.size, region.getpixel((0, 0)))).getbbox(),
             "the native VIC-IV viewport is blank")


def sprite_check(number, conn):
    require_vic4(conn)
    pointers = poll(lambda: io(conn, 0xd06c)[:3], lambda value: value == b'\xf0\xa7\x80',
                    "native 16-bit sprite pointers at $A7F0")
    mask = 1 if number.startswith('16') else 3
    poll(lambda: io(conn, 0xd015)[0], lambda bits: bits & mask == mask, "active sprites")
    data = read_bytes(conn, POINTERS)
    need(SPRITES <= int.from_bytes(data[:2], 'little') * 64 < SPRITES+0x100,
         "native sprite pointer does not select the original artwork")
    need(any(read_bytes(conn, SPRITES+16)), "sprite art was not copied to Chip RAM")
    observe = lambda: io(conn, 0xd000)
    before = observe()
    if number in {'1600','1610','1620','1630','4200','4210','4220','4230','4270','4280','4290'}:
        command(conn, "s ffd3615 02")
        try:
            poll(observe, lambda result: result[0] != before[0], "sprite movement after joystick input")
        finally:
            command(conn, "s ffd3615 7f")
    elif number != '1300':
        poll(observe, lambda result: result != before, "animated sprite coordinates")
    else:
        need(before[:4] == bytes([30,60,50,80]), "unexpected static sprite coordinates")
    if number in {'1370', '1380'}:
        changing(lambda: read_bytes(conn, POINTERS)[:2], "successive frames of the original sprite art", 3)
    return f"PTR16={pointers.hex()}, positions={before[:8].hex(' ')}"


def changing(observe, description, minimum=2, seconds=4):
    seen = set()

    def collect():
        seen.add(observe())
        return seen

    poll(collect, lambda values: len(values) >= minimum, description, seconds)
    return seen


def symbols(prg):
    return {name: int(address, 16) for address, name in re.findall(
        r"^al ([a-fA-F0-9]+) \.(\S+)$", prg.with_suffix(".lbl").read_text(), re.M)}


def raster_check(number, conn, labels):
    poll(lambda: io(conn, 0xd054)[0] & 0x40, bool, "VIC-IV VFAST setup")
    require_vic4(conn)
    if number in {'0400','0410'}:
        changes = {vic4_pixel(conn, 40, row) for row in (96, 300, 410, 550)}
        need(changes == {"000000", "f0f0f0"}, f"raster black/white pixels {changes}")
    elif number == '1010':
        changes = {vic4_pixel(conn, 40, row) for row in range(120, 480, 64)}
        need(len(changes) >= 4, f"raster-derived colors {changes}")
    elif number == '1425':
        fast = labels["fast_frames"]
        slow = labels["slow_frames"]
        changes = changing(lambda: (read_bytes(conn, fast)[0], read_bytes(conn, slow)[0]),
                           "both phases of native VFAST switching", 3)
        need(len({phase[0] for phase in changes}) > 1 and len({phase[1] for phase in changes}) > 1,
             f"two clock phases did not advance: {changes}")
    elif number in {'1430','1440','1450'}:
        progress = changing(lambda: read_bytes(conn, labels["lesson_raster_frames"])[0], "native IRQ frame counter", 4)
        origin = io(conn, 0xd04c)[0]
        need(origin in range(80, 95, 2), f"invalid scroll origin {origin}")
        row = 24 if number == '1430' else 18
        art = lambda: read_bytes(conn, SCREEN + 40 * row)
        changing(art, "different character contents across frames", 2, 8)
        changes = progress
    elif number in {'1400','1410'}:
        changing(lambda: read_bytes(conn, labels["lesson_raster_frames"])[0], "native IRQ frame counter")
        changes = {vic4_pixel(conn, 40, row) for row in range(200, 476, 24)}
        if number == '1400':
            need(changes == {"0000f0", "9090f0"}, f"incorrect raster blue bands {changes}")
        else:
            need(len(changes) >= 8, f"expected a palette of raster bars, observed {changes}")
    else:
        changes = changing(lambda: io(conn, 0xd020)[0] & 15, "visible border color advances", 4)
    return f"raster effect samples {sorted(changes)}"


KEY_SCROLL = {'1160','1260','1270','1280','1800','1810','1820'}
JOY_SCROLL = {'1245','1470','1480'}
JOYSTICK_SPRITES = {'1600','1610','1620','1630','4200','4210','4220','4230','4270','4280','4290'}


def scene(conn, bitmap=False):
    screen = text_screen(conn)
    font = int.from_bytes(io(conn, 0xd068)[:3], 'little')
    target = font if bitmap else screen
    cells = tuple(read_bytes(conn, target+n) for n in (144, 328, 604, 808))
    return target, cells


def scroll_check(number, conn):
    require_vic4(conn)
    bitmap = number == '1820'
    tile = number in {'1160','1245','1270','1280','1460','1470','1480','1800','1810','1820'}
    observe = lambda: scene(conn, bitmap)
    expected_bases = {0xe000} if bitmap else {SCREEN, 0xc400, 0xc800}
    target, cells = poll(observe, lambda pair: pair[0] in expected_bases and (not tile or len(set(b''.join(pair[1]))) > 2),
                         "initialized lesson tiles or screen", 8)
    before = (target, cells)
    if number == '1160':
        press(conn, 0x12)  # D: next tile column
    elif number in KEY_SCROLL:
        press(conn, 0x02)
        press(conn, 0x07)
    elif number in JOY_SCROLL:
        command(conn, "s ffd3615 02")
    try:
        poll(observe, lambda after: after != before, "display data changed during scrolling", 6)
    finally:
        if number in JOY_SCROLL:
            command(conn, "s ffd3615 7f")
    if number not in {'1160','1200','1210','1800','1810','1820'}:
        coords = io(conn, 0xd04c)
        need(80 <= coords[0] <= 96 and 90 <= coords[2] <= 104, "VIC-IV fine origin out of range")
    return f"changing {'bitmap' if bitmap else 'screen'} data at ${target:04X}"


def bitmap_check(number, conn):
    require_vic4(conn)
    poll(lambda: bool(io(conn, 0xd011)[0] & 0x20), bool, "VIC-IV bitmap fetch")
    target, cells = poll(lambda: scene(conn, True), lambda pair: pair[0] in {0xa000, 0xe000},
                         "a native bitmap base")
    if number in {'5020','5030','1540'}:
        bases = changing(lambda: scene(conn, True)[0], "alternating bitmap buffers")
        need(bases == {0xa000, 0xe000}, f"unexpected bitmap buffers {bases}")
    elif number in {'5000','5010'}:
        observe = lambda: tuple(read_bytes(conn, target+n) for n in range(1280, 7000, 160))
        changing(observe, "vector bitmap changes between frames")
    return f"VIC-IV bitmap at ${target:04X}"


def mux_check(number, conn):
    require_vic4(conn)
    poll(lambda: io(conn, 0xd06c)[:3], lambda value: value == b'\x00\xa8\x80',
         "native 16-bit sprite pointer table at $A800")
    poll(lambda: io(conn, 0xd01a)[0] & 1, bool, "native multiplexer raster IRQ enabled")
    observe = lambda: read_bytes(conn, 0xa800)
    observed = changing(observe, "multiplexer reusing sprite channels", 6, 8)
    images = {int.from_bytes(pointers[i:i+2], 'little') * 64
              for pointers in observed for i in range(0, 16, 2)}
    used = {image for image in images if 0xa000 <= image < 0xa800}
    need(len(used) > 8, f"only {len(used)} original images observed on eight hardware slots")
    return f"{len(used)} original images observed in hardware PTR16 slots"


def verify_bitmap(number, ram, picture, upstream):
    if number == '1520':
        asset = (upstream / 'Resources/blumba.mcimg').read_bytes()
        need(bulk(ram, 0xe000, 8000) == asset[:8000], "original bitmap bytes differ")
        need(bulk(ram, SCREEN, 1000) == asset[8000:9000], "original cell colors differ")
    elif number == '1500':
        ink = sum(x.bit_count() for x in bulk(ram, 0xe000, 8000))
        need(100 < ink < 12000, f"expected plotted curves, found {ink} set pixels")
    with Image.open(picture) as image:
        region = image.convert("RGB").crop((100, 120, 700, 470))
        need(len(region.getcolors(256) or ()) >= 2, "VIC-IV bitmap is visually blank")


INTERACTIVE = {'0050', '0070', '3000', '3010', '3020', '3030', '3040', '3050'}

KEYS = {'A': 0x0a, 'N': 0x27, 'M': 0x24, 'O': 0x26, 'V': 0x1f, 'E': 0x0e,
        'R': 0x11, 'T': 0x16, 'H': 0x1d, 'I': 0x21, 'L': 0x2a, 'K': 0x25,
        'Y': 0x19, '1': 0x38, ' ': 0x3c, '\n': 0x01}


def console_action(number, conn):
    sequences = {'0050': 'A\n', '0070': '1\nN\n',
                 '3000': 'TAKE KEY\n', '3010': 'MOVE NORTH\n', '3020': 'LOOK\n',
                 '3030': 'LOOK\n', '3040': 'LOOK\n', '3050': 'LOOK\n'}
    time.sleep(.6)
    for key in sequences.get(number, ''):
        press(conn, KEYS[key])


def check_live(number, xemu, rom, prg, log, directory):
    with machine_live(xemu, rom, prg, "65", log) as (conn, process, window):
        frame_counter = symbols(prg)["lesson_raster_frames"]
        changing(lambda: read_bytes(conn, frame_counter)[0], "native raster frame count")
        pictures = []
        for frame in range(5):
            pictures.append(capture(window, directory / f"{number}-frame-{frame}.png"))
            time.sleep(.10)
        if number == '1530':
            top = pictures[0].crop((100, 120, 700, 460))
            need(len(top.getcolors(256) or ()) >= 4, "split bitmap region lacks original image colors")
            rows = [image.crop((110, 482, 680, 500)) for image in pictures]
            need(len({row.tobytes() for row in rows}) > 2, "split text row is static or blank")
            need(any(len(row.getcolors(256) or ()) >= 2 for row in rows), "split text glyphs are absent")
            detail = "live multicolor bitmap and independently moving text row"
        elif number == '1420':
            row_sets = [{y for y in range(150, 500) if picture.getpixel((4, y)) == (0, 0, 240)}
                        for picture in pictures]
            need(all(20 < len(rows) < 330 for rows in row_sets), "moving blue raster band absent")
            need(len({min(rows) for rows in row_sets}) > 1, "raster band did not move")
            detail = "moving blue and light-blue bands seen in separate live frames"
        else:
            purple = (240, 0, 240)
            rows_by_band = []
            for band in range(4):
                top = 104 + 100 * band
                count = max(sum(pixel == purple for pixel in image.crop((75, top, 720, top+84)).getdata())
                            for image in pictures)
                rows_by_band.append(count)
            need(min(rows_by_band) >= 70, f"one band lacks sprite pixels: {rows_by_band}")
            detail = f"four live bands of sprite pixels using eight hardware slots: {rows_by_band}"
        require_vic4(conn)
        exit_xemu(conn, process)
    return detail


def run_case(xemu, rom, upstream, directory, prg, check, expected):
    number = prg.stem
    log = directory / f"{number}.xemu.log"
    screen = directory / f"{number}.screen"
    picture = directory / f"{number}.png"
    dump = directory / f"{number}.ram"
    check_prg(prg)
    if number in LIVE_CHECKS:
        with LIVE_LOCK:
            return check_live(number, xemu, rom, prg, log, directory)
    audio = directory / f"{number}.pcm" if check == 'sid' else None
    args = ("-prg", str(prg), "-prgmode", "65", "-joyport", "2",
            "-videostd", "0", "-lockvideostd", "-screenshot", str(picture),
            "-dumpmem", str(dump), "-dumpscreen", str(screen))
    if number in JOYSTICK_SPRITES | JOY_SCROLL:
        args += ('-curskeyjoy',)
    if check == 'returns' and number != '1100':
        args += ('-prgexit',)
    detail = ''
    with machine(xemu, rom, log, args, audio=audio) as (conn, process):
        if check != 'returns' or number in INTERACTIVE or number == '1100':
            header = prg.read_bytes()[2:18]
            poll(lambda: read_bytes(conn, 0x2001), lambda data: data == header,
                 f"{prg.name} in native BASIC 65 RAM", 20)
        if number == '1100':
            marker = symbols(prg)["rom_report_done"]
            poll(lambda: read_bytes(conn, marker)[0], lambda value: value == 1, "4096 ROM glyph rows processed", 60)
            time.sleep(.65)
            exit_xemu(conn, process)
        elif check == 'returns':
            if number in INTERACTIVE:
                console_action(number, conn)
            if process.wait(timeout=20):
                raise ValueError("program did not return to native BASIC 65")
        else:
            time.sleep(.20)
            if check == 'console':
                console_action(number, conn)
            elif check == 'screen':
                visible_screen = screen_check(number, conn)
            elif check == 'sprite':
                detail = sprite_check(number, conn)
            elif check == 'raster':
                detail = raster_check(number, conn, symbols(prg))
            elif check == 'counter':
                counter = symbols(prg)["counter"]
                changing(lambda: read_bytes(conn, counter)[:4], "long counter advances")
                press(conn, 0x0a)
                before = read_bytes(conn, counter)[:4]
                time.sleep(.15)
                need(read_bytes(conn, counter)[:4] == before, "counter continues after native key press")
                require_vic4(conn)
                detail = f"counter stopped at {int.from_bytes(before, 'little')} after A"
            elif check == 'sid':
                require_vic4(conn)
                need(number != '2010' or io(conn, 0xd01a)[0] & 1, "SID raster IRQ disabled")
                start = audio.stat().st_size if audio.exists() else 0
                poll(lambda: audio.stat().st_size if audio.exists() else 0,
                     lambda size: size >= start + 88200, "at least half a second of native SID PCM", 8)
            elif check == 'scroll':
                detail = scroll_check(number, conn)
            elif check == 'bitmap':
                detail = bitmap_check(number, conn)
            elif check == 'mux':
                detail = mux_check(number, conn)
            else:
                raise ValueError(f"Unhandled check {check}")
            exit_xemu(conn, process)
    require_basic65_prg(prg, log)
    need("Closed-ROMs detected with version 920413" in log.read_text(errors="replace"), "wrong BASIC 65 ROM")
    if check in {'returns', 'console'}:
        text = strip_xemu_case(screen.read_text())
        if check == 'returns':
            need(re.search(r"(?m)^READY\.$", text), "missing BASIC 65 READY prompt after the program")
        need(re.search(expected, text), f"expected output /{expected}/ in {screen.name}")
        detail = expected
        if number == '0060':
            ram = dump.read_bytes()
            cells = bulk(ram, 0x800, 2000)
            colors = bulk(ram, 0x1f800, 2000)
            for label, color in zip(('BLACK', 'WHITE', 'RED', 'GREEN', 'YELLOW'), (0, 1, 2, 5, 7)):
                glyphs = bytes(ord(char) & 0x3f for char in label)
                index = cells.find(glyphs)
                need(index >= 0 and colors[index:index+len(glyphs)] == bytes([color])*len(glyphs),
                     f"the displayed {label} has the wrong Color RAM value")
            detail = "five console words in the expected native Color RAM colors"
    elif check == 'screen':
        verify_screen(number, dump.read_bytes(), picture, visible_screen)
        detail = expected
    elif number == '1280':
        labels = symbols(prg)
        ram = dump.read_bytes()
        tile_count = 12  # pipes30.ctm contains twelve 4 by 4 tiles.
        original = bulk(ram, labels['PipTiles'], tile_count * 16)
        tile_map = bulk(ram, labels['PipeMap'], 30 * 30)
        retiled = bulk(ram, labels['PipeRetiled'], 256)
        need(max(tile_map) < tile_count, "the map references a missing tile")
        for glyph in range(16):
            expected_row = original[glyph::16] + bytes(16 - tile_count)
            need(retiled[16 * glyph:16 * (glyph + 1)] == expected_row,
                 f"incorrect tile data in glyph row {glyph}")
        detail = f"scroll updates native display memory and transposes {tile_count} tiles"
    elif check == 'sid':
        signal = array('h')
        signal.frombytes(audio.read_bytes()[-88200:])
        span = max(signal) - min(signal)
        need(span > 100, f"silent SID capture, signal span={span}")
        asset = (upstream / 'Resources/gtu_a000_1x.sid').read_bytes()[0x7e:]
        load_at = 0xa000 - 0x2001 + 2
        need(bulk(prg.read_bytes(), load_at, len(asset)) == asset, "the packaged SID payload differs from the original")
        ram = dump.read_bytes()
        loaded = bulk(ram, 0xa000, len(asset))
        # The player initializes and updates its own state inside the loaded payload.
        need(loaded[:16] == asset[:16] and loaded[0x248:] == asset[0x248:], "the SID code does not match the loaded payload")
        if number == '4520':
            font = (upstream / 'Resources/militaryfont.bin').read_bytes()
            need(bulk(ram, SCREEN, len(font)) == font, "the linked font region differs from the original")
            need(bulk(ram, 0xc800, 256) == bytes(range(256)), "the linked font is not displayed")
        detail = f"audible original SID payload, PCM span={span}"
    elif check == 'bitmap':
        verify_bitmap(number, dump.read_bytes(), picture, upstream)
    return detail


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("upstream", type=Path)
    parser.add_argument("build", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("ids", nargs="*")
    parser.add_argument("--require-all", action="store_true")
    parser.add_argument("--jobs", type=int, default=3)
    args = parser.parse_args()
    entries = lessons(args.upstream.resolve())
    checks = lesson_configurations()
    need(checks.keys() <= entries.keys(), "checks for unknown tutorial IDs")
    if args.require_all:
        need(not args.ids, "--require-all needs the entire corpus")
        need(checks.keys() == entries.keys(), f"no runtime check for {', '.join(entries.keys()-checks.keys())}")
    selected = args.ids or list(checks)
    need(set(selected) <= checks.keys(), "selected tutorial is missing a runtime check")
    directory = args.output.resolve()
    directory.mkdir(parents=True, exist_ok=True)
    xemu = shutil.which(os.environ.get("XEMU", "xmega65"))
    rom = Path(os.environ["MEGA65_ROM"]).resolve()
    need(xemu, "set XEMU to xmega65.native")

    def case(number):
        try:
            result = run_case(xemu, rom, args.upstream.resolve(), directory, args.build.resolve() / f"{number}.prg", *checks[number])
        except Exception as error:
            print(f"FAIL {number}: {error}", flush=True)
            return number, 'FAIL', str(error)
        print(f"PASS {number} native: {result}", flush=True)
        return number, 'PASS', result

    with ThreadPoolExecutor(max_workers=args.jobs) as executor:
        results = list(executor.map(case, selected))
    with (directory / "results.tsv").open("w") as stream:
        writer = csv.writer(stream, delimiter="\t", lineterminator="\n")
        writer.writerow(("id", "status", "observation"))
        writer.writerows(results)
    passed = sum(status == 'PASS' for _, status, _ in results)
    print(f"{passed}/{len(selected)} selected lessons passed native Xemu checks ({len(entries)} lessons total)")
    return passed != len(selected)


if __name__ == "__main__":
    sys.exit(main())
