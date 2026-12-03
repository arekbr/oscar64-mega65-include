# Effects

## Orbital Freight

Orbital Freight is a pixel-art flyover built from a stationary FCM sky and
three independently moving Raster Rewrite Buffer passes. The distant ridge
moves one logical pixel every two frames. The settlement and rail deck
move two pixels per frame. A courier moves across the sky in its own pass
with a pulsing engine. Press **Space** to pause or resume. Reset returns to
BASIC 65.

The display is H320 with 25 rows. Each row has 93 CHR16 entries, although
only 320 logical pixels are visible. The first 40 entries form the FCM sky.
Signed GOTOX positions let the NCM scenery scroll at pixel granularity.
Each 21-cell strip includes a spare cell to cover the exposed right edge.
Transparent GOTOX passes preserve visible pixels from previous layers.

The program uploads the shared attribute list to physical Color RAM with
DMAgic and seeds the second screen list with a second DMA transfer. During
play the CPU builds the hidden list and swaps it at the frame boundary.
All tiles and palette ramps are drawn at startup from the C source.

| Memory | Use |
| --- | --- |
| `$4000`, `$5400` | Two 4,650-byte screen lists |
| `$6700` | Staging buffer for the Color RAM list |
| `$7A00–$CFBF` | FCM and NCM tile pixels |
| `$FF80000` | Shared Color RAM attributes |

From the repository root:

```sh
"$OSCAR64" -tm=mega65 -tf=prg -n -O2 -i=include -o=orbital_freight.prg \
    showcase/examples/effects/orbital_freight.c
xmega65.native -rom "$MEGA65_ROM" -prgmode 65 -prg orbital_freight.prg
```

With `XEMU` and `MEGA65_ROM` set, check the native BASIC 65 launch, DMA
upload, animation phases and rendered pixels:

```sh
xvfb-run -a python3 showcase/examples/effects/verify.py orbital_freight.prg artifacts/orbital_freight
```

The check uses PAL timing, Pillow and the repository's existing X11 Xemu
test harness. Its two paused screenshots preserve the visible result.
[VIC-IV GOTOX and Raster Rewrite Buffer reference](https://github.com/MEGA65/mega65-user-guide/blob/e04ae2a75718a2b88432b2e1183f784422f398ed/appendix-viciv-registers.tex#L548)

## Attic Aurora

The program draws an animated aurora above a shoreline and its reflection.
It generates sixteen complete 320×200 FCM frames at startup. The border
changes color as each frame is written to the cache. With the cache ready,
DMAgic loads each 64,000-byte frame from Attic RAM into the hidden Chip RAM
page. A VIC-IV screen-list flip reveals that page at the frame boundary.
Press **Space** to pause or resume. Reset returns to BASIC 65.

The cache uses 1,024,000 bytes starting at physical `$080F8000`. The first
frame crosses the `$08100000` boundary. Each visible screen list contains a
contiguous range of character IDs, so the 320×200 image uses the native
8×8 tile fetch as an indexed bitmap. No per-pixel drawing takes place
during playback.

| Memory | Use |
| --- | --- |
| `$4800`, `$5000` | Screen lists selecting the two Chip RAM frame buffers |
| `$5800` | One 2,560-byte row of 8×8 tiles during frame generation |
| `$40000`, `$50000` | Two 64,000-byte Chip RAM pixel buffers |
| `$080F8000–$081F1FFF` | Sixteen contiguous frames in Attic RAM |

This example needs Attic RAM. An unsuccessful read-back stops playback and
shows a purple border. Start it from native BASIC 65:

```sh
"$OSCAR64" -tm=mega65 -tf=prg -n -O2 -i=include -o=attic_aurora.prg \
    showcase/examples/effects/attic_aurora.c
xmega65.native -rom "$MEGA65_ROM" -prgmode 65 -prg attic_aurora.prg
```

With `XEMU` and `MEGA65_ROM` set, check the Attic cache, both Chip RAM
pages and the displayed animation:

```sh
xvfb-run -a python3 showcase/examples/effects/verify_aurora.py attic_aurora.prg artifacts/attic_aurora
```

[MEGA65 physical memory map](https://github.com/MEGA65/mega65-user-guide/blob/e04ae2a75718a2b88432b2e1183f784422f398ed/appendix-memorymap.tex)
