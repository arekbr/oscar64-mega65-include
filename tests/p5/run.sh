#!/usr/bin/env bash
set -euo pipefail

here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
: "${MEGA65_ROM:?Set MEGA65_ROM to the BASIC 65 ROM}"
exec xvfb-run -a python3 -u "$here/run.py"
