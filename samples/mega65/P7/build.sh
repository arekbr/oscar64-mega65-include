#!/usr/bin/env bash
set -euo pipefail

here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
repo=$(cd -- "$here/../../.." && pwd)
output=${1:?Podaj katalog wyników}
oscar64=$(command -v "${OSCAR64:-oscar64}")
c1541=$(command -v "${C1541:-c1541}")
mkdir -p -- "$output"
output=$(cd -- "$output" && pwd)

"$oscar64" -tm=mega65 -tf=prg -n "-O${OSCAR64_OPT:-2}" "-i=$repo/include" \
    "-o=$output/flight.prg" "$here/demo.c" >"$output/build.log" 2>&1 || {
    cat "$output/build.log" >&2
    exit 1
}
if rg -qi '\bwarning\b' "$output/build.log"; then
    cat "$output/build.log" >&2
    exit 1
fi

python3 "$here/sprite.py" "$output/asset.seq"
disk=$(mktemp --suffix=.d81 "$output/flight-XXXXXXXX")
trap 'rm -f -- "$disk"' EXIT
"$c1541" -format 'flight marker,65' d81 "$disk" \
    -write "$output/flight.prg" flight \
    -write "$output/asset.seq" 'asset,s' >"$output/d81.log" 2>&1
mv -- "$disk" "$output/flight.d81"
"$c1541" -attach "$output/flight.d81" -list >>"$output/d81.log" 2>&1
printf '%s\n' "$output/flight.d81"
