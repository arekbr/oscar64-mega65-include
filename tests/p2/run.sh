#!/usr/bin/env bash
set -euo pipefail

here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
oscar64=$(command -v "${OSCAR64:-oscar64}")
xemu=$(command -v "${XEMU:-xmega65}")
export PYTHONDONTWRITEBYTECODE=1

if [[ -n ${ARTIFACTS:-} ]]; then
    output="$ARTIFACTS/p2"
else
    output=$(mktemp -d)
    trap 'rm -r -- "$output"' EXIT
fi

python3 "$here/run.py" "$oscar64" "$xemu" "$output"
