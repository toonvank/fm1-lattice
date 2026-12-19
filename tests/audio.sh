#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p out
${CC:-cc} -O2 -std=c11 -ffp-contract=off -Wall -Wextra -Wno-unused-function tests/render.c -o out/render
for part in sub micro glass matrix suite; do
    seconds=16
    if [ "$part" = matrix ]; then seconds=120; fi
    if [ "$part" = suite ]; then seconds=604; fi
    out/render "$part" "$seconds" | ffmpeg -y -v error -f s16le -ar 44100 -ac 2 -i - \
        -af "afade=t=out:st=$((seconds-2)):d=2" -codec:a libmp3lame -b:a 192k \
        -metadata title="LATTICE / $part" "out/$part.mp3"
    echo "out/$part.mp3"
done
