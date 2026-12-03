# Native BASIC 65, KERNAL and D81

Use Oscar64 `156307c`, Xemu `40dfef0`, VICE `c1541`, and ROM 920413.
The test verifies the ROM's SHA-256 before booting. The ROM can be prepared
from the official patch following [the MEGA65 ROM FAQ](https://mega65.org/rom-faq).
The test builds private D81s and a temporary SD per emulator process.

```sh
MEGA65_ROM=/absolute/path/MEGA65.ROM OSCAR64=/path/to/oscar64 \
XEMU=/path/to/xmega65.native ARTIFACTS=/path/to/output tests/p6/run.sh
```

The test puts a machine-code program and a 313-byte SEQ file on the same
D81. Xemu enters `RUN"*"` in BASIC. The program tries an unavailable device
and an absent file. It checks both errors and default input/output channels,
then reads every byte of the fixture on the same logical file number. It also checks a
three-byte capacity, buffer guards, local and zero-page data, and a
chained KERNAL IRQ. It restores the original vector and returns to
`READY.`. The host types `PRINT 12+34` and `RUN` into BASIC. It checks
the result 46, the two runs and the prompt. A deliberate change in the
second sector alters both the byte-by-byte check and the checksum.

The checked programs use the native SYS mapping and the stock Oscar64 CRT.
The IRQ wrapper is only in the probe. Applications should use ordinary
foreground KERNAL calls, retain the native system map and B=0, and provide
an unused logical file number. Avoid concurrent calls to KERNAL I/O.

To build the minimal console and SEQ example and prepare a D81:

```sh
oscar64 -tm=mega65 -tf=prg -n -O2 "-i=$PWD/include" -o=demo.prg samples/mega65/p6_kernal.c
printf 'HELLO' > asset.seq
c1541 -format "demo,65" d81 demo.d81 -write demo.prg first -write asset.seq 'asset,s'
```

Mount the D81 as unit 8 and enter `RUN"*"` in BASIC 65. The host names to
`c1541` are lower-case so the on-disk filenames use the PETSCII range
`$41–$5A`. The C example opens `ASSET,S,R`.
