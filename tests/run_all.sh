#!/usr/bin/env bash
set -euo pipefail

tests=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
repo=$(cd -- "$tests/.." && pwd)
upstream=$(cd -- "${OSCAR64_SOURCE:?Set OSCAR64_SOURCE to the upstream checkout}" && pwd)
oscar64=$(command -v "${OSCAR64:-oscar64}")
work=$(mktemp -d)
trap 'rm -r -- "$work"' EXIT
export PYTHONDONTWRITEBYTECODE=1

printf 'Upstream Oscar64 %s\n' "$(git -C "$upstream" rev-parse HEAD)"
"$tests/p1/run.sh"

echo "Expected failures"
mutate() {
    local name=$1 file=$2 reason=$3
    shift 3
    local prefix="$work/$name"
    mkdir "$prefix"
    cp -R "$repo/include" "$prefix/include"
    local path="$prefix/include/mega65/$file"
    sed "$@" "$path" >"$prefix/changed"
    if cmp -s "$path" "$prefix/changed"; then
        printf '!! %s mutation made no change\n' "$name" >&2
        return 1
    fi
    mv -- "$prefix/changed" "$path"
    python3 "$tests/p1/check_p1.py" --oscar64 "$oscar64" --include "$prefix/include" --expect-fail "$reason"
}

mutate shifted_field vic4.h 'vic4.ctrl_c: expected write $D054' \
    -e '/byte[[:space:]]*ctrl_c;/i\	byte pad_mut;'
mutate wrong_mask vic4.h 'VIC4_CTRLC_VFAST: expected write' \
    -e '/^#define VIC4_CTRLC_VFAST/s/0x40/0x20/'
mutate wrong_base dmagic.h 'dmagic.addr_lsb_trig: expected write $D700' \
    -e '/^#define dmagic/s/0xd700/0xd701/'
mutate short_word vic4.h 'vic4.line_step: expected write $D059' \
    -e 's/volatile word\([[:space:]]*line_step;\)/volatile byte\1/'
mutate swapped_record dmagic.h 'job.sub_command: expected write $1809' \
    -e '/byte[[:space:]]*sub_command;/h' -e '/byte[[:space:]]*sub_command;/d' \
    -e '/word[[:space:]]*modulo;/G'

sed 's/GS VIC-IV:VFAST/GS VIC-IV:NO_SUCH_REGISTER/' "$tests/p1/expected.tsv" >"$work/bad-ref.tsv"
if cmp -s "$tests/p1/expected.tsv" "$work/bad-ref.tsv"; then
    printf '!! reference mutation made no change\n' >&2
    exit 1
fi
python3 "$tests/p1/check_p1.py" --oscar64 "$oscar64" --table "$work/bad-ref.tsv" \
    --expect-fail "reference 'GS VIC-IV:NO_SUCH_REGISTER': expected one match, found 0"
python3 "$tests/p1/check_p1.py" --oscar64 "$oscar64" --drop 'vic4.color_border' \
    --expect-fail 'vic4.color_border: expected write $D020'
echo 'WYNIK: 7 address, mask, source and listing negative controls detected'

cat >"$work/coexist.c" <<'C'
#include <c64/vic.h>
#include <c64/cia.h>
#include <c64/sid.h>
#include <mega65/vic4.h>
#include <mega65/cia.h>
#include <mega65/sid.h>
#include <mega65/io.h>
#include <mega65/dmagic.h>
#include <mega65/input.h>
#include <mega65/video.h>
#include <mega65/dma_memory.h>
#include <mega65/raster.h>
#include <mega65/cia_timer.h>
#include <mega65/controls.h>
#include <mega65/audio.h>
#include <mega65/kernal.h>
#include <mega65/hyppo.h>
#include <mega65/bitmap.h>
#include <mega65/cartridge.h>
#include <mega65/lzo.h>
#include <mega65/memory_map.h>
#include <mega65/raster_schedule.h>
#include <mega65/sprites.h>
#include <mega65/standalone.h>
#include <mega65/scrolling.h>
#include <mega65/sprite_mux.h>

