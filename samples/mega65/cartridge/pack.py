"""Pack an Oscar64 MEGA65 PRG and optional banks as an Xemu native cartridge."""
import argparse
from pathlib import Path
import re
import struct
import sys

BOOT_ADDRESS = 0x8000
BOOT_SIZE = 0x2000
BANK_SIZE = 0x1000


def word(value):
    return struct.pack("<H", value)


def boot_chip(prg):
    basic = re.match(rb"\x01\x20.{4}\x9e(\d+)\x00", prg, re.DOTALL)
    if not basic:
        raise ValueError("Expected a native MEGA65 SYS PRG starting at $2001")
    entry = int(basic[1])
    payload = prg[2:]
    if not 0x2001 <= entry < 0x2001 + len(payload):
        raise ValueError("SYS address is outside the PRG payload")
    pages = (len(payload) + 255) // 256

    # ROM jumps to $8000 after copying this chip into RAM. Load the PRG into
    # its normal address, call SYS with a valid return address, then idle.
    loop = BOOT_ADDRESS + 12
    first_data = loop + pages * 6 + 6 + 3 + 3
    if first_data + pages * 256 > BOOT_ADDRESS + BOOT_SIZE:
        raise ValueError("PRG exceeds the cartridge's 8 KiB startup chip")
    jump_to_code = b"\x4c" + word(BOOT_ADDRESS + 10)
    loader = bytearray(jump_to_code * 2 + b"\x01M65\xa2\x00")
    for page in range(pages):
        loader += b"\xbd" + word(first_data + page * 256)   # LDA source,X
        loader += b"\x9d" + word(0x2001 + page * 256)       # STA destination,X
    loader += b"\xe8\xf0\x03\x4c" + word(loop)
    loader += b"\x20" + word(entry)
    loader += b"\x4c" + word(BOOT_ADDRESS + len(loader))
    return (loader + payload.ljust(pages * 256, b"\x00")).ljust(BOOT_SIZE, b"\xff")


def cartridge(prg, slots=()):
    output = bytearray(struct.pack(
        ">16sIHHBB6x32s", b"MEGA65 CARTRIDGE", 64, 0x0100, 0, 1, 1, b"Oscar64 MEGA65"
    ))
    if len(slots) > 7:
        raise ValueError("At most seven flat banks fit below the startup chip")
    chips = [(BOOT_ADDRESS, boot_chip(prg))]
    for number, payload in enumerate(slots, 1):
        if not payload or len(payload) > BANK_SIZE:
            raise ValueError(f"Bank {number} requires 1–{BANK_SIZE} bytes")
        chips.append((number * BANK_SIZE, payload.ljust(BANK_SIZE, b"\xff")))
    for address, payload in chips:
        output += struct.pack(">4sIHHHH", b"CHIP", 16 + len(payload), 0, 0, address, len(payload))
        output += payload
    return bytes(output)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("program", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("banks", nargs="*", type=Path, help="Oscar64 overlay PRGs, in bank order")
    args = parser.parse_args()
    args.output.write_bytes(cartridge(args.program.read_bytes(), [path.read_bytes()[2:] for path in args.banks]))


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError) as error:
        sys.exit(f"Cartridge packing: {error}")
