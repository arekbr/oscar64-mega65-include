"""Verify that an Oscar64 PRG started through BASIC 65 with live VIC-IV I/O."""
import time

from native_rom import command, read_bytes

CPU_IO = 0x7770000


def require_vic4(conn):
    key = read_bytes(conn, CPU_IO + 0xD02F)[0]
    if key != 0x53:
        raise RuntimeError(f"VIC-IV I/O is not unlocked: CPU $D02F = ${key:02x}")


def require_basic65_prg(prg, log):
    with prg.open("rb") as stream:
        if stream.read(2) != b"\x01\x20":
            raise RuntimeError(f"{prg.name} does not begin at BASIC 65's $2001")
    boot = log.read_text(errors="replace")
    if ("INJECT: prepare for C65 mode" not in boot
            or "INJECT: hit 'READY.' trigger" not in boot
            or "INJECT: prepare for C64 mode" in boot):
        raise RuntimeError(f"BASIC 65 did not start {prg.name}. See {log}")


def vic4_pixel(conn, x, y):
    command(conn, f"s ffd307d {(x + 8) & 255:02x} {y & 255:02x} "
                  f"{(y >> 4 & 0xf0) | ((x + 8) >> 8):02x}")
    time.sleep(0.12)
    mode = read_bytes(conn, 0xffd307c)[0] & 0x3f
    components = []
    for channel in (0x40, 0x80, 0xc0):
        command(conn, f"s ffd307c {mode | channel:02x}")
        components.append(read_bytes(conn, 0xffd307d)[0])
    return bytes(components).hex()
