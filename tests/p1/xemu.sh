#!/usr/bin/env bash
set -euo pipefail

here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
repo=$(cd -- "$here/../.." && pwd)
oscar64=$(command -v "${OSCAR64:-oscar64}")
xemu=$(command -v "${XEMU:-xmega65}")
temp=$(mktemp -d)
trap 'rm -r -- "$temp"' EXIT
export TMPDIR="$temp"

output="$temp/results"
if [[ -n ${ARTIFACTS:-} ]]; then
    output="$ARTIFACTS/xemu"
fi
mkdir -p "$output"
output=$(cd -- "$output" && pwd)
python3 - "$xemu" <<'PY'
import hashlib
from pathlib import Path
import sys
exe = Path(sys.argv[1])
print(f"Xemu {exe} SHA-256 {hashlib.sha256(exe.read_bytes()).hexdigest()}")
PY

run_case() {
    local kind=$1 opt=$2 source=$3 want_rc=$4 want_bytes=$5
    shift 5
    local prefix="$output/$kind-O$opt" rc=0 readback
    "$oscar64" -tm=mega65 -tf=prg -n "-O$opt" "-i=$repo/include" \
        "-o=$prefix.prg" "$@" "$source" >"$prefix.build" 2>&1 || {
        cat "$prefix.build"
        return 1
    }
    if grep -qiE '\bwarning\b' "$prefix.build"; then
        cat "$prefix.build"
        return 1
    fi
    readback=$(python3 "$here/xemu_smoke.py" "$xemu" "$prefix.prg" "$prefix.log" 2>&1) || rc=$?
    printf '%s\n' "$readback" >"$prefix.result"
    if [[ $rc != "$want_rc" || $readback != "Xemu read-back $want_bytes"* ]]; then
        printf '!! %s -O%s: expected rc=%s, read-back %s, got rc=%s and %s\n' \
            "$kind" "$opt" "$want_rc" "$want_bytes" "$rc" "$readback" >&2
        return 1
    fi
    printf '%s -O%s rc=%s, %s\n' "$kind" "$opt" "$rc" "$want_bytes"
}

example="$repo/samples/mega65/p1_mmio.c"
for opt in 0 2; do
    run_case control "$opt" "$here/xemu_control.c" 0 "5a a5 12 a6 a6 a6 a6 34"
    run_case sample "$opt" "$example" 0 "5a a5 12 a6 a6 a6 a6 34"
    run_case omit_trigger "$opt" "$example" 1 "5a a5 12 11 22 33 44 34" -dOMIT_TRIGGER
    run_case omit_unlock "$opt" "$example" 1 "5a f5 12 11 22 33 44 34" -dOMIT_UNLOCK
done
if pgrep -f -- "^[^ ]+ .* -uartmon $temp/m65-smoke-[^ ]+/mon[.]sock" >/dev/null; then
    printf '!! an Xemu child is still using the test monitor path\n' >&2
    exit 1
fi
printf 'WYNIK: 8 Xemu trials, including 4 verified negative controls\n'
