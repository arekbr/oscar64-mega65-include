# VIC-IV raster scope

Compare the legacy VIC-II raster counter with the native VIC-IV physical
counter. The amber and cyan traces show their measured values over a
single frame, with a white dot where both values occupy the same plot
cell. Each column spans 20 physical lines and each row spans 48 counter
values. The numbers at the top are the highest values observed plus one.

`m65_raster_line()` combines the raster MSB in `$D011` with `$D012`.
`m65_raster_physical_line()` reads `$D052/$D053`. The sampling loop brackets
the logical read with two physical reads and stores the pair when both
physical readings agree. The measured physical wrap delimits the frame.
[MEGA65 core I/O map](https://github.com/MEGA65/mega65-core/blob/289f1700f868bad49a23ae5e638114fd32180d46/iomap.txt)

The program draws the plot after sampling so drawing time cannot interfere
with measurement. It uses CHR16 screen cells and a custom solid glyph at
index 255. In 40 columns the 2,000-byte colour array fits inside the 2 KiB
CPU window selected by CRAM2K.

From the repository root, build a native PRG and start it in BASIC 65:

```sh
oscar64 -tm=mega65 -tf=prg -n -O2 "-i=$PWD/include" -o=raster_scope.prg \
    native/original/tutorials/raster_scope/raster_scope.c
```

The program takes ownership of the display until reset. With standard
timing, the two line counts in the emulator are 312 and 624 in PAL,
or 263 and 526 in NTSC.
