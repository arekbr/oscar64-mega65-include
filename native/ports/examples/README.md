# Native MEGA65 ports of the Oscar64 examples

Browse the complete C and C++ source for all 68 examples. The paths mirror
the original Oscar64 sample categories. The original source and resources
come from revision `156307c` of Oscar64 by drmortalwombat and contributors.
The MEGA65 adaptations are dated 2026-12-03. See the [source notices](../../../NOTICE.md)
and [GPL v3 license](../../../LICENSE).

| Examples | Source |
| --- | --- |
| Games | [Breakout](games/breakout.c), [Lander](games/lander.c), [all games](games/) |
| Fractals and bitmaps | [Fractals](fractals/), [hires](hires/), [multicolor](hiresmc/), [particles](particles/) |
| Raster, scrolling and sprites | [Raster](rasterirq/), [scrolling](scrolling/), [sprites](sprites/) |
| BASIC 65, disk I/O, memory and cartridges | [Console](stdio/), [KERNAL I/O](kernalio/), [memory and cartridges](memmap/) |

## Build these sources

From the repository root, initialize the original asset checkout and set
`OSCAR64` to the [tested compiler](../../../README.md#compiler-compatibility).
The script compiles the source in this directory.

```sh
git submodule update --init upstream/oscar64
export OSCAR64=/path/to/oscar64
python3 native/ports/examples/build.py build/examples stdio/helloworld.c games/lander.c
```

Omit the source paths to build all 68 examples, or add `--opt 0` to build
without optimization. A normal PRG can be launched directly from BASIC 65.
The six cartridge builds also produce a CRT, and the two overlay examples
produce a D81. Disk input samples require the files described in the
[KERNAL I/O guide](../../../samples/mega65/kernalio/README.md) and
[memory examples guide](../../../samples/mega65/memmap/README.md).
The [coverage guide](../../../docs/SAMPLES.md#macierz-uruchomień) links
the emulator checks, including the disk image fixtures and CRT boot tests.

## Refresh the source copies

The published ports come from the pinned original sources and the
[adaptations](../../../samples/mega65/) used by the coverage tests. Shared
headers are in those adaptation directories and in
[`include/mega65`](../../../include/mega65/). After changing a patch or
replacement file, regenerate the readable source and verify the result.

```sh
python3 native/ports/examples/export.py
python3 native/ports/examples/export.py --check
```
