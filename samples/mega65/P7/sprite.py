"""Generate the P7 flight marker as a 24x21 monochrome VIC sprite."""
from pathlib import Path
import sys


def image():
    rows = bytearray()
    for y in range(21):
        half = 10 - abs(y - 10)
        row = 0
        for x in range(24):
            distance = abs(x - 11)
            if distance <= half and distance + abs(y - 10) >= 3:
                row |= 1 << (23 - x)
        rows.extend(row.to_bytes(3, "big"))
    return bytes(rows) + b"\0"


def resource():
    return b"M65\x01" + image()


if __name__ == "__main__":
    Path(sys.argv[1]).write_bytes(resource())
