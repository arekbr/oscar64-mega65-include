"""Verify the VIC-IV probe's MMIO, glyph data and screenshot pixels."""
import re

from PIL import Image


BACKGROUND = (0, 0, 0)
BORDER = (0x18, 0x24, 0x30)
TEXT = ((0xd2, 0x51, 0x79), (0x20, 0xc4, 0xc1), (0xa6, 0xb9, 0x22), (0x32, 0x75, 0xc8))
ALT = (0x7e, 0x28, 0xb8)
SPRITE = (0xe8, 0x48, 0xaf)
FCM = ((0x72, 0x3c, 0x67), (0x62, 0x95, 0xf9))
NCM = ((0x28, 0xae, 0x49), (0xbc, 0x66, 0x37))


def verify(output, mode, ntsc):
    memory = {}
    for location, data in re.findall(r":([0-9A-F]{8}):([0-9A-F]{32})", output.with_suffix(".mon").read_text()):
        memory.update((int(location, 16) + index, byte)
                      for index, byte in enumerate(bytes.fromhex(data)))

    def read(address, expected):
        actual = bytes(memory[address + index] for index in range(len(expected)))
        if actual != bytes(expected):
            raise RuntimeError(f"${address:08X}: expected {bytes(expected).hex(' ')}, got {actual.hex(' ')}")

    def register(address, *expected):
        read(0x7770000 + address, expected)

    if mode == "static_layout":
        read(0x1600, [0x5a, 1])
        register(0xd058, 40, 0)
        register(0xd060, 0, 0x40, 0, 0, 0, 0)
        register(0xd07b, 24)
        return

    if mode == "bounds":
        read(0x1600, [0x5a, 0, 0x3c])
        read(0x1700, [0xff, 0x17])
        register(0xd04c, 0x23, 0xa1, 0x56, 0x54)
        register(0xd058, 200, 0)
        register(0xd060, 0xb0, 0xff, 5, 0, 0xb0, 0x7f)
        register(0xd068, 0xff, 0xff, 5)
        register(0xd06c, 0xf0, 0xff, 0x85)
        register(0xd070, 0xe4)
        register(0xd07b, 0)
        return

    text40 = mode == "text40"
    shifted = mode == "shift"
    extended = mode in {"extended", "no_gotox", "no_fcm", "no_ncm"}
    fcm_enabled = extended and mode != "no_fcm"
    pitch = 44 if text40 else 160 if mode == "wrong_pitch" else 164
    color_offset = 0x18 if text40 else 0x108 if mode == "wrong_colptr" else 0x402
    sprite_table = 0x10 if mode == "wrong_sprite_table" else 0
    register(0xd031, 0x40 if text40 else 0xc0)
    register(0xd054, 0x40 | (0 if text40 else 1) | (4 if fcm_enabled else 0))
    register(0xd058, pitch, 0)
    register(0xd05d, 0x40, 40 if text40 else 80)
    register(0xd060, 0, 0x40 if text40 else 0x50, 0, 0, color_offset & 255, color_offset >> 8)
    register(0xd068, 0, 0x60, 0)
    register(0xd06c, sprite_table, 0x7e, 0x80)
    register(0xd070, 0x9c if mode == "wrong_palette" else 0xac)
    register(0xd072, 0)
    register(0xd07b, 3)
    read(0x7e00, [0xe0, 1])
    read(0x7e10, [0xe1, 1])
    if extended:
        read(0x7000, [0x31] * 4 + [0x32] * 4)
        read(0x7040, [0x21] * 8)
        read(0x5014, [64, 0, 0xc0, 1, 0xc1, 1])
        read(0xff80416, [0 if mode == "no_gotox" else 0x10, 0, 0, 1,
                          0 if mode == "no_ncm" else 8, 0x40])

    with Image.open(output.with_suffix(".png")) as png:
        frame = png.convert("RGB")
    height, top = (527, 56) if ntsc else (625, 104)
    sprite_top = 244
    if frame.size != (800, height):
        raise RuntimeError(f"Expected VIC-IV frame 800x{height}, got {frame.size}")

    def pixel(x, y, expected):
        actual = frame.getpixel((x, y))
        if actual != expected:
            raise RuntimeError(f"pixel ({x}, {y}): expected {expected}, got {actual}")

    pixel(20, top + 8, BORDER)
    pixel(300, top + 8, BACKGROUND)
    if mode == "wrong_sprite_table":
        pixel(351, sprite_top, BACKGROUND)
        if SPRITE in set(frame.getdata()):
            raise RuntimeError("sprite color is visible with the decoy table")
    else:
        pixel(350, sprite_top, BACKGROUND)
        pixel(351, sprite_top, SPRITE)
        pixel(367, sprite_top, BACKGROUND)
        pixel(367, sprite_top + 20, SPRITE)
        pixel(398, sprite_top + 41, SPRITE)
        pixel(399, sprite_top + 41, BACKGROUND)

    if extended:
        y = top + 8
        x = 168 if mode == "no_gotox" else 144
        for index in range(8):
            pixel(x + index, y, FCM[index // 4] if fcm_enabled else BACKGROUND)
        for index in range(16):
            pixel(x + 8 + index, y, BACKGROUND if mode == "no_ncm" else NCM[index % 2])
        if mode == "no_gotox":
            pixel(144, y, BACKGROUND)
        return

    shift = 4 if shifted else 0
    if shifted:
        pixel(80, top + 8, BACKGROUND)
        pixel(84, top + 2, BACKGROUND)

    colors = (ALT,) * 4 if mode == "wrong_palette" else TEXT
    for row in range(4):
        y = top + 8 + row * 16 + shift
        left, right = colors[row], colors[3 - row]
        if mode == "wrong_colptr" or (mode == "wrong_pitch" and row != 0):
            left = right = BACKGROUND
        for index in range(8):
            pixel(80 + shift + index, y, left if index % 2 == 0 or text40 else BACKGROUND)
        if text40:
            pixel(88, y, BACKGROUND)
        for index in range(7 - shift):
            pixel(712 + shift + index, y,
                  right if index % 2 == 1 or text40 else BACKGROUND)
