# Oscar64 for native MEGA65

`include/mega65` exposes the native MEGA65 I/O personality, VIC-IV,
DMAgic, four SIDs, CIA and keyboard/paddle registers to Oscar64. Higher-level
modules provide video, physical RAM transfers, raster and CIA timers, input,
sound and file I/O. The library uses the compiler's standard C64 types and
the native MEGA65 target.

- [Oscar64 examples](docs/SAMPLES.md) covers 68 original examples with native ports and checks.
- [OscarTutorials](tutorials/README.md) builds 96 lessons (101 source files) for BASIC 65.
- [Native MEGA65 programs](native/README.md) provides complete C/C++ sources for lessons and examples,
  with both original MEGA65 programs and the Oscar64 ports.
- [MEGA65 Showcase](showcase/README.md) includes Prism Forge and 12 other programs. Lessons cover
  VIC-IV graphics, sprites, compositing, stereo SID, Audio DMA, DMAgic, 45GS02 and FAT32.

## Get the sources

```sh
git clone --recurse-submodules https://github.com/arekbr/oscar64-mega65-include.git
cd oscar64-mega65-include
```

The two submodules contain the original sources and assets at fixed
revisions. Browse the original [Oscar64 samples](https://github.com/drmortalwombat/oscar64/tree/156307c3e6433839858feae59dea9dac400720bf/samples)
and [OscarTutorials](https://github.com/drmortalwombat/OscarTutorials/tree/a8ec7255f53c8040c875c2058d76128707b8ce31). For a plain Git clone, run
`git submodule update --init --recursive` before building the ports.
GitHub's source ZIP omits the submodule contents.

## Build a native PRG

Build with Oscar64 revision `f52a4ff` and the compiler's runtime headers
from that revision. See [compiler compatibility](#compiler-compatibility)
for the tested setup and optimization notes.

Build the P1 example from this checkout:

```sh
oscar64 -tm=mega65 -tf=prg -n -O2 "-i=$PWD/include" -o=p1_mmio.prg samples/mega65/p1_mmio.c
```

The example selects MEGA65 I/O, writes border colour `$A5` and uses an
enhanced F018B DMA fill. Its eight-byte result is at physical `$1600`.
It runs until reset. The P6 example returns to BASIC 65.

| Header | Contents |
| --- | --- |
| `mega65/io.h` | Select the VIC-IV, VIC-III or VIC-II I/O personality. The CPU I/O window must already be visible. |
| `mega65/vic4.h` | Register block, RGB palette and masks. Named raster and IRQ accesses expose the different read and write meanings. |
| `mega65/video.h` | 40/80-column text, CHR16, character origin and font, palettes and 16-bit sprite pointers. |
| `mega65/dmagic.h` | DMA registers, enhanced options and the 12-byte F018B record. The list must be ready in physical RAM. |
| `mega65/dma_memory.h` | Synchronous copy and fill by physical address for Chip RAM and Attic RAM. |
| `mega65/cia.h` | Shared CIA layout, masks and read/acknowledge or mask-write operations. |
| `mega65/cia_timer.h`, `mega65/raster.h` | CIA Timer A, raster polling, VIC-II compare IRQ and the standalone RAM IRQ vector. |
| `mega65/sid.h` | Four SID register blocks and mode bits. |
| `mega65/input.h` | ASCII keyboard event peek/pop, modifiers, routing and paddle values. |
| `mega65/controls.h`, `mega65/audio.h` | Pop an ASCII event, read joystick directions and fire on either port, and play a triangle tone on any SID. |
| `mega65/kernal.h` | PETSCII console output and bounded sequential file reads through BASIC 65 KERNAL. |
| `mega65/hyppo.h` | FAT directory entries and bounded file reads through Hyppo. |

Keep ownership of the I/O personality, IRQ masks and DMA registers explicit.
In particular, an interrupt handler or ROM routine using DMA must not run while
the caller is preparing and triggering a list.

## Compiler compatibility

- **Compiler and runtime.** The library tests, 68 sample ports, 96 numbered
  tutorial ports and 13 Showcase programs were checked in Xemu with Oscar64
  `f52a4ff`. Build Oscar64 from that revision and use its matching runtime
  headers. The `v1.32.273` release binaries predate this revision and the
  fixes below. The `upstream/oscar64` submodule supplies the original
  sample sources at `156307c`.
  [Tested Oscar64 source](https://github.com/drmortalwombat/oscar64/tree/f52a4ffe994599186c7fb62563fdad7b323d2a10) ·
  [Oscar64 v1.32.273 release](https://github.com/drmortalwombat/oscar64/releases/tag/v1.32.273)
- **Native builds.** Use `-tm=mega65 -tf=prg -n` for BASIC 65 PRGs. The
  published build scripts use native code generation. Earlier Oscar64
  revisions had separate bytecode (`-bc`) bugs in startup and inline
  assembly operand binding. Both fixes are included in the tested revision.
  [Inline assembly fix (#497)](https://github.com/drmortalwombat/oscar64/pull/497) ·
  [Bytecode startup fix (#498)](https://github.com/drmortalwombat/oscar64/pull/498)
- **Lesson 4030.** With Oscar64 `8df82b0` at `-O2`, lesson 4030 started but
  printed incorrect values. With `f52a4ff` at `-O2`, it printed the expected
  values in Xemu. The tutorial build script now uses the selected
  optimization level for this lesson. With `8df82b0`, use `--opt 0` for
  lesson 4030 (`-O0` when compiling by hand).
  [Tutorial build instructions](tutorials/README.md#build-and-run)
- **Optimized custom code.** The library retains two workarounds for older
  Oscar64 revisions: explicit SID address selection and a rewritten VIC-IV
  screen address bounds check. Oscar64 PR #499 proposed fixes for these two
  cases, signed arguments passed to unsigned parameters, and certain loops
  with two array indices. The maintainer committed separate fixes and closed
  the PR without merging it. All four test programs from the PR produced the
  expected results with `f52a4ff` in both native and bytecode builds at
  `-O0`, `-O1`, `-O2`, `-O3` and `-Os`. If an optimized build gives
  unexpected results, compare its output with an `-O0` build and check the
  expected result in BASIC 65.
  [Optimizer pull request (#499)](https://github.com/drmortalwombat/oscar64/pull/499)

## Run the tests

The suite runs on Linux with Bash, GNU Make, GCC, Python 3.10+ and Pillow.
Register tests use the reference files fetched below. Set `ARTIFACTS` to an
existing output directory to keep listings, disk images and logs.

P1–P4 use Xemu's built-in stub and an isolated virtual SD card. To include
P5–P7, follow the [MEGA65 ROM FAQ](https://mega65.org/rom-faq) for BASIC 65 ROM
920413 and set `MEGA65_ROM` to its absolute path. Disk tests require `c1541`
from VICE. The input and audio tests require `xvfb-run`, `xdotool`, `xwininfo`
and SDL's disk audio driver. Each emulator gets a private boot environment.

```sh
export OSCAR64=/path/to/oscar64
export OSCAR64_SOURCE="$PWD/upstream/oscar64"
export XEMU=/path/to/xmega65.native
# Set MEGA65_ROM to include the BASIC 65 tests (P5–P7).
export MEGA65_ROM=/path/to/MEGA65.ROM
python3 tests/fetch_references.py
tests/run_all.sh
```

Run `tests/p1/run.sh` for the register and compiler listing tests, or
`tests/p1/xemu.sh` for its Xemu tests alone. Sample build and test commands are
in the [VIC-IV notes](tests/p2/README.md) and [raster/CIA notes](tests/p4/README.md).

Test a single milestone with its `tests/pN/run.sh` script. The
[KERNAL notes](tests/p6/README.md) show how to generate a D81 and boot
the console and SEQ example. [Flight Marker](samples/mega65/P7/README.md)
builds a D81 with a PRG and a sprite asset. Mount the disk as unit 8
and enter `RUN"FLIGHT"` in BASIC 65.

The checks use [Xemu 40dfef0](https://github.com/lgblgblgb/xemu/tree/40dfef0d1d5f56be2469492715c12bdb32c75b67).
Showcase checks use the PAL video mode.

## Register references

`tests/p1/expected.tsv` links public MEGA65 fields and constants to
the source files fetched into `tests/ref` and verified against SHA-256
checksums. The table has byte writes (`B`),
little-endian word writes (`W`), byte reads (`R`), constants (`M`),
DMA record fields (`O`) and ordered calls (`S`).

- [MEGA65 core I/O map](https://github.com/MEGA65/mega65-core/blob/289f1700f868bad49a23ae5e638114fd32180d46/iomap.txt)
- [MEGA65 User Guide and Chipset Reference sources](https://github.com/MEGA65/mega65-user-guide/tree/e04ae2a75718a2b88432b2e1183f784422f398ed)
- [LLVM-MOS SDK MEGA65 declarations](https://github.com/llvm-mos/llvm-mos-sdk/tree/555253f65a0fa3b4bbe8a203fe21f160da27f931/mos-platform/mega65)
- [cc65 MEGA65 assembler map](https://github.com/cc65/cc65/blob/eebf54af545f4ae52f8489a2f6d4d5f93e7942d2/asminc/mega65.inc)

## License

See [LICENSE](LICENSE) for GPL v3 and [NOTICE.md](NOTICE.md) for the origins
of the adapted examples, lessons and hardware reference data.
