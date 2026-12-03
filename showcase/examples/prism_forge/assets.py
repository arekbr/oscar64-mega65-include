"""Generate Prism Forge's original indexed artwork."""
from pathlib import Path

FONT = {
    "0": "0e11131519110e", "1": "040c040404040e", "2": "0e11010204081f",
    "3": "1e01010601111e", "4": "02060a121f0202", "5": "1f10101e01111e",
    "6": "0610101e11110e", "7": "1f010204080808", "8": "0e11110e11110e",
    "9": "0e11110f01020c", "A": "0e11111f111111", "B": "1e11111e11111e",
    "C": "0e11101010110e", "D": "1e11111111111e", "E": "1f10101e10101f",
    "F": "1f10101e101010", "G": "0e11101711110f", "H": "1111111f111111",
    "I": "0e04040404040e", "J": "0702020212120c", "K": "11121418141211",
    "L": "1010101010101f", "M": "111b1515111111", "N": "11191513111111",
    "O": "0e11111111110e", "P": "1e11111e101010", "Q": "0e11111115120d",
    "R": "1e11111e141211", "S": "0f10100e01011e", "T": "1f040404040404",
    "U": "1111111111110e", "V": "11111111110a04", "W": "11111115151b11",
    "X": "11110a040a1111", "Y": "11110a04040404", "Z": "1f01020408101f",
}

# Indices are shared with the drawing code. Each logical artwork cell is
# 16x8 pixels, split into two consecutive 8x8 FCM glyphs for H640.
BACKGROUND = 16
PALETTE = [
    (6, 9, 23), (12, 19, 40), (18, 30, 55), (24, 43, 69),
    (40, 73, 99), (58, 117, 153), (83, 177, 205), (156, 239, 239),
    (213, 244, 250), (247, 254, 255), (68, 96, 128), (16, 29, 49),
    (9, 14, 30), (31, 51, 74), (127, 160, 191), (21, 33, 54),
]
BRICK_COLORS = [(248, 87, 118), (252, 154, 75), (247, 218, 112),
                (78, 223, 156), (61, 190, 245), (170, 127, 250)]
SPRITE_PALETTE = [
    (0, 0, 0), (12, 33, 55), (22, 56, 88), (47, 98, 134),
    (33, 129, 163), (46, 171, 194), (75, 213, 220), (132, 246, 238),
    (165, 201, 229), (209, 239, 249), (248, 255, 255), (80, 120, 166),
    (136, 91, 214), (59, 52, 126), (178, 136, 242), (255, 191, 102),
]


def cell(fn):
    return bytes(fn(half * 8 + x, y) for half in range(2)
                 for y in range(8) for x in range(8))


def char_cell(rows, title=False):
    def pixel(x, y):
        col = (x - 3) // 2
        if x >= 3 and col < 5 and y < 7 and rows[y] & (16 >> col):
            return (25 if y < 2 else 23) if title else (24 if y < 3 else 30)
        return BACKGROUND
    return cell(pixel)


def brick(x, y, part, index):
    u = part * 16 + x
    if y == 7 or u in (0, 47) or (y in (0, 6) and u in (1, 46)):
        return BACKGROUND
    if y in (0, 6) or u in (1, 46):
        return 32 + index * 12 + (9 if y == 0 else 1)
    shine = 3 if (u + y * 4) % 23 < 3 else 0
    return 32 + index * 12 + min(11, 9 - y + shine)


def sprite(fn):
    # 16-color wide sprites use eight bytes per row. Index zero is transparent.
    return bytes((fn(x, y) << 4) | fn(x + 1, y)
                 for y in range(8) for x in range(0, 16, 2))


def paddle(x, y):
    if (y in (0, 7) and (x < 3 or x > 28)) or (y in (1, 6) and x in (0, 31)):
        return 0
    if y in (0, 7) or x in (0, 31):
        return 2
    if x in (1, 30):
        return 14
    if x in (2, 29):
        return 12
    if x in (15, 16) and y in (2, 3, 4):
        return 15
    return (0, 8, 10, 7, 6, 5, 3, 0)[y]


def ball(x, y):
    d2 = (2 * x - 7) ** 2 + (2 * y - 7) ** 2
    if d2 > 51:
        return 0
    if d2 > 39:
        return 3
    return 10 if x + y < 7 else 7 if x + y < 10 else 5


def spark(x, y):
    if abs(x - 4) + abs(y - 3) > 4:
        return 0
    if x == 4 or y == 3:
        return 10 if abs(x - 4) + abs(y - 3) < 2 else 15
    return 12


def generate(destination):
    palette = list(PALETTE)
    for base in BRICK_COLORS:
        for i in range(12):
            palette.append(tuple(min(255, round(value * (.20 + .075 * i))) for value in base))
    tiles = [cell(lambda x, y: BACKGROUND)]
    for variant in range(7):
        tiles.append(cell(lambda x, y: 18 + variant // 3
                          if (x + 17 * y + 13 * variant) % 109 == 0 else BACKGROUND))
    tiles += [
        cell(lambda x, y: 17 + (3 if x in (3, 12) else 0)),
        cell(lambda x, y: 17 + (3 if y in (1, 6) else 0)),
        cell(lambda x, y: 17 + (4 if x in (2, 13) or y in (1, 6) else 0)),
        cell(lambda x, y: 17 + (5 if y == 3 else 2 if y in (2, 4) else 0)),
    ]
    tiles += [char_cell(bytes.fromhex(value)) for value in FONT.values()]
    tiles += [char_cell(bytes.fromhex(value), True) for value in FONT.values()]
    tiles += [cell(lambda x, y: brick(x, y, part, i))
              for i in range(6) for part in range(3)]
    assert len(tiles) == 102
    (destination / "forge-tiles.bin").write_bytes(b"".join(tiles))
    (destination / "forge-sprites.bin").write_bytes(
        sprite(paddle) + sprite(lambda x, y: paddle(x + 16, y))
        + sprite(ball) + sprite(spark))
    (destination / "forge-colors.bin").write_bytes(
        bytes(value for rgb in palette + SPRITE_PALETTE for value in rgb))


if __name__ == "__main__":
    import sys

    generate(Path(sys.argv[1]))
