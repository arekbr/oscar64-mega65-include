#!/usr/bin/env python3
"""Check both audio lessons against native BASIC 65, UART and stereo PCM."""

from argparse import ArgumentParser
from array import array
import math
import os
from pathlib import Path
import re
import sys
import time

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parents[3] / "tests/support"))
from native_rom import command, exit_xemu, machine, press, read_bytes, type_keys
from native_sample import require_basic65_prg, require_vic4

RATE = 44100
CH0 = 0xffd3720
CH2 = 0xffd3740
CH3 = 0xffd3750


def check(condition, message):
    if not condition:
        raise RuntimeError(message)


def stereo_timer(pcm):
    return pcm.stat().st_size // 4


def stereo(pcm, start, stop=None):
    if stop is None:
        stop = stereo_timer(pcm)
    wave = array("h")
    with pcm.open("rb") as stream:
        stream.seek(4 * start)
        wave.frombytes(stream.read(4 * (stop - start)))
    if sys.byteorder != "little":
        wave.byteswap()
    return wave[::2], wave[1::2]


def rms(samples):
    return math.sqrt(sum(x * x for x in samples) / max(1, len(samples)))


def peak(samples, frequency):
    angle = 2 * math.pi * frequency / RATE
    scale = 2 * math.cos(angle)
    s1 = s2 = 0
    for sample in samples:
        current = sample + scale * s1 - s2
        s2 = s1
        s1 = current
    return math.sqrt(max(0, s1 * s1 + s2 * s2 - scale * s1 * s2)) / len(samples)


def wait_audio(pcm):
    deadline = time.monotonic() + 10
    while time.monotonic() < deadline:
        if pcm.is_file() and pcm.stat().st_size:
            return
        time.sleep(0.05)
    raise RuntimeError("SDL did not write audio")


def wait_program(conn, prg):
    deadline = time.monotonic() + 15
    end = 0x2001 + prg.stat().st_size - 2
    while time.monotonic() < deadline:
        status = command(conn, "r")
        pc = re.search(rb"\r\n([0-9A-F]{4}) ", status)
        if pc and 0x200d <= int(pc[1], 16) < end:
            return
        time.sleep(.04)
    raise RuntimeError(f"BASIC 65 did not execute {prg}")


def check_sid(pcm):
    start = stereo_timer(pcm)
    time.sleep(3.0)
    left, right = stereo(pcm, start)
    energy = [rms(left), rms(right), rms([l - r for l, r in zip(left, right)])]
    check(min(energy) > 50, f"silent or mono SID signal: {energy}")
    # C5 and E4 occur in the score at different times and mainly in opposite
    # channels. Search short windows so a melody's rests don't mask the notes.
    ratios = [0, 0]
    window = RATE // 10
    for offset in range(0, len(left) - window, window // 2):
        l = left[offset:offset + window]
        r = right[offset:offset + window]
        for index, frequency, signal, other in ((0, 523, l, r), (1, 330, r, l)):
            amplitude = peak(signal, frequency)
            if amplitude > 30:
                ratios[index] = max(ratios[index], amplitude / max(1, peak(other, frequency)))
    check(min(ratios) > 1.5, f"lost independent SID stereo parts: {ratios}")
    print(f"SID stereo RMS L/R/difference {energy}; C5/E4 channel ratios {ratios}")


def check_dma(conn, pcm):
    initial = [read_bytes(conn, address) for address in (CH0, CH2)]
    check(initial[0][0] == 0xc2 and initial[1][0] == 0xc3,
          f"8/16-bit loops not armed: {[data.hex() for data in initial]}")
    for address, sample in zip((CH0, CH2), initial):
        seen = {sample[10:13]}
        for _ in range(4):
            time.sleep(.025)
            seen.add(read_bytes(conn, address)[10:13])
        check(len(seen) > 1, f"DMA pointer stopped at ${address:x}")
    start = stereo_timer(pcm)
    time.sleep(.42)
    left, right = stereo(pcm, start)
    levels = (peak(left, 250), peak(right, 250), peak(left, 375), peak(right, 375))
    check(levels[0] > max(100, 1.6 * levels[1]) and levels[3] > max(100, 1.6 * levels[2]),
          f"wrong DMA frequencies or stereo balance: {levels}")

    type_keys(conn, "1")
    time.sleep(.13)
    check(read_bytes(conn, CH0)[0] == 0 and read_bytes(conn, CH2)[0] == 0,
          "1 did not disable both channels")
    start = stereo_timer(pcm)
    time.sleep(.17)
    check(max(map(rms, stereo(pcm, start))) < 5, "DMA loops are still audible after stop")

    start = stereo_timer(pcm)
    type_keys(conn, " ")
    time.sleep(.26)
    check(read_bytes(conn, CH3)[0] & 8, "one-shot did not assert its stop flag")
    left, right = stereo(pcm, start)
    pulse = max(rms(left), rms(right))
    tail = max(rms(left[-RATE // 8:]), rms(right[-RATE // 8:]))
    check(pulse > 100 and tail < 5, f"expected a finite PCM drum, heard {pulse}, tail {tail}")
    print(f"DMA 250/375 Hz channel levels {levels}; drum RMS {pulse:.1f}, silent tail {tail:.1f}")


def run(prg, out_dir, xemu, rom, lesson):
    log = out_dir / f"{lesson}.log"
    pcm = out_dir / f"{lesson}.pcm"
    screen = out_dir / f"{lesson}.screen"
    args = ("-prg", str(prg), "-prgmode", "65", "-dumpscreen", str(screen))
    with machine(xemu, rom, log, args, audio=pcm) as (conn, process):
        wait_audio(pcm)
        wait_program(conn, prg)
        time.sleep(.12)
        require_vic4(conn)
        if lesson == "audio_dma":
            check_dma(conn, pcm)
        else:
            check_sid(pcm)
        press(conn, 0x3e)  # Q on the MEGA65 keyboard matrix.
        time.sleep(.25)
        start = stereo_timer(pcm)
        time.sleep(.18)
        check(max(map(rms, stereo(pcm, start))) < 5, "audio is still playing after Q")
        type_keys(conn, "PRINT 12+34\n")
        time.sleep(.30)
        exit_xemu(conn, process)
    require_basic65_prg(prg, log)
    text = screen.read_text(errors="replace")
    check(text.count("READY.") >= 2 and re.search(r"(?<!\S)46(?!\S)", text), f"Q did not return to BASIC 65. See {screen}")
    print(f"PASS {lesson}: native BASIC 65 audio and Q/PRINT")


def main():
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("sid", type=Path)
    parser.add_argument("dma", type=Path)
    parser.add_argument("out", type=Path)
    args = parser.parse_args()
    args.out.mkdir(parents=True, exist_ok=True)
    xemu = Path(os.environ["XEMU"])
    rom = Path(os.environ["MEGA65_ROM"])
    run(args.sid.resolve(), args.out.resolve(), xemu, rom, "sid_stereo")
    run(args.dma.resolve(), args.out.resolve(), xemu, rom, "audio_dma")


if __name__ == "__main__":
    main()
