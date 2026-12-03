#!/usr/bin/env bash
set -euo pipefail

root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
output=${1:?Specify a fresh output directory}
mkdir "$output"
output=$(cd -- "$output" && pwd)
cd "$root"
export PYTHONDONTWRITEBYTECODE=1

python3 showcase/build.py "$output/O0" --opt 0
python3 showcase/build.py "$output/O2" --disk

display() {
    xvfb-run -a -s '-screen 0 1280x900x24 -noreset' "$@"
}

display python3 showcase/tutorials/graphics/verify.py "$output/O0" "$output/O2" "$output/graphics"

for opt in O0 O2; do
    prg=$output/$opt
    results=$output/check-$opt
    display python3 showcase/examples/prism_forge/verify.py "$prg/prism_forge.prg" "$results/prism_forge"
    display python3 showcase/examples/effects/verify.py "$prg/orbital_freight.prg" "$results/orbital_freight"
    display python3 showcase/examples/effects/verify_aurora.py "$prg/attic_aurora.prg" "$results/attic_aurora"
    python3 showcase/tutorials/audio/verify.py "$prg/sid_stereo.prg" "$prg/audio_dma.prg" "$results/audio"
    python3 showcase/tutorials/math/verify.py "$prg/math_unit.prg" "$results/math"
    display python3 showcase/examples/fractal/verify.py "$prg/fractal.prg" "$results/fractal"
    python3 showcase/tutorials/cpu/verify.py "$prg/far_cpu.prg" "$results/far_cpu"
    display python3 showcase/tutorials/compositing/verify.py "$prg/glass_signal.prg" "$results/glass_signal"
    python3 showcase/tutorials/storage/verify.py "$prg/sd_gallery.prg" "$results/sd_gallery"
done

python3 showcase/check_disk.py "$output/O2" "$output/disk"
