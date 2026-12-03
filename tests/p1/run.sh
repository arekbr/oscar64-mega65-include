#!/usr/bin/env bash
set -euo pipefail

here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
oscar64=$(command -v "${OSCAR64:-oscar64}")
export PYTHONDONTWRITEBYTECODE=1

printf 'Oscar64 %s\n' "$oscar64"
args=()
if [[ -n ${ARTIFACTS:-} ]]; then
    args+=(--artifacts "$ARTIFACTS/listing")
fi
python3 "$here/check_p1.py" --oscar64 "$oscar64" "${args[@]}"
python3 "$here/check_cross.py" --cc "${CC:-gcc}"
