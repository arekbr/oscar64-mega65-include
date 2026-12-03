# Native MEGA65 programs

All programs in this collection have complete C or C++ sources. Use the
[verified Oscar64 revision](../README.md#compiler-compatibility) and build
for BASIC 65 with `-tm=mega65 -tf=prg -n`.

## Original lessons and examples

| Program | What it demonstrates |
| --- | --- |
| [Palette Banks](original/tutorials/palette_banks/README.md) | Switch between two VIC-IV RGB palettes while keeping the pixel indices and screen map in place. |
| [Raster Scope](original/tutorials/raster_scope/README.md) | Compare VIC-II and VIC-IV raster counters sampled over one frame and plotted in CHR16. |
| [Signal Harbor](original/examples/signal_harbor/README.md) | Read a navigation display and use the joystick to track a signal in a full-colour VIC-IV scene. |

The [MEGA65 Showcase](../showcase/README.md) has 13 more complete programs,
including Prism Forge, and a build that packages them on a D81.

## Full source of the Oscar64 ports

- [OscarTutorials](ports/tutorials/README.md) contains all 96 lessons and
  their 101 C/C++ source files for native BASIC 65.
- [Oscar64 examples](ports/examples/README.md) contains the native source
  for all 68 examples.

The original versions and shared assets are available from the
[upstream submodules](../README.md#get-the-sources).
