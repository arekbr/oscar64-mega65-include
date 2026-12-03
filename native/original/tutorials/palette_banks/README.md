# VIC-IV palette banks

Press **1** for Copper or **2** for Glacier. The colour card changes
while the screen map and pixel indices stay in place.

Build from the repository root with Oscar64 and run the resulting PRG
in BASIC 65.

```sh
oscar64 -tm=mega65 -tf=prg -n -O2 "-i=$PWD/include" -o=palette_banks.prg \
    native/original/tutorials/palette_banks/palette_banks.c
```

1. `draw_card` writes eight 8×8 tiles. In Full Color Mode each pixel is an
   index from `$20` to `$2F`. The 16-bit screen entries select the tiles.
2. `write_palette` selects CPU access to bank 1 or 2 and programs two
   different sets of RGB values at those same indices.
3. On a key press the program waits for the logical raster to wrap and
   changes the display bank in `$D070`. CPU access stays on bank 3.

The program owns VIC-IV and the keyboard queue until reset.
