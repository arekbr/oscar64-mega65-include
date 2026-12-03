# Signal Harbor

Receive four signals at a timing gate. Use joystick 2 Up and Down or
keys 1–4 to select a lane. Press Fire or Space when the signal reaches
the highlighted gate. A lock earns 10 points and a centred lock earns
25. A signal that passes the gate counts as a miss. Press Fire or Space
to start the next round.

Build from the repository root with Oscar64 and its matching runtime
headers. See [compiler compatibility](../../../../README.md#compiler-compatibility).

```sh
oscar64 -tm=mega65 -tf=prg -n -O2 "-i=$PWD/include" -o=signal_harbor.prg \
    native/original/examples/signal_harbor/signal_harbor.c
```

Start the PRG through BASIC 65. In Xemu, use `-prgmode 65 -curskeyjoy
-joyport 2` to use the cursor keys and right Ctrl as joystick 2. The
example takes over video, sound and input until reset.

## How it works

The four packets share one 16×16 sprite image at `$5200`. VIC-IV reads
absolute image addresses through 16-bit pointers at `$5000`. Each
sprite has a different group of 16 colours in palette bank 3. Bank 1
supplies the text and the full-colour tiles that mark the tracks and the
gate. The tiles and sprite are drawn in code at startup.
[MEGA65 VIC-IV register reference](https://github.com/MEGA65/mega65-user-guide/blob/e04ae2a75718a2b88432b2e1183f784422f398ed/appendix-viciv-registers.tex#L3087)

The main loop takes one step per raster frame. A packet advances in
ordinary sprite coordinates, so the same position drives both the
sprite and the hit test. Each successful lock plays a different
triangle tone on the SID assigned to that lane. Packet movement and
the four note timers advance independently.
