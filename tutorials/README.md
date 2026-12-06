# OscarTutorials on native MEGA65

All 96 numbered lessons and their 101 C/C++ source files are taken from the
pinned [OscarTutorials revision a8ec725](https://github.com/drmortalwombat/OscarTutorials/tree/a8ec7255f53c8040c875c2058d76128707b8ce31).
The patch build applies the lesson patches to an output-directory copy.
Embedded assets are read from the pinned checkout. The ports use native
Oscar64 PRGs that load at `$2001` and start through BASIC 65. Lessons that take
ownership of VIC-IV or the raster IRQ run until reset.

[Browse the complete MEGA65 lesson sources](../native/ports/tutorials/source).
The build can use these files directly with `--native-sources`.

## Build and run

```sh
git submodule update --init upstream/OscarTutorials
export OSCAR64=/path/to/oscar64
python3 tutorials/build.py upstream/OscarTutorials /path/to/prgs --native-sources
```

The compiler needs its matching runtime includes. The tested toolchain is
Oscar64 `f52a4ff`, Xemu `40dfef0`, and BASIC 65 ROM 920413. The ROM can be
prepared as described in the [MEGA65 ROM FAQ](https://mega65.org/rom-faq).
Use a native Xemu launch for any resulting program, for example:

```sh
xmega65.native -rom /path/to/MEGA65.ROM -prgmode 65 -prg /path/to/prgs/1700.prg
```

Append lesson numbers to `build.py` for a smaller build. Pass `--opt 0` to
inspect a listing without optimization. Lesson 4030 printed incorrect values
at `-O2` with Oscar64 `8df82b0` and `23142fe`. With either revision, build
lesson 4030 separately with `--opt 0` (`-O0` when compiling by hand).
`--list` reports the pinned sources. [Compiler compatibility](../README.md#compiler-compatibility)

## Emulator checks

```sh
export XEMU=/path/to/xmega65.native
export MEGA65_ROM=/path/to/MEGA65.ROM
xvfb-run -a python3 tutorials/run.py upstream/OscarTutorials /path/to/prgs /path/to/results --require-all
```

The runner needs Python with Pillow, Xvfb, `xdotool`, `xwininfo`, and ImageMagick
`import`. SID checks use SDL's disk audio driver. The runner checks the actual
BASIC 65 launch and the behavior in [checks.tsv](checks.tsv). Depending on the
lesson, evidence includes screen and Color RAM, live raster pixels, keyboard or
joystick response, bitmap buffers, PCM, or verified physical memory. The report
and emulator artifacts are written to the result directory. `--require-all`
requires a check for every numbered lesson in the pinned source tree.

Lesson 1425 switches VIC-IV VFAST during vertical blank. Lesson 4510 uses a
native MAP window to verify a contiguous 50,000-byte span. Lessons 4000–4030
report elapsed CIA ticks. Joystick lessons use port 2. Lesson 1160 uses W/A/S/D.