#define BYTE_AT(address) (*(volatile byte *)(address))
int main(void)
{
    BYTE_AT(0x1700) = sizeof(struct VIC4);
    BYTE_AT(0x1701) = sizeof(struct DMAJobF018B);
    BYTE_AT(0x1702) = sizeof(struct DMAgic);
    return 0;
}
C
for opt in 0 2; do
    "$oscar64" -tm=mega65 -tf=prg -n "-O$opt" "-i=$repo/include" \
        "-o=$work/coexist-O$opt.prg" "$work/coexist.c" >"$work/coexist-O$opt.log" 2>&1 || {
        cat "$work/coexist-O$opt.log"
        exit 1
    }
    if grep -qiE '\bwarning\b' "$work/coexist-O$opt.log"; then
        cat "$work/coexist-O$opt.log"
        exit 1
    fi
    python3 - "$work/coexist-O$opt.asm" "$tests/p1" <<'PY'
from pathlib import Path
import sys
sys.path.insert(0, sys.argv[2])
from check_p1 import trace_listing
trace = trace_listing(Path(sys.argv[1]).read_text())
sizes = [("write", 0x1700, 128), ("write", 0x1701, 12), ("write", 0x1702, 18)]
if trace != sizes:
    raise SystemExit(f"!! unexpected coexistence/structure-size probe {trace}")
PY
done
echo 'WYNIK: C64 and MEGA65 headers coexist at -O0 and -O2'

printf 'Building upstream C64 examples twice\n'
for run in baseline extra; do
    mkdir "$work/$run"
    git -C "$upstream" archive HEAD samples | tar -xf - -C "$work/$run"
done
# Use a wrapper so rules that omit OSCAR64_CFLAGS also get the include path.
printf '#!/usr/bin/env bash\nexec "$P1_OSCAR64" "-i=$P1_INCLUDE" "$@"\n' >"$work/with-include"
chmod +x "$work/with-include"
export P1_OSCAR64="$oscar64" P1_INCLUDE="$repo/include"
for run in baseline extra; do
    compiler=$oscar64
    if [[ $run == extra ]]; then
        compiler=$work/with-include
    fi
    make -C "$work/$run/samples" -j4 "OSCAR64_CC=$compiler" "OSCAR64_CXX=$compiler" >"$work/$run.log" 2>&1 || {
        cat "$work/$run.log"
        exit 1
    }
done
if [[ -n ${ARTIFACTS:-} ]]; then
    cp "$work/baseline.log" "$ARTIFACTS/c64-baseline.log"
    cp "$work/extra.log" "$ARTIFACTS/c64-extra.log"
fi
python3 - "$work" <<'PY'
from pathlib import Path
import sys
root = Path(sys.argv[1])
kinds = {".prg", ".crt", ".d64"}
def binaries(path):
    return {f.relative_to(path): f.read_bytes() for f in path.rglob("*")
            if f.suffix in kinds and f.is_file()}
baseline = binaries(root / "baseline")
extra = binaries(root / "extra")
for name in sorted(baseline.keys() | extra.keys()):
    if baseline.get(name) != extra.get(name):
        raise SystemExit(f"!! C64 parity differs for {name}")
if not baseline:
    raise SystemExit("!! no upstream binaries built")
counts = ", ".join(f"{suffix} {sum(p.suffix == suffix for p in baseline)}" for suffix in sorted(kinds))
print(f"WYNIK: {len(baseline)} identical upstream C64 files ({counts})")
PY

"$tests/p1/xemu.sh"
echo 'P1 PASS'

for step in p2 p3 p4; do
    "$tests/$step/run.sh"
done

if [[ -z ${MEGA65_ROM:-} ]]; then
    echo 'WYNIK: P1-P4 PASS. Set MEGA65_ROM to run P5-P7.'
    exit 0
fi

for step in p5 p6 p6-hyppo p7; do
    "$tests/$step/run.sh"
done
echo 'WYNIK CAŁOŚCI: P1-P7 PASS'
