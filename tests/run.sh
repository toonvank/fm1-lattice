#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p out
${CC:-cc} -O2 -std=c11 -ffp-contract=off -Wall -Wextra -Werror \
    -fsanitize=undefined,float-cast-overflow -fno-sanitize-recover=all \
    tests/check.c -lm -o out/check
out/check
PYTHONPATH=tools python3 - <<'PY'
from pathlib import Path
import fm1_install
product, image = fm1_install.load_package(Path("out/lattice.fwsc"), force=False)
assert product == "FM-1_5288423"
assert fm1_install.package_board(image) == "fm1"
print("PASS  FM-1 package integrity, layout and identity", product)
PY
