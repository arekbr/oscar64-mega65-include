# OscarTutorials ports for MEGA65

Browse the [complete lesson source tree](source). It has 96 numbered
lessons, with 101 C/C++ files and their local headers. The folder names
match the pinned [OscarTutorials upstream source](https://github.com/drmortalwombat/OscarTutorials/tree/a8ec7255f53c8040c875c2058d76128707b8ce31).

## Build from these files

From the repository root, initialize the original asset checkout and
use the verified Oscar64 version with its runtime headers.

```sh
git submodule update --init upstream/OscarTutorials
export OSCAR64=/path/to/oscar64
python3 tutorials/build.py upstream/OscarTutorials build/tutorial-prgs --native-sources
```

Append one or more lesson numbers to build a subset. Generated PRGs load
in BASIC 65. Lessons with `#embed` resources use the matching files from
the source submodule. Lesson 4030 builds with `-O0`. See the
[tutorial instructions](../../../tutorials/README.md) for running the
PRGs and the emulator checks.

## Reproduce the source tree

On a system with GNU patch, export to a fresh directory and compare
the result with the checked-in source tree.

```sh
python3 tutorials/build.py upstream/OscarTutorials build/tutorial-source --export-sources
diff -r native/ports/tutorials/source build/tutorial-source
```

The [lesson patches](../../../tutorials/patches) show the changes against
upstream. The [license and source notices](../../../NOTICE.md) identify
the original project and its revision.
