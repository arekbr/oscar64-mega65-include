# Hardware math on native MEGA65

`math_unit.c` prints a full unsigned 64-bit product and a Q32.32 quotient
on the BASIC 65 screen. Each of the two operands takes four writes, least
significant byte first. The same operands feed separate multiplication
and division results.

| Operation | Fixture and interpretation |
| --- | --- |
| 32×32-bit multiplication | `$FEDCBA98 × $87654321 = $86CB36506541D598`. Read all eight result bytes to keep the carry above bit 31. |
| 32-bit division | `7 / 3` yields `$00000002.55555555`. The two four-byte halves are the integer part and a fraction in units of `2^-32`. The program rejects a zero denominator before changing the operands. |

The lesson waits on the math status register before reading a result.
Masking IRQs stops interrupt handlers from interleaving access to the
shared operand registers during the benchmark. The example restores CPU
speed and exits to BASIC. [FPGA I/O map](https://github.com/MEGA65/mega65-core/blob/289f1700f868bad49a23ae5e638114fd32180d46/iomap.txt)

Each loop computes the same 128 products and consumes **both** halves in
an XOR checksum. The software loop independently multiplies by shifting
and adding with an explicit carry. The clock reads the running Timer
A/Timer B cascade supplied by BASIC 65 ROM 920413. The printed CIA ticks
include operand writes, result reads, procedure calls and loop overhead.
Xemu 40dfef0 computes results on read and does not model busy latency.
Treat its timing as an emulator comparison for these two code paths.
[FPGA implementation](https://github.com/MEGA65/mega65-core/blob/289f1700f868bad49a23ae5e638114fd32180d46/src/vhdl/gs4510.vhdl)
· [Xemu implementation](https://github.com/lgblgblgb/xemu/blob/40dfef0d1d5f56be2469492715c12bdb32c75b67/targets/mega65/io_mapper.c#L139)

From the repository root:

```sh
export OSCAR64=/path/to/oscar64
"$OSCAR64" -tm=mega65 -tf=prg -n -O2 "-i=$PWD/include" -o=math_unit.prg \
    showcase/tutorials/math/math_unit.c
export XEMU=/path/to/xmega65.native
export MEGA65_ROM=/path/to/MEGA65.ROM
python3 showcase/tutorials/math/verify.py math_unit.prg /path/to/evidence
```

To test the failure path, flip one bit of the high product result in a
test copy and run the verifier with `--bad-product`. The final BASIC
screen must report `MATH CHECK FAIL`.
