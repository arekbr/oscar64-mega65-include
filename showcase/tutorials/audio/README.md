# Sound on native MEGA65

## Four SIDs

`sid_stereo.c` plays an original 32-step phrase. Follow the triangle lead
and bass on the first SID pair, then listen for a pulse reply and sustained
fifths on the second pair. Each chip has independent envelopes and volume.
Change one part in the score and compare left and right recordings. The
lesson uses the machine's existing mixer settings, so mono output or custom
routing can make the stereo separation less apparent.

The raster supplies frame timing. A fractional accumulator runs the score
at 50 ticks per second in both PAL and NTSC. Each step lasts nine ticks.
The two-tick gate-off interval lets the lead and reply retrigger their SID
envelopes. Press **Q** to silence the four chips and return to BASIC 65.

## Stereo sample playback

`audio_dma.c` synthesizes three small waveforms before handing them to
Audio DMA. Channel 0 plays an 8-bit triangle loop near 250 Hz. Channel 2
plays a 16-bit loop near 375 Hz, using a triangle plus its third harmonic.
Channel 3 plays a descending drum as a one-shot, with the border lit while
its stop flag is clear.

- **1** switches both loops on or off.
- **Space** triggers the drum.
- **Q** stops the three channels and restores the global Audio DMA and CPU
  speed settings before returning to BASIC 65.

The byte count and playback rate are independent. The DMA compares the
low sixteen bits of the current pointer with the exclusive end address.
The 24-bit phase increment is `round(sample_rate × 2^24 / 40,500,000)`.
The example uses a fast CPU clock and small bank-0 Chip RAM buffers. It
leaves the mixer balance to the machine and does not require expansion RAM.

[MEGA65 Chipset Reference sources](https://github.com/MEGA65/mega65-user-guide/blob/e04ae2a75718a2b88432b2e1183f784422f398ed/appendix-dmagic.tex#L562)
and [FPGA I/O map](https://github.com/MEGA65/mega65-core/blob/289f1700f868bad49a23ae5e638114fd32180d46/iomap.txt).

## Build and check

From the repository root, with Oscar64 and its matching runtime installed:

```sh
export OSCAR64=/path/to/oscar64
for lesson in sid_stereo audio_dma; do
    "$OSCAR64" -tm=mega65 -tf=prg -n -O2 "-i=$PWD/include" \
        "-o=$lesson.prg" "showcase/tutorials/audio/$lesson.c"
done
export XEMU=/path/to/xmega65.native
export MEGA65_ROM=/path/to/MEGA65.ROM
python3 showcase/tutorials/audio/verify.py sid_stereo.prg audio_dma.prg /path/to/evidence
```

The check uses native ROM 920413, Xemu's serial monitor and stereo SDL
disk output. It verifies the recorded pitches and channel balance, moving
DMA pointers, loop silence, a finite drum and return to BASIC with a
working `PRINT`.
