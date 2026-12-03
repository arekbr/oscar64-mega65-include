# Source and license notices

The library, adaptations, tests and Showcase in this project are distributed
under the GNU General Public License, version 3. See [LICENSE](LICENSE).

The project includes MEGA65 adaptations dated 2026-12-03. Patches and
replacement examples under `samples/mega65` adapt [Oscar64 samples at
156307c](https://github.com/drmortalwombat/oscar64/tree/156307c3e6433839858feae59dea9dac400720bf/samples).
Lesson patches under `tutorials/patches` adapt [OscarTutorials at
a8ec725](https://github.com/drmortalwombat/OscarTutorials/tree/a8ec7255f53c8040c875c2058d76128707b8ce31).
Both upstream projects are maintained by
[drmortalwombat](https://github.com/drmortalwombat) and published under GPL v3.
See the pinned license files for
[Oscar64](https://github.com/drmortalwombat/oscar64/blob/156307c3e6433839858feae59dea9dac400720bf/LICENSE)
and [OscarTutorials](https://github.com/drmortalwombat/OscarTutorials/blob/a8ec7255f53c8040c875c2058d76128707b8ce31/LICENSE).
The submodules preserve the upstream sources, assets and credits. The
complete adaptations under [native/ports](native/README.md) come from
the same two revisions and retain their upstream source and license
notices. The programs under `native/original` were written for MEGA65.

`tests/fetch_references.py` obtains the register references from the
[MEGA65 core](https://github.com/MEGA65/mega65-core),
[MEGA65 User Guide](https://github.com/MEGA65/mega65-user-guide),
[LLVM-MOS SDK](https://github.com/llvm-mos/llvm-mos-sdk) and
[cc65](https://github.com/cc65/cc65).
The files are verified against `tests/ref/SHA256SUMS`.
BASIC 65 ROMs are obtained separately as described in the
[MEGA65 ROM FAQ](https://mega65.org/rom-faq).
